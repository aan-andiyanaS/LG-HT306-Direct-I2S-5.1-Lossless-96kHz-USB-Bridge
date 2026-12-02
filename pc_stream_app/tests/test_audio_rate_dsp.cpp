#include "app_state.h"
#include "audio_rate_dsp.h"
#include "lossless_codec.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

using namespace ht306::audio;

static int g_failures = 0;

#define EXPECT_TRUE(cond, msg)                                                 \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, msg); \
            g_failures++;                                                      \
        }                                                                      \
    } while (0)

static double MeasureToneGainDb(
    const std::vector<float>& interleaved_6ch,
    uint32_t sample_rate,
    double freq_hz,
    size_t skip_frames
) {
    const size_t total_frames = interleaved_6ch.size() / 6u;
    if (total_frames <= skip_frames + 64u) {
        return -200.0;
    }
    double cos_sum = 0.0;
    double sin_sum = 0.0;
    const size_t count = total_frames - skip_frames;
    const double two_pi = 2.0 * 3.14159265358979323846;
    for (size_t i = skip_frames; i < total_frames; ++i) {
        double phase = two_pi * freq_hz * (static_cast<double>(i) / static_cast<double>(sample_rate));
        double sample = static_cast<double>(interleaved_6ch[i * 6u]);
        cos_sum += sample * std::cos(phase);
        sin_sum += sample * std::sin(phase);
    }
    double mag = (2.0 / static_cast<double>(count)) * std::sqrt(cos_sum * cos_sum + sin_sum * sin_sum);
    if (mag < 1e-10) {
        return -200.0;
    }
    return 20.0 * std::log10(mag);
}

static void TestResolveTargetSampleRate() {
    auto r0 = ResolveTargetSampleRate(SampleRateMode::AUTO, 0u);
    EXPECT_TRUE(!r0.valid_input && r0.target_rate == 96000u && !r0.resampled, "rate 0 invalid");

    auto r_bad = ResolveTargetSampleRate(SampleRateMode::AUTO, 999999u);
    EXPECT_TRUE(!r_bad.valid_input, "rate 999999 invalid");

    auto r44 = ResolveTargetSampleRate(SampleRateMode::AUTO, 44100u);
    EXPECT_TRUE(r44.valid_input && r44.target_rate == 48000u && !r44.clamped_from_high && r44.resampled, "auto 44.1k -> 48k");

    auto r48 = ResolveTargetSampleRate(SampleRateMode::AUTO, 48000u);
    EXPECT_TRUE(r48.valid_input && r48.target_rate == 48000u && !r48.clamped_from_high && !r48.resampled, "auto 48k native");

    auto r88 = ResolveTargetSampleRate(SampleRateMode::AUTO, 88200u);
    EXPECT_TRUE(r88.valid_input && r88.target_rate == 96000u && !r88.clamped_from_high && r88.resampled, "auto 88.2k -> 96k");

    auto r96 = ResolveTargetSampleRate(SampleRateMode::AUTO, 96000u);
    EXPECT_TRUE(r96.valid_input && r96.target_rate == 96000u && !r96.clamped_from_high && !r96.resampled, "auto 96k native");

    auto r176 = ResolveTargetSampleRate(SampleRateMode::AUTO, 176400u);
    EXPECT_TRUE(r176.valid_input && r176.target_rate == 96000u && r176.clamped_from_high && r176.resampled, "auto 176.4k -> 96k clamped");

    auto r192 = ResolveTargetSampleRate(SampleRateMode::AUTO, 192000u);
    EXPECT_TRUE(r192.valid_input && r192.target_rate == 96000u && r192.clamped_from_high && r192.resampled, "auto 192k -> 96k clamped");

    auto l48 = ResolveTargetSampleRate(SampleRateMode::LOCK_48K, 96000u);
    EXPECT_TRUE(l48.valid_input && l48.target_rate == 48000u && l48.clamped_from_high && l48.resampled, "lock48k 96k -> 48k");

    auto l96 = ResolveTargetSampleRate(SampleRateMode::LOCK_96K, 48000u);
    EXPECT_TRUE(l96.valid_input && l96.target_rate == 96000u && !l96.clamped_from_high && l96.resampled, "lock96k 48k -> 96k");

    std::printf("[PASS] TestResolveTargetSampleRate\n");
}

static void TestFloatToInt32Safe() {
    int32_t max_pos = FloatToInt32Safe(1.0f);
    int32_t over_pos = FloatToInt32Safe(1.5f);
    int32_t min_neg = FloatToInt32Safe(-1.0f);
    int32_t over_neg = FloatToInt32Safe(-1.5f);
    int32_t zero_val = FloatToInt32Safe(0.0f);
    int32_t nan_val = FloatToInt32Safe(0.0f / 0.0f);

    EXPECT_TRUE(max_pos == 2147483647, "+1.0f must convert to INT32_MAX without wrap-around");
    EXPECT_TRUE(over_pos == 2147483647, "+1.5f must clamp cleanly to INT32_MAX");
    EXPECT_TRUE(min_neg == -2147483647 || min_neg == INT32_MIN, "-1.0f valid negative full scale");
    EXPECT_TRUE(over_neg == min_neg, "-1.5f clamped cleanly");
    EXPECT_TRUE(zero_val == 0, "0.0f -> 0");
    EXPECT_TRUE(nan_val == 0, "NaN -> 0");

    std::printf("[PASS] TestFloatToInt32Safe\n");
}

static void TestDecodeInterleavedFormats() {
    float out[6] = {};

    // 1. IEEE Float 2ch
    float f2[2] = { 0.5f, -0.25f };
    AudioStreamFormat fmt_f{ SampleFormat::IEEE_FLOAT32, 2, 96000, 32, 0 };
    EXPECT_TRUE(DecodeInterleavedFrameToFloat6(reinterpret_cast<const uint8_t*>(f2), 0, fmt_f, out), "float decode");
    EXPECT_TRUE(std::fabs(out[0] - 0.5f) < 1e-6f && std::fabs(out[1] + 0.25f) < 1e-6f && out[2] == 0.0f, "float values");

    // 2. PCM 16-bit
    int16_t p16[2] = { 16384, -32768 };
    AudioStreamFormat fmt_16{ SampleFormat::PCM16, 2, 48000, 16, 0 };
    EXPECT_TRUE(DecodeInterleavedFrameToFloat6(reinterpret_cast<const uint8_t*>(p16), 0, fmt_16, out), "pcm16 decode");
    EXPECT_TRUE(std::fabs(out[0] - 0.5f) < 1e-4f && std::fabs(out[1] + 1.0f) < 1e-4f, "pcm16 values");

    // 3. PCM 24-bit packed (3 bytes per sample)
    uint8_t p24[6] = {
        0xFF, 0xFF, 0x7F, // +max (8388607)
        0x00, 0x00, 0x80  // -1.0 (-8388608)
    };
    AudioStreamFormat fmt_24{ SampleFormat::PCM24_PACKED, 2, 96000, 24, 0 };
    EXPECT_TRUE(DecodeInterleavedFrameToFloat6(p24, 0, fmt_24, out), "pcm24 decode");
    EXPECT_TRUE(out[0] > 0.9999f && std::fabs(out[1] + 1.0f) < 1e-6f, "pcm24 values");

    // 4. PCM 24-in-32 (4-byte container -> SampleFormat::PCM32)
    int32_t p32[2] = { 1073741824, INT32_MIN };
    AudioStreamFormat fmt_32{ SampleFormat::PCM32, 2, 96000, 24, 0 };
    EXPECT_TRUE(DecodeInterleavedFrameToFloat6(reinterpret_cast<const uint8_t*>(p32), 0, fmt_32, out), "pcm32 decode");
    EXPECT_TRUE(std::fabs(out[0] - 0.5f) < 1e-6f && std::fabs(out[1] + 1.0f) < 1e-6f, "pcm32 values");

    // 5. Unsupported
    AudioStreamFormat fmt_bad{ SampleFormat::UNSUPPORTED, 2, 48000, 16, 0 };
    EXPECT_TRUE(!DecodeInterleavedFrameToFloat6(p24, 0, fmt_bad, out), "unsupported must return false");

    std::printf("[PASS] TestDecodeInterleavedFormats\n");
}

