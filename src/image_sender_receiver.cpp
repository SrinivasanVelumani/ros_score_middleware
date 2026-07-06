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

#include "image_sender_receiver.h"
#include "image_capture.h"
#include "configs.h"

#include "score/mw/log/logging.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;

namespace score::mw::com
{

namespace
{

std::atomic<bool> g_shutdown{false};

void SignalHandler(int /*sig*/) noexcept
{
    g_shutdown.store(true, std::memory_order_relaxed);
}

void InstallSignalHandlers()
{
    std::signal(SIGINT,  SignalHandler);
    std::signal(SIGTERM, SignalHandler);
}

constexpr std::size_t SAMPLES_PER_CYCLE = 2U;

}  // namespace

// ---------------------------------------------------------------------------
// Skeleton (publisher) — reads from /dev/video, sends over IPC
// ---------------------------------------------------------------------------
int ImageSenderReceiver::RunAsSkeleton(const score::mw::com::InstanceSpecifier& instance_specifier)
{
    InstallSignalHandlers();

    CameraCapture camera{score::mw::com::config::kCameraDevice};
    if (!camera.Open())
    {
        score::mw::log::LogError("ImgSk") << "Failed to open" << score::mw::com::config::kCameraDevice << ". Aborting.";
        std::cerr << "[ImgSk] ERROR: Failed to open " << score::mw::com::config::kCameraDevice << "\n";
        return EXIT_FAILURE;
    }
    std::cerr << "[ImgSk] Camera " << score::mw::com::config::kCameraDevice << " opened OK\n";

    score::mw::log::LogInfo("ImgSk") << "Creating skeleton for" << instance_specifier.ToString();
    auto create_result = ImageServiceSkeleton::Create(instance_specifier);
    if (!create_result.has_value())
    {
        score::mw::log::LogError("ImgSk") << "Unable to construct skeleton:" << create_result.error();
        return EXIT_FAILURE;
    }
    auto& skeleton = create_result.value();

    const auto offer_result = skeleton.OfferService();
    if (!offer_result.has_value())
    {
        score::mw::log::LogError("ImgSk") << "Unable to offer service:" << offer_result.error();
        return EXIT_FAILURE;
    }
    score::mw::log::LogInfo("ImgSk") << "Service offered. Publishing camera frames (Ctrl+C to stop)...";
    std::cerr << "[ImgSk] Service offered. Sending frames (Ctrl+C to stop)...\n";

    while (!g_shutdown.load(std::memory_order_relaxed))
    {
        auto sample_result = skeleton.image_event_.Allocate();
        if (!sample_result.has_value())
        {
            score::mw::log::LogError("ImgSk") << "Sample allocation failed:" << sample_result.error();
            break;
        }
        auto sample = std::move(sample_result).value();

        if (!camera.ReadFrame(*sample))
        {
            score::mw::log::LogWarn("ImgSk") << "Camera read failed or timed out, retrying...";
            continue;
        }

        score::mw::log::LogDebug("ImgSk")
            << "Sending frame seq=" << sample->sequence
            << " ts=" << sample->timestamp_sec << "." << sample->timestamp_nsec
            << " bytes=" << sample->data_length;
        std::cerr << "[ImgSk] frame seq=" << sample->sequence
                  << " bytes=" << sample->data_length << "\n";

        skeleton.image_event_.Send(std::move(sample));
    }

    score::mw::log::LogInfo("ImgSk") << "Shutdown. Stopping service offer...";
    skeleton.StopOfferService();
    score::mw::log::LogInfo("ImgSk") << "Skeleton terminated.";
    return EXIT_SUCCESS;
}

// ---------------------------------------------------------------------------
// Proxy (subscriber) — receives IPC frames and logs them
// ---------------------------------------------------------------------------
int ImageSenderReceiver::RunAsProxy(const score::mw::com::InstanceSpecifier& instance_specifier)
{
    InstallSignalHandlers();

    score::mw::log::LogInfo("ImgPx") << "Looking for ImageService" << instance_specifier.ToString();

    ServiceHandleContainer<impl::HandleType> handles{};
    do
    {
        if (g_shutdown.load(std::memory_order_relaxed))
        {
            return EXIT_SUCCESS;
        }
        auto handles_result = ImageServiceProxy::FindService(instance_specifier);
        if (!handles_result.has_value())
        {
            score::mw::log::LogError("ImgPx") << "FindService failed:" << handles_result.error();
            return EXIT_FAILURE;
        }
        handles = std::move(handles_result).value();
        if (handles.empty())
        {
            score::mw::log::LogDebug("ImgPx") << "Service not found yet, retrying in 500 ms...";
            std::this_thread::sleep_for(500ms);
        }
    } while (handles.empty());

    score::mw::log::LogInfo("ImgPx") << "Service found. Constructing proxy...";

    auto proxy_result = ImageServiceProxy::Create(std::move(handles.front()));
    if (!proxy_result.has_value())
    {
        score::mw::log::LogError("ImgPx") << "Unable to construct proxy:" << proxy_result.error();
        return EXIT_FAILURE;
    }
    auto& proxy = proxy_result.value();

    score::mw::log::LogInfo("ImgPx") << "Subscribing to image_event (Ctrl+C to stop)...";
    std::cerr << "[ImgPx] Subscribed. Waiting for frames (Ctrl+C to stop)...\n";
    proxy.image_event_.Subscribe(SAMPLES_PER_CYCLE);

    std::size_t total_frames{0U};

    while (!g_shutdown.load(std::memory_order_relaxed))
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(33));  // ~30 fps poll rate

        auto num_samples_result = proxy.image_event_.GetNewSamples(
            [&total_frames, &instance_specifier](SamplePtr<Image> sample) noexcept {
                ++total_frames;
                score::mw::log::LogInfo("ImgPx")
                    << instance_specifier.ToString()
                    << " frame#" << total_frames
                    << " seq="   << sample->sequence
                    << " ts="    << sample->timestamp_sec << "." << sample->timestamp_nsec
                    << " size="  << sample->data_length << "B"
                    << " res="   << sample->width << "x" << sample->height << " YUYV";
                std::cerr << "[ImgPx] frame#" << total_frames
                          << " seq=" << sample->sequence
                          << " size=" << sample->data_length << "B"
                          << " res=" << sample->width << "x" << sample->height << "\n";
            },
            SAMPLES_PER_CYCLE);

        if (!num_samples_result.has_value())
        {
            score::mw::log::LogError("ImgPx") << "GetNewSamples error:" << num_samples_result.error();
            proxy.image_event_.Unsubscribe();
            return EXIT_FAILURE;
        }
    }

    score::mw::log::LogInfo("ImgPx")
        << "Shutdown. Total frames received:" << total_frames << ". Unsubscribing...";
    proxy.image_event_.Unsubscribe();
    score::mw::log::LogInfo("ImgPx") << "Proxy terminated.";
    return EXIT_SUCCESS;
}

}  // namespace score::mw::com
