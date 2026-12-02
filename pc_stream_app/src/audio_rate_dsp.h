#pragma once

#include "app_state.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ht306::audio {

enum class SampleFormat : uint8_t {
    UNSUPPORTED = 0,
    IEEE_FLOAT32,
    PCM16,
    PCM24_PACKED,
    PCM32
};

enum class SampleRateMode : uint8_t {
    AUTO = 0,
    LOCK_96K = 1,
    LOCK_48K = 2
};

struct AudioStreamFormat {
    SampleFormat format = SampleFormat::UNSUPPORTED;
    uint16_t channels = 0;
    uint32_t sample_rate = 0;
    uint16_t valid_bits = 0;
    uint32_t channel_mask = 0;
};

enum class ChannelRoutingMode : uint8_t {
    DISCRETE_1TO1 = 0,
    STEREO_UPMIX = 1,
    DUAL_MONO = 3
};

struct ResolvedRate {
    uint32_t target_rate = 48000u;
    bool valid_input = false;
    bool clamped_from_high = false;
    bool resampled = false;
};

/**
 * Resolves the target RP2350 output rate (always 48000 Hz or 96000 Hz)
 * from the active UI mode and captured Windows/VB-Cable input rate.
 */
inline ResolvedRate ResolveTargetSampleRate(SampleRateMode mode, uint32_t input_rate) {
    ResolvedRate res{};
    if (input_rate < 8000u || input_rate > 384000u) {
        res.target_rate = (mode == SampleRateMode::LOCK_48K) ? 48000u : 96000u;
        res.valid_input = false;
        res.clamped_from_high = false;
        res.resampled = false;
        return res;
    }

    res.valid_input = true;
    switch (mode) {
        case SampleRateMode::LOCK_48K:
            res.target_rate = 48000u;
            res.clamped_from_high = (input_rate > 48000u);
            break;
        case SampleRateMode::LOCK_96K:
            res.target_rate = 96000u;
            res.clamped_from_high = (input_rate > 96000u);
            break;
        case SampleRateMode::AUTO:
        default:
            res.target_rate = (input_rate <= 48000u) ? 48000u : 96000u;
            res.clamped_from_high = (input_rate > 96000u);
            break;
    }
    res.resampled = (input_rate != res.target_rate);
    return res;
}

/**
 * Converts normalized float [-1.0, 1.0] to signed 32-bit PCM using double
 * arithmetic so +1.0f never rounds up to 2^31 (UB / INT32_MIN wrap-around).
 */
inline int32_t FloatToInt32Safe(float s) {
    if (!std::isfinite(s)) {
        return 0;
    }
    double clamped = (std::clamp)(static_cast<double>(s), -1.0, 1.0);
    double scaled = (std::clamp)(clamped * 2147483648.0, -2147483648.0, 2147483647.0);
    return static_cast<int32_t>(std::llround(scaled));
}

/**
 * Converts normalized float [-1.0, 1.0] to signed 24-bit PCM [-8388608, +8388607]
 * using 2^23 symmetry so decoded PCM24 values round-trip with 0 LSB error.
 */
inline int32_t FloatToInt24Safe(float s) {
    if (!std::isfinite(s)) {
        return 0;
    }
    double clamped = (std::clamp)(static_cast<double>(s), -1.0, 1.0);
    double scaled = (std::clamp)(clamped * 8388608.0, -8388608.0, 8388607.0);
    return static_cast<int32_t>(std::llround(scaled));
}

inline uint32_t BytesPerSample(SampleFormat fmt) {
    switch (fmt) {
        case SampleFormat::IEEE_FLOAT32:
        case SampleFormat::PCM32:
            return 4u;
        case SampleFormat::PCM24_PACKED:
            return 3u;
        case SampleFormat::PCM16:
            return 2u;
        case SampleFormat::UNSUPPORTED:
        default:
            return 0u;
    }
}

/**
 * Decodes up to 8 channels of a single interleaved input frame into normalized
 * float [-1.0, 1.0]. Sample stride strictly follows container SampleFormat
 * (e.g., 24-in-32 uses PCM32 with 4-byte stride).
 */
inline bool DecodeInterleavedFrameToFloat8(
    const uint8_t* src,
    uint32_t frame_idx,
    const AudioStreamFormat& fmt,
    float out_ch[8]
) {
    for (int c = 0; c < 8; ++c) {
        out_ch[c] = 0.0f;
    }
    if (src == nullptr || fmt.channels == 0u) {
        return false;
    }
    uint32_t bps = BytesPerSample(fmt.format);
    if (bps == 0u) {
        return false;
    }

    const size_t ch_count = static_cast<size_t>(fmt.channels);
    const size_t copy_ch = (std::min)(ch_count, size_t{8});
    const uint8_t* frame_ptr = src + static_cast<size_t>(frame_idx) * ch_count * bps;

    switch (fmt.format) {
        case SampleFormat::IEEE_FLOAT32:
            for (size_t c = 0; c < copy_ch; ++c) {
                float f = 0.0f;
                std::memcpy(&f, frame_ptr + c * 4u, sizeof(float));
                out_ch[c] = std::isfinite(f) ? f : 0.0f;
            }
            return true;

        case SampleFormat::PCM32:
            for (size_t c = 0; c < copy_ch; ++c) {
                int32_t v = 0;
                std::memcpy(&v, frame_ptr + c * 4u, sizeof(int32_t));
                out_ch[c] = static_cast<float>(static_cast<double>(v) / 2147483648.0);
            }
            return true;

        case SampleFormat::PCM24_PACKED:
            for (size_t c = 0; c < copy_ch; ++c) {
                const uint8_t* p = frame_ptr + c * 3u;
                uint32_t u = static_cast<uint32_t>(p[0]) |
                             (static_cast<uint32_t>(p[1]) << 8) |
                             (static_cast<uint32_t>(p[2]) << 16);
                if (u & 0x800000u) {
                    u |= 0xFF000000u;
                }
                int32_t v = static_cast<int32_t>(u);
                out_ch[c] = static_cast<float>(v) / 8388608.0f;
            }
            return true;

        case SampleFormat::PCM16:
            for (size_t c = 0; c < copy_ch; ++c) {
                int16_t v = 0;
                std::memcpy(&v, frame_ptr + c * 2u, sizeof(int16_t));
                out_ch[c] = static_cast<float>(v) / 32768.0f;
            }
            return true;

        default:
            return false;
    }
}