static void RunResampleRatioCheck(uint32_t in_rate, uint32_t out_rate, double pass_freq, double alias_freq) {
    RateResampler6Ch rs;
    rs.Configure(in_rate, out_rate);

    const size_t chunk = in_rate / 100u; // 10 ms chunks for 1 full second
    std::vector<float> in_chunk(chunk * 6u, 0.0f);
    std::vector<float> out_chunk;
    std::vector<float> all_out;
    all_out.reserve(out_rate * 6u);

    const double two_pi = 2.0 * 3.14159265358979323846;
    size_t sample_idx = 0;

    for (int step = 0; step < 100; ++step) {
        for (size_t i = 0; i < chunk; ++i) {
            double t = static_cast<double>(sample_idx++) / static_cast<double>(in_rate);
            float sig = static_cast<float>(0.5 * std::sin(two_pi * pass_freq * t));
            if (alias_freq > 0.0) {
                sig += static_cast<float>(0.5 * std::sin(two_pi * alias_freq * t));
            }
            for (int c = 0; c < 6; ++c) {
                in_chunk[i * 6u + c] = sig;
            }
        }
        rs.Process(in_chunk.data(), chunk, out_chunk);
        all_out.insert(all_out.end(), out_chunk.begin(), out_chunk.end());
    }

    const size_t total_out_frames = all_out.size() / 6u;
    int64_t diff = static_cast<int64_t>(total_out_frames) - static_cast<int64_t>(out_rate);
    EXPECT_TRUE(std::llabs(diff) <= 32, "1s resampled frame count within tolerance");

    double gain_pass = MeasureToneGainDb(all_out, out_rate, pass_freq, out_rate / 10u);
    double expected_db = -6.02; // amplitude 0.5
    EXPECT_TRUE(gain_pass > expected_db - 1.5 && gain_pass < expected_db + 1.0, "passband 1kHz preserved");

    if (alias_freq > 0.0) {
        double folded = std::fabs(std::fmod(alias_freq, static_cast<double>(out_rate)));
        if (folded > static_cast<double>(out_rate) * 0.5) {
            folded = static_cast<double>(out_rate) - folded;
        }
        double alias_db = MeasureToneGainDb(all_out, out_rate, folded, out_rate / 10u);
        EXPECT_TRUE(alias_db < -40.0, "ultrasonic alias suppressed >40dB");
    }
}

static void TestResampler() {
    // 1. Bit-exact bypass check
    {
        RateResampler6Ch rs;
        rs.Configure(96000u, 96000u);
        EXPECT_TRUE(rs.IsBypass(), "96k->96k is bypass");
        std::vector<float> in(48 * 6, 0.1234567f);
        in[7] = -0.9876543f;
        std::vector<float> out;
        size_t n = rs.Process(in.data(), 48, out);
        EXPECT_TRUE(n == 48 && std::memcmp(in.data(), out.data(), in.size() * sizeof(float)) == 0, "bitwise exact bypass");
    }

    // 2. Ratios & anti-aliasing
    RunResampleRatioCheck(192000u, 96000u, 1000.0, 70000.0);
    RunResampleRatioCheck(192000u, 48000u, 1000.0, 35000.0);
    RunResampleRatioCheck(176400u, 96000u, 1000.0, 70000.0);
    RunResampleRatioCheck(96000u, 48000u, 1000.0, 35000.0);
    RunResampleRatioCheck(44100u, 48000u, 1000.0, 0.0);
    RunResampleRatioCheck(48000u, 96000u, 1000.0, 0.0);

    // 3. Guard input_rate == 0 and nullptr flush
    {
        RateResampler6Ch rs;
        rs.Configure(0u, 48000u);
        std::vector<float> in(48 * 6, 0.5f), out;
        EXPECT_TRUE(rs.Process(in.data(), 48, out) == 0, "invalid rate safely produces 0 frames");

        rs.Configure(192000u, 96000u);
        EXPECT_TRUE(rs.Process(nullptr, 96, out) > 0, "nullptr zero flush succeeds");
    }

    std::printf("[PASS] TestResampler\n");
}

static void TestFloatToInt24Safe() {
    int32_t max_pos = FloatToInt24Safe(1.0f);
    int32_t over_pos = FloatToInt24Safe(1.5f);
    int32_t min_neg = FloatToInt24Safe(-1.0f);
    int32_t over_neg = FloatToInt24Safe(-1.5f);
    int32_t zero_val = FloatToInt24Safe(0.0f);
    int32_t nan_val = FloatToInt24Safe(std::numeric_limits<float>::quiet_NaN());
    int32_t inf_val = FloatToInt24Safe(std::numeric_limits<float>::infinity());
    int32_t ninf_val = FloatToInt24Safe(-std::numeric_limits<float>::infinity());

    EXPECT_TRUE(max_pos == 8388607, "+1.0f must convert to +8388607");
    EXPECT_TRUE(over_pos == 8388607, "+1.5f must clamp cleanly to +8388607");
    EXPECT_TRUE(min_neg == -8388607 || min_neg == -8388608, "-1.0f valid 24-bit negative full scale");
    EXPECT_TRUE(over_neg == min_neg, "-1.5f must clamp cleanly");
    EXPECT_TRUE(zero_val == 0, "0.0f -> 0");
    EXPECT_TRUE(nan_val == 0, "NaN -> 0");
    EXPECT_TRUE(inf_val == 0 && ninf_val == 0, "+/-Inf -> 0");

    std::printf("[PASS] TestFloatToInt24Safe\n");
}

