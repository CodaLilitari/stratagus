// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "media_pack.h"

#include <vector>

namespace media
{
inline constexpr int Rate = 48000;

std::vector<std::uint8_t> Scale2x(const std::vector<std::uint8_t> &src, int width, int height);
std::vector<std::int16_t> Resample(const std::vector<float> &input, int rate, int channels);
void DoubleImage(const fs::path &source, const fs::path &out);
void ConvertSample(const fs::path &source, const fs::path &out);
void DoubleVideo(const fs::path &source, const fs::path &out, const fs::path &ffmpeg);
} // namespace media
