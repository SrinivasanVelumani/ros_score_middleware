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

#ifndef SCORE_MW_COM_IMAGE_CAPTURE_H
#define SCORE_MW_COM_IMAGE_CAPTURE_H

#include "configs.h"
#include "image_datatype.h"

#include <cstdint>
#include <string>

namespace score::mw::com
{

/// @brief Captures frames from a V4L2 camera device (e.g. /dev/video).
///        Uses memory-mapped (mmap) buffers for efficient zero-copy capture.
class CameraCapture
{
  public:
    static constexpr std::uint32_t DEFAULT_WIDTH  = 640U;
    static constexpr std::uint32_t DEFAULT_HEIGHT = 480U;

    explicit CameraCapture(std::string device = score::mw::com::config::kCameraDevice);
    ~CameraCapture();

    CameraCapture(const CameraCapture&)            = delete;
    CameraCapture& operator=(const CameraCapture&) = delete;

    /// @brief Open the device, set YUYV format, allocate mmap buffers, start streaming.
    /// @return true on success.
    bool Open();

    /// @brief Block until a frame is ready (up to 2 s), copy it into @p out.
    /// @return true on success, false on timeout or error.
    bool ReadFrame(Image& out);

    /// @brief Stop streaming, unmap buffers, close the file descriptor.
    void Close();

    bool IsOpen() const noexcept { return fd_ >= 0; }

  private:
    struct MmapBuffer
    {
        void*       start{nullptr};
        std::size_t length{0U};
    };

    bool InitFormat();
    bool InitMmap();
    bool StartStreaming();
    void StopStreaming();
    void FreeMmapBuffers();

    std::string device_;
    int         fd_{-1};

    // Filled in by InitFormat() from VIDIOC_S_FMT response
    std::uint32_t actual_width_{0U};
    std::uint32_t actual_height_{0U};
    std::uint32_t actual_step_{0U};       // bytes per row
    std::uint32_t actual_frame_size_{0U}; // sizeimage reported by driver

    static constexpr std::size_t NUM_BUFFERS = 4U;
    MmapBuffer buffers_[NUM_BUFFERS]{};

    std::uint64_t sequence_{0U};
};

}  // namespace score::mw::com

#endif  // SCORE_MW_COM_IMAGE_CAPTURE_H