static void TestDecode8ChAndDownmix() {
    // 1. 8-ch (7.1: FL, FR, FC, LFE, BL, BR, SL, SR)
    float src71[8] = { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f };
    float dec8[8] = {};
    AudioStreamFormat fmt71{ SampleFormat::IEEE_FLOAT32, 8, 96000, 32, 0x63Fu };
    EXPECT_TRUE(DecodeInterleavedFrameToFloat8(reinterpret_cast<const uint8_t*>(src71), 0, fmt71, dec8), "8ch float decode");
    for (int i = 0; i < 8; ++i) {
        EXPECT_TRUE(std::fabs(dec8[i] - src71[i]) < 1e-6f, "8ch channel value preserved");
    }

    float out6[6] = {};
    const float atten_db = -3.0f;
    const float downmix_lin = std::pow(10.0f, atten_db / 20.0f);
    NormalizeChannelsTo6ChEx(dec8, out6, 8, 0x63Fu, atten_db, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::fabs(out6[0] - 0.1f) < 1e-6f, "7.1 FL preserved");
    EXPECT_TRUE(std::fabs(out6[1] - 0.2f) < 1e-6f, "7.1 FR preserved");
    EXPECT_TRUE(std::fabs(out6[2] - 0.3f) < 1e-6f, "7.1 FC preserved");
    EXPECT_TRUE(std::fabs(out6[3] - 0.4f) < 1e-6f, "7.1 LFE preserved");
    EXPECT_TRUE(std::fabs(out6[4] - (0.7f + 0.5f) * downmix_lin) < 1e-5f, "7.1 BL+SL folded into SL");
    EXPECT_TRUE(std::fabs(out6[5] - (0.8f + 0.6f) * downmix_lin) < 1e-5f, "7.1 BR+SR folded into SR");

    // Verify SL/SR-only signal is NOT dropped
    float sl_only[8] = { 0, 0, 0, 0, 0, 0, 0.5f, -0.5f };
    NormalizeChannelsTo6ChEx(sl_only, out6, 8, 0x63Fu, atten_db, ChannelRoutingMode::DISCRETE_1TO1, true);
    EXPECT_TRUE(std::fabs(out6[4] - 0.5f * downmix_lin) < 1e-5f, "7.1 SL-only not dropped");
    EXPECT_TRUE(std::fabs(out6[5] + 0.5f * downmix_lin) < 1e-5f, "7.1 SR-only not dropped");

    // 2. 4-ch Quad (FL, FR, BL, BR -> BL->SL, BR->SR, C=0, LFE=0)
    float quad[8] = { 0.25f, -0.25f, 0.6f, -0.7f, 0, 0, 0, 0 };
    NormalizeChannelsTo6ChEx(quad, out6, 4, 0x33u, atten_db, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::fabs(out6[0] - 0.25f) < 1e-6f, "Quad FL");
    EXPECT_TRUE(std::fabs(out6[1] + 0.25f) < 1e-6f, "Quad FR");
    EXPECT_TRUE(out6[2] == 0.0f && out6[3] == 0.0f, "Quad C and LFE must be 0");
    EXPECT_TRUE(std::fabs(out6[4] - 0.6f) < 1e-6f, "Quad BL mapped to SL");
    EXPECT_TRUE(std::fabs(out6[5] + 0.7f) < 1e-6f, "Quad BR mapped to SR");

    // 4-ch with channel_mask == 0 defaults to Quad as well
    NormalizeChannelsTo6ChEx(quad, out6, 4, 0u, atten_db, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(out6[2] == 0.0f && out6[3] == 0.0f && std::fabs(out6[4] - 0.6f) < 1e-6f && std::fabs(out6[5] + 0.7f) < 1e-6f,
                "4ch mask=0 defaults to Quad mapping");

    // 4-ch explicit 3.1 (FL, FR, FC, LFE, mask 0x0F)
    NormalizeChannelsTo6ChEx(quad, out6, 4, 0x0Fu, atten_db, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::fabs(out6[2] - 0.6f) < 1e-6f && std::fabs(out6[3] + 0.7f) < 1e-6f && out6[4] == 0.0f && out6[5] == 0.0f,
                "4ch mask=0x0F maps to 3.1");

    std::printf("[PASS] TestDecode8ChAndDownmix\n");
}

static void TestPolyphasePerformance() {
    RateResampler6Ch rs;
    rs.Configure(192000u, 96000u);

    const size_t chunk = 1920u; // 10 ms at 192 kHz
    std::vector<float> in_chunk(chunk * 6u, 0.25f);
    std::vector<float> out_chunk;

    auto t0 = std::chrono::steady_clock::now();
    size_t total_out = 0;
    for (int i = 0; i < 100; ++i) {
        total_out += rs.Process(in_chunk.data(), chunk, out_chunk);
    }
    auto t1 = std::chrono::steady_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    EXPECT_TRUE(total_out >= 95900u && total_out <= 96100u, "192k->96k perf frame count");
    EXPECT_TRUE(elapsed_ms < 250.0, "Polyphase LUT 1s 192k->96k 6ch must finish well below real-time (<250 ms)");
    std::printf("[PASS] TestPolyphasePerformance (1s 192k->96k 6ch in %.2f ms)\n", elapsed_ms);
}

static void TestEncode24BitWhiteNoiseVerbatim() {
    int32_t pcm_in[HT306_SUBFRAME_SAMPLES * HT306_NUM_CHANNELS];
    int32_t pcm_dec[HT306_SUBFRAME_SAMPLES * HT306_NUM_CHANNELS];
    uint8_t packet[HT306_MAX_PACKET_BYTES];

    uint32_t seed = 0x12345678u;
    for (size_t i = 0; i < HT306_SUBFRAME_SAMPLES * HT306_NUM_CHANNELS; ++i) {
        seed = seed * 1664525u + 1013904223u;
        float f = (static_cast<float>(seed & 0x7FFFFFFFu) / 1073741824.0f) - 1.0f;
        pcm_in[i] = FloatToInt24Safe(f);
    }

    size_t enc_len = 0;
    uint8_t flags = HT306_FLAG_BITDEPTH_24 | HT306_FLAG_RATE_96KHZ;
    HT306_CodecStatus_t st = ht306_lossless_encode_frame_flags(
        pcm_in,
        HT306_SUBFRAME_SAMPLES,
        42,
        flags,
        packet,
        sizeof(packet),
        &enc_len
    );

    EXPECT_TRUE(st == HT306_CODEC_OK, "24-bit white noise encode must succeed");
    EXPECT_TRUE(enc_len <= 878u, "24-bit white noise packet must be <= 878 bytes");
    EXPECT_TRUE((packet[5] & HT306_FLAG_VERBATIM_RAW) != 0u, "24-bit white noise must auto-trigger VERBATIM_RAW");

    uint8_t decoded_frames = 0;
    HT306_CodecStatus_t dec_st = ht306_lossless_decode_frame_ex(
        packet,
        enc_len,
        pcm_dec,
        nullptr,
        HT306_SUBFRAME_SAMPLES,
        &decoded_frames
    );
    EXPECT_TRUE(dec_st == HT306_CODEC_OK && decoded_frames == HT306_SUBFRAME_SAMPLES, "24-bit verbatim decode must succeed");
    EXPECT_TRUE(std::memcmp(pcm_in, pcm_dec, sizeof(pcm_in)) == 0, "24-bit white noise decode must be 100% bit-exact");

    std::printf("[PASS] TestEncode24BitWhiteNoiseVerbatim (enc_len=%zu B, flags=0x%02X)\n", enc_len, packet[5]);
}

static void TestHoistedDecode8ChAndDownmixLinear() {
    // Verify all 4 hoisted formats on full 8 channels
    {
        float src_f[8] = { -1.0f, -0.5f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f, -0.125f };
        float out8[8] = {};
        AudioStreamFormat fmt{ SampleFormat::IEEE_FLOAT32, 8, 96000, 32, 0x63Fu };
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(reinterpret_cast<const uint8_t*>(src_f), 0, fmt, out8), "8ch IEEE_FLOAT32");
        for (int c = 0; c < 8; ++c) {
            EXPECT_TRUE(std::fabs(out8[c] - src_f[c]) < 1e-6f, "8ch float exact");
        }
    }
    {
        int16_t src_16[8] = { -32768, -16384, 0, 8192, 16384, 24576, 32767, -4096 };
        float out8[8] = {};
        AudioStreamFormat fmt{ SampleFormat::PCM16, 8, 48000, 16, 0x63Fu };
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(reinterpret_cast<const uint8_t*>(src_16), 0, fmt, out8), "8ch PCM16");
        EXPECT_TRUE(std::fabs(out8[0] + 1.0f) < 1e-4f && std::fabs(out8[4] - 0.5f) < 1e-4f && out8[6] > 0.9999f, "8ch PCM16 values");
    }
    {
        uint8_t src_24[8 * 3] = {};
        for (int c = 0; c < 8; ++c) {
            int32_t v = (c == 0) ? -8388608 : (c == 7 ? 8388607 : (c * 1000000 - 3000000));
            uint32_t u = static_cast<uint32_t>(v);
            src_24[c * 3 + 0] = static_cast<uint8_t>(u & 0xFFu);
            src_24[c * 3 + 1] = static_cast<uint8_t>((u >> 8) & 0xFFu);
            src_24[c * 3 + 2] = static_cast<uint8_t>((u >> 16) & 0xFFu);
        }
        float out8[8] = {};
        AudioStreamFormat fmt{ SampleFormat::PCM24_PACKED, 8, 96000, 24, 0x63Fu };
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(src_24, 0, fmt, out8), "8ch PCM24_PACKED");
        EXPECT_TRUE(std::fabs(out8[0] + 1.0f) < 1e-6f && out8[7] > 0.9999f, "8ch PCM24_PACKED endpoints");
    }
    {
        int32_t src_32[8] = { INT32_MIN, -1073741824, 0, 536870912, 1073741824, 1610612736, INT32_MAX, -268435456 };
        float out8[8] = {};
        AudioStreamFormat fmt{ SampleFormat::PCM32, 8, 96000, 24, 0x63Fu };
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(reinterpret_cast<const uint8_t*>(src_32), 0, fmt, out8), "8ch PCM32");
        EXPECT_TRUE(std::fabs(out8[0] + 1.0f) < 1e-6f && std::fabs(out8[4] - 0.5f) < 1e-6f && out8[6] > 0.9999f, "8ch PCM32 values");
    }

    // Verify NormalizeChannelsTo6ChLinear matches NormalizeChannelsTo6ChEx bit-for-bit
    const float src71[8] = { 0.1f, -0.2f, 0.3f, -0.4f, 0.5f, -0.6f, 0.7f, -0.8f };
    float out_ex[6] = {};
    float out_lin[6] = {};
    const float atten_db = -4.5f;
    NormalizeChannelsTo6ChEx(src71, out_ex, 8, 0x63Fu, atten_db, ChannelRoutingMode::DISCRETE_1TO1, false);
    NormalizeChannelsTo6ChLinear(src71, out_lin, 8, 0x63Fu, ComputeDownmixLinear(atten_db), ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::memcmp(out_ex, out_lin, sizeof(out_ex)) == 0, "NormalizeChannelsTo6ChLinear bit-exact with Ex");

    std::printf("[PASS] TestHoistedDecode8ChAndDownmixLinear\n");
}

