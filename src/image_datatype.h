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

#ifndef SCORE_MW_COM_IMAGE_DATATYPE_H
#define SCORE_MW_COM_IMAGE_DATATYPE_H

#include "score/mw/com/types.h"

#include <array>
#include <cstdint>

namespace score::mw::com
{

/// Maximum number of bytes for a single image frame.
/// 640 * 480 * 2 = 614400 bytes covers YUYV (2 bytes/pixel) at 640x480.
constexpr std::size_t IMAGE_MAX_DATA_BYTES = 614400U;  // 640 * 480 * 2 (YUYV)

/// @brief Pixel encoding enumeration
enum class ImageEncoding : std::uint32_t
{
    kRGB8  = 0U,
    kBGR8  = 1U,
    kGray8 = 2U,
    kRGBA8 = 3U,
    kYUYV  = 4U,   // YUV 4:2:2 interleaved — native /dev/video output
};

/// @brief A single image frame transferred via IPC
struct Image
{
    Image() = default;
    Image(Image&&) = default;
    Image(const Image&) = default;
    Image& operator=(Image&&) = default;
    Image& operator=(const Image&) = default;

    /// @brief Frame sequence counter (monotonically increasing)
    std::uint64_t sequence{0U};

    /// @brief Capture timestamp – seconds part  [s]
    std::uint32_t timestamp_sec{0U};

    /// @brief Capture timestamp – nanoseconds part  [ns]
    std::uint32_t timestamp_nsec{0U};

    /// @brief Image width in pixels
    std::uint32_t width{0U};

    /// @brief Image height in pixels
    std::uint32_t height{0U};

    /// @brief Number of bytes per row (may include padding)
    std::uint32_t step{0U};

    /// @brief Pixel encoding
    ImageEncoding encoding{ImageEncoding::kRGB8};

    /// @brief Actual number of valid bytes in `data`
    std::uint32_t data_length{0U};

    /// @brief Raw pixel data (up to IMAGE_MAX_DATA_BYTES bytes)
    std::array<std::uint8_t, IMAGE_MAX_DATA_BYTES> data{};
};

// ---------------------------------------------------------------------------
// IPC service interface — same template-trait pattern as scrample
// ---------------------------------------------------------------------------
template <typename Trait>
class ImageServiceInterface : public Trait::Base
{
  public:
    using Trait::Base::Base;

    /// @brief The single IPC event carrying Image frames
    typename Trait::template Event<Image> image_event_{*this, "image_event"};
};

using ImageServiceProxy    = AsProxy<ImageServiceInterface>;
using ImageServiceSkeleton = AsSkeleton<ImageServiceInterface>;

}  // namespace score::mw::com

#endif  // SCORE_MW_COM_IMAGE_DATATYPE_H
