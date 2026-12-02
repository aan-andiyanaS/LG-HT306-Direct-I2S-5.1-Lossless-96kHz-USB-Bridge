#pragma once

#include <cstdint>
#include <atomic>
#include <deque>
#include <string>
#include <vector>
#include <chrono>
#include <mutex>
#include <type_traits>

namespace ht306 {

enum class RoutingPreset {
    DISCRETE_1TO1 = 0,
    STEREO_UPMIX,
    DUAL_MONO
};

enum class CapturePathMode : uint8_t {
    DISCONNECTED = 0,
    LOOPBACK = 1,
    VBCABLE_CAPTURE = 2,
    SWEEP_ONLY = 3
};

enum class SampleRatePreference : uint8_t {
    AUTO = 0,
    LOCK_96K = 1,
    LOCK_48K = 2
};

enum class OutputTopology : uint8_t {
    TOPO_2_0 = 0,
    TOPO_2_1 = 1,
    TOPO_3_1 = 2,
    TOPO_4_0 = 3,
    TOPO_4_1 = 4,
    TOPO_5_1 = 5
};

inline uint8_t OutputTopologyToMask(OutputTopology topo) {
    // Bitmask order: bit 0=FL, 1=FR, 2=C, 3=LFE, 4=SL, 5=SR
    switch (topo) {
        case OutputTopology::TOPO_2_0: return 0x03u;
        case OutputTopology::TOPO_2_1: return 0x0Bu;
        case OutputTopology::TOPO_3_1: return 0x0Fu;
        case OutputTopology::TOPO_4_0: return 0x33u;
        case OutputTopology::TOPO_4_1: return 0x3Bu;
        case OutputTopology::TOPO_5_1:
        default: return 0x3Fu;
    }
}

inline bool ChannelActiveInTopology(OutputTopology topo, int ch) {
    if (ch < 0 || ch >= 6) return false;
    return (OutputTopologyToMask(topo) & (1u << static_cast<unsigned>(ch))) != 0u;
}

inline const char* OutputTopologyToString(OutputTopology topo) {
    switch (topo) {
        case OutputTopology::TOPO_2_0: return "2.0";
        case OutputTopology::TOPO_2_1: return "2.1";
        case OutputTopology::TOPO_3_1: return "3.1";
        case OutputTopology::TOPO_4_0: return "4.0";
        case OutputTopology::TOPO_4_1: return "4.1";
        case OutputTopology::TOPO_5_1:
        default: return "5.1";
    }
}

inline bool ParseOutputTopology(const std::string& s, OutputTopology& out) {
    if (s == "2.0") { out = OutputTopology::TOPO_2_0; return true; }
    if (s == "2.1") { out = OutputTopology::TOPO_2_1; return true; }
    if (s == "3.1") { out = OutputTopology::TOPO_3_1; return true; }
    if (s == "4.0") { out = OutputTopology::TOPO_4_0; return true; }
    if (s == "4.1") { out = OutputTopology::TOPO_4_1; return true; }
    if (s == "5.1") { out = OutputTopology::TOPO_5_1; return true; }
    return false;
}

struct AudioEndpointInfo {
    std::wstring id;
    std::string name;
    bool is_default = false;
};

struct ChannelMeters {
    float peak_db = -60.0f;     // -60 dBFS to 0 dBFS
    float peak_hold_db = -60.0f;
    bool clipped = false;
};

struct StreamTelemetry {
    std::atomic<uint32_t> sample_rate{96000};
    std::atomic<uint32_t> input_sample_rate{96000};
    std::atomic<uint32_t> bit_depth{24};
    std::atomic<uint32_t> channels{6};
    std::atomic<bool> rate_clamped{false};
    std::atomic<CapturePathMode> capture_path{CapturePathMode::DISCONNECTED};
    std::atomic<float> throughput_kbs{0.0f};
    std::atomic<uint32_t> underrun_count{0};
    std::atomic<uint16_t> usb_queued_blocks{0};
    std::atomic<uint16_t> usb_ring_capacity{128};
    std::atomic<uint64_t> last_queue_update_ms{0};
    std::atomic<float> asrc_drift_ppm{0.0f};
    std::atomic<float> codec_compression_pct{100.0f};
    std::atomic<uint32_t> i2s_underrun_count{0};
};

struct HardwareInfo {
    bool detected = false;
    std::string com_port = "";
    uint16_t vid = 0x2E8A;
    uint16_t pid = 0x4306;
    uint32_t uptime_sec = 0;
    std::string last_heartbeat_text = "Waiting for RP2350...";
    bool pio_ready = false;
    bool mux_high = false;
    bool dsp_locked = false;
    uint32_t pll_freq_hz = 147430000;
    std::string fw_version = "RP2350-Direct-I2S";
};

// Zero-allocation POD DSP snapshot safe for high-frequency AudioCapture MMCSS thread reads
struct AudioDspSettings {
    bool bit_perfect_mode = false;
    bool mute_master = false;
    float master_volume_db = 0.0f;      // -60.0 dB to +6.0 dB
    bool limiter_enabled = true;
    int lip_sync_delay_ms = 24;         // 0 to 200 ms (Cinema 5.1 default)
    OutputTopology output_topology = OutputTopology::TOPO_5_1;
    bool time_alignment_enabled = false;