static void Test24BitExactRoundTripAnd61Surround() {
    // 1. Exact 24-bit round-trip (PC-C4: 2^23 scale symmetry, 0-LSB error across extreme & strided values)
    const int32_t boundaries[] = { -8388608, -8388607, -4194304, -1, 0, 1, 4194304, 8388606, 8388607 };
    AudioStreamFormat fmt24{ SampleFormat::PCM24_PACKED, 1, 96000, 24, 0x04u };
    uint8_t packed[3] = {};
    float dec8[8] = {};

    for (int32_t sample : boundaries) {
        uint32_t u = static_cast<uint32_t>(sample);
        packed[0] = static_cast<uint8_t>(u & 0xFFu);
        packed[1] = static_cast<uint8_t>((u >> 8) & 0xFFu);
        packed[2] = static_cast<uint8_t>((u >> 16) & 0xFFu);
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(packed, 0, fmt24, dec8), "boundary PCM24 decode");
        int32_t rt = FloatToInt24Safe(dec8[0]);
        EXPECT_TRUE(rt == sample, "PCM24 boundary round-trip must be 0-LSB exact");
    }

    for (int32_t s = -8388608; s <= 8388607; s += 8191) {
        uint32_t u = static_cast<uint32_t>(s);
        packed[0] = static_cast<uint8_t>(u & 0xFFu);
        packed[1] = static_cast<uint8_t>((u >> 8) & 0xFFu);
        packed[2] = static_cast<uint8_t>((u >> 16) & 0xFFu);
        EXPECT_TRUE(DecodeInterleavedFrameToFloat8(packed, 0, fmt24, dec8), "sweep PCM24 decode");
        int32_t rt = FloatToInt24Safe(dec8[0]);
        EXPECT_TRUE(rt == s, "PCM24 sweep round-trip must be 0-LSB exact");
    }

    // 2. 6.1 Surround: standard Windows 0x70F (BC=4, SL=5, SR=6) vs legacy 0x13F (BL=4, BR=5, BC=6)
    const float src61[8] = { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.0f };
    float out6[6] = {};
    const float dl = ComputeDownmixLinear(-3.0f);

    NormalizeChannelsTo6ChLinear(src61, out6, 7, 0x70Fu, dl, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::fabs(out6[4] - (0.6f + 0.5f) * dl) < 1e-5f, "6.1 0x70F SL+BC");
    EXPECT_TRUE(std::fabs(out6[5] - (0.7f + 0.5f) * dl) < 1e-5f, "6.1 0x70F SR+BC");

    NormalizeChannelsTo6ChLinear(src61, out6, 7, 0x13Fu, dl, ChannelRoutingMode::DISCRETE_1TO1, false);
    EXPECT_TRUE(std::fabs(out6[4] - (0.5f + 0.7f) * dl) < 1e-5f, "6.1 0x13F BL+BC");
    EXPECT_TRUE(std::fabs(out6[5] - (0.6f + 0.7f) * dl) < 1e-5f, "6.1 0x13F BR+BC");

    std::printf("[PASS] Test24BitExactRoundTripAnd61Surround\n");
}

