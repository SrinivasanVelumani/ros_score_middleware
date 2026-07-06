/********************************************************************************
 * Copyright (c) 2026 Contributors to the Eclipse Foundation
 *
 * See the NOTICE file(s) distributed with this work for additional
 * information regarding copyright ownership.
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "image_capture.h"

#include "score/mw/log/logging.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <unistd.h>

#include <cstring>

namespace score::mw::com
{

namespace
{

/// Wrapper around ioctl that retries on EINTR.
int xioctl(int fd, unsigned long request, void* arg)
{
    int ret{};
    do
    {
        ret = ::ioctl(fd, request, arg);
    } while (ret == -1 && errno == EINTR);
    return ret;
}

/// Returns the current errno description as std::string to avoid
/// the deprecated char* overload of LogStream::operator<<.
std::string ErrnoStr()
{
    return std::string{std::strerror(errno)};
}

}  // namespace

CameraCapture::CameraCapture(std::string device) : device_{std::move(device)} {}

CameraCapture::~CameraCapture()
{
    Close();
}

bool CameraCapture::Open()
{
    fd_ = ::open(device_.c_str(), O_RDWR | O_NONBLOCK);
    if (fd_ < 0)
    {
        score::mw::log::LogError("Cam") << "Cannot open" << device_ << ":" << ErrnoStr();
        return false;
    }

    // Verify V4L2 capture capability
    v4l2_capability cap{};
    if (xioctl(fd_, VIDIOC_QUERYCAP, &cap) < 0)
    {
        score::mw::log::LogError("Cam") << device_ << "is not a V4L2 device";
        ::close(fd_);
        fd_ = -1;
        return false;
    }
    if (!(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE))
    {
        score::mw::log::LogError("Cam") << device_ << "does not support video capture";
        ::close(fd_);
        fd_ = -1;
        return false;
    }
    if (!(cap.capabilities & V4L2_CAP_STREAMING))
    {
        score::mw::log::LogError("Cam") << device_ << "does not support streaming I/O";
        ::close(fd_);
        fd_ = -1;
        return false;
    }

    if (!InitFormat() || !InitMmap() || !StartStreaming())
    {
        Close();
        return false;
    }

    score::mw::log::LogInfo("Cam") << "Camera ready:" << device_
                                    << DEFAULT_WIDTH << "x" << DEFAULT_HEIGHT << "YUYV";
    return true;
}

bool CameraCapture::InitFormat()
{
    v4l2_format fmt{};
    fmt.type                = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width       = DEFAULT_WIDTH;
    fmt.fmt.pix.height      = DEFAULT_HEIGHT;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    fmt.fmt.pix.field       = V4L2_FIELD_INTERLACED;

    if (xioctl(fd_, VIDIOC_S_FMT, &fmt) < 0)
    {
        score::mw::log::LogError("Cam") << "VIDIOC_S_FMT failed:" << ErrnoStr();
        return false;
    }
    if (fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_YUYV)
    {
        score::mw::log::LogError("Cam") << device_ << "does not support YUYV pixel format";
        return false;
    }

    // Read back the driver-negotiated values — may differ from what was requested
    actual_width_      = fmt.fmt.pix.width;
    actual_height_     = fmt.fmt.pix.height;
    actual_step_       = fmt.fmt.pix.bytesperline;
    actual_frame_size_ = fmt.fmt.pix.sizeimage;

    if (actual_frame_size_ > static_cast<std::uint32_t>(IMAGE_MAX_DATA_BYTES))
    {
        score::mw::log::LogError("Cam")
            << "Driver frame size" << actual_frame_size_
            << "exceeds IMAGE_MAX_DATA_BYTES" << IMAGE_MAX_DATA_BYTES
            << "— increase IMAGE_MAX_DATA_BYTES or lower the resolution";
        return false;
    }

    score::mw::log::LogInfo("Cam")
        << "Format negotiated:" << actual_width_ << "x" << actual_height_
        << "step=" << actual_step_ << "sizeimage=" << actual_frame_size_;
    return true;
}

bool CameraCapture::InitMmap()
{
    v4l2_requestbuffers req{};
    req.count  = static_cast<std::uint32_t>(NUM_BUFFERS);
    req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    if (xioctl(fd_, VIDIOC_REQBUFS, &req) < 0)
    {
        score::mw::log::LogError("Cam") << "VIDIOC_REQBUFS failed:" << ErrnoStr();
        return false;
    }
    if (req.count < 2U)
    {
        score::mw::log::LogError("Cam") << "Insufficient mmap buffer memory on device";
        return false;
    }

    for (std::size_t i = 0U; i < NUM_BUFFERS; ++i)
    {
        v4l2_buffer buf{};
        buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index  = static_cast<std::uint32_t>(i);

        if (xioctl(fd_, VIDIOC_QUERYBUF, &buf) < 0)
        {
            score::mw::log::LogError("Cam") << "VIDIOC_QUERYBUF failed for buffer" << i;
            return false;
        }

        buffers_[i].length = buf.length;
        buffers_[i].start  = ::mmap(nullptr,
                                     buf.length,
                                     PROT_READ | PROT_WRITE,
                                     MAP_SHARED,
                                     fd_,
                                     buf.m.offset);

        if (buffers_[i].start == MAP_FAILED)
        {
            score::mw::log::LogError("Cam") << "mmap failed for buffer" << i << ":" << ErrnoStr();
            buffers_[i].start  = nullptr;
            buffers_[i].length = 0U;
            return false;
        }
    }
    return true;
}

bool CameraCapture::StartStreaming()
{
    for (std::size_t i = 0U; i < NUM_BUFFERS; ++i)
    {
        v4l2_buffer buf{};
        buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index  = static_cast<std::uint32_t>(i);

        if (xioctl(fd_, VIDIOC_QBUF, &buf) < 0)
        {
            score::mw::log::LogError("Cam") << "VIDIOC_QBUF failed for buffer" << i << ":" << ErrnoStr();
            return false;
        }
    }

    v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (xioctl(fd_, VIDIOC_STREAMON, &type) < 0)
    {
        score::mw::log::LogError("Cam") << "VIDIOC_STREAMON failed:" << ErrnoStr();
        return false;
    }

    score::mw::log::LogInfo("Cam") << "Streaming started";
    return true;
}

bool CameraCapture::ReadFrame(Image& out)
{
    // Wait for a frame to become ready (2-second timeout)
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd_, &fds);
    timeval tv{2, 0};

    const int r = ::select(fd_ + 1, &fds, nullptr, nullptr, &tv);
    if (r < 0 && errno != EINTR)
    {
        score::mw::log::LogError("Cam") << "select() error:" << ErrnoStr();
        return false;
    }
    if (r == 0)
    {
        score::mw::log::LogWarn("Cam") << "select() timeout: no frame within 2 s";
        return false;
    }

    v4l2_buffer buf{};
    buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    if (xioctl(fd_, VIDIOC_DQBUF, &buf) < 0)
    {
        score::mw::log::LogError("Cam") << "VIDIOC_DQBUF failed:" << ErrnoStr();
        return false;
    }

    // Populate the Image struct from driver-reported dimensions
    out.sequence       = sequence_++;
    out.width          = actual_width_;
    out.height         = actual_height_;
    out.step           = actual_step_;
    out.encoding       = ImageEncoding::kYUYV;
    out.timestamp_sec  = static_cast<std::uint32_t>(buf.timestamp.tv_sec);
    out.timestamp_nsec = static_cast<std::uint32_t>(buf.timestamp.tv_usec) * 1000U;

    // Clamp to actual frame size reported during init (already validated <= IMAGE_MAX_DATA_BYTES)
    const auto copy_bytes = (buf.bytesused < actual_frame_size_)
                                ? buf.bytesused
                                : actual_frame_size_;
    out.data_length = copy_bytes;
    std::memcpy(out.data.data(), buffers_[buf.index].start, copy_bytes);

    // Requeue the buffer for the next capture
    if (xioctl(fd_, VIDIOC_QBUF, &buf) < 0)
    {
        score::mw::log::LogError("Cam") << "VIDIOC_QBUF (requeue) failed:" << ErrnoStr();
        return false;
    }

    return true;
}

void CameraCapture::StopStreaming()
{
    if (fd_ < 0)
    {
        return;
    }
    v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    xioctl(fd_, VIDIOC_STREAMOFF, &type);
    score::mw::log::LogInfo("Cam") << "Streaming stopped";
}

void CameraCapture::FreeMmapBuffers()
{
    for (auto& buf : buffers_)
    {
        if (buf.start != nullptr && buf.start != MAP_FAILED)
        {
            ::munmap(buf.start, buf.length);
        }
        buf.start  = nullptr;
        buf.length = 0U;
    }
}

void CameraCapture::Close()
{
    StopStreaming();
    FreeMmapBuffers();
    if (fd_ >= 0)
    {
        ::close(fd_);
        fd_ = -1;
        score::mw::log::LogInfo("Cam") << "Camera closed:" << device_;
    }
}

}  // namespace score::mw::com
