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

#ifndef SCORE_MW_COM_IMAGE_IPC_BRIDGE_H
#define SCORE_MW_COM_IMAGE_IPC_BRIDGE_H

#ifdef __cplusplus
#include <cstdint>
#else
#include <stdint.h>
#endif

/**
 * @brief Callback invoked once per received IPC image frame.
 *
 * @param width           Frame width in pixels.
 * @param height          Frame height in pixels.
 * @param step            Bytes per row (may include padding).
 * @param encoding        ROS 2 encoding string (e.g. "yuv422_yuy2", "rgb8").
 * @param timestamp_sec   Capture timestamp — seconds part.
 * @param timestamp_nsec  Capture timestamp — nanoseconds part.
 * @param data            Pointer to raw pixel bytes (valid only during the call).
 * @param data_len        Number of valid bytes in @p data.
 * @param user_data       Opaque pointer passed through from ipc_proxy_run().
 */
typedef void (*image_frame_cb_t)(
    uint32_t    width,
    uint32_t    height,
    uint32_t    step,
    const char* encoding,
    uint32_t    timestamp_sec,
    uint32_t    timestamp_nsec,
    const uint8_t* data,
    uint32_t    data_len,
    void*       user_data);

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the score IPC runtime, subscribe to ImageService and call
 *        @p callback for every received image frame.  Blocks until SIGINT or
 *        SIGTERM.
 *
 * @param manifest_path    Path to mw_com_config.json (absolute or relative to CWD).
 * @param log_config_path  Path to logging.json, or NULL to skip log configuration.
 * @param callback         Called for every received frame on the polling thread.
 * @param user_data        Opaque pointer forwarded to every @p callback invocation.
 * @return EXIT_SUCCESS (0) on clean shutdown, EXIT_FAILURE (1) on error.
 */
int ipc_proxy_run(const char*      manifest_path,
                  const char*      log_config_path,
                  image_frame_cb_t callback,
                  void*            user_data);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // SCORE_MW_COM_IMAGE_IPC_BRIDGE_H