void TestStudioSurroundShaperAnd32TapAlias() {
    // 1) Verify 32-tap 44.1k->48k suppresses high-frequency alias (>60 dB below fundamental)
    RateResampler6Ch resampler;
    resampler.Configure(44100u, 48000u);
    EXPECT_TRUE(!resampler.IsBypass(), "44.1k->48k should not bypass");

    const uint32_t in_frames = 4410u;
    std::vector<float> in6(in_frames * 6u, 0.0f);
    constexpr double kPi = 3.14159265358979323846;
    const double test_freq = 18000.0;
    for (uint32_t i = 0; i < in_frames; ++i) {
        const float s = 0.8f * static_cast<float>(std::sin(2.0 * kPi * test_freq * static_cast<double>(i) / 44100.0));
        in6[i * 6u + 0u] = s;
        in6[i * 6u + 1u] = s;
    }

    std::vector<float> out6;
    const size_t out_frames = resampler.Process(in6.data(), in_frames, out6);
    EXPECT_TRUE(out_frames > 4000u, "44.1k->48k output frame count");

    // Measure energy at 18 kHz vs alias image at (44100 - 18000) = 26.1 kHz -> folded in 48k to 21.9 kHz
    const size_t start = 512u;
    const size_t count = out_frames - start;
    double c18 = 0.0, s18 = 0.0, cal = 0.0, sal = 0.0;
    for (size_t i = 0; i < count; ++i) {
        const double x = static_cast<double>(out6[(start + i) * 6u]);
        const double ph18 = 2.0 * kPi * 18000.0 * static_cast<double>(i) / 48000.0;
        const double phal = 2.0 * kPi * 21900.0 * static_cast<double>(i) / 48000.0;
        c18 += x * std::cos(ph18);
        s18 += x * std::sin(ph18);
        cal += x * std::cos(phal);
        sal += x * std::sin(phal);
    }
    const double mag_18k = std::sqrt(c18 * c18 + s18 * s18) / static_cast<double>(count);
    const double mag_alias = std::sqrt(cal * cal + sal * sal) / static_cast<double>(count);
    const double rejection_db = 20.0 * std::log10((mag_18k + 1e-12) / (mag_alias + 1e-12));
    EXPECT_TRUE(rejection_db > 60.0, "32-tap 44.1k->48k alias rejection > 60 dB");

    // 2) Verify StudioSurroundShaper: L/R untouched, LFE attenuates 1 kHz, SL/SR delayed by 15 ms & warm-filtered
    StudioSurroundShaper shaper;
    shaper.Configure(48000u);

    double lfe_1k_rms = 0.0;
    double sr_1k_rms = 0.0;
    for (int i = 0; i < 4800; ++i) {
        const float l = 0.7f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / 48000.0));
        const float r = 0.4f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / 48000.0));
        float f[6] = {l, r, 0.0f, 0.0f, 0.0f, 0.0f};
        shaper.ProcessFrame(f);
        EXPECT_TRUE(std::fabs(f[0] - l) < 1e-6f, "StudioSurroundShaper L untouched");
        EXPECT_TRUE(std::fabs(f[1] - r) < 1e-6f, "StudioSurroundShaper R untouched");
        if (i == 4799) {
            EXPECT_TRUE(std::fabs(f[2] - 0.35f * (l + r)) < 1e-5f, "StudioSurroundShaper C gentle fill");
        }
        if (i >= 2400) {
            lfe_1k_rms += static_cast<double>(f[3]) * static_cast<double>(f[3]);
            sr_1k_rms += static_cast<double>(f[4]) * static_cast<double>(f[4]);
        }
    }
    lfe_1k_rms = std::sqrt(lfe_1k_rms / 2400.0);
    sr_1k_rms = std::sqrt(sr_1k_rms / 2400.0);
    EXPECT_TRUE(lfe_1k_rms < 0.02, "LFE attenuates 1 kHz");
    EXPECT_TRUE(sr_1k_rms > 0.10, "SL/SR passes 1 kHz ambience");

    // Feed 50 Hz sub-bass tone: LFE should pass strongly
    shaper.Reset();
    double lfe_50_rms = 0.0;
    for (int i = 0; i < 9600; ++i) {
        const float s = 0.7f * static_cast<float>(std::sin(2.0 * kPi * 50.0 * static_cast<double>(i) / 48000.0));
        float f[6] = {s, s, 0.0f, 0.0f, 0.0f, 0.0f};
        shaper.ProcessFrame(f);
        if (i >= 4800) {
            lfe_50_rms += static_cast<double>(f[3]) * static_cast<double>(f[3]);
        }
    }
    lfe_50_rms = std::sqrt(lfe_50_rms / 4800.0);
    EXPECT_TRUE(lfe_50_rms > 0.35, "LFE passes 50 Hz sub-bass");

    // Check 15 ms Haas delay (720 samples @ 48 kHz)
    shaper.Reset();
    for (int i = 0; i < 720; ++i) {
        float f[6] = {(i == 0) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        shaper.ProcessFrame(f);
        EXPECT_TRUE(std::fabs(f[4]) < 1e-6f, "SL silent before 15 ms Haas delay");
        EXPECT_TRUE(std::fabs(f[5]) < 1e-6f, "SR silent before 15 ms Haas delay");
    }
    float f720[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    shaper.ProcessFrame(f720);
    EXPECT_TRUE(std::fabs(f720[4]) > 0.01f, "SL outputs after 15 ms Haas delay");

    // 3) Verify StudioSurroundShaper @ 96 kHz stability & 1440-sample Haas delay
    shaper.Configure(96000u);
    for (int i = 0; i < 1440; ++i) {
        float f[6] = {(i == 0) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        shaper.ProcessFrame(f);
        EXPECT_TRUE(std::fabs(f[4]) < 1e-6f, "SL silent before 15 ms Haas delay @ 96k");
    }
    float f1440[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    shaper.ProcessFrame(f1440);
    EXPECT_TRUE(std::fabs(f1440[4]) > 0.005f, "SL outputs after 15 ms Haas delay @ 96k");

    // 4) Verify ProcessAllStereoFrame (C = 0.5*(L+R), LFE attenuates 1 kHz, 15 ms Haas delay)
    shaper.Configure(48000u);
    double all_lfe_1k = 0.0;
    for (int i = 0; i < 4800; ++i) {
        const float l = 0.6f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / 48000.0));
        const float r = 0.4f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / 48000.0));
        float f[6] = {l, r, 0.0f, 0.0f, 0.0f, 0.0f};
        shaper.ProcessAllStereoFrame(f);
        EXPECT_TRUE(std::fabs(f[0] - l) < 1e-6f, "AllStereo L untouched");
        EXPECT_TRUE(std::fabs(f[1] - r) < 1e-6f, "AllStereo R untouched");
        EXPECT_TRUE(std::fabs(f[2] - 0.5f * (l + r)) < 1e-5f, "AllStereo C = 0.5*(L+R)");
        if (i >= 2400) {
            all_lfe_1k += static_cast<double>(f[3]) * static_cast<double>(f[3]);
        }
    }
    all_lfe_1k = std::sqrt(all_lfe_1k / 2400.0);
    EXPECT_TRUE(all_lfe_1k < 0.02, "AllStereo LFE attenuates 1 kHz vocal/treble");

    // 5) Verify ProcessDiscreteComfortFrame (FL/FR/C untouched, LFE 10 Hz subsonic attenuated vs 60 Hz, SL/SR 18 kHz attenuated)
    shaper.Reset();
    double lfe_10_rms = 0.0, lfe_60_rms = 0.0, sl_1k_rms = 0.0, sl_18k_rms = 0.0;
    for (int i = 0; i < 9600; ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        const float sub10 = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 10.0 * t));
        const float s1k = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * t));
        float f[6] = {0.1f, -0.2f, 0.3f, sub10, s1k, s1k};
        shaper.ProcessDiscreteComfortFrame(f);
        EXPECT_TRUE(std::fabs(f[0] - 0.1f) < 1e-6f, "DiscreteComfort FL untouched");
        EXPECT_TRUE(std::fabs(f[1] + 0.2f) < 1e-6f, "DiscreteComfort FR untouched");
        EXPECT_TRUE(std::fabs(f[2] - 0.3f) < 1e-6f, "DiscreteComfort C untouched");
        if (i >= 4800) {
            lfe_10_rms += static_cast<double>(f[3]) * static_cast<double>(f[3]);
            sl_1k_rms += static_cast<double>(f[4]) * static_cast<double>(f[4]);
        }
    }
    shaper.Reset();
    for (int i = 0; i < 4800; ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        const float sub60 = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 60.0 * t));
        const float s18k = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 18000.0 * t));
        float f[6] = {0.0f, 0.0f, 0.0f, sub60, s18k, s18k};
        shaper.ProcessDiscreteComfortFrame(f);
        if (i >= 2400) {
            lfe_60_rms += static_cast<double>(f[3]) * static_cast<double>(f[3]);
            sl_18k_rms += static_cast<double>(f[4]) * static_cast<double>(f[4]);
        }
    }
    lfe_10_rms = std::sqrt(lfe_10_rms / 4800.0);
    lfe_60_rms = std::sqrt(lfe_60_rms / 2400.0);
    sl_1k_rms = std::sqrt(sl_1k_rms / 4800.0);
    sl_18k_rms = std::sqrt(sl_18k_rms / 2400.0);
    EXPECT_TRUE(lfe_10_rms < 0.15 && lfe_60_rms > 0.30, "DiscreteComfort LFE 24 Hz HPF attenuates 10 Hz vs 60 Hz");
    EXPECT_TRUE(sl_18k_rms < sl_1k_rms * 0.55, "DiscreteComfort SL/SR 12 kHz LPF softens 18 kHz vs 1 kHz");

    std::printf("[PASS] TestStudioSurroundShaperAnd32TapAlias (alias_rej=%.1f dB, LFE_50=%.3f, LFE_1k=%.4f)\n",
                rejection_db, lfe_50_rms, lfe_1k_rms);
}

