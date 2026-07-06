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

#include "image_ipc_bridge.h"
#include "assert_handler.h"
#include "image_datatype.h"

#include "score/mw/log/logging.h"
#include "score/mw/com/runtime.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;
using namespace score::mw::com;

namespace
{

std::atomic<bool> g_bridge_shutdown{false};

void BridgeSignalHandler(int /*sig*/) noexcept
{
    g_bridge_shutdown.store(true, std::memory_order_relaxed);
}

constexpr std::size_t SAMPLES_PER_CYCLE = 2U;

/// @brief Map IPC ImageEncoding to the ROS 2 sensor_msgs encoding string.
constexpr const char* ToRosEncoding(ImageEncoding enc) noexcept
{
    switch (enc)
    {
        case ImageEncoding::kRGB8:  return "rgb8";
        case ImageEncoding::kBGR8:  return "bgr8";
        case ImageEncoding::kGray8: return "mono8";
        case ImageEncoding::kRGBA8: return "rgba8";
        case ImageEncoding::kYUYV:  return "yuv422_yuy2";
        default:                    return "rgb8";
    }
}

}  // namespace

extern "C" int ipc_proxy_run(const char*      manifest_path,
                              const char*      log_config_path,
                              image_frame_cb_t callback,
                              void*            user_data)
{
    if (log_config_path != nullptr)
    {
        ::setenv("SCORE_LOG_CONFIG", log_config_path, 0);
    }

    score::mw::com::SetupAssertHandler();

    std::signal(SIGINT,  BridgeSignalHandler);
    std::signal(SIGTERM, BridgeSignalHandler);

    // Initialise the IPC runtime with the service manifest
    score::StringLiteral runtime_args[2U] = {"--service_instance_manifest", manifest_path};
    score::mw::com::runtime::InitializeRuntime(2, runtime_args);

    const auto specifier_result =
        score::mw::com::InstanceSpecifier::Create(std::string{"score/ImageService"});
    if (!specifier_result.has_value())
    {
        std::cerr << "[IpcBridge] Invalid instance specifier.\n";
        return EXIT_FAILURE;
    }
    const auto& specifier = specifier_result.value();

    // Wait until the publisher skeleton comes online
    ServiceHandleContainer<impl::HandleType> handles{};
    do
    {
        if (g_bridge_shutdown.load(std::memory_order_relaxed))
        {
            return EXIT_SUCCESS;
        }
        auto handles_result = ImageServiceProxy::FindService(specifier);
        if (!handles_result.has_value())
        {
            score::mw::log::LogError("IpcBridge") << "FindService failed:" << handles_result.error();
            return EXIT_FAILURE;
        }
        handles = std::move(handles_result).value();
        if (handles.empty())
        {
            score::mw::log::LogDebug("IpcBridge") << "Service not found yet, retrying in 500 ms...";
            std::cerr << "[IpcBridge] Waiting for image_publisher (score/ImageService)...\n";
            std::this_thread::sleep_for(500ms);
        }
    } while (handles.empty());

    auto proxy_result = ImageServiceProxy::Create(std::move(handles.front()));
    if (!proxy_result.has_value())
    {
        score::mw::log::LogError("IpcBridge") << "Unable to construct proxy:" << proxy_result.error();
        return EXIT_FAILURE;
    }
    auto& proxy = proxy_result.value();

    proxy.image_event_.Subscribe(SAMPLES_PER_CYCLE);
    std::cerr << "[IpcBridge] Subscribed to ImageService. Forwarding frames (Ctrl+C to stop)...\n";

    std::size_t total_frames{0U};

    while (!g_bridge_shutdown.load(std::memory_order_relaxed))
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(33));  // ~30 fps poll rate

        auto result = proxy.image_event_.GetNewSamples(
            [&callback, &user_data, &total_frames](SamplePtr<Image> sample) noexcept {
                ++total_frames;

                score::mw::log::LogDebug("IpcBridge")
                    << "frame#" << total_frames
                    << " seq=" << sample->sequence
                    << " res=" << sample->width << "x" << sample->height
                    << " bytes=" << sample->data_length;
                std::cerr << "[IpcBridge] frame#" << total_frames
                          << " seq=" << sample->sequence
                          << " res=" << sample->width << "x" << sample->height
                          << " bytes=" << sample->data_length
                          << " -> /camera/image\n";

                if (callback != nullptr)
                {
                    callback(
                        sample->width,
                        sample->height,
                        sample->step,
                        ToRosEncoding(sample->encoding),
                        sample->timestamp_sec,
                        sample->timestamp_nsec,
                        sample->data.data(),
                        sample->data_length,
                        user_data);
                }
            },
            SAMPLES_PER_CYCLE);

        if (!result.has_value())
        {
            score::mw::log::LogError("IpcBridge") << "GetNewSamples error:" << result.error();
            proxy.image_event_.Unsubscribe();
            return EXIT_FAILURE;
        }
    }

    score::mw::log::LogInfo("IpcBridge")
        << "Shutdown. Total frames forwarded:" << total_frames;
    proxy.image_event_.Unsubscribe();
    return EXIT_SUCCESS;
}
