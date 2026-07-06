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

#include "assert_handler.h"
#include "configs.h"
#include "image_sender_receiver.h"

#include "score/mw/log/logging.h"
#include "score/mw/com/runtime.h"

#include <cstdlib>
#include <iostream>

// Hardcoded IPC config path (relative to bazel workspace root)
static constexpr const char* kManifestPath = "src/etc/mw_com_config.json";

int main()
{
    // Point score logging to our config so Info/Debug messages appear on console
    ::setenv("SCORE_LOG_CONFIG", "src/etc/logging.json", 0);

    std::cerr << "[image_publisher] starting...\n";

    score::mw::com::SetupAssertHandler();

    // Initialise the IPC runtime with the service manifest
    score::StringLiteral runtime_args[2U] = {"--service_instance_manifest", kManifestPath};
    score::mw::com::runtime::InitializeRuntime(2, runtime_args);

    const auto specifier_result = score::mw::com::InstanceSpecifier::Create(std::string{"score/ImageService"});
    if (!specifier_result.has_value())
    {
        std::cerr << "[image_publisher] Invalid instance specifier.\n";
        return EXIT_FAILURE;
    }

    std::cerr << "[image_publisher] IPC runtime ready. Opening " << score::mw::com::config::kCameraDevice << "...\n";
    score::mw::log::LogInfo("Pub") << "Image publisher starting — reading from " << score::mw::com::config::kCameraDevice;

    score::mw::com::ImageSenderReceiver handler{};
    return handler.RunAsSkeleton(specifier_result.value());
}