void TestMicroAsrcRateTrim() {
    RateResampler6Ch bypass_resampler;
    bypass_resampler.Configure(48000u, 48000u, false);
    EXPECT_TRUE(bypass_resampler.IsBypass(), "micro_asrc=false should bypass 48k->48k");

    constexpr uint32_t kInFrames = 48000u;
    constexpr double kPi = 3.14159265358979323846;
    std::vector<float> in6(kInFrames * 6u, 0.0f);
    for (uint32_t i = 0; i < kInFrames; ++i) {
        const float s = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / 48000.0));
        in6[i * 6u + 0u] = s;
        in6[i * 6u + 1u] = s;
    }

    std::vector<float> out6;
    RateResampler6Ch asrc_pos;
    asrc_pos.Configure(48000u, 48000u, true);
    EXPECT_TRUE(!asrc_pos.IsBypass(), "micro_asrc=true should not bypass 48k->48k");
    asrc_pos.SetRateTrimPpm(100.0);
    const size_t out_pos = asrc_pos.Process(in6.data(), kInFrames, out6);
    // 48000 * (1 + 100e-6) = 48004.8 minus filter lookahead (~16 frames)
    EXPECT_TRUE(std::abs(static_cast<int>(out_pos) - 47989) <= 2, "+100 ppm produces +4.8 extra frames");

    double rms = 0.0;
    const size_t start = 1000u;
    for (size_t i = start; i < out_pos; ++i) {
        const double v = static_cast<double>(out6[i * 6u]);
        rms += v * v;
    }
    rms = std::sqrt(rms / static_cast<double>(out_pos - start));
    const double expected_rms = 0.5 / std::sqrt(2.0);
    EXPECT_TRUE(std::fabs(rms - expected_rms) / expected_rms < 0.02, "Micro-ASRC 1 kHz sine RMS within 2%");

    RateResampler6Ch asrc_neg;
    asrc_neg.Configure(48000u, 48000u, true);
    asrc_neg.SetRateTrimPpm(-100.0);
    const size_t out_neg = asrc_neg.Process(in6.data(), kInFrames, out6);
    EXPECT_TRUE(std::abs(static_cast<int>(out_neg) - 47979) <= 2, "-100 ppm produces -4.8 fewer frames");
    EXPECT_TRUE(static_cast<int>(out_pos) - static_cast<int>(out_neg) >= 8, "+100 vs -100 ppm delta >= 8 frames");

    // Verify 2-channel fast path matches L/R of 6-channel while zeroing ch 2..5
    RateResampler6Ch asrc_2ch;
    asrc_2ch.Configure(48000u, 48000u, true);
    asrc_2ch.SetRateTrimPpm(100.0);
    std::vector<float> out_ref6, out_fast2;
    asrc_pos.Reset();
    asrc_pos.SetRateTrimPpm(100.0);
    const size_t n_ref6 = asrc_pos.Process(in6.data(), 1024u, out_ref6, 6u);
    const size_t n_fast2 = asrc_2ch.Process(in6.data(), 1024u, out_fast2, 2u);
    EXPECT_TRUE(n_ref6 == n_fast2 && n_fast2 > 900u, "2-ch fast path matches 6-ch frame count");
    for (size_t i = 0; i < n_fast2; ++i) {
        EXPECT_TRUE(std::fabs(out_fast2[i * 6u + 0u] - out_ref6[i * 6u + 0u]) < 1e-6f, "2-ch L exact");
        EXPECT_TRUE(std::fabs(out_fast2[i * 6u + 1u] - out_ref6[i * 6u + 1u]) < 1e-6f, "2-ch R exact");
        EXPECT_TRUE(out_fast2[i * 6u + 2u] == 0.0f && out_fast2[i * 6u + 3u] == 0.0f &&
                    out_fast2[i * 6u + 4u] == 0.0f && out_fast2[i * 6u + 5u] == 0.0f, "2-ch zeros ch 2..5");
    }

    std::printf("[PASS] TestMicroAsrcRateTrim (out_pos=%zu, out_neg=%zu, rms=%.4f)\n",
                out_pos, out_neg, rms);
}

static void TestBitDepthQuantizerAndCodecRoundTrip() {
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(24) == 0u, "24-bit -> shift_code 0");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(22) == 1u, "22-bit -> shift_code 1");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(16) == 4u, "16-bit -> shift_code 4");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(15) == 4u, "15-bit -> shift_code 4");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(10) == 7u, "10-bit -> shift_code 7");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(8) == 7u, "8-bit -> shift_code 7");
    EXPECT_TRUE(ComputeExperimentCodecShiftCode(1) == 7u, "1-bit -> shift_code 7");

    constexpr size_t kSamples = HT306_SUBFRAME_SAMPLES * HT306_NUM_CHANNELS;
    int32_t src_pcm[kSamples];
    int32_t quant_pcm[kSamples];
    int32_t dec_pcm[kSamples];
    uint8_t pkt[HT306_MAX_PACKET_BYTES];

    constexpr double kPi = 3.14159265358979323846;
    for (size_t f = 0; f < HT306_SUBFRAME_SAMPLES; ++f) {
        for (size_t ch = 0; ch < HT306_NUM_CHANNELS; ++ch) {
            const float val = (f < 4u)
                ? 0.0f
                : 0.75f * static_cast<float>(std::sin(2.0 * kPi * (440.0 + ch * 110.0) * static_cast<double>(f) / 96000.0));
            src_pcm[f * HT306_NUM_CHANNELS + ch] = FloatToInt24Safe(val);
        }
    }

    uint32_t rng = 0xCAFEBABEu;
    for (int bits = 24; bits >= 1; --bits) {
        for (int dither_mode = 0; dither_mode <= 1; ++dither_mode) {
            const bool use_dither = (dither_mode == 1);
            QuantizePcm24Block(src_pcm, quant_pcm, kSamples, bits, use_dither, rng);

            // Silence frames (f < 4) must remain exact 0 regardless of bit depth/dither
            for (size_t i = 0; i < 4u * HT306_NUM_CHANNELS; ++i) {
                EXPECT_TRUE(quant_pcm[i] == 0, "Silence sample must stay 0 after quantization");
            }

            const uint8_t fine_sb = ComputeFineShiftBits(bits);
            const uint8_t flags = static_cast<uint8_t>(HT306_FLAG_BITDEPTH_24 | HT306_FLAG_RATE_96KHZ);
            size_t enc_len = 0;
            HT306_CodecStatus_t st = ht306_lossless_encode_frame_shifted(
                quant_pcm,
                HT306_SUBFRAME_SAMPLES,
                static_cast<uint8_t>(bits),
                flags,
                fine_sb,
                pkt,
                sizeof(pkt),
                &enc_len
            );
            EXPECT_TRUE(st == HT306_CODEC_OK && enc_len > 0 && enc_len <= HT306_MAX_PACKET_BYTES,
                        "Quantized packet must encode cleanly");

            uint8_t decoded_frames = 0;
            HT306_CodecStatus_t dec_st = ht306_lossless_decode_frame_ex(
                pkt,
                enc_len,
                dec_pcm,
                nullptr,
                HT306_SUBFRAME_SAMPLES,
                &decoded_frames
            );
            EXPECT_TRUE(dec_st == HT306_CODEC_OK && decoded_frames == HT306_SUBFRAME_SAMPLES,
                        "Quantized packet must decode cleanly");
            EXPECT_TRUE(std::memcmp(quant_pcm, dec_pcm, sizeof(quant_pcm)) == 0,
                        "Decoded PCM must match quantized 24..1 bit PCM bit-for-bit");
        }
    }

    std::printf("[PASS] TestBitDepthQuantizerAndCodecRoundTrip (24 -> 1 bit, dither ON/OFF bit-exact)\n");
}

