# *******************************************************************************
# Copyright (c) 2026 Contributors to the Eclipse Foundation
#
# See the NOTICE file(s) distributed with this work for additional
# information regarding copyright ownership.
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

# Publisher: opens /dev/video0, captures YUYV frames, sends over IPC
cc_binary(
    name = "image_publisher",
    srcs = [
        "assert_handler.cpp",
        "assert_handler.h",
        "main.cpp",
    ],
    data = ["etc/mw_com_config.json"],
    visibility = ["//visibility:public"],
    deps = [
        ":image_sender_receiver",
        "@score_baselibs//score/language/futurecpp",
        "@score_baselibs//score/mw/log:frontend",
        "@score_communication//score/mw/com",
    ],
)

# Subscriber: receives IPC frames and logs them
cc_binary(
    name = "image_subscriber",
    srcs = [
        "assert_handler.cpp",
        "assert_handler.h",
        "main_subscriber.cpp",
    ],
    data = ["etc/mw_com_config.json"],
    visibility = ["//visibility:public"],
    deps = [
        ":image_sender_receiver",
        "@score_baselibs//score/language/futurecpp",
        "@score_baselibs//score/mw/log:frontend",
        "@score_communication//score/mw/com",
    ],
)

cc_library(
    name = "image_sender_receiver",
    srcs = [
        "image_sender_receiver.cpp",
    ],
    hdrs = [
        "image_sender_receiver.h",
    ],
    deps = [
        ":configs",
        ":image_capture",
        ":image_datatype",
        "@score_baselibs//score/mw/log:frontend",
        "@score_communication//score/mw/com",
    ],
)

# Shared library exposing a plain C API consumed by the ROS 2 ament_cmake bridge.
# Build with: bazel build //src:libimage_ipc_bridge.so
cc_binary(
    name = "libimage_ipc_bridge.so",
    srcs = [
        "assert_handler.cpp",
        "assert_handler.h",
        "image_ipc_bridge.cpp",
        "image_ipc_bridge.h",
    ],
    linkshared = True,
    visibility = ["//visibility:public"],
    deps = [
        ":configs",
        ":image_datatype",
        "@score_baselibs//score/language/futurecpp",
        "@score_baselibs//score/mw/log:frontend",
        "@score_communication//score/mw/com",
    ],
)

cc_library(
    name = "configs",
    hdrs = [
        "configs.h",
    ],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "image_capture",
    srcs = [
        "image_capture.cpp",
    ],
    hdrs = [
        "image_capture.h",
    ],
    deps = [
        ":configs",
        ":image_datatype",
        "@score_baselibs//score/mw/log:frontend",
    ],
)

cc_library(
    name = "image_datatype",
    hdrs = [
        "image_datatype.h",
    ],
    deps = [
        "@score_baselibs//score/language/futurecpp",
        "@score_communication//score/mw/com",
    ],
)