    // Channel trims (-12dB to +12dB) — matches Cinema 5.1 default profile
    float trims[6] = { 0.0f, 0.0f, 1.5f, 1.5f, 0.0f, 0.0f };
    bool mutes[6] = { false, false, false, false, false, false };
    bool solos[6] = { false, false, false, false, false, false };
    bool phase_inverts[6] = { false, false, false, false, false, false };

    // 6x6 routing matrix (output_ch -> input_ch, default identity 0->0, 1->1, ...)
    int routing_map[6] = { 0, 1, 2, 3, 4, 5 };
    RoutingPreset routing_preset = RoutingPreset::DISCRETE_1TO1;
    float downmix_attenuation_db = -3.0f;

    // Flexible speaker spatial distances (meters) & azimuth angles (deg) for FL, FR, C, LFE, SL, SR
    float speaker_distances_m[6] = { 2.50f, 2.50f, 2.50f, 2.50f, 2.50f, 2.50f };
    float speaker_angles_deg[6]  = { -45.0f, 45.0f, 0.0f, -25.0f, -135.0f, 135.0f };

    // Bit-depth experiment mode (usable across all profiles including Direct Studio)
    bool experiment_mode = false;
    int experiment_bit_depth = 24;      // 1..24 bit (default 24)
    bool experiment_dither = true;      // TPDF dither ON/OFF for quantization experiment
};

struct CustomSpeakerPreset {
    std::string name;
    float distances_m[6] = { 2.50f, 2.50f, 2.50f, 2.50f, 2.50f, 2.50f };
    float angles_deg[6]  = { -45.0f, 45.0f, 0.0f, -25.0f, -135.0f, 135.0f };
};

struct CustomDspProfile {
    std::string id;
    std::string name;
    bool limiter_enabled = true;
    int lip_sync_delay_ms = 0;
    float trims[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    bool mutes[6] = { false, false, false, false, false, false };
    bool solos[6] = { false, false, false, false, false, false };
    bool phase_inverts[6] = { false, false, false, false, false, false };
    RoutingPreset routing_preset = RoutingPreset::DISCRETE_1TO1;
    bool experiment_mode = false;
    int experiment_bit_depth = 24;
    bool experiment_dither = true;
};

struct AppSettings : AudioDspSettings {
    std::string active_profile = "Cinema 5.1";
    std::string active_custom_profile_id;
    std::vector<CustomSpeakerPreset> custom_speaker_presets;
    std::vector<CustomDspProfile> custom_dsp_profiles;
    std::string ui_language = "id";
};

enum class LogLevel {
    LOG_DEBUG = 0,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR
};

struct LogEntry {
    uint64_t seq = 0;
    std::string timestamp;
    std::string full_timestamp;
    LogLevel level = LogLevel::LOG_INFO;
    std::string subsystem;
    std::string message;
    uint32_t repeat_count = 1;
};

struct AppState {
    std::atomic<bool> is_streaming{false};

    // Leaf mutex protecting hw_info, meters[6], and settings across Audio/USB/UI threads.
    mutable std::mutex state_mutex;
    std::atomic<bool> hw_detected{false};
    HardwareInfo hw_info;
    StreamTelemetry telemetry;
    ChannelMeters meters[6]; // FL, FR, C, LFE, SL, SR
    AppSettings settings;