static void TestOutputTopologyAndTimeAlignment() {
    // 1. Topology 2.0 fold-down & zeroing of C/LFE/SL/SR
    float ch20[6] = { 0.2f, -0.1f, 0.4f, 0.5f, 0.2f, -0.2f };
    ApplyOutputTopology(ch20, ht306::OutputTopology::TOPO_2_0);
    EXPECT_TRUE(ch20[2] == 0.0f && ch20[3] == 0.0f && ch20[4] == 0.0f && ch20[5] == 0.0f,
                "2.0 topology must zero C/LFE/SL/SR");
    EXPECT_TRUE(std::fabs(ch20[0] - (0.2f + 0.4f * 0.70710678f + 0.2f * 0.70710678f)) < 1e-5f,
                "2.0 topology folds C and SL cleanly into FL");

    // 2. Topology 3.1 keeps C & LFE, folds surrounds into FL/FR
    float ch31[6] = { 0.0f, 0.0f, 0.3f, 0.25f, 0.4f, 0.4f };
    ApplyOutputTopology(ch31, ht306::OutputTopology::TOPO_3_1);
    EXPECT_TRUE(std::fabs(ch31[2] - 0.3f) < 1e-6f && std::fabs(ch31[3] - 0.25f) < 1e-6f,
                "3.1 topology preserves C and LFE");
    EXPECT_TRUE(ch31[4] == 0.0f && ch31[5] == 0.0f && ch31[0] > 0.25f && ch31[1] > 0.25f,
                "3.1 topology zeroes surrounds and folds into FL/FR");

    // 3. Time-alignment OFF forces 0.0 ms regardless of speaker distances
    ht306::AudioDspSettings s;
    s.speaker_distances_m[0] = 1.0f;
    s.speaker_distances_m[1] = 4.43f;
    s.time_alignment_enabled = false;
    float d_off[6] = {};
    ComputeTimeAlignmentDelaysMs(s, d_off);
    for (int i = 0; i < 6; ++i) {
        EXPECT_TRUE(d_off[i] == 0.0f, "time_alignment_enabled=false yields 0.0 ms");
    }

    // 4. Time-alignment ON computes 343 m/s delta across active topology channels only
    s.time_alignment_enabled = true;
    s.output_topology = ht306::OutputTopology::TOPO_2_0;
    s.speaker_distances_m[4] = 8.0f; // inactive in 2.0, must not pull max_dist
    float d_on[6] = {};
    ComputeTimeAlignmentDelaysMs(s, d_on);
    EXPECT_TRUE(std::fabs(d_on[0] - 10.0f) < 0.05f && d_on[1] == 0.0f && d_on[4] == 0.0f,
                "time_alignment_enabled=true aligns active 2.0 speakers accurately");

    std::printf("[PASS] TestOutputTopologyAndTimeAlignment\n");
}

void TestAppStateLogging() {
    ht306::AppState st;
    const auto init_logs = st.GetRecentLogsSnapshot(100);
    EXPECT_TRUE(init_logs.size() == 1u && init_logs[0].seq == 1u, "Startup AppState initializes with seq=1");

    st.AddLog(ht306::LogLevel::LOG_DEBUG, "CDC", "Routine telemetry debug sample");
    st.AddLog(ht306::LogLevel::LOG_WARN, "WinUSB", "Transient timeout");
    st.AddLog(ht306::LogLevel::LOG_WARN, "WinUSB", "Transient timeout");
    st.AddLog(ht306::LogLevel::LOG_WARN, "WinUSB", "Transient timeout");

    auto logs = st.GetRecentLogsSnapshot(100);
    EXPECT_TRUE(logs.size() == 3u, "Identical consecutive warnings collapse into single entry");
    EXPECT_TRUE(logs.back().repeat_count == 3u, "Collapsed warning tracks repeat_count=3");
    EXPECT_TRUE(!st.ConsumeUrgentDiskFlush(), "LOG_WARN does not trigger urgent disk flush");

    st.AddLog(ht306::LogLevel::LOG_ERROR, "WASAPI", "Stream lost");
    EXPECT_TRUE(st.ConsumeUrgentDiskFlush(), "LOG_ERROR flags urgent disk flush");

    // Live [VU 5.1] updates dedicated strip without flooding event buffer when record_vu_in_log=false
    const size_t before_vu_len = st.GetRecentLogsSnapshot(100).size();
    st.UpdateLiveVuSerial("[VU 5.1] FL:[####..] FR:[####..]");
    EXPECT_TRUE(st.GetLiveVuSerialSnapshot() == "[VU 5.1] FL:[####..] FR:[####..]", "Live VU strip updated");
    EXPECT_TRUE(st.GetRecentLogsSnapshot(100).size() == before_vu_len, "Live VU does not pollute event log by default");

    // Opt-in recording of VU stream routes cleanly as LOG_DEBUG under CDC_VU
    st.record_vu_in_log.store(true);
    st.UpdateLiveVuSerial("[VU 5.1] FL:[######] FR:[######]");
    auto after_opt_in = st.GetRecentLogsSnapshot(100);
    EXPECT_TRUE(after_opt_in.size() == before_vu_len + 1u &&
                after_opt_in.back().level == ht306::LogLevel::LOG_DEBUG &&
                after_opt_in.back().subsystem == "CDC_VU",
                "Opt-in VU logging records LOG_DEBUG under CDC_VU");

    auto drained = st.DrainPendingDiskLogLines();
    EXPECT_TRUE(drained.size() >= 4u && st.DrainPendingDiskLogLines().empty(), "Pending disk log queue drains cleanly");

    std::printf("[PASS] TestAppStateLogging\n");
}