/**
 * Backwards-compatible wrapper decoding up to 6 channels of an interleaved frame.
 */
inline bool DecodeInterleavedFrameToFloat6(
    const uint8_t* src,
    uint32_t frame_idx,
    const AudioStreamFormat& fmt,
    float out_ch[6]
) {
    float tmp8[8];
    bool ok = DecodeInterleavedFrameToFloat8(src, frame_idx, fmt, tmp8);
    for (int c = 0; c < 6; ++c) {
        out_ch[c] = tmp8[c];
    }
    return ok;
}

inline float ComputeDownmixLinear(float downmix_attenuation_db) {
    const float atten_db = std::isfinite(downmix_attenuation_db)
        ? (std::clamp)(downmix_attenuation_db, -12.0f, 0.0f)
        : -3.0f;
    return std::pow(10.0f, atten_db / 20.0f);
}

/**
 * Normalizes 1..8 input channels into standard 5.1 layout (FL, FR, C, LFE, SL, SR)
 * using precomputed linear downmix attenuation (avoids 96k-192k pow() calls/sec):
 * - 8-ch (7.1: FL, FR, FC, LFE, BL, BR, SL, SR): folds BL/BR into SL/SR
 * - 4-ch Quad (FL, FR, BL, BR): maps BL->SL, BR->SR with C=0, LFE=0 (unless 3.1 mask 0x0F)
 * - 5-ch (5.0 / 4.1) & 3-ch (3.0 / 2.1) & Stereo (2.0) & Mono (1.0)
 */
inline void NormalizeChannelsTo6ChLinear(
    const float src8[8],
    float dst6[6],
    uint16_t in_channels,
    uint32_t channel_mask,
    float downmix_lin,
    ChannelRoutingMode routing_mode,
    bool bit_perfect
) {
    for (int c = 0; c < 6; ++c) {
        dst6[c] = 0.0f;
    }

    if (in_channels >= 8u) {
        // 7.1 Surround (FL, FR, FC, LFE, BL, BR, SL, SR) -> 5.1 (FL, FR, C, LFE, SL, SR)
        dst6[0] = src8[0];
        dst6[1] = src8[1];
        dst6[2] = src8[2];
        dst6[3] = src8[3];
        dst6[4] = (src8[6] + src8[4]) * downmix_lin;
        dst6[5] = (src8[7] + src8[5]) * downmix_lin;
    } else if (in_channels == 7u) {
        // 6.1 Surround:
        // - Standard Windows 0x70F (FL, FR, FC, LFE, BC, SL, SR): BC=4, SL=5, SR=6
        // - Legacy 0x13F or mask=0 (FL, FR, FC, LFE, BL, BR, BC): BL=4, BR=5, BC=6
        dst6[0] = src8[0];
        dst6[1] = src8[1];
        dst6[2] = src8[2];
        dst6[3] = src8[3];
        if ((channel_mask & 0x600u) == 0x600u && (channel_mask & 0x30u) == 0u) {
            dst6[4] = (src8[5] + src8[4]) * downmix_lin;
            dst6[5] = (src8[6] + src8[4]) * downmix_lin;
        } else {
            dst6[4] = (src8[4] + src8[6]) * downmix_lin;
            dst6[5] = (src8[5] + src8[6]) * downmix_lin;
        }
    } else if (in_channels == 6u) {
        for (int c = 0; c < 6; ++c) {
            dst6[c] = src8[c];
        }
    } else if (in_channels == 5u) {
        constexpr uint32_t kMaskLfe = 0x08u;
        dst6[0] = src8[0];
        dst6[1] = src8[1];
        if ((channel_mask & kMaskLfe) != 0u && (channel_mask & 0x04u) == 0u) {
            // 4.1 (FL, FR, LFE, BL, BR)
            dst6[2] = 0.0f;
            dst6[3] = src8[2];
            dst6[4] = src8[3];
            dst6[5] = src8[4];
        } else {
            // 5.0 (FL, FR, FC, BL/SL, BR/SR)
            dst6[2] = src8[2];
            dst6[3] = 0.0f;
            dst6[4] = src8[3];
            dst6[5] = src8[4];
        }
    } else if (in_channels == 4u) {
        constexpr uint32_t kMaskFcLfe = 0x0Cu;       // SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY
        constexpr uint32_t kMaskSurround = 0x630u;   // BL | BR | SL | SR
        dst6[0] = src8[0];
        dst6[1] = src8[1];
        if ((channel_mask & kMaskFcLfe) == kMaskFcLfe && (channel_mask & kMaskSurround) == 0u) {
            // 3.1 (FL, FR, FC, LFE)
            dst6[2] = src8[2];
            dst6[3] = src8[3];
            dst6[4] = 0.0f;
            dst6[5] = 0.0f;
        } else {
            // 4.0 Quad (FL, FR, BL, BR or FL, FR, SL, SR) -> map rear/side to SL, SR
            dst6[2] = 0.0f;
            dst6[3] = 0.0f;
            dst6[4] = src8[2];
            dst6[5] = src8[3];
        }
    } else if (in_channels == 3u) {
        dst6[0] = src8[0];
        dst6[1] = src8[1];
        if ((channel_mask & 0x08u) != 0u && (channel_mask & 0x04u) == 0u) {
            // 2.1 (FL, FR, LFE)
            dst6[2] = 0.0f;
            dst6[3] = src8[2];
        } else {
            // 3.0 (FL, FR, FC)
            dst6[2] = src8[2];
            dst6[3] = 0.0f;
        }
        dst6[4] = 0.0f;
        dst6[5] = 0.0f;
    } else if (in_channels == 2u) {
        dst6[0] = src8[0];
        dst6[1] = src8[1];
    } else if (in_channels == 1u) {
        dst6[0] = src8[0];
        dst6[1] = src8[0];
    }

    if (!bit_perfect && in_channels >= 2u) {
        if (routing_mode == ChannelRoutingMode::STEREO_UPMIX) {
            float L = dst6[0];
            float R = dst6[1];
            dst6[2] = (L + R) * 0.5f;
            dst6[3] = (L + R) * 0.35f;
            dst6[4] = L * 0.707f;
            dst6[5] = R * 0.707f;
        } else if (routing_mode == ChannelRoutingMode::DUAL_MONO) {
            float L = dst6[0];
            float R = dst6[1];
            dst6[0] = dst6[2] = dst6[4] = L;
            dst6[1] = dst6[3] = dst6[5] = R;
        }
    }
}

