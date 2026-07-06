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

#ifndef SCORE_MW_COM_IMAGE_SENDER_RECEIVER_H
#define SCORE_MW_COM_IMAGE_SENDER_RECEIVER_H

#include "image_datatype.h"

namespace score::mw::com
{

/// @brief Encapsulates the skeleton (publisher) and proxy (subscriber) for the
///        Image IPC service.
class ImageSenderReceiver
{
  public:
    /// @brief Run as skeleton (publisher).
    ///        Opens /dev/video, captures YUYV frames and publishes them
    ///        over IPC until SIGINT/SIGTERM or a camera error.
    int RunAsSkeleton(const score::mw::com::InstanceSpecifier& instance_specifier);

    /// @brief Run as proxy (subscriber).
    ///        Subscribes to the image event and logs every received frame
    ///        until SIGINT/SIGTERM.
    int RunAsProxy(const score::mw::com::InstanceSpecifier& instance_specifier);
};

}  // namespace score::mw::com

#endif  // SCORE_MW_COM_IMAGE_SENDER_RECEIVER_H