void TestAdaptiveUsbBudgetController() {
    AdaptiveUsbBudgetController ctrl;

    // 1. 48 kHz continuous 24-bit verbatim (~857.4 KB/s < 960 KB/s) stays locked at 24-bit (shift 0)
    for (int i = 0; i < 400; ++i) {
        ctrl.UpdateAfterEncode(48000u, 857.4f, 64u, true, 1000ULL + static_cast<uint64_t>(i));
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 0u && ctrl.wire_debt_bytes == 0.0f,
                "48 kHz continuous 24-bit verbatim stays locked at 24-bit with zero wire debt");

    // 2. 96 kHz short transient burst (20 ms = 40 blocks @ 1200 KB/s) stays in 24-bit (debt ~4.9 KB < 8 KB)
    ctrl.Reset();
    for (int i = 0; i < 200; ++i) {
        ctrl.UpdateAfterEncode(96000u, 880.0f, 64u, true);
    }
    for (int i = 0; i < 40; ++i) {
        ctrl.UpdateAfterEncode(96000u, 1200.0f, 60u, true);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 0u && ctrl.wire_debt_bytes < AdaptiveUsbBudgetController::kWireDebtStepDownBytes,
                "96 kHz 20 ms transient burst absorbed in 24-bit by VBV leaky bucket & EWMA");

    // 3. 96 kHz sustained LFE burst (1200 KB/s) steps down bit 1 in ~34 ms (75 blocks),
    //    and continuing 1120 KB/s steps down bit 2 within ~45 ms (90 blocks) after 40 ms cooldown
    ctrl.Reset();
    for (int i = 0; i < 75; ++i) {
        ctrl.UpdateAfterEncode(96000u, 1200.0f, 52u, true);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 1u,
                "96 kHz LFE burst steps down bit 1 within ~34 ms via VBV wire debt (960/8KB)");
    for (int i = 0; i < 90; ++i) {
        ctrl.UpdateAfterEncode(96000u, 1120.0f, 52u, true);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "Continuing overload steps down bit 2 within ~45 ms after 40 ms cooldown");

    // 4. Deadband (915..960 KB/s, zero debt, Q>=24, no stall) holds rock-solid with zero oscillation
    ctrl.Reset();
    ctrl.active_shift_bits = 2u; // 22-bit
    ctrl.ewma_kbs = 940.0f;
    ctrl.ewma_initialized = true;
    for (int i = 0; i < 2000; ++i) {
        EXPECT_TRUE(!ctrl.ShouldProbeStepUp(96000u, 50u, true, false),
                    "Deadband never probes step-up while EWMA is 940 KB/s");
        ctrl.UpdateAfterEncode(96000u, 945.0f, 50u, true);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "Deadband holds 22-bit steady for 1+ second without chattering");

    // 5. Predictive step-up (<915 KB/s for 1500 ms = 3000 blocks, wire_debt <= 1 KB, Q>=42, no stall)
    ctrl.Reset();
    ctrl.active_shift_bits = 2u;
    ctrl.ewma_kbs = 905.0f;
    ctrl.ewma_initialized = true;
    for (int i = 0; i < 3005; ++i) {
        ctrl.UpdateAfterEncode(96000u, 900.0f, 56u, true, 0ULL, false, 0ULL);
    }
    EXPECT_TRUE(ctrl.ShouldProbeStepUp(96000u, 56u, true, false),
                "Green zone (<915 KB/s for 1500 ms, Q>=42, no stall) triggers calm predictive probe");
    EXPECT_TRUE(!ctrl.EvaluateStepUpCandidate(96000u, 960.0f),
                "Predictive check rejects step-up when candidate > 950 KB/s");
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "Rejected step-up keeps current bit depth steady");

    for (int i = 0; i < 1520; ++i) {
        ctrl.UpdateAfterEncode(96000u, 900.0f, 58u, true);
    }
    EXPECT_TRUE(ctrl.ShouldProbeStepUp(96000u, 58u, true, false),
                "Green zone re-triggers after 750 ms backoff when EWMA < 915 KB/s");
    EXPECT_TRUE(ctrl.EvaluateStepUpCandidate(96000u, 945.0f) && ctrl.ActiveShiftBits() == 1u,
                "Predictive check accepts candidate <= 950 KB/s (22 -> 23 bit)");

    // 6. Low-bitrate floor guard (<700 / <650 KB/s) & kMaxAutoShiftBits=8 (16-bit floor)
    ctrl.Reset();
    ctrl.active_shift_bits = 4u; // 20-bit
    ctrl.ewma_kbs = 500.0f;
    ctrl.ewma_initialized = true;
    for (int i = 0; i < 100; ++i) {
        ctrl.UpdateAfterEncode(96000u, 500.0f, 8u, true, 2000ULL + static_cast<uint64_t>(i), true, 3000ULL + static_cast<uint64_t>(i));
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 4u && !ctrl.IsEmergency(8u, true, 2100ULL, true, 3100ULL),
                "Low bitrate (<650 KB/s) never drops bit depth even on transient Q<12 or TX stall");

    ctrl.Reset();
    ctrl.active_shift_bits = 8u; // 16-bit floor
    ctrl.ewma_kbs = 1200.0f;
    ctrl.ewma_initialized = true;
    ctrl.UpdateAfterEncode(96000u, 1200.0f, 4u, true, 4000ULL, true, 4000ULL);
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 8u,
                "Auto bit-depth never drops below 16-bit (kMaxAutoShiftBits = 8)");

    // 7. Emergency protection vs resume-grace, frozen 1-Hz CDC, cooldown, and deduplicated TX stall
    ctrl.Reset();
    ctrl.active_shift_bits = 0u;
    ctrl.ewma_kbs = 1000.0f;
    ctrl.ewma_initialized = true;
    ctrl.UpdateAfterEncode(96000u, 1000.0f, 4u, false, 0ULL, false, 0ULL); // resume grace: has_q=false
    EXPECT_TRUE(!ctrl.IsEmergency(4u, false, 0ULL, false, 0ULL) && ctrl.ActiveShiftBits() == 0u,
                "Resume/prefill grace (has_q=false, Q=4) keeps 24-bit purity");

    // Frozen 1-Hz [VU 5.1] reading (same queue_ts_ms=5000ULL) may step down AT MOST ONCE across 500 ms!
    for (int i = 0; i < 1000; ++i) {
        ctrl.UpdateAfterEncode(96000u, 950.0f, 10u, true, 5000ULL);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 1u,
                "Frozen 1-Hz Direct Studio Q<12 reading steps down at most once without open-loop runaway");

    // Moderate bus Q<24 with fresh timestamps obeys 120 ms (240-block @ 96k) cooldown strictly
    ctrl.UpdateAfterEncode(96000u, 950.0f, 20u, true, 6000ULL);
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "Fresh Q<24 triggers 1-bit moderate step-down (with 120 ms cooldown)");
    for (int i = 0; i < 239; ++i) {
        ctrl.UpdateAfterEncode(96000u, 950.0f, 20u, true, 6001ULL + static_cast<uint64_t>(i));
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "120 ms (240-block) cooldown holds steady right up to block 239");
    ctrl.UpdateAfterEncode(96000u, 950.0f, 20u, true, 6300ULL);
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 3u,
                "Step-down resumes cleanly once 120 ms cooldown expires and fresh Q<24 arrives");

    // Cumulative QPC TX backpressure stall acts once per tx_stall_ts_ms event
    ctrl.Reset();
    ctrl.active_shift_bits = 0u;
    ctrl.ewma_kbs = 1000.0f;
    ctrl.ewma_initialized = true;
    for (int i = 0; i < 200; ++i) {
        ctrl.UpdateAfterEncode(96000u, 1000.0f, 50u, true, 0ULL, true, 7000ULL);
    }
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 1u,
                "Single blocking TX stall event (tx_stall_ts=7000) steps down 1 bit cleanly once");

    ctrl.Reset();
    ctrl.active_shift_bits = 0u;
    ctrl.ewma_kbs = 1080.0f;
    ctrl.ewma_initialized = true;
    ctrl.UpdateAfterEncode(96000u, 1120.0f, 50u, true, 0ULL, true, 8000ULL);
    EXPECT_TRUE(ctrl.ActiveShiftBits() == 2u,
                "Severe TX stall emergency (EWMA > 1020 KB/s) steps down 2 bits quickly");

    std::printf("[PASS] TestAdaptiveUsbBudgetController\n");
}

int main() {
    TestResolveTargetSampleRate();
    TestFloatToInt32Safe();
    TestFloatToInt24Safe();
    TestDecodeInterleavedFormats();
    TestDecode8ChAndDownmix();
    TestResampler();
    TestPolyphasePerformance();
    TestEncode24BitWhiteNoiseVerbatim();
    TestHoistedDecode8ChAndDownmixLinear();
    Test24BitExactRoundTripAnd61Surround();
    TestStudioSurroundShaperAnd32TapAlias();
    TestMicroAsrcRateTrim();
    TestBitDepthQuantizerAndCodecRoundTrip();
    TestOutputTopologyAndTimeAlignment();
    TestAppStateLogging();
    TestAdaptiveUsbBudgetController();

    if (g_failures > 0) {
        std::fprintf(stderr, "FAILED: %d assertions failed\n", g_failures);
        return 1;
    }
    std::printf("ALL AUDIO_RATE_DSP TESTS PASSED\n");
    return 0;
}