inline void NormalizeChannelsTo6ChEx(
    const float src8[8],
    float dst6[6],
    uint16_t in_channels,
    uint32_t channel_mask,
    float downmix_attenuation_db,
    ChannelRoutingMode routing_mode,
    bool bit_perfect
) {
    NormalizeChannelsTo6ChLinear(
        src8,
        dst6,
        in_channels,
        channel_mask,
        ComputeDownmixLinear(downmix_attenuation_db),
        routing_mode,
        bit_perfect
    );
}

/**
 * Stateful 6-channel Windowed-Sinc (Blackman) Polyphase LUT sample-rate converter.
 * Precomputes a 64-phase filter bank in Configure() so Process() executes zero
 * sin()/cos() calls. Bypasses processing with zero bit modification when in_rate == out_rate.
 */
class RateResampler6Ch {
public:
    static constexpr size_t kChannels = 6u;
    static constexpr size_t kMaxTaps = 64u;
    static constexpr size_t kNumPhases = 64u;
    static constexpr double kPi = 3.14159265358979323846;

    void Configure(uint32_t in_rate, uint32_t out_rate, bool enable_micro_asrc = false) {
        if (in_rate == in_rate_ && out_rate == out_rate_ &&
            enable_micro_asrc == micro_asrc_ && configured_) {
            return;
        }
        in_rate_ = in_rate;
        out_rate_ = out_rate;
        micro_asrc_ = enable_micro_asrc;
        configured_ = (in_rate >= 8000u && in_rate <= 384000u &&
                       out_rate >= 8000u && out_rate <= 384000u);

        if (!configured_ || (in_rate_ == out_rate_ && !micro_asrc_)) {
            taps_ = 16u;
            half_taps_ = taps_ / 2u;
            cutoff_ = 0.45;
            polyphase_lut_.clear();
        } else if (in_rate_ == out_rate_) {
            // Micro-ASRC mode: 32-tap wide-passband Blackman sinc for sub-sample drift tracking
            taps_ = 32u;
            half_taps_ = 16u;
            cutoff_ = 0.48;
            BuildPolyphaseLut();
        } else {
            // Scale tap count with decimation ratio so 1:1/44.1->48 uses 32 taps (>65 dB alias rejection) and 2:1 uses 64 taps.
            double down_ratio = (in_rate_ > out_rate_)
                ? (static_cast<double>(in_rate_) / static_cast<double>(out_rate_))
                : 1.0;
            size_t desired = static_cast<size_t>(std::ceil(32.0 * down_ratio));
            if (desired & 1u) {
                desired++;
            }
            taps_ = (std::clamp)(desired, size_t{32}, kMaxTaps);
            half_taps_ = taps_ / 2u;
            cutoff_ = (in_rate_ > out_rate_)
                ? (0.45 * static_cast<double>(out_rate_) / static_cast<double>(in_rate_))
                : 0.45;
            BuildPolyphaseLut();
        }
        Reset();
    }

    void Reset() {
        if (!configured_ || (in_rate_ == out_rate_ && !micro_asrc_)) {
            buffer_.clear();
            phase_ = 0.0;
            return;
        }
        buffer_.assign((half_taps_ - 1u) * kChannels, 0.0f);
        phase_ = static_cast<double>(half_taps_ - 1u);
    }

    bool IsBypass() const {
        return configured_ && (in_rate_ == out_rate_) && !micro_asrc_;
    }

    void SetRateTrimPpm(double ppm) {
        rate_trim_ppm_ = (std::clamp)(ppm, -400.0, 400.0);
    }