    mutable std::mutex devices_mutex;
    std::vector<AudioEndpointInfo> available_devices;
    std::atomic<int> active_device_index{0};
    std::wstring active_device_id;
    std::atomic<SampleRatePreference> sample_rate_mode{SampleRatePreference::LOCK_96K};
    std::atomic<uint32_t> capture_reinit_generation{0};

    // 5.1 Acoustic Sweep test state
    std::atomic<int> sweep_active_channel{-1}; // -1 = idle, 0..5 = FL, FR, C, LFE, SL, SR
    std::atomic<bool> sweep_running{false};
    std::atomic<bool> sweep_auto_loop{false};
    std::atomic<int> test_signal_type{1};      // 0: Chirp Sweep, 1: Pink Noise, 2: Sine 1kHz, 3: Dual-Tone, 4: Polarity Pulse
    std::atomic<float> test_level_dbfs{-20.0f};

    // Diagnostics / Log
    mutable std::mutex log_mutex;
    std::deque<LogEntry> logs;
    std::deque<std::string> pending_disk_lines;
    uint64_t next_log_seq = 1;
    std::string live_vu_serial_line;
    uint64_t live_vu_revision = 0;
    std::atomic<bool> record_vu_in_log{false};
    std::atomic<bool> disk_flush_urgent{false};
    std::atomic<uint64_t> log_revision{0};
    std::atomic<uint64_t> settings_revision{1};
    std::atomic<uint64_t> devices_revision{1};

    AppState();
    void AddLog(LogLevel level, const std::string& subsystem, const std::string& msg);
    void ClearLogs();
    void UpdateLiveVuSerial(const std::string& vu_line);
    std::string GetLiveVuSerialSnapshot(uint64_t* out_rev = nullptr) const;
    std::vector<std::string> DrainPendingDiskLogLines();
    bool ConsumeUrgentDiskFlush() { return disk_flush_urgent.exchange(false, std::memory_order_acq_rel); }
    std::string FormatLogsForExport() const;
    uint64_t GetLogRevision() const { return log_revision.load(std::memory_order_acquire); }
    uint64_t GetSettingsRevision() const { return settings_revision.load(std::memory_order_acquire); }
    uint64_t GetDevicesRevision() const { return devices_revision.load(std::memory_order_acquire); }
    std::vector<LogEntry> GetRecentLogsSnapshot(size_t max_count) const;

    // Thread-safe snapshots and updates for settings, hw_info, and meters
    AppSettings GetSettingsSnapshot() const;
    AudioDspSettings GetAudioDspSettingsSnapshot(uint64_t* out_rev = nullptr) const;
    template <typename Fn>
    void UpdateSettings(Fn&& fn) {
        std::lock_guard<std::mutex> lock(state_mutex);
        fn(settings);
        settings_revision.fetch_add(1, std::memory_order_release);
    }

    bool IsHwDetected() const { return hw_detected.load(std::memory_order_acquire); }
    HardwareInfo GetHwInfoSnapshot() const;
    template <typename Fn, typename = std::enable_if_t<std::is_invocable_v<Fn, HardwareInfo&>>>
    void UpdateHwInfo(Fn&& fn) {
        std::lock_guard<std::mutex> lock(state_mutex);
        fn(hw_info);
        hw_detected.store(hw_info.detected, std::memory_order_release);
    }

    void GetMetersSnapshot(ChannelMeters out[6]) const;
    void UpdateMetersFromPeaks(const float ch_max[6], const bool ch_clipped[6]);
    void DecayMeters();
    void ResetMeterPeaks();

    std::vector<AudioEndpointInfo> GetAvailableDevicesSnapshot() const;
    void SetAvailableDevices(
        std::vector<AudioEndpointInfo> next_devices,
        const std::wstring& preferred_id_or_empty,
        bool auto_select_ht306
    );
    bool SelectDeviceByIndex(int idx, std::string* out_name = nullptr);
    bool SelectDeviceById(const std::wstring& id);
    AudioEndpointInfo GetActiveDeviceSnapshot(int* out_index = nullptr) const;
    void RequestCaptureReinit() { capture_reinit_generation.fetch_add(1, std::memory_order_release); }
};

} // namespace ht306
