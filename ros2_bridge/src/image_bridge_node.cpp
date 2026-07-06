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

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

#include <cstdlib>
#include <string>

// ---------------------------------------------------------------------------
// Plain-C callback — called from the score IPC polling thread.
// user_data is a non-owning raw pointer to the rclcpp publisher.
// rclcpp publishers are thread-safe, so publishing here is safe.
// ---------------------------------------------------------------------------
static void on_image_frame(
    uint32_t       width,
    uint32_t       height,
    uint32_t       step,
    const char*    encoding,
    uint32_t       timestamp_sec,
    uint32_t       timestamp_nsec,
    const uint8_t* data,
    uint32_t       data_len,
    void*          user_data)
{
    auto* pub = static_cast<
        rclcpp::Publisher<sensor_msgs::msg::Image>*>(user_data);

    sensor_msgs::msg::Image msg{};
    msg.header.stamp.sec     = static_cast<int32_t>(timestamp_sec);
    msg.header.stamp.nanosec = timestamp_nsec;
    msg.header.frame_id      = "camera";
    msg.height               = height;
    msg.width                = width;
    msg.step                 = step;
    msg.encoding             = encoding;
    msg.is_bigendian         = 0U;
    msg.data.assign(data, data + data_len);

    pub->publish(msg);
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv)
{
    rclcpp::init(argc, argv);

    auto node = rclcpp::Node::make_shared("image_bridge");

    // Paths can be overridden at launch time:
    //   ros2 run image_bridge image_bridge_node \
    //       --ros-args -p manifest_path:=/abs/path/to/mw_com_config.json
    node->declare_parameter("manifest_path",
        "src/etc/mw_com_config.json");
    node->declare_parameter("log_config_path",
        "src/etc/logging.json");

    const std::string manifest  = node->get_parameter("manifest_path").as_string();
    const std::string log_cfg   = node->get_parameter("log_config_path").as_string();

    auto pub = node->create_publisher<sensor_msgs::msg::Image>(
        "/camera/image", rclcpp::QoS(10));

    RCLCPP_INFO(node->get_logger(),
        "image_bridge: starting IPC proxy (manifest: %s)", manifest.c_str());
    RCLCPP_INFO(node->get_logger(),
        "image_bridge: publishing to /camera/image");

    // ipc_proxy_run() blocks until SIGINT / SIGTERM, calling on_image_frame()
    // for each received IPC frame.  pub.get() is passed as user_data so the
    // callback can publish without needing a global variable.
    const int ret = ipc_proxy_run(
        manifest.c_str(),
        log_cfg.c_str(),
        on_image_frame,
        pub.get());

    rclcpp::shutdown();
    return ret;
}