    /**
     * Appends input frames (nullptr = in_frames of zeros) and writes resampled
     * 6-channel interleaved output into out_interleaved_6ch (cleared first).
     * When active_channels == 2, only channels 0..1 are convolved (ch 2..5 set to 0)
     * while preserving all 6 channels in lookback for glitch-free preset switching.
     * Returns number of output frames written.
     */
    size_t Process(
        const float* in_interleaved_6ch,
        size_t in_frames,
        std::vector<float>& out_interleaved_6ch,
        size_t active_channels = kChannels
    ) {
        out_interleaved_6ch.clear();
        if (!configured_ || in_frames == 0u) {
            return 0u;
        }

        if (in_rate_ == out_rate_ && !micro_asrc_) {
            out_interleaved_6ch.resize(in_frames * kChannels, 0.0f);
            if (in_interleaved_6ch != nullptr) {
                std::memcpy(
                    out_interleaved_6ch.data(),
                    in_interleaved_6ch,
                    in_frames * kChannels * sizeof(float)
                );
            }
            return in_frames;
        }

        const size_t prev_samples = buffer_.size();
        buffer_.resize(prev_samples + in_frames * kChannels, 0.0f);
        if (in_interleaved_6ch != nullptr) {
            std::memcpy(
                buffer_.data() + prev_samples,
                in_interleaved_6ch,
                in_frames * kChannels * sizeof(float)
            );
        }

        const size_t total_frames = buffer_.size() / kChannels;
        const double step = (static_cast<double>(in_rate_) / static_cast<double>(out_rate_)) *
                            (1.0 - rate_trim_ppm_ * 1e-6);
        const size_t est_out = static_cast<size_t>(std::ceil(static_cast<double>(in_frames) / step)) + 8u;
        out_interleaved_6ch.resize(est_out * kChannels);

        const float* lut_data = polyphase_lut_.data();
        const bool stereo_only = (active_channels == 2u);
        size_t out_frames = 0u;
        float* out_data = out_interleaved_6ch.data();

        while (true) {
            const size_t idx = static_cast<size_t>(std::floor(phase_));
            if (idx + half_taps_ >= total_frames) {
                break;
            }
            const double frac = phase_ - static_cast<double>(idx);
            const size_t start_idx = idx - (half_taps_ - 1u);

            const double scaled_p = frac * static_cast<double>(kNumPhases);
            size_t p0 = static_cast<size_t>(scaled_p);
            if (p0 >= kNumPhases) {
                p0 = kNumPhases - 1u;
            }
            const size_t p1 = p0 + 1u;
            const float alpha = static_cast<float>(scaled_p - static_cast<double>(p0));
            const float one_minus_alpha = 1.0f - alpha;

            const float* row0 = lut_data + p0 * taps_;
            const float* row1 = lut_data + p1 * taps_;
            const float* src_ptr = &buffer_[start_idx * kChannels];

            if (out_frames >= est_out) {
                out_interleaved_6ch.resize((out_frames + 8u) * kChannels);
                out_data = out_interleaved_6ch.data();
            }
            float* dst_frame = out_data + out_frames * kChannels;

            if (stereo_only) {
                double a0 = 0.0;
                double a1 = 0.0;
                for (size_t k = 0; k < taps_; ++k) {
                    const double w = static_cast<double>(row0[k] * one_minus_alpha + row1[k] * alpha);
                    a0 += static_cast<double>(src_ptr[0]) * w;
                    a1 += static_cast<double>(src_ptr[1]) * w;
                    src_ptr += kChannels;
                }
                dst_frame[0] = static_cast<float>(a0);
                dst_frame[1] = static_cast<float>(a1);
                dst_frame[2] = 0.0f;
                dst_frame[3] = 0.0f;
                dst_frame[4] = 0.0f;
                dst_frame[5] = 0.0f;
            } else {
                double a0 = 0.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, a4 = 0.0, a5 = 0.0;
                for (size_t k = 0; k < taps_; ++k) {
                    const double w = static_cast<double>(row0[k] * one_minus_alpha + row1[k] * alpha);
                    a0 += static_cast<double>(src_ptr[0]) * w;
                    a1 += static_cast<double>(src_ptr[1]) * w;
                    a2 += static_cast<double>(src_ptr[2]) * w;
                    a3 += static_cast<double>(src_ptr[3]) * w;
                    a4 += static_cast<double>(src_ptr[4]) * w;
                    a5 += static_cast<double>(src_ptr[5]) * w;
                    src_ptr += kChannels;
                }
                dst_frame[0] = static_cast<float>(a0);
                dst_frame[1] = static_cast<float>(a1);
                dst_frame[2] = static_cast<float>(a2);
                dst_frame[3] = static_cast<float>(a3);
                dst_frame[4] = static_cast<float>(a4);
                dst_frame[5] = static_cast<float>(a5);
            }
            out_frames++;
            phase_ += step;
        }
        out_interleaved_6ch.resize(out_frames * kChannels);

        // Discard already consumed prefix while preserving (half_taps_ - 1) lookback samples.
        const size_t next_idx = static_cast<size_t>(std::floor(phase_));
        if (next_idx > (half_taps_ - 1u)) {
            const size_t drop_frames = next_idx - (half_taps_ - 1u);
            if (drop_frames < total_frames) {
                const size_t drop_elems = drop_frames * kChannels;
                buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(drop_elems));
                phase_ -= static_cast<double>(drop_frames);
            } else {
                Reset();
            }
        }

        return out_interleaved_6ch.size() / kChannels;
    }

private:
    void BuildPolyphaseLut() {
        polyphase_lut_.assign((kNumPhases + 1u) * taps_, 0.0f);
        const double half_span = static_cast<double>(half_taps_);
        const double inv_span = 1.0 / static_cast<double>(taps_);
        std::array<double, kMaxTaps> row_weights{};

        for (size_t p = 0; p <= kNumPhases; ++p) {
            const double frac = static_cast<double>(p) / static_cast<double>(kNumPhases);
            double weight_sum = 0.0;
            for (size_t k = 0; k < taps_; ++k) {
                const double x = (static_cast<double>(k) - static_cast<double>(half_taps_ - 1u)) - frac;
                const double win_arg = (x + half_span) * inv_span;
                double w = 0.0;
                if (win_arg > 0.0 && win_arg < 1.0) {
                    w = 0.42 - 0.5 * std::cos(2.0 * kPi * win_arg) + 0.08 * std::cos(4.0 * kPi * win_arg);
                }
                const double sinc_arg = 2.0 * cutoff_ * x;
                const double s = (std::fabs(sinc_arg) < 1e-9)
                    ? 1.0
                    : std::sin(kPi * sinc_arg) / (kPi * sinc_arg);
                const double coeff = w * s;
                row_weights[k] = coeff;
                weight_sum += coeff;
            }
            const double norm = (std::fabs(weight_sum) > 1e-12) ? (1.0 / weight_sum) : 1.0;
            float* dst = &polyphase_lut_[p * taps_];
            for (size_t k = 0; k < taps_; ++k) {
                dst[k] = static_cast<float>(row_weights[k] * norm);
            }
        }
    }

    uint32_t in_rate_ = 0u;
    uint32_t out_rate_ = 0u;
    bool configured_ = false;
    bool micro_asrc_ = false;
    double rate_trim_ppm_ = 0.0;
    size_t taps_ = 32u;
    size_t half_taps_ = 16u;
    double cutoff_ = 0.45;
    double phase_ = 15.0;
    std::vector<float> polyphase_lut_;
    std::vector<float> buffer_;
};

