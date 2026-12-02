#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <vector>

namespace dingosdk::anim_studio::game_clips::detail {
struct Channel {
    std::vector<std::uint16_t> frames;
    std::vector<std::array<float, 4>> values;
};
struct Eclipse {
    std::vector<Channel> rotations, vectors, scalars;
};
template <class T> T read(std::span<const std::byte> bytes, std::size_t at) {
    if (at > bytes.size() || sizeof(T) > bytes.size() - at) throw std::runtime_error("its animation is cut short");
    T value;
    std::memcpy(&value, bytes.data() + at, sizeof(value));
    return value;
}
inline std::uint16_t big16(std::span<const std::byte> bytes, std::size_t at) {
    return static_cast<std::uint16_t>((read<std::uint8_t>(bytes, at) << 8) | read<std::uint8_t>(bytes, at + 1));
}
// The smallest-three quaternion: three components and the lane of the largest, which is made up.
inline std::array<float, 4> quaternion(std::uint32_t largest, std::array<float, 3> c) {
    constexpr std::array<std::array<unsigned, 3>, 4> lanes{{{1, 2, 3}, {0, 2, 3}, {0, 1, 3}, {0, 1, 2}}};
    std::array<float, 4> q{};
    double sum{};
    for (std::size_t i = 0; i < 3; ++i) {
        q[lanes[largest & 3][i]] = c[i];
        sum += double(c[i]) * c[i];
    }
    if (!std::isfinite(sum) || sum > 1.0001) throw std::runtime_error("its animation has a broken rotation");
    q[largest & 3] = static_cast<float>(std::sqrt(std::max(0.0, 1 - sum)));
    return q;
}
inline std::array<float, 4> quaternion64(std::uint64_t p) {
    return quaternion(static_cast<std::uint32_t>(p & 3), {(static_cast<float>(p >> 43) - 1048576.0F) * 6.743499056938163e-7F,
                                                          (static_cast<float>((p >> 22) & 0x1FFFFF) - 1048576.0F) * 6.743499056938163e-7F,
                                                          (static_cast<float>((p >> 2) & 0xFFFFF) - 524288.0F) * 1.3487003798218211e-6F});
}
inline Eclipse read_eclipse(std::span<const std::byte> bytes) {
    if (bytes.size() < 80) throw std::runtime_error("its animation is cut short");
    const auto data = read<std::uint32_t>(bytes, 0x3C), size = read<std::uint32_t>(bytes, 0x38);
    const auto q_format = read<std::uint32_t>(bytes, 0x24), v_format = read<std::uint32_t>(bytes, 0x28);
    const auto f_format = read<std::uint32_t>(bytes, 0x2C), time_format = read<std::uint32_t>(bytes, 0x30);
    if (data > bytes.size() || size > bytes.size() - data || data < 80 || q_format > 3 || v_format > 2 || f_format > 2 || time_format > 1)
        throw std::runtime_error("its animation's layout is not one this reads");
    const auto payload = bytes.subspan(data, size);
    Eclipse out;
    const auto table = [&](std::size_t count_at, std::size_t offset_at, std::size_t stride, std::vector<Channel>& output, unsigned kind) {
        const auto count = read<std::uint32_t>(bytes, count_at), start = read<std::uint32_t>(bytes, offset_at);
        if (count > 65535 || (count && (start < 80 || start > data || count > (data - start) / stride)))
            throw std::runtime_error("its animation's channels are out of bounds");
        for (std::uint32_t c = 0; c < count; ++c) {
            const std::size_t at = start + c * stride;
            const auto keys = read<std::uint32_t>(bytes, at);
            if (!keys || keys > 65536) throw std::runtime_error("an animation channel has no keys");
            Channel channel;
            if (kind == 0 && keys == 1) {
                channel.frames.push_back(0);
                channel.values.push_back(quaternion64(read<std::uint64_t>(bytes, at + 4)));
            } else if (kind && keys == 2) {
                const auto first = read<std::uint32_t>(bytes, at + 4), last = read<std::uint32_t>(bytes, at + 8);
                if (first > 65535 || last > 65535) throw std::runtime_error("an animation key's time is broken");
                channel.frames = {static_cast<std::uint16_t>(first), static_cast<std::uint16_t>(last)};
                for (unsigned k = 0; k < 2; ++k) {
                    std::array<float, 4> value{};
                    for (unsigned d = 0; d < (kind == 1 ? 3U : 1U); ++d) value[d] = read<float>(bytes, at + (kind == 1 ? 16 + k * 16 : 12 + k * 4) + d * 4);
                    channel.values.push_back(value);
                }
            } else {
                const auto times = read<std::uint32_t>(bytes, at + 4), values = read<std::uint32_t>(bytes, at + 8);
                for (std::uint32_t k = 0; k < keys; ++k)
                    channel.frames.push_back(time_format ? big16(payload, times + k * 2ULL) : read<std::uint8_t>(payload, times + k));
                for (std::uint32_t k = 0; k < keys; ++k) {
                    std::array<float, 4> value{};
                    if (kind == 0) {
                        if (q_format == 0) {
                            const std::size_t p = values + k * 4ULL;
                            const unsigned a = read<std::uint8_t>(payload, p), b = read<std::uint8_t>(payload, p + 1);
                            const unsigned c0 = read<std::uint8_t>(payload, p + 2), d = read<std::uint8_t>(payload, p + 3);
                            value = quaternion(d & 3, {(static_cast<float>(a | (b >> 6) << 8) - 512.0F) * 0.0013824179768562317F,
                                                       (static_cast<float>((b & 63) | (c0 >> 4) << 6) - 512.0F) * 0.0013824179768562317F,
                                                       (static_cast<float>((c0 & 15) | (d >> 2) << 4) - 512.0F) * 0.0013824179768562317F});
                        } else if (q_format == 1) {
                            const std::size_t p = values + k * 6ULL;
                            const unsigned a = big16(payload, p), b = big16(payload, p + 2), c0 = big16(payload, p + 4);
                            value = quaternion(((a & 1) << 1) | (b & 1), {(static_cast<float>(a & ~1U) - 32768.0F) * 2.157951530534774e-5F,
                                                                          (static_cast<float>(b & ~1U) - 32768.0F) * 2.157951530534774e-5F,
                                                                          (static_cast<float>(c0) - 32768.0F) * 2.157951530534774e-5F});
                        } else if (q_format == 2) value = quaternion64(read<std::uint64_t>(payload, values + k * 8ULL));
                        else
                            for (unsigned d = 0; d < 4; ++d) value[d] = read<float>(payload, values + k * 16ULL + d * 4);
                    } else {
                        const auto format = kind == 1 ? v_format : f_format;
                        const unsigned dimensions = kind == 1 ? 3U : 1U, width = format == 0 ? 1U : format == 1 ? 2U : 4U;
                        for (unsigned d = 0; d < dimensions; ++d) {
                            const std::size_t p = values + (std::size_t(k) * dimensions + d) * width;
                            if (format == 2) value[d] = read<float>(payload, p);
                            else {
                                const auto least = read<float>(bytes, at + (kind == 1 ? 16 : 12) + d * 4);
                                const auto range = read<float>(bytes, at + (kind == 1 ? 32 : 16) + d * 4);
                                const float share = format ? big16(payload, p) / 65535.0F : read<std::uint8_t>(payload, p) / 255.0F;
                                // Both compressed channel types store a bias and a range.
                                // The two-key inline case above stores actual endpoints.
                                // Confirmed against the supported native channel readers.
                                value[d] = least + share * range;
                            }
                        }
                    }
                    channel.values.push_back(value);
                }
            }
            for (std::size_t k = 1; k < channel.frames.size(); ++k)
                if (channel.frames[k] <= channel.frames[k - 1]) throw std::runtime_error("an animation channel's keys are out of order");
            output.push_back(std::move(channel));
        }
    };
    table(0, 4, 12, out.rotations, 0);
    table(12, 16, 48, out.vectors, 1);
    table(0x18, 0x1C, 20, out.scalars, 2);
    return out;
}
}
