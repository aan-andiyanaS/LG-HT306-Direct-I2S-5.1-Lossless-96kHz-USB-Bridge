#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "app_state.h"
#include "audio_rate_dsp.h"
#include "usb_transport.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <atomic>
#include <vector>
#include <cstdint>
#include <string>

namespace ht306::audio {

class AudioCapture {
public:
    AudioCapture(AppState& state, usb::UsbTransport& transport);
    ~AudioCapture();

    bool Start();
    void Stop();
    bool IsRunning() const;

private:
    static DWORD WINAPI CaptureThreadProc(LPVOID param);
    void CaptureLoop();

    static AudioStreamFormat ParseWaveFormat(const WAVEFORMATEX* pwfx);

    void NormalizeChannelsTo6Ch(
        const float src8[8],
        float dst6[6],
        uint16_t in_channels,
        uint32_t channel_mask,
        float downmix_lin,
        const AudioDspSettings& settings
    ) const;

    void FlushUsbBatch(
        std::vector<uint8_t>& usb_batch,
        uint32_t& usb_batch_packets,
        uint32_t output_rate
    );

    void EmitProcessedFrames6Ch(
        const float* frames_6ch,
        size_t num_frames,
        uint32_t output_rate,
        bool is_sweep,
        bool allow_silence_gate,
        const AudioDspSettings& settings,
        uint64_t settings_rev,
        std::vector<int32_t>& pcm6ch_block,
        int& frame_in_block,
        std::vector<uint8_t>& usb_packet,
        std::vector<uint8_t>& usb_batch,
        uint32_t& usb_batch_packets,
        ULONGLONG& last_meter_update_tick
    );

    void PumpSweepIfActive(
        LARGE_INTEGER qpc_freq,
        LARGE_INTEGER& qpc_last,
        uint32_t sweep_rate,
        std::vector<int32_t>& pcm6ch_block,
        int& frame_in_block,
        std::vector<uint8_t>& usb_packet,
        std::vector<uint8_t>& usb_batch,
        uint32_t& usb_batch_packets,
        ULONGLONG& last_meter_update_tick
    );

    bool WaitStopMs(DWORD ms) const;
    void LogThrottled(LogLevel level, const std::string& key, const std::string& msg);

    float GenerateTestSample(uint32_t mix_rate, float amp);
    static float ApplySoftLimiter(float sample);

    AppState& m_state;
    usb::UsbTransport& m_transport;

    std::atomic<bool> m_running{false};
    HANDLE m_thread = NULL;
    HANDLE m_stop_event = NULL;

    uint8_t m_seq = 0;

    // Smoothed linear gain per channel (default 1.0f)
    float m_smoothed_gain[6] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };

    // Resampler & reusable DSP scratch buffers
    RateResampler6Ch m_resampler;
    bool m_resampler_asrc_enabled = false;
    double m_asrc_integrator = 0.0;
    double m_asrc_ppm = 0.0;
    ULONGLONG m_last_fb_poll_tick = 0;
    StudioSurroundShaper m_surround_shaper;
    int m_last_shaper_mode = 0;
    uint32_t m_dither_rng = 0x12345678u;
    AdaptiveUsbBudgetController m_usb_budget;
    std::vector<int32_t> m_dithered_block;
    std::vector<float> m_in_frames_6ch;
    std::vector<float> m_resampled_6ch;

    // Per-channel spatial time-alignment delay buffers (0..25 ms, aligned to farthest speaker)
    std::vector<float> m_ch_delay_buf[6];
    size_t m_ch_delay_pos[6] = { 0, 0, 0, 0, 0, 0 };
    size_t m_ch_delay_frames[6] = { 0, 0, 0, 0, 0, 0 };
    uint32_t m_ch_delay_rate = 0;

    // AV Lip-Sync circular delay buffer (0..200 ms, 6-channel)
    std::vector<float> m_lipsync_buf;
    size_t m_lipsync_pos = 0;
    size_t m_lipsync_delay_frames = 0;
    uint32_t m_lipsync_rate = 0;

    // Gain snapshot cache
    uint64_t m_cached_gain_rev = 0;
    float m_cached_target_gain[6] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    bool m_cached_any_solo = false;

    // Silence gate & status logging state
    float m_current_block_peak = 0.0f;
    uint32_t m_silent_blocks_streak = 0;
    bool m_was_in_silence_standby = true;
    ULONGLONG m_stream_resume_tick_ms = 0ULL;
    std::string m_last_status_key;

    // Test tone & acoustic sweep generator states
    int m_last_sweep_ch = -1;
    ULONGLONG m_sweep_last_advance_tick = 0;
    float m_chirp_phase = 0.0f;
    float m_chirp_t = 0.0f;
    float m_sine_phase = 0.0f;
    float m_tone2_phase = 0.0f;

    // Paul Kellet's 7-element pink noise filter states + fast LCG seed
    float m_b0 = 0.0f;
    float m_b1 = 0.0f;
    float m_b2 = 0.0f;
    float m_b3 = 0.0f;
    float m_b4 = 0.0f;
    float m_b5 = 0.0f;
    float m_b6 = 0.0f;
    uint32_t m_lcg_seed = 123456789u;
};

} // namespace ht306::audio