// Studio-grade 2.0 -> 5.1 surround shaper for comfortable Music / Hi-Fi listening:
// - Keeps L/R untouched; gentle 0.35*(L+R) Center fill
// - LFE: 24 Hz HPF + 110 Hz 2nd-order Butterworth LPF
// - SL/SR: L-R/R-L ambience matrix (0.58L - 0.16R) + 120 Hz HPF + 6.5 kHz warm LPF + 15 ms Haas delay
class StudioSurroundShaper {
public:
    void Configure(uint32_t sample_rate) {
        if (sample_rate == 0u) {
            sample_rate = 48000u;
        }
        if (configured_ && sample_rate_ == sample_rate) {
            return;
        }
        sample_rate_ = sample_rate;
        const double fs = static_cast<double>(sample_rate);
        lfe_hpf_.SetHighPass(24.0, fs);
        lfe_lpf_.SetLowPass(110.0, fs);
        sl_hpf_.SetHighPass(120.0, fs);
        sl_lpf_.SetLowPass(6500.0, fs);
        sr_hpf_.SetHighPass(120.0, fs);
        sr_lpf_.SetLowPass(6500.0, fs);
        surr_air_lpf_l_.SetLowPass(12000.0, fs);
        surr_air_lpf_r_.SetLowPass(12000.0, fs);

        delay_samples_ = (std::max)(size_t{1}, static_cast<size_t>(std::lround(0.015 * fs)));
        delay_sl_.assign(delay_samples_, 0.0f);
        delay_sr_.assign(delay_samples_, 0.0f);
        delay_pos_ = 0u;
        configured_ = true;
        Reset();
    }

    void Reset() {
        lfe_hpf_.Reset();
        lfe_lpf_.Reset();
        sl_hpf_.Reset();
        sl_lpf_.Reset();
        sr_hpf_.Reset();
        sr_lpf_.Reset();
        surr_air_lpf_l_.Reset();
        surr_air_lpf_r_.Reset();
        std::fill(delay_sl_.begin(), delay_sl_.end(), 0.0f);
        std::fill(delay_sr_.begin(), delay_sr_.end(), 0.0f);
        delay_pos_ = 0u;
    }

    void ProcessFrame(float* frame6) {
        if (!configured_) {
            Configure(48000u);
        }
        const float l = frame6[0];
        const float r = frame6[1];
        const float mono_sum = 0.5f * (l + r);

        // Center: gentle fill so L/R stereo image remains primary
        frame6[2] = 0.35f * (l + r);

        // LFE: sub-bass only (24 Hz - 110 Hz)
        frame6[3] = lfe_lpf_.Process(lfe_hpf_.Process(mono_sum));

        // SL/SR: decorrelated ambience + warm bandlimit + 15 ms Haas delay
        const float sl_in = sl_lpf_.Process(sl_hpf_.Process(0.58f * l - 0.16f * r));
        const float sr_in = sr_lpf_.Process(sr_hpf_.Process(0.58f * r - 0.16f * l));

        const float sl_out = delay_sl_[delay_pos_];
        const float sr_out = delay_sr_[delay_pos_];
        delay_sl_[delay_pos_] = sl_in;
        delay_sr_[delay_pos_] = sr_in;
        delay_pos_++;
        if (delay_pos_ >= delay_samples_) {
            delay_pos_ = 0u;
        }

        frame6[4] = sl_out;
        frame6[5] = sr_out;
    }

    // All-Stereo / Dual Mono comfort shaper:
    // - L/R untouched; Center = 0.5*(L+R)
    // - LFE = 24 Hz - 110 Hz (eliminates vocal/treble bleed to subwoofer)
    // - SL/SR = 0.707*L / 0.707*R + 120 Hz HPF + 6.5 kHz warm LPF + 15 ms Haas delay
    void ProcessAllStereoFrame(float* frame6) {
        if (!configured_) {
            Configure(48000u);
        }
        const float l = frame6[0];
        const float r = frame6[1];
        const float mono_sum = 0.5f * (l + r);

        frame6[2] = mono_sum;
        frame6[3] = lfe_lpf_.Process(lfe_hpf_.Process(mono_sum));

        const float sl_in = sl_lpf_.Process(sl_hpf_.Process(0.707f * l));
        const float sr_in = sr_lpf_.Process(sr_hpf_.Process(0.707f * r));

        const float sl_out = delay_sl_[delay_pos_];
        const float sr_out = delay_sr_[delay_pos_];
        delay_sl_[delay_pos_] = sl_in;
        delay_sr_[delay_pos_] = sr_in;
        delay_pos_++;
        if (delay_pos_ >= delay_samples_) {
            delay_pos_ = 0u;
        }

        frame6[4] = sl_out;
        frame6[5] = sr_out;
    }

    // Discrete 5.1 / Movie / Gaming comfort shaper:
    // - FL/FR/C untouched
    // - LFE: 24 Hz subsonic HPF (removes infrasonic ear pressure)
    // - SL/SR: gentle 12 kHz air roll-off (reduces rear satellite harshness while preserving cues)
    void ProcessDiscreteComfortFrame(float* frame6) {
        if (!configured_) {
            Configure(48000u);
        }
        frame6[3] = lfe_hpf_.Process(frame6[3]);
        frame6[4] = surr_air_lpf_l_.Process(frame6[4]);
        frame6[5] = surr_air_lpf_r_.Process(frame6[5]);
    }

private:
    struct Biquad {
        static constexpr double kPi = 3.14159265358979323846;
        static constexpr double kSqrt2 = 1.41421356237309504880;
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void Reset() {
            z1 = 0.0f;
            z2 = 0.0f;
        }

        void SetLowPass(double fc, double fs) {
            const double ratio = (std::clamp)(fc / fs, 0.0001, 0.45);
            const double k = std::tan(kPi * ratio);
            const double k2 = k * k;
            const double norm = 1.0 / (1.0 + kSqrt2 * k + k2);
            b0 = static_cast<float>(k2 * norm);
            b1 = static_cast<float>(2.0 * k2 * norm);
            b2 = b0;
            a1 = static_cast<float>(2.0 * (k2 - 1.0) * norm);
            a2 = static_cast<float>((1.0 - kSqrt2 * k + k2) * norm);
        }

        void SetHighPass(double fc, double fs) {
            const double ratio = (std::clamp)(fc / fs, 0.0001, 0.45);
            const double k = std::tan(kPi * ratio);
            const double k2 = k * k;
            const double norm = 1.0 / (1.0 + kSqrt2 * k + k2);
            b0 = static_cast<float>(norm);
            b1 = static_cast<float>(-2.0 * norm);
            b2 = b0;
            a1 = static_cast<float>(2.0 * (k2 - 1.0) * norm);
            a2 = static_cast<float>((1.0 - kSqrt2 * k + k2) * norm);
        }

        float Process(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            if (std::fabs(z1) < 1e-25f) z1 = 0.0f;
            if (std::fabs(z2) < 1e-25f) z2 = 0.0f;
            return y;
        }
    };

    uint32_t sample_rate_ = 48000u;
    bool configured_ = false;
    Biquad lfe_hpf_;
    Biquad lfe_lpf_;
    Biquad sl_hpf_;
    Biquad sl_lpf_;
    Biquad sr_hpf_;
    Biquad sr_lpf_;
    Biquad surr_air_lpf_l_;
    Biquad surr_air_lpf_r_;
    size_t delay_samples_ = 720u;
    std::vector<float> delay_sl_;
    std::vector<float> delay_sr_;
    size_t delay_pos_ = 0u;
};

/**
 * Generates zero-mean triangular PDF dither noise spanning (-2^drop_bits, +2^drop_bits).
 */
inline int32_t NextTpdfDither(uint32_t& rng, uint32_t drop_bits) {
    if (drop_bits == 0u || drop_bits >= 32u) {
        return 0;
    }
    if (rng == 0u) {
        rng = 0x12345678u;
    }
    const uint32_t msb_shift = 32u - drop_bits;
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    const uint32_t u1 = rng >> msb_shift;
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    const uint32_t u2 = rng >> msb_shift;
    return static_cast<int32_t>(u1) - static_cast<int32_t>(u2);
}

/**
 * Maps a target bit depth [1..24] to the closest firmware-compatible
 * codec shift_code [0..7] (where codec shift_bits = shift_code * 2 <= 14).
 */
inline uint8_t ComputeExperimentCodecShiftCode(int target_bits) {
    const int clamped_bits = (std::clamp)(target_bits, 1, 24);
    const int drop_bits = 24 - clamped_bits;
    return static_cast<uint8_t>((std::min)(7, drop_bits / 2));
}

/**
 * Maps a target bit depth [1..24] to exact 1-bit right-shift count clamped to [0..15].
 */
inline uint8_t ComputeFineShiftBits(int target_bits) {
    const int clamped_bits = (std::clamp)(target_bits, 1, 24);
    return static_cast<uint8_t>((std::clamp)(24 - clamped_bits, 0, 15));
}

/**
 * Quantizes signed 24-bit PCM [-8388608, +8388607] down to target_bits [1..24],
 * preserving alignment with codec shift_code (multiples of 2^(2*shift_code))
 * and zero-DC silence handling.
 */
inline void QuantizePcm24Block(
    const int32_t* in_pcm24,
    int32_t* out_pcm24,
    size_t count,
    int target_bits,
    bool enable_dither,
    uint32_t& rng
) {
    if (!in_pcm24 || !out_pcm24 || count == 0u) {
        return;
    }
    const int clamped_bits = (std::clamp)(target_bits, 1, 24);
    if (clamped_bits == 24) {
        std::memcpy(out_pcm24, in_pcm24, count * sizeof(int32_t));
        return;
    }

    const uint32_t drop_bits = static_cast<uint32_t>(24 - clamped_bits);
    if (clamped_bits == 1) {
        // 1-bit symmetric mid-riser around 0 (+/- 2^22) with true silence preserved
        constexpr int32_t kOneBitPos = 1 << 22;
        constexpr int32_t kOneBitNeg = -(1 << 22);
        for (size_t i = 0; i < count; ++i) {
            const int32_t s = (std::clamp)(in_pcm24[i], -8388608, 8388607);
            if (s == 0) {
                out_pcm24[i] = 0;
                continue;
            }
            const int32_t dither = enable_dither ? NextTpdfDither(rng, drop_bits) : 0;
            const int32_t val = (std::clamp)(s + dither, -8388608, 8388607);
            out_pcm24[i] = (val >= 0) ? kOneBitPos : kOneBitNeg;
        }
        return;
    }

    const int32_t half = 1 << (drop_bits - 1u);
    const int32_t min_q = -(1 << (clamped_bits - 1));
    const int32_t max_q = (1 << (clamped_bits - 1)) - 1;
    for (size_t i = 0; i < count; ++i) {
        const int32_t s = (std::clamp)(in_pcm24[i], -8388608, 8388607);
        if (s == 0) {
            out_pcm24[i] = 0;
            continue;
        }
        const int32_t dither = enable_dither ? NextTpdfDither(rng, drop_bits) : 0;
        const int32_t val = (std::clamp)(s + dither, -8388608, 8388607);
        int32_t q = (val >= 0)
            ? ((val + half) >> drop_bits)
            : -(((-val) + half) >> drop_bits);
        q = (std::clamp)(q, min_q, max_q);
        out_pcm24[i] = static_cast<int32_t>(static_cast<uint32_t>(q) << drop_bits);
    }
}

/**
 * Downmixes/masks 6-channel audio (FL, FR, C, LFE, SL, SR) according to the active
 * physical speaker OutputTopology. Safe -3 dB (0.7071) fold-down preserves dialogue
 * and surround content while zeroing unconnected output pins.
 */
inline void ApplyOutputTopology(float ch[6], OutputTopology topo) {
    if (topo == OutputTopology::TOPO_5_1) {
        return;
    }
    constexpr float kInvSqrt2 = 0.70710678f;
    const bool has_c   = ChannelActiveInTopology(topo, 2);
    const bool has_lfe = ChannelActiveInTopology(topo, 3);
    const bool has_sur = ChannelActiveInTopology(topo, 4) && ChannelActiveInTopology(topo, 5);

    if (!has_c) {
        const float c_fold = ch[2] * kInvSqrt2;
        ch[0] += c_fold;
        ch[1] += c_fold;
        ch[2] = 0.0f;
    }
    if (!has_sur) {
        ch[0] += ch[4] * kInvSqrt2;
        ch[1] += ch[5] * kInvSqrt2;
        ch[4] = 0.0f;
        ch[5] = 0.0f;
    }
    if (!has_lfe) {
        ch[3] = 0.0f;
    }
}

/**
 * Computes per-channel time-alignment delays (ms, capped at 25 ms) relative to the
 * farthest active speaker using 343 m/s speed of sound. Returns all zeros when
 * time_alignment_enabled is false or bit_perfect_mode is true.
 */
inline void ComputeTimeAlignmentDelaysMs(const AudioDspSettings& settings, float out_delay_ms[6]) {
    if (!settings.time_alignment_enabled || settings.bit_perfect_mode) {
        for (int c = 0; c < 6; ++c) {
            out_delay_ms[c] = 0.0f;
        }
        return;
    }

    float clamped_dist[6];
    float max_dist = 0.50f;
    for (int c = 0; c < 6; ++c) {
        clamped_dist[c] = (std::clamp)(settings.speaker_distances_m[c], 0.50f, 8.00f);
        if (ChannelActiveInTopology(settings.output_topology, c) && clamped_dist[c] > max_dist) {
            max_dist = clamped_dist[c];
        }
    }
    for (int c = 0; c < 6; ++c) {
        if (!ChannelActiveInTopology(settings.output_topology, c)) {
            out_delay_ms[c] = 0.0f;
            continue;
        }
        const float delta_m = (std::max)(0.0f, max_dist - clamped_dist[c]);
        out_delay_ms[c] = (std::clamp)((delta_m / 343.0f) * 1000.0f, 0.0f, 25.0f);
    }
}

/**
 * Hybrid Fast VBV Leaky-Bucket (960 KB/s, 8 KB) + EWMA + BBA + Calm 1500 ms Step-Up ABR:
 * - Predicts USB 1.1 wire queue drain on a millisecond scale against a safe 960 KB/s budget,
 *   stepping down within ~30-40 ms on sudden LFE/dense bursts before the 64 ms RP2350 ring empties.
 * - Ignores normal WASAPI pipelining bursts; reacts to cumulative blocking USB TX stalls (>=10 ms)
 *   or genuine queue drops, never double-acting on frozen timestamps and never dropping below 16-bit
 *   or when EWMA bandwidth is already below 700 KB/s (650 KB/s emergency floor).
 * - Holds a calm deadband (~915..960 KB/s) with a 1500 ms green-zone hold and conservative 950 KB/s
 *   step-up ceiling so bit depth stays rock-solid instead of brushing the physical USB 1.1 wall.
 */
struct AdaptiveUsbBudgetController {
    static constexpr float    kWireBudgetKbs         = 960.0f;
    static constexpr float    kWireDebtStepDownBytes = 8192.0f;  /* ~8 ms drain @ 960 KB/s */
    static constexpr float    kWireDebtSevereBytes   = 16384.0f; /* ~16 ms drain -> 2-bit step */
    static constexpr float    kWireDebtMaxBytes      = 49152.0f;
    static constexpr float    kStepDownCeilingKbs    = 1040.0f;
    static constexpr float    kStepUpTargetKbs       = 950.0f;
    static constexpr float    kStepUpIdleKbs         = 915.0f;
    static constexpr float    kMinKbsForStepDown     = 700.0f;
    static constexpr float    kMinKbsForEmergency    = 650.0f;
    static constexpr uint8_t  kMaxAutoShiftBits      = 8u; /* Floor at 16-bit (24..16 bit) */
    static constexpr uint16_t kQueueModerate         = 24u;
    static constexpr uint16_t kQueueEmergency        = 12u;
    static constexpr uint16_t kQueueHealthyForUp     = 42u;

    uint8_t  active_shift_bits    = 0u;
    float    ewma_kbs             = 0.0f;
    float    wire_debt_bytes      = 0.0f;
    bool     ewma_initialized     = false;
    uint32_t overload_blocks      = 0u;
    uint32_t stable_blocks        = 0u;
    uint32_t down_cooldown_blocks = 0u;
    uint64_t last_q_step_ts_ms    = 0ULL;
    uint64_t last_tx_stall_ts_ms  = 0ULL;

    void Reset() {
        active_shift_bits = 0u;
        ewma_kbs = 0.0f;
        wire_debt_bytes = 0.0f;
        ewma_initialized = false;
        overload_blocks = 0u;
        stable_blocks = 0u;
        down_cooldown_blocks = 0u;
        last_q_step_ts_ms = 0ULL;
        last_tx_stall_ts_ms = 0ULL;
    }

    uint8_t ActiveShiftBits() const {
        return active_shift_bits;
    }

    bool IsQueueActionable(bool has_queue_telemetry, uint64_t queue_ts_ms) const {
        return has_queue_telemetry && (queue_ts_ms == 0ULL || queue_ts_ms != last_q_step_ts_ms);
    }

    bool IsTxStallActionable(bool has_recent_tx_stall, uint64_t tx_stall_ts_ms) const {
        return has_recent_tx_stall && tx_stall_ts_ms > 0ULL && tx_stall_ts_ms != last_tx_stall_ts_ms;
    }

    bool IsEmergency(
        uint16_t queued_blocks,
        bool has_queue_telemetry,
        uint64_t queue_ts_ms = 0ULL,
        bool has_recent_tx_stall = false,
        uint64_t tx_stall_ts_ms = 0ULL
    ) const {
        if (ewma_initialized && ewma_kbs < kMinKbsForEmergency) {
            return false;
        }
        const bool q_emg = IsQueueActionable(has_queue_telemetry, queue_ts_ms) &&
                           (queued_blocks < kQueueEmergency);
        const bool tx_emg = IsTxStallActionable(has_recent_tx_stall, tx_stall_ts_ms);
        return q_emg || tx_emg;
    }

    bool ShouldProbeStepUp(
        uint32_t output_rate,
        uint16_t queued_blocks,
        bool has_queue_telemetry,
        bool has_recent_tx_stall = false
    ) const {
        if (active_shift_bits == 0u || down_cooldown_blocks > 0u || !ewma_initialized) {
            return false;
        }
        if (has_recent_tx_stall ||
            wire_debt_bytes > 1024.0f ||
            (has_queue_telemetry && queued_blocks < kQueueHealthyForUp) ||
            ewma_kbs >= kStepUpIdleKbs) {
            return false;
        }
        const uint32_t up_hold_blocks = (output_rate >= 88200u) ? 3000u : 1500u; /* ~1500 ms */
        return stable_blocks >= up_hold_blocks;
    }

    bool EvaluateStepUpCandidate(uint32_t output_rate, float candidate_pkt_kbs) {
        const uint32_t up_hold_blocks = (output_rate >= 88200u) ? 3000u : 1500u;
        if (active_shift_bits > 0u && candidate_pkt_kbs <= kStepUpTargetKbs) {
            active_shift_bits--;
            stable_blocks = 0u;
            overload_blocks = 0u;
            return true;
        }
        stable_blocks = up_hold_blocks / 2u;
        return false;
    }

    void UpdateAfterEncode(
        uint32_t output_rate,
        float pkt_kbs,
        uint16_t queued_blocks,
        bool has_queue_telemetry,
        uint64_t queue_ts_ms = 0ULL,
        bool has_recent_tx_stall = false,
        uint64_t tx_stall_ts_ms = 0ULL
    ) {
        const bool is_96k = (output_rate >= 88200u);
        const float alpha = is_96k ? 0.02f : 0.04f;
        ewma_kbs = ewma_initialized ? (ewma_kbs + alpha * (pkt_kbs - ewma_kbs)) : pkt_kbs;
        ewma_initialized = true;

        const float blocks_per_sec = (output_rate > 0u) ? (static_cast<float>(output_rate) / 48.0f) : 1000.0f;
        const float pkt_bytes = (pkt_kbs * 1024.0f) / blocks_per_sec;
        const float budget_bytes = (kWireBudgetKbs * 1024.0f) / blocks_per_sec;
        wire_debt_bytes = (std::clamp)(wire_debt_bytes + (pkt_bytes - budget_bytes), 0.0f, kWireDebtMaxBytes);

        if (down_cooldown_blocks > 0u) {
            down_cooldown_blocks--;
        }

        const bool q_actionable = IsQueueActionable(has_queue_telemetry, queue_ts_ms);
        const bool q_emergency = q_actionable && (queued_blocks < kQueueEmergency) && (ewma_kbs >= kMinKbsForEmergency);
        const bool tx_emergency = IsTxStallActionable(has_recent_tx_stall, tx_stall_ts_ms) && (ewma_kbs >= kMinKbsForEmergency);
        const bool emergency = q_emergency || tx_emergency;

        const bool q_moderate = q_actionable && (queued_blocks < kQueueModerate) && (ewma_kbs >= kMinKbsForStepDown);

        /* Priority 1: Emergency (hardware queue critical or blocking USB TX stall) */
        if (emergency) {
            overload_blocks = 0u;
            stable_blocks = 0u;
            if (down_cooldown_blocks == 0u && active_shift_bits < kMaxAutoShiftBits) {
                const uint8_t step = (ewma_kbs > 1020.0f && active_shift_bits + 2u <= kMaxAutoShiftBits) ? 2u : 1u;
                active_shift_bits = static_cast<uint8_t>(active_shift_bits + step);
                down_cooldown_blocks = is_96k ? 80u : 40u; /* ~40 ms */
                wire_debt_bytes *= 0.5f;
                if (q_emergency && queue_ts_ms > 0ULL) {
                    last_q_step_ts_ms = queue_ts_ms;
                }
                if (tx_emergency && tx_stall_ts_ms > 0ULL) {
                    last_tx_stall_ts_ms = tx_stall_ts_ms;
                }
            }
            return;
        }

        /* Priority 2: Fast VBV leaky-bucket wire-debt step-down (~30-40 ms vs 64 ms ring) */
        if (wire_debt_bytes >= kWireDebtStepDownBytes) {
            if (down_cooldown_blocks == 0u && active_shift_bits < kMaxAutoShiftBits) {
                const uint8_t step = (wire_debt_bytes >= kWireDebtSevereBytes && active_shift_bits + 2u <= kMaxAutoShiftBits) ? 2u : 1u;
                active_shift_bits = static_cast<uint8_t>(active_shift_bits + step);
                down_cooldown_blocks = is_96k ? 80u : 40u; /* ~40 ms */
                wire_debt_bytes *= 0.5f;
                overload_blocks = 0u;
                stable_blocks = 0u;
            }
            return;
        }

        /* Priority 3: Slow EWMA ceiling or moderate queue drop */
        if (ewma_kbs > kStepDownCeilingKbs || q_moderate) {
            overload_blocks++;
        } else {
            overload_blocks = 0u;
        }

        const uint32_t overload_limit = is_96k ? 120u : 60u; /* ~60 ms sustained overload */
        if ((overload_blocks >= overload_limit || q_moderate) &&
            down_cooldown_blocks == 0u &&
            active_shift_bits < kMaxAutoShiftBits) {
            active_shift_bits++;
            down_cooldown_blocks = is_96k ? 240u : 120u; /* ~120 ms cooldown */
            wire_debt_bytes *= 0.5f;
            overload_blocks = 0u;
            stable_blocks = 0u;
            if (q_moderate && queue_ts_ms > 0ULL) {
                last_q_step_ts_ms = queue_ts_ms;
            }
            return;
        }

        /* Priority 4: Green-zone calm step-up accumulation (~1500 ms hold) */
        const uint32_t up_hold_blocks = is_96k ? 3000u : 1500u; /* ~1500 ms green zone */
        if (active_shift_bits > 0u &&
            down_cooldown_blocks == 0u &&
            !has_recent_tx_stall &&
            wire_debt_bytes <= 1024.0f &&
            (!has_queue_telemetry || queued_blocks >= kQueueHealthyForUp) &&
            ewma_kbs < kStepUpIdleKbs) {
            if (stable_blocks < up_hold_blocks) {
                stable_blocks++;
            }
        } else if (stable_blocks > 0u) {
            stable_blocks--;
        }
    }
};

} // namespace ht306::audio
