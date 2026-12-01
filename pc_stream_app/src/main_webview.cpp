// ============================================================================
// LG HT306 Audio Bridge - Direct I2S 96kHz Lossless
// WebView2 Desktop Application Host & Native IPC Bridge
// ============================================================================

#include <windows.h>
#include <dbt.h>
#include <dwmapi.h>
#include <shlwapi.h>
#include <shellapi.h>
#include "WebView2.h"
#include "webview/webview.h"
#include "app_state.h"
#include "audio_capture.h"
#include "usb_transport.h"
#include "audio_endpoint_helper.h"
#include "audio_policy_manager.h"
#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cctype>
#include <tlhelp32.h>

#ifndef PBT_APMSUSPEND
#define PBT_APMSUSPEND 0x0004
#endif
#ifndef PBT_APMRESUMESUSPEND
#define PBT_APMRESUMESUSPEND 0x0007
#endif
#ifndef PBT_APMRESUMEAUTOMATIC
#define PBT_APMRESUMEAUTOMATIC 0x0012
#endif

namespace ht306 {
    using AudioCapture = audio::AudioCapture;
    using UsbTransport = usb::UsbTransport;
}

// ----------------------------------------------------------------------------
// Global Instances
// ----------------------------------------------------------------------------
ht306::AppState g_State;
ht306::UsbTransport g_UsbTransport(g_State);
ht306::AudioCapture g_AudioCapture(g_State, g_UsbTransport);
std::atomic<bool> g_Running{true};
std::atomic<bool> g_TelemetryDirty{true};
std::atomic<bool> g_FullSnapshotDirty{true};
std::atomic<HWND> g_MainHwnd{NULL};
webview::webview* g_pWebview = nullptr;
ICoreWebView2* g_pCoreWebView2 = nullptr;

enum class PolicyCmd : uint8_t {
    NONE = 0,
    SWITCH_HT306,
    RESTORE_DEFAULT,
    DEBUG_ON,
    DEBUG_OFF,
    SYNC_NAMES
};

struct PolicyAction {
    PolicyCmd cmd = PolicyCmd::NONE;
    int rate_pref = -1; // -1 = none, 0 = AUTO, 1 = LOCK_96K, 2 = LOCK_48K
    bool refresh_devices = false;
};

std::mutex g_PolicyMutex;
std::condition_variable g_PolicyCv;
std::deque<PolicyAction> g_PolicyQueue;

// Tracked auxiliary background threads (joined on exit — zero detached threads)
std::mutex g_AuxThreadMutex;
std::thread g_InstallThread;
std::atomic<bool> g_InstallInProgress{false};
std::thread g_PostBootTrimThread;
std::mutex g_PostBootTrimMutex;
std::condition_variable g_PostBootTrimCv;
std::atomic<uint32_t> g_PostBootTrimGen{0};

void EnqueuePolicyAction(PolicyCmd cmd, int rate_pref = -1, bool refresh_devices = false) {
    {
        std::lock_guard<std::mutex> lock(g_PolicyMutex);
        // Coalesce consecutive pure device-refresh requests during USB hotplug storms
        if (cmd == PolicyCmd::NONE && rate_pref < 0 && refresh_devices && !g_PolicyQueue.empty()) {
            const auto& back = g_PolicyQueue.back();
            if (back.cmd == PolicyCmd::NONE && back.rate_pref < 0 && back.refresh_devices) {
                return;
            }
        }
        g_PolicyQueue.push_back(PolicyAction{ cmd, rate_pref, refresh_devices });
    }
    g_PolicyCv.notify_one();
}

void SignalShutdown() {
    {
        std::lock_guard<std::mutex> lock(g_PolicyMutex);
        g_Running.store(false);
    }
    g_PolicyCv.notify_all();
    {
        std::lock_guard<std::mutex> lock(g_PostBootTrimMutex);
    }
    g_PostBootTrimCv.notify_all();
}

void JoinAuxThreads() {
    {
        std::lock_guard<std::mutex> lock(g_PostBootTrimMutex);
    }
    g_PostBootTrimCv.notify_all();
    std::thread trim_to_join;
    std::thread install_to_join;
    {
        std::lock_guard<std::mutex> lock(g_AuxThreadMutex);
        if (g_PostBootTrimThread.joinable()) {
            trim_to_join = std::move(g_PostBootTrimThread);
        }
        if (g_InstallThread.joinable()) {
            install_to_join = std::move(g_InstallThread);
        }
    }
    if (trim_to_join.joinable()) {
        trim_to_join.join();
    }
    if (install_to_join.joinable()) {
        install_to_join.join();
    }
}

void PolicyWorkerLoop() {
    HRESULT hrCom = CoInitializeEx(NULL, COINIT_MULTITHREADED);

    while (g_Running.load()) {
        PolicyAction action{};

        {
            std::unique_lock<std::mutex> lock(g_PolicyMutex);
            g_PolicyCv.wait(lock, []() {
                return !g_Running.load() || !g_PolicyQueue.empty();
            });
            if (!g_Running.load()) break;

            action = g_PolicyQueue.front();
            g_PolicyQueue.pop_front();
        }

        const PolicyCmd cmd = action.cmd;
        const int rate_pref = action.rate_pref;
        const bool refresh_devices = action.refresh_devices;

        if (cmd == PolicyCmd::SWITCH_HT306) {
            if (!g_State.IsHwDetected()) {
                ht306::audio::AudioPolicyManager::Instance().SetManualVisibilityOverride(true);
            }
            bool ok = ht306::audio::AudioPolicyManager::Instance().SwitchToHT306(g_State);
            ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
            if (ok) {
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "AudioPolicy",
                    "Switched Windows taskbar default audio device to LG HT306");
            }
        } else if (cmd == PolicyCmd::RESTORE_DEFAULT) {
            ht306::audio::AudioPolicyManager::Instance().SetManualVisibilityOverride(false);
            ht306::audio::AudioPolicyManager::Instance().RestorePreviousDefault(g_State);
            ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
        } else if (cmd == PolicyCmd::DEBUG_ON) {
            ht306::audio::AudioPolicyManager::Instance().SetManualVisibilityOverride(true);
            if (ht306::audio::AudioPolicyManager::Instance().SwitchToHT306(g_State)) {
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "DebugAudio",
                    "Mode Debug Aktif: LG HT306 Home Theater diaktifkan tanpa RP2350");
            }
            ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
        } else if (cmd == PolicyCmd::DEBUG_OFF) {
            ht306::audio::AudioPolicyManager::Instance().SetManualVisibilityOverride(false);
            if (!g_UsbTransport.CheckHardwarePresence()) {
                ht306::audio::AudioPolicyManager::Instance().RestorePreviousDefault(g_State);
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "DebugAudio",
                    "Mode Debug Nonaktif: LG HT306 Home Theater disembunyikan dari Taskbar");
            } else {
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "DebugAudio",
                    "Mode Debug Nonaktif (RP2350 masih terhubung)");
            }
            ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
        } else if (cmd == PolicyCmd::SYNC_NAMES) {
            bool ok = ht306::audio::AudioPolicyManager::Instance().SyncEndpointNames();
            if (ok) {
                ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
                ht306::audio::AudioPolicyManager::Instance().SwitchToHT306(g_State);
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "Driver",
                    "Nama audio taskbar berhasil diubah menjadi: LG HT306 Home Theater");
            } else {
                g_State.AddLog(ht306::LogLevel::LOG_WARN, "Driver",
                    "Gagal atau dibatalkan menyinkronkan nama taskbar.");
            }
        }

        if (rate_pref == static_cast<int>(ht306::SampleRatePreference::LOCK_48K) ||
            rate_pref == static_cast<int>(ht306::SampleRatePreference::LOCK_96K)) {
            const uint32_t target_sr = (rate_pref == static_cast<int>(ht306::SampleRatePreference::LOCK_48K))
                ? 48000u : 96000u;
            const bool was_capturing = g_AudioCapture.IsRunning();
            if (was_capturing) {
                g_AudioCapture.Stop();
            }
            ht306::audio::AudioPolicyManager::Instance().ApplySampleRateToHT306Endpoints(g_State, target_sr);
            if (was_capturing && g_Running.load()) {
                g_AudioCapture.Start();
            }
        } else if (rate_pref == static_cast<int>(ht306::SampleRatePreference::AUTO)) {
            g_State.RequestCaptureReinit();
        }

        if (refresh_devices) {
            ht306::audio::AudioPolicyManager::Instance().CheckDriverStatus();
            ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
        }

        g_TelemetryDirty.store(true);
    }

    if (SUCCEEDED(hrCom)) {
        CoUninitialize();
    }
}


// ----------------------------------------------------------------------------
// Child WebView2 Working Set Trimmer (never evict our own real-time audio process)
// ----------------------------------------------------------------------------
void TrimWorkingSetTree() {
    DWORD myPid = GetCurrentProcessId();
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);
        std::vector<DWORD> pids;
        if (Process32First(hSnap, &pe)) {
            do {
                if (pe.th32ParentProcessID == myPid) {
                    pids.push_back(pe.th32ProcessID);
                }
            } while (Process32Next(hSnap, &pe));
        }
        const size_t direct_count = pids.size();
        if (direct_count > 0 && Process32First(hSnap, &pe)) {
            do {
                for (size_t i = 0; i < direct_count; ++i) {
                    if (pe.th32ParentProcessID == pids[i]) {
                        pids.push_back(pe.th32ProcessID);
                        break;
                    }
                }
            } while (Process32Next(hSnap, &pe));
        }
        CloseHandle(hSnap);

        for (DWORD pid : pids) {
            HANDLE hProc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_INFORMATION, FALSE, pid);
            if (hProc) {
                SetProcessWorkingSetSize(hProc, (SIZE_T)-1, (SIZE_T)-1);
                CloseHandle(hProc);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Win32 Theming & Helper Functions
// ----------------------------------------------------------------------------
void EnableImmersiveDarkMode(HWND hwnd) {
    if (!hwnd) return;
    BOOL darkMode = TRUE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE (20 on Win10 2004+, 19 on earlier builds)
    if (FAILED(DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode)))) {
        DwmSetWindowAttribute(hwnd, 19 /* DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 */, &darkMode, sizeof(darkMode));
    }
}

static std::string ResolveUiHtmlPath() {
    char exePath[MAX_PATH] = { 0 };
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    PathRemoveFileSpecA(exePath);

    char candidate[MAX_PATH] = { 0 };

    // 1. In <exe_dir>\ui\index.html
    PathCombineA(candidate, exePath, "ui\\index.html");
    if (GetFileAttributesA(candidate) != INVALID_FILE_ATTRIBUTES) {
        return candidate;
    }

    // 2. In <exe_dir>\..\ui\index.html (when running from build/)
    PathCombineA(candidate, exePath, "..\\ui\\index.html");
    if (GetFileAttributesA(candidate) != INVALID_FILE_ATTRIBUTES) {
        char full[MAX_PATH] = { 0 };
        GetFullPathNameA(candidate, MAX_PATH, full, NULL);
        return full;
    }

    // 3. Current working directory: ui\index.html
    if (GetFileAttributesA("ui\\index.html") != INVALID_FILE_ATTRIBUTES) {
        char full[MAX_PATH] = { 0 };
        GetFullPathNameA("ui\\index.html", MAX_PATH, full, NULL);
        return full;
    }

    // 4. pc_stream_app\ui\index.html
    if (GetFileAttributesA("pc_stream_app\\ui\\index.html") != INVALID_FILE_ATTRIBUTES) {
        char full[MAX_PATH] = { 0 };
        GetFullPathNameA("pc_stream_app\\ui\\index.html", MAX_PATH, full, NULL);
        return full;
    }

    return "ui\\index.html";
}

static std::string PathToUrl(const std::string& path) {
    char full[MAX_PATH] = { 0 };
    GetFullPathNameA(path.c_str(), MAX_PATH, full, NULL);
    std::string s = full;
    for (char& c : s) {
        if (c == '\\') c = '/';
    }
    return "file:///" + s;
}

// ----------------------------------------------------------------------------
// JSON Unwrapping & Parsing Utilities
// ----------------------------------------------------------------------------
static std::string UnwrapJsonRpc(const std::string& input) {
    std::string s = input;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.erase(0, 1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();

    // If it's a JSON array [ ... ]
    if (s.size() >= 2 && s.front() == '[' && s.back() == ']') {
        s = s.substr(1, s.size() - 2);
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) s.erase(0, 1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    }
    // If it's a quoted string "..."
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        int n = webview::detail::json_unescape(s.c_str(), s.length(), nullptr);
        if (n > 0) {
            std::string unesc(n, '\0');
            webview::detail::json_unescape(s.c_str(), s.length(), &unesc[0]);
            s = unesc;
        }
    }
    return s;
}

static std::string EscapeJsonString(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char uc : input) {
        char c = static_cast<char>(uc);
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\b') out += "\\b";
        else if (c == '\f') out += "\\f";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (uc < 0x20u) {
            char hex[7];
            std::snprintf(hex, sizeof(hex), "\\u%04x", static_cast<unsigned int>(uc));
            out += hex;
        } else {
            out += c;
        }
    }
    return out;
}

static inline float SafeJsonFloat(float v, float fallback = 0.0f) {
    return std::isfinite(v) ? v : fallback;
}

static bool JsonGetInt(const std::string& s, const std::string& key, int& out_val) {
    std::string v = webview::detail::json_parse(s, key, 0);
    if (v.empty()) return false;
    try {
        out_val = std::stoi(v);
        return true;
    } catch (...) {
        return false;
    }
}

static bool JsonGetFloat(const std::string& s, const std::string& key, float& out_val) {
    std::string v = webview::detail::json_parse(s, key, 0);
    if (v.empty()) return false;
    try {
        float parsed = std::stof(v);
        if (!std::isfinite(parsed)) return false;
        out_val = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

static bool JsonGetBool(const std::string& s, const std::string& key, bool& out_val) {
    std::string v = webview::detail::json_parse(s, key, 0);
    if (v.empty()) return false;
    if (v == "true" || v == "1") {
        out_val = true;
        return true;
    }
    if (v == "false" || v == "0") {
        out_val = false;
        return true;
    }
    return false;
}

static int ParseChannelIndex(const std::string& ch_str) {
    if (ch_str.empty()) return -1;
    if (ch_str == "FL"  || ch_str == "fl"  || ch_str == "0") return 0;
    if (ch_str == "FR"  || ch_str == "fr"  || ch_str == "1") return 1;
    if (ch_str == "C"   || ch_str == "c"   || ch_str == "2") return 2;
    if (ch_str == "LFE" || ch_str == "lfe" || ch_str == "SW" || ch_str == "sw" || ch_str == "3") return 3;
    if (ch_str == "SL"  || ch_str == "sl"  || ch_str == "4") return 4;
    if (ch_str == "SR"  || ch_str == "sr"  || ch_str == "5") return 5;
    try {
        int idx = std::stoi(ch_str);
        if (idx >= 0 && idx < 6) return idx;
    } catch (...) {}
    return -1;
}

static bool ParseRoutingMap(const std::string& json, int map_out[6]) {
    size_t pos = json.find("\"routing_map\"");
    if (pos == std::string::npos) pos = json.find("routing_map");
    if (pos == std::string::npos) return false;

    size_t colon = json.find(':', pos);
    if (colon == std::string::npos) return false;

    size_t obj_start = json.find('{', colon);
    size_t arr_start = json.find('[', colon);

    if (arr_start != std::string::npos && (obj_start == std::string::npos || arr_start < obj_start)) {
        size_t arr_end = json.find(']', arr_start);
        if (arr_end != std::string::npos) {
            std::string sub = json.substr(arr_start + 1, arr_end - arr_start - 1);
            std::stringstream ss(sub);
            std::string item;
            int idx = 0;
            while (std::getline(ss, item, ',') && idx < 6) {
                try {
                    int val = std::stoi(item);
                    if (val < 0 || val >= 6) return false;
                    map_out[idx++] = val;
                } catch (...) {
                    return false;
                }
            }
            return (idx == 6);
        }
    } else if (obj_start != std::string::npos) {
        size_t obj_end = json.find('}', obj_start);
        if (obj_end != std::string::npos) {
            std::string sub = json.substr(obj_start, obj_end - obj_start + 1);
            int matched = 0;
            for (int i = 0; i < 6; ++i) {
                std::string k1 = "\"" + std::to_string(i) + "\"";
                size_t kp = sub.find(k1);
                if (kp == std::string::npos) {
                    kp = sub.find(std::to_string(i) + ":");
                }
                if (kp != std::string::npos) {
                    size_t c = sub.find(':', kp);
                    if (c != std::string::npos) {
                        size_t sep = sub.find_first_of(",}", c);
                        size_t val_start = sub.find_first_of("012345", c);
                        if (val_start != std::string::npos && val_start < sub.size() &&
                            (sep == std::string::npos || val_start < sep)) {
                            map_out[i] = sub[val_start] - '0';
                            matched++;
                        }
                    }
                }
            }
            return matched > 0;
        }
    }
    return false;
}

static bool ParseFloatArray6(const std::string& json, const char* key, float out[6]) {
    size_t pos = json.find(std::string("\"") + key + "\"");
    if (pos == std::string::npos) return false;
    size_t arr_start = json.find('[', pos);
    size_t arr_end = (arr_start != std::string::npos) ? json.find(']', arr_start) : std::string::npos;
    if (arr_start == std::string::npos || arr_end == std::string::npos) return false;
    std::stringstream ss(json.substr(arr_start + 1, arr_end - arr_start - 1));
    std::string item;
    int idx = 0;
    while (std::getline(ss, item, ',') && idx < 6) {
        try {
            float v = std::stof(item);
            if (std::isfinite(v)) out[idx] = v;
            idx++;
        } catch (...) {
            return false;
        }
    }
    return idx == 6;
}

static bool ParseBoolArray6(const std::string& json, const char* key, bool out[6]) {
    size_t pos = json.find(std::string("\"") + key + "\"");
    if (pos == std::string::npos) return false;
    size_t arr_start = json.find('[', pos);
    size_t arr_end = (arr_start != std::string::npos) ? json.find(']', arr_start) : std::string::npos;
    if (arr_start == std::string::npos || arr_end == std::string::npos) return false;
    std::stringstream ss(json.substr(arr_start + 1, arr_end - arr_start - 1));
    std::string item;
    int idx = 0;
    while (std::getline(ss, item, ',') && idx < 6) {
        if (item.find("true") != std::string::npos || item.find('1') != std::string::npos) {
            out[idx++] = true;
        } else if (item.find("false") != std::string::npos || item.find('0') != std::string::npos) {
            out[idx++] = false;
        } else {
            return false;
        }
    }
    return idx == 6;
}

static std::string SanitizePresetName(std::string s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    s = s.substr(a, b - a + 1);
    if (s.size() > 24) s.resize(24);
    return s;
}

static void ParseCustomSpeakerPresets(const std::string& json, std::vector<ht306::CustomSpeakerPreset>& out) {
    out.clear();
    size_t key_pos = json.find("\"custom_speaker_presets\"");
    if (key_pos == std::string::npos) return;
    size_t arr_start = json.find('[', key_pos);
    if (arr_start == std::string::npos) return;

    size_t pos = arr_start + 1;
    int depth = 1;
    size_t obj_start = std::string::npos;
    while (pos < json.size() && depth > 0 && out.size() < 8) {
        char ch = json[pos];
        if (ch == '"') {
            pos++;
            while (pos < json.size()) {
                if (json[pos] == '\\' && pos + 1 < json.size()) { pos += 2; continue; }
                if (json[pos] == '"') break;
                pos++;
            }
        } else if (ch == '[') {
            depth++;
        } else if (ch == ']') {
            depth--;
            if (depth == 0) break;
        } else if (ch == '{' && depth == 1) {
            obj_start = pos;
        } else if (ch == '}' && depth == 1 && obj_start != std::string::npos) {
            std::string obj = json.substr(obj_start, pos - obj_start + 1);
            std::string pname = SanitizePresetName(webview::detail::json_parse(obj, "name", 0));
            if (!pname.empty()) {
                ht306::CustomSpeakerPreset p;
                p.name = pname;
                if (ParseFloatArray6(obj, "distances_m", p.distances_m)) {
                    for (int i = 0; i < 6; ++i) p.distances_m[i] = (std::clamp)(p.distances_m[i], 0.50f, 8.00f);
                }
                if (ParseFloatArray6(obj, "angles_deg", p.angles_deg)) {
                    for (int i = 0; i < 6; ++i) p.angles_deg[i] = (std::clamp)(p.angles_deg[i], -180.0f, 180.0f);
                }
                out.push_back(std::move(p));
            }
            obj_start = std::string::npos;
        }
        pos++;
    }
}

static void WriteCustomSpeakerPresetsJson(std::ostream& os, const std::vector<ht306::CustomSpeakerPreset>& presets) {
    os << "[";
    for (size_t k = 0; k < presets.size() && k < 8; ++k) {
        const auto& p = presets[k];
        if (k > 0) os << ",";
        os << "{\"name\":\"" << EscapeJsonString(p.name) << "\",\"distances_m\":[";
        for (int i = 0; i < 6; ++i) os << SafeJsonFloat((std::clamp)(p.distances_m[i], 0.50f, 8.00f), 2.50f) << (i < 5 ? "," : "");
        os << "],\"angles_deg\":[";
        for (int i = 0; i < 6; ++i) os << SafeJsonFloat((std::clamp)(p.angles_deg[i], -180.0f, 180.0f), 0.0f) << (i < 5 ? "," : "");
        os << "]}";
    }
    os << "]";
}

static void ParseCustomDspProfiles(const std::string& json, std::vector<ht306::CustomDspProfile>& out) {
    out.clear();
    size_t key_pos = json.find("\"custom_dsp_profiles\"");
    if (key_pos == std::string::npos) return;
    size_t arr_start = json.find('[', key_pos);
    if (arr_start == std::string::npos) return;

    size_t pos = arr_start + 1;
    int depth = 1;
    size_t obj_start = std::string::npos;
    while (pos < json.size() && depth > 0 && out.size() < 12) {
        char ch = json[pos];
        if (ch == '"') {
            pos++;
            while (pos < json.size()) {
                if (json[pos] == '\\' && pos + 1 < json.size()) { pos += 2; continue; }
                if (json[pos] == '"') break;
                pos++;
            }
        } else if (ch == '[') {
            depth++;
        } else if (ch == ']') {
            depth--;
            if (depth == 0) break;
        } else if (ch == '{' && depth == 1) {
            obj_start = pos;
        } else if (ch == '}' && depth == 1 && obj_start != std::string::npos) {
            std::string obj = json.substr(obj_start, pos - obj_start + 1);
            std::string pname = SanitizePresetName(webview::detail::json_parse(obj, "name", 0));
            if (!pname.empty()) {
                ht306::CustomDspProfile p;
                p.name = pname;
                p.id = webview::detail::json_parse(obj, "id", 0);
                if (p.id.empty()) p.id = "cust_" + std::to_string(out.size() + 1);
                JsonGetBool(obj, "limiter_enabled", p.limiter_enabled);
                if (JsonGetInt(obj, "lip_sync_delay_ms", p.lip_sync_delay_ms)) {
                    p.lip_sync_delay_ms = (std::clamp)(p.lip_sync_delay_ms, 0, 200);
                }
                if (ParseFloatArray6(obj, "trims_db", p.trims)) {
                    for (int i = 0; i < 6; ++i) p.trims[i] = (std::clamp)(p.trims[i], -12.0f, 12.0f);
                }
                ParseBoolArray6(obj, "mutes", p.mutes);
                ParseBoolArray6(obj, "solos", p.solos);
                ParseBoolArray6(obj, "phase_inverts", p.phase_inverts);
                int rp = 0;
                if (JsonGetInt(obj, "routing_preset", rp)) {
                    if (rp == static_cast<int>(ht306::RoutingPreset::STEREO_UPMIX)) p.routing_preset = ht306::RoutingPreset::STEREO_UPMIX;
                    else if (rp == static_cast<int>(ht306::RoutingPreset::DUAL_MONO)) p.routing_preset = ht306::RoutingPreset::DUAL_MONO;
                    else p.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                }
                JsonGetBool(obj, "experiment_mode", p.experiment_mode);
                if (JsonGetInt(obj, "experiment_bit_depth", p.experiment_bit_depth)) {
                    p.experiment_bit_depth = (std::clamp)(p.experiment_bit_depth, 1, 24);
                }
                JsonGetBool(obj, "experiment_dither", p.experiment_dither);
                out.push_back(std::move(p));
            }
            obj_start = std::string::npos;
        }
        pos++;
    }
}

static void WriteCustomDspProfilesJson(std::ostream& os, const std::vector<ht306::CustomDspProfile>& profiles) {
    os << "[";
    for (size_t k = 0; k < profiles.size() && k < 12; ++k) {
        const auto& p = profiles[k];
        if (k > 0) os << ",";
        os << "{\"id\":\"" << EscapeJsonString(p.id) << "\","
           << "\"name\":\"" << EscapeJsonString(p.name) << "\","
           << "\"limiter_enabled\":" << (p.limiter_enabled ? "true" : "false") << ","
           << "\"lip_sync_delay_ms\":" << (std::clamp)(p.lip_sync_delay_ms, 0, 200) << ","
           << "\"routing_preset\":" << static_cast<int>(p.routing_preset) << ","
           << "\"experiment_mode\":" << (p.experiment_mode ? "true" : "false") << ","
           << "\"experiment_bit_depth\":" << (std::clamp)(p.experiment_bit_depth, 1, 24) << ","
           << "\"experiment_dither\":" << (p.experiment_dither ? "true" : "false") << ","
           << "\"trims_db\":[";
        for (int i = 0; i < 6; ++i) os << SafeJsonFloat(p.trims[i], 0.0f) << (i < 5 ? "," : "");
        os << "],\"mutes\":[";
        for (int i = 0; i < 6; ++i) os << (p.mutes[i] ? "true" : "false") << (i < 5 ? "," : "");
        os << "],\"solos\":[";
        for (int i = 0; i < 6; ++i) os << (p.solos[i] ? "true" : "false") << (i < 5 ? "," : "");
        os << "],\"phase_inverts\":[";
        for (int i = 0; i < 6; ++i) os << (p.phase_inverts[i] ? "true" : "false") << (i < 5 ? "," : "");
        os << "]}";
    }
    os << "]";
}

static std::string GetConfigFilePath(bool create_dir) {
    char appdata[MAX_PATH] = { 0 };
    DWORD n = GetEnvironmentVariableA("APPDATA", appdata, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return "";
    }
    std::string dir = std::string(appdata) + "\\HT306Bridge";
    if (create_dir) {
        CreateDirectoryA(dir.c_str(), NULL);
    }
    return dir + "\\config.json";
}

static std::string GetLogsDirPath(bool create_dir) {
    std::string cfg = GetConfigFilePath(create_dir);
    if (cfg.empty()) return {};
    size_t pos = cfg.find_last_of("\\/");
    std::string base = (pos != std::string::npos) ? cfg.substr(0, pos) : cfg;
    std::string dir = base + "\\logs";
    if (create_dir) {
        CreateDirectoryA(dir.c_str(), NULL);
    }
    return dir;
}

static void PruneOldLogFiles(const std::string& logs_dir, size_t max_keep) {
    if (logs_dir.empty()) return;
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA((logs_dir + "\\ht306-*.log").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;
    std::vector<std::string> files;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            files.emplace_back(fd.cFileName);
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
    if (files.size() <= max_keep) return;
    std::sort(files.begin(), files.end());
    size_t remove_count = files.size() - max_keep;
    for (size_t i = 0; i < remove_count; ++i) {
        DeleteFileA((logs_dir + "\\" + files[i]).c_str());
    }
}

static std::mutex g_DiskLogMutex;
static ULONGLONG g_LastDiskFlushMs = 0;

static void FlushDiskLogs(bool force) {
    const ULONGLONG now_ms = GetTickCount64();
    const bool urgent = g_State.ConsumeUrgentDiskFlush();
    if (!force && !urgent && g_LastDiskFlushMs != 0 && (now_ms - g_LastDiskFlushMs < 2000ULL)) {
        return;
    }
    std::vector<std::string> batch = g_State.DrainPendingDiskLogLines();
    if (batch.empty()) {
        if (force || g_LastDiskFlushMs == 0) g_LastDiskFlushMs = now_ms;
        return;
    }
    std::lock_guard<std::mutex> lock(g_DiskLogMutex);
    g_LastDiskFlushMs = now_ms;
    std::string logs_dir = GetLogsDirPath(true);
    if (logs_dir.empty()) return;

    std::time_t now_t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &now_t);
    char date_buf[16];
    std::snprintf(date_buf, sizeof(date_buf), "%04d%02d%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    std::string active_path = logs_dir + "\\ht306-" + date_buf + ".log";

    constexpr ULONGLONG kMaxLogBytes = 5ULL * 1024ULL * 1024ULL;
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExA(active_path.c_str(), GetFileExInfoStandard, &fad)) {
        ULONGLONG fsz = (static_cast<ULONGLONG>(fad.nFileSizeHigh) << 32) | static_cast<ULONGLONG>(fad.nFileSizeLow);
        if (fsz >= kMaxLogBytes) {
            char rot_buf[40];
            std::snprintf(rot_buf, sizeof(rot_buf), "\\ht306-%04d%02d%02d-%02d%02d%02d.log",
                          tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
            MoveFileExA(active_path.c_str(), (logs_dir + rot_buf).c_str(), MOVEFILE_REPLACE_EXISTING);
            PruneOldLogFiles(logs_dir, 7u);
        }
    }

    std::ofstream f(active_path, std::ios::binary | std::ios::app);
    if (f.is_open()) {
        for (const auto& line : batch) {
            f << line << "\n";
        }
        f.flush();
    }
    PruneOldLogFiles(logs_dir, 7u);
}

static std::string ExportLogsSnapshotFile() {
    FlushDiskLogs(true);
    std::string logs_dir = GetLogsDirPath(true);
    if (logs_dir.empty()) return {};
    std::time_t now_t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &now_t);
    char name_buf[48];
    std::snprintf(name_buf, sizeof(name_buf), "\\ht306-export-%04d%02d%02d-%02d%02d%02d.log",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    std::string export_path = logs_dir + name_buf;
    std::string dump = g_State.FormatLogsForExport();
    std::ofstream f(export_path, std::ios::binary | std::ios::trunc);
    if (!f.is_open()) return {};
    f << "# HT306 Digital DDC Diagnostic Export\n";
    f << dump;
    f.flush();
    return f.good() ? export_path : std::string{};
}

static void LogStartupSnapshot() {
    const ht306::AppSettings s = g_State.GetSettingsSnapshot();
    const auto drv = ht306::audio::AudioPolicyManager::Instance().GetCachedDriverStatus();
    const auto sr = g_State.sample_rate_mode.load();
    const char* sr_lbl = (sr == ht306::SampleRatePreference::LOCK_48K) ? "48kHz Lock" : "96kHz Lock";
    std::ostringstream os;
    os << "Startup env: Target=RP2350-Direct-I2S | Profile=" << s.active_profile
       << " (" << ht306::OutputTopologyToString(s.output_topology) << ", " << sr_lbl << ")"
       << " | Driver=" << (drv.installed ? (drv.endpoint_name.empty() ? "VB-CABLE" : drv.endpoint_name) : "Fallback-Loopback")
       << " | Logs=%APPDATA%\\HT306Bridge\\logs";
    g_State.AddLog(ht306::LogLevel::LOG_INFO, "Startup", os.str());
}

static std::string WideIdToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &out[0], needed, nullptr, nullptr);
    if (written <= 0) return {};
    return out;
}

static std::wstring Utf8ToWideId(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    int written = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], needed);
    if (written <= 0) return {};
    return out;
}

static bool SaveConfigToDisk() {
    std::string path = GetConfigFilePath(true);
    if (path.empty()) return false;
    const ht306::AppSettings s = g_State.GetSettingsSnapshot();
    const ht306::AudioEndpointInfo active_dev = g_State.GetActiveDeviceSnapshot();
    const auto sr_enum = g_State.sample_rate_mode.load();
    const char* sr_str = (sr_enum == ht306::SampleRatePreference::LOCK_48K) ? "48k"
                       : (sr_enum == ht306::SampleRatePreference::AUTO) ? "auto"
                       : "96k";

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f.is_open()) return false;
    f << std::fixed << std::setprecision(2);
    f << "{\n"
      << "  \"mode\": \"" << (s.bit_perfect_mode ? "bitperfect" : "desktop") << "\",\n"
      << "  \"profile\": \"" << EscapeJsonString(s.active_profile) << "\",\n"
      << "  \"active_custom_profile_id\": \"" << EscapeJsonString(s.active_custom_profile_id) << "\",\n"
      << "  \"ui_language\": \"" << EscapeJsonString(s.ui_language) << "\",\n"
      << "  \"output_topology\": \"" << ht306::OutputTopologyToString(s.output_topology) << "\",\n"
      << "  \"time_alignment_enabled\": " << (s.time_alignment_enabled ? "true" : "false") << ",\n"
      << "  \"active_device_id\": \"" << EscapeJsonString(WideIdToUtf8(active_dev.id)) << "\",\n"
      << "  \"master_volume_db\": " << SafeJsonFloat(s.master_volume_db, 0.0f) << ",\n"
      << "  \"mute_master\": " << (s.mute_master ? "true" : "false") << ",\n"
      << "  \"sample_rate_mode\": \"" << sr_str << "\",\n"
      << "  \"limiter_enabled\": " << (s.limiter_enabled ? "true" : "false") << ",\n"
      << "  \"lip_sync_delay_ms\": " << (std::clamp)(s.lip_sync_delay_ms, 0, 200) << ",\n"
      << "  \"routing_preset\": " << static_cast<int>(s.routing_preset) << ",\n"
      << "  \"experiment_mode\": " << (s.experiment_mode ? "true" : "false") << ",\n"
      << "  \"experiment_bit_depth\": " << (std::clamp)(s.experiment_bit_depth, 1, 24) << ",\n"
      << "  \"experiment_dither\": " << (s.experiment_dither ? "true" : "false") << ",\n"
      << "  \"trims_db\": [";
    for (int i = 0; i < 6; ++i) f << SafeJsonFloat(s.trims[i], 0.0f) << (i < 5 ? ", " : "");
    f << "],\n  \"mutes\": [";
    for (int i = 0; i < 6; ++i) f << (s.mutes[i] ? "true" : "false") << (i < 5 ? ", " : "");
    f << "],\n  \"solos\": [";
    for (int i = 0; i < 6; ++i) f << (s.solos[i] ? "true" : "false") << (i < 5 ? ", " : "");
    f << "],\n  \"phase_inverts\": [";
    for (int i = 0; i < 6; ++i) f << (s.phase_inverts[i] ? "true" : "false") << (i < 5 ? ", " : "");
    f << "],\n  \"routing_map\": [";
    for (int i = 0; i < 6; ++i) f << (std::clamp)(s.routing_map[i], 0, 5) << (i < 5 ? ", " : "");
    f << "],\n  \"speaker_distances_m\": [";
    for (int i = 0; i < 6; ++i) f << SafeJsonFloat((std::clamp)(s.speaker_distances_m[i], 0.50f, 8.00f), 2.50f) << (i < 5 ? ", " : "");
    f << "],\n  \"speaker_angles_deg\": [";
    for (int i = 0; i < 6; ++i) f << SafeJsonFloat((std::clamp)(s.speaker_angles_deg[i], -180.0f, 180.0f), 0.0f) << (i < 5 ? ", " : "");
    f << "],\n  \"custom_speaker_presets\": ";
    WriteCustomSpeakerPresetsJson(f, s.custom_speaker_presets);
    f << ",\n  \"custom_dsp_profiles\": ";
    WriteCustomDspProfilesJson(f, s.custom_dsp_profiles);
    f << "\n}\n";
    return f.good();
}

static void LoadConfigFromDisk() {
    std::string path = GetConfigFilePath(false);
    if (path.empty()) return;
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return;
    std::ostringstream buf;
    buf << f.rdbuf();
    const std::string json = buf.str();
    if (json.empty()) return;

    ht306::AppSettings loaded;
    std::string mode = webview::detail::json_parse(json, "mode", 0);
    if (!mode.empty()) loaded.bit_perfect_mode = (mode == "bitperfect");
    std::string prof = webview::detail::json_parse(json, "profile", 0);
    if (!prof.empty()) loaded.active_profile = prof;
    std::string cust_id = webview::detail::json_parse(json, "active_custom_profile_id", 0);
    if (!cust_id.empty()) loaded.active_custom_profile_id = cust_id;
    std::string ui_lang = webview::detail::json_parse(json, "ui_language", 0);
    if (ui_lang == "id" || ui_lang == "en" || ui_lang == "ja") loaded.ui_language = ui_lang;
    std::string topo_str = webview::detail::json_parse(json, "output_topology", 0);
    if (!topo_str.empty()) {
        ht306::OutputTopology parsed_topo = ht306::OutputTopology::TOPO_5_1;
        if (ht306::ParseOutputTopology(topo_str, parsed_topo)) loaded.output_topology = parsed_topo;
    }
    JsonGetBool(json, "time_alignment_enabled", loaded.time_alignment_enabled);
    float mv = 0.0f;
    if (JsonGetFloat(json, "master_volume_db", mv)) loaded.master_volume_db = (std::clamp)(mv, -60.0f, 6.0f);
    JsonGetBool(json, "mute_master", loaded.mute_master);
    JsonGetBool(json, "limiter_enabled", loaded.limiter_enabled);
    int delay = 0;
    if (JsonGetInt(json, "lip_sync_delay_ms", delay)) loaded.lip_sync_delay_ms = (std::clamp)(delay, 0, 200);
    JsonGetBool(json, "experiment_mode", loaded.experiment_mode);
    int exp_bits = 24;
    if (JsonGetInt(json, "experiment_bit_depth", exp_bits)) loaded.experiment_bit_depth = (std::clamp)(exp_bits, 1, 24);
    JsonGetBool(json, "experiment_dither", loaded.experiment_dither);
    if (loaded.bit_perfect_mode) {
        loaded.experiment_mode = false;
    }
    int preset_int = 0;
    if (JsonGetInt(json, "routing_preset", preset_int)) {
        if (preset_int == static_cast<int>(ht306::RoutingPreset::STEREO_UPMIX)) loaded.routing_preset = ht306::RoutingPreset::STEREO_UPMIX;
        else if (preset_int == static_cast<int>(ht306::RoutingPreset::DUAL_MONO) || preset_int == 3) loaded.routing_preset = ht306::RoutingPreset::DUAL_MONO;
        else loaded.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
    }
    ParseFloatArray6(json, "trims_db", loaded.trims);
    for (int i = 0; i < 6; ++i) loaded.trims[i] = (std::clamp)(loaded.trims[i], -12.0f, 12.0f);
    ParseBoolArray6(json, "mutes", loaded.mutes);
    ParseBoolArray6(json, "solos", loaded.solos);
    ParseBoolArray6(json, "phase_inverts", loaded.phase_inverts);
    ParseRoutingMap(json, loaded.routing_map);
    if (ParseFloatArray6(json, "speaker_distances_m", loaded.speaker_distances_m)) {
        for (int i = 0; i < 6; ++i) loaded.speaker_distances_m[i] = (std::clamp)(loaded.speaker_distances_m[i], 0.50f, 8.00f);
    }
    if (ParseFloatArray6(json, "speaker_angles_deg", loaded.speaker_angles_deg)) {
        for (int i = 0; i < 6; ++i) loaded.speaker_angles_deg[i] = (std::clamp)(loaded.speaker_angles_deg[i], -180.0f, 180.0f);
    }
    ParseCustomSpeakerPresets(json, loaded.custom_speaker_presets);
    ParseCustomDspProfiles(json, loaded.custom_dsp_profiles);

    g_State.UpdateSettings([&](ht306::AppSettings& s) {
        s = loaded;
    });

    std::string sr = webview::detail::json_parse(json, "sample_rate_mode", 0);
    if (sr == "48k") {
        g_State.sample_rate_mode.store(ht306::SampleRatePreference::LOCK_48K);
    } else if (sr == "auto") {
        g_State.sample_rate_mode.store(ht306::SampleRatePreference::AUTO);
    } else if (sr == "96k") {
        g_State.sample_rate_mode.store(ht306::SampleRatePreference::LOCK_96K);
    }
    std::string saved_dev_id = webview::detail::json_parse(json, "active_device_id", 0);
    if (!saved_dev_id.empty()) {
        std::wstring wide_dev_id = Utf8ToWideId(saved_dev_id);
        if (!wide_dev_id.empty()) {
            g_State.SelectDeviceById(wide_dev_id);
        }
    }
    g_State.AddLog(ht306::LogLevel::LOG_INFO, "Config", "Loaded saved settings from config.json");
}


// ----------------------------------------------------------------------------
// IPC Command Handler
// ----------------------------------------------------------------------------
void HandleNativeCommand(const std::string& raw_json_str) {
    std::string json = UnwrapJsonRpc(raw_json_str);
    std::string action = webview::detail::json_parse(json, "action", 0);
    if (action.empty()) {
        action = webview::detail::json_parse(json, "cmd", 0);
    }

    if (action == "tab_switched") {
        return;
    }

    if (action == "toggle_stream") {
        bool next_stream = !g_State.is_streaming.load();
        std::string str_val = webview::detail::json_parse(json, "streaming", 0);
        if (str_val == "true" || str_val == "1") {
            next_stream = true;
        } else if (str_val == "false" || str_val == "0") {
            next_stream = false;
        }

        if (next_stream) {
            g_AudioCapture.Start();
            g_State.is_streaming.store(true);
            uint32_t cur_sr = g_State.telemetry.sample_rate.load();
            if (cur_sr == 0) {
                cur_sr = (g_State.sample_rate_mode.load() == ht306::SampleRatePreference::LOCK_48K) ? 48000u : 96000u;
            }
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Stream",
                "Audio stream started (" + std::to_string(cur_sr / 1000) + "kHz 5.1)");
        } else {
            g_AudioCapture.Stop();
            g_State.is_streaming.store(false);
            g_State.telemetry.throughput_kbs.store(0.0f);
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Stream", "Audio stream stopped");
        }
    }
    else if (action == "set_volume" || action == "set_master_volume") {
        float vol = 0.0f;
        bool has_vol = (JsonGetFloat(json, "volume_db", vol) || JsonGetFloat(json, "volume", vol) || JsonGetFloat(json, "val", vol));
        if (has_vol) {
            if (vol < -60.0f) vol = -60.0f;
            if (vol > 6.0f) vol = 6.0f;
        }
        bool muted = false;
        bool has_muted = JsonGetBool(json, "muted", muted);
        if (has_vol || has_muted) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                if (has_vol) s.master_volume_db = vol;
                if (has_muted) s.mute_master = muted;
            });
        }
    }
    else if (action == "set_trim" || action == "set_gain") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        std::string ch_str = webview::detail::json_parse(json, "channel", 0);
        int ch_idx = ParseChannelIndex(ch_str);
        float gain = 0.0f;
        bool has_gain = false;
        if (ch_idx >= 0 && ch_idx < 6) {
            if (JsonGetFloat(json, "gain_db", gain) || JsonGetFloat(json, "trim_db", gain) || JsonGetFloat(json, "val", gain)) {
                if (gain < -12.0f) gain = -12.0f;
                if (gain > 12.0f) gain = 12.0f;
                has_gain = true;
            }
        }
        bool reset_val = false;
        bool do_reset = (JsonGetBool(json, "reset", reset_val) && reset_val);
        if (has_gain || do_reset) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                if (has_gain) s.trims[ch_idx] = gain;
                if (do_reset) {
                    for (int i = 0; i < 6; ++i) s.trims[i] = 0.0f;
                }
            });
        }
    }
    else if (action == "set_mute" || action == "set_mutes") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        std::string ch_str = webview::detail::json_parse(json, "channel", 0);
        int ch_idx = ParseChannelIndex(ch_str);
        bool muted_val = false;
        if (ch_idx >= 0 && ch_idx < 6 && JsonGetBool(json, "muted", muted_val)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.mutes[ch_idx] = muted_val;
            });
        }
    }
    else if (action == "set_solo") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        std::string ch_str = webview::detail::json_parse(json, "channel", 0);
        int ch_idx = ParseChannelIndex(ch_str);
        bool solo_val = false;
        if (ch_idx >= 0 && ch_idx < 6 && JsonGetBool(json, "solo", solo_val)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.solos[ch_idx] = solo_val;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Mixer", "Channel " + std::to_string(ch_idx) + (solo_val ? " solo enabled" : " solo disabled"));
        }
    }
    else if (action == "set_phase") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        std::string ch_str = webview::detail::json_parse(json, "channel", 0);
        int ch_idx = ParseChannelIndex(ch_str);
        bool invert_val = false;
        if (ch_idx >= 0 && ch_idx < 6 && JsonGetBool(json, "invert", invert_val)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.phase_inverts[ch_idx] = invert_val;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Mixer", "Channel " + std::to_string(ch_idx) + (invert_val ? " phase inverted (180 deg)" : " phase normal (0 deg)"));
        }
    }
    else if (action == "set_mode") {
        std::string mode = webview::detail::json_parse(json, "mode", 0);
        bool bitperfect = (mode == "bitperfect");
        bool bp_field = false;
        if (JsonGetBool(json, "bit_perfect_mode", bp_field)) {
            bitperfect = bp_field;
        }
        bool exp_disabled = false;
        g_State.UpdateSettings([&](ht306::AppSettings& s) {
            s.bit_perfect_mode = bitperfect;
            if (bitperfect && s.experiment_mode) {
                s.experiment_mode = false;
                exp_disabled = true;
            }
        });
        if (bitperfect) {
            g_State.telemetry.bit_depth.store(24u);
        }
        if (exp_disabled) {
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Experiment", "Bit-Depth Experiment disabled automatically (Bit-Perfect mode active)");
        }
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "DSP", bitperfect ? "Switched to Bit-Perfect Pass-thru mode" : "Switched to Desktop OS-Linked mode");
    }
    else if (action == "set_experiment" || action == "set_experiment_bit_depth") {
        bool next_mode = false;
        bool has_mode = JsonGetBool(json, "experiment_mode", next_mode) || JsonGetBool(json, "enabled", next_mode);
        int next_bits = 24;
        bool has_bits = JsonGetInt(json, "experiment_bit_depth", next_bits) ||
                        JsonGetInt(json, "bit_depth", next_bits) ||
                        JsonGetInt(json, "bits", next_bits);
        bool next_dither = true;
        bool has_dither = JsonGetBool(json, "experiment_dither", next_dither) || JsonGetBool(json, "dither", next_dither);

        bool rejected_bitperfect = false;
        bool active_after = false;
        int bits_after = 24;
        bool dither_after = true;
        g_State.UpdateSettings([&](ht306::AppSettings& s) {
            if (has_bits) {
                s.experiment_bit_depth = (std::clamp)(next_bits, 1, 24);
            }
            if (has_dither) {
                s.experiment_dither = next_dither;
            }
            if (has_mode) {
                if (next_mode && s.bit_perfect_mode) {
                    s.experiment_mode = false;
                    rejected_bitperfect = true;
                } else {
                    s.experiment_mode = next_mode;
                }
            }
            active_after = s.experiment_mode;
            bits_after = s.experiment_bit_depth;
            dither_after = s.experiment_dither;
        });

        if (rejected_bitperfect) {
            g_State.AddLog(ht306::LogLevel::LOG_WARN, "Experiment",
                "Mode Experiment tidak dapat diaktifkan saat profil Bit-Perfect sedang aktif.");
        } else {
            if (active_after) {
                g_State.telemetry.bit_depth.store(static_cast<uint32_t>(bits_after));
            } else {
                g_State.telemetry.bit_depth.store(24u);
            }
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Experiment",
                std::string("Bit-Depth Experiment ") + (active_after ? "ON" : "OFF") +
                " | Target: " + std::to_string(bits_after) + "-bit | TPDF Dither: " +
                (dither_after ? "ON" : "OFF"));
        }
    }
    else if (action == "test_sweep" || action == "sweep_test") {
        std::string sw_action = webview::detail::json_parse(json, "sweep_action", 0);
        if (sw_action.empty()) sw_action = webview::detail::json_parse(json, "sub_action", 0);
        if (sw_action.empty()) sw_action = webview::detail::json_parse(json, "cmd", 0);
        if (sw_action.empty()) sw_action = webview::detail::json_parse(json, "action", 0);
        if (sw_action == "test_sweep" || sw_action == "sweep_test") sw_action = "start";

        std::string ch_str = webview::detail::json_parse(json, "channel", 0);
        int ch_idx = ParseChannelIndex(ch_str);
        float lvl = g_State.test_level_dbfs.load();
        if (JsonGetFloat(json, "level_db", lvl)) {
            lvl = (std::clamp)(lvl, -60.0f, 0.0f);
        }

        int sig_type = 1;
        if (JsonGetInt(json, "signal_type", sig_type)) {
            g_State.test_signal_type.store(sig_type);
        }
        bool auto_loop = false;
        bool has_loop = JsonGetBool(json, "auto_loop", auto_loop);

        if (sw_action == "stop" || sw_action == "pause") {
            g_State.sweep_auto_loop.store(false);
            g_State.sweep_running.store(false);
            g_State.sweep_active_channel.store(-1);
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "SweepTest", "5.1 acoustic sweep paused/idle");
        } else {
            if (ch_idx < 0) ch_idx = 0;
            // Set test_level_dbfs BEFORE activating sweep channel so audio thread never reads stale level
            g_State.test_level_dbfs.store(lvl);
            g_State.sweep_auto_loop.store(has_loop ? auto_loop : false);
            g_State.sweep_active_channel.store(ch_idx);
            g_State.sweep_running.store(true);
            if (!g_AudioCapture.IsRunning()) {
                g_AudioCapture.Start();
                g_State.is_streaming.store(true);
            }
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "SweepTest", "Acoustic test signal (" + std::to_string(g_State.test_signal_type.load()) + ") active on channel " + std::to_string(ch_idx));
        }
    }
    else if (action == "install_driver" || action == "install_audio_driver") {
        if (g_InstallInProgress.exchange(true)) {
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Driver", "Driver installation is already in progress.");
        } else {
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Driver", "Starting background installation for LG HT306 Virtual Audio Driver (WHQL)...");
            std::thread prev_thread;
            {
                std::lock_guard<std::mutex> lock(g_AuxThreadMutex);
                if (g_InstallThread.joinable()) {
                    prev_thread = std::move(g_InstallThread);
                }
                g_InstallThread = std::thread([]() {
                    // Never pass UI HWND across threads (avoids invalid/destroyed HWND in MessageBoxA)
                    bool ok = ht306::audio::AudioPolicyManager::Instance().InstallDriver(NULL, &g_Running);
                    g_InstallInProgress.store(false);
                    if (!g_Running.load()) return;
                    if (ok) {
                        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Driver", "LG HT306 Audio Driver successfully installed & set as default playback device!");
                        EnqueuePolicyAction(PolicyCmd::SWITCH_HT306, -1, true);
                    } else {
                        g_State.AddLog(ht306::LogLevel::LOG_WARN, "Driver", "Driver installation cancelled or not completed.");
                        g_TelemetryDirty.store(true);
                    }
                });
            }
            if (prev_thread.joinable()) {
                prev_thread.join();
            }
        }
    }
    else if (action == "sync_audio_names" || action == "rename_audio_device") {
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Driver", "Menyinkronkan penamaan Windows Taskbar ke 'LG HT306 Home Theater'...");
        EnqueuePolicyAction(PolicyCmd::SYNC_NAMES);
    }
    else if (action == "switch_to_ht306" || action == "set_taskbar_default" || action == "force_show_ht306") {
        EnqueuePolicyAction(PolicyCmd::SWITCH_HT306);
    }
    else if (action == "restore_default_playback" || action == "hide_ht306_endpoint") {
        EnqueuePolicyAction(PolicyCmd::RESTORE_DEFAULT);
    }
    else if (action == "toggle_debug_audio" || action == "set_debug_audio") {
        bool cur_override = ht306::audio::AudioPolicyManager::Instance().GetManualVisibilityOverride();
        bool next_override = !cur_override;
        JsonGetBool(json, "enabled", next_override);
        JsonGetBool(json, "enable", next_override);
        EnqueuePolicyAction(next_override ? PolicyCmd::DEBUG_ON : PolicyCmd::DEBUG_OFF);
    }
    else if (action == "reboot_bootsel") {
        (void)g_UsbTransport.RebootBootsel();
    }
    else if (action == "set_profile") {
        std::string prof = webview::detail::json_parse(json, "profile", 0);
        if (prof.empty()) prof = webview::detail::json_parse(json, "name", 0);
        if (!prof.empty()) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.active_profile = prof;
                s.active_custom_profile_id.clear();
                for (int i = 0; i < 6; ++i) {
                    s.routing_map[i] = i;
                    s.mutes[i] = false;
                    s.solos[i] = false;
                    s.phase_inverts[i] = false;
                }
                if (prof.find("Cinema") != std::string::npos || prof.find("Movie") != std::string::npos) {
                    float t[6] = {0.0f, 0.0f, 1.5f, 1.5f, 0.0f, 0.0f};
                    for (int i = 0; i < 6; ++i) s.trims[i] = t[i];
                    s.bit_perfect_mode = false;
                    s.limiter_enabled = true;
                    s.lip_sync_delay_ms = 24;
                    s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                } else if (prof.find("Flat") != std::string::npos) {
                    for (int i = 0; i < 6; ++i) s.trims[i] = 0.0f;
                    s.master_volume_db = 0.0f;
                    s.mute_master = false;
                    s.bit_perfect_mode = false;
                    s.limiter_enabled = false;
                    s.lip_sync_delay_ms = 0;
                    s.time_alignment_enabled = false;
                    s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                } else if (prof.find("Music") != std::string::npos) {
                    for (int i = 0; i < 6; ++i) s.trims[i] = 0.0f;
                    s.bit_perfect_mode = false;
                    s.limiter_enabled = true;
                    s.lip_sync_delay_ms = 0;
                    s.routing_preset = ht306::RoutingPreset::STEREO_UPMIX;
                } else if (prof.find("Game") != std::string::npos || prof.find("Gaming") != std::string::npos) {
                    float t[6] = {0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f};
                    for (int i = 0; i < 6; ++i) s.trims[i] = t[i];
                    s.bit_perfect_mode = false;
                    s.limiter_enabled = true;
                    s.lip_sync_delay_ms = 0;
                    s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                } else if (prof.find("Bit-Perfect") != std::string::npos || prof.find("Pass-Through") != std::string::npos || prof.find("bitperfect") != std::string::npos || prof.find("Direct") != std::string::npos) {
                    for (int i = 0; i < 6; ++i) s.trims[i] = 0.0f;
                    s.master_volume_db = 0.0f;
                    s.mute_master = false;
                    s.bit_perfect_mode = true;
                    s.limiter_enabled = false;
                    s.experiment_mode = false;
                    s.lip_sync_delay_ms = 0;
                    s.time_alignment_enabled = false;
                    s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                }
            });
            if (g_State.GetSettingsSnapshot().bit_perfect_mode) {
                g_State.telemetry.bit_depth.store(24u);
            }
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Profiles", "Activated profile: " + prof);
        }
    }
    else if (action == "save_custom_profile") {
        std::string pname = SanitizePresetName(webview::detail::json_parse(json, "name", 0));
        std::string pid = webview::detail::json_parse(json, "id", 0);
        if (!pname.empty()) {
            std::string chosen_id;
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                ht306::CustomDspProfile entry;
                entry.name = pname;
                entry.limiter_enabled = s.limiter_enabled;
                entry.lip_sync_delay_ms = s.lip_sync_delay_ms;
                for (int i = 0; i < 6; ++i) {
                    entry.trims[i] = s.trims[i];
                    entry.mutes[i] = s.mutes[i];
                    entry.solos[i] = s.solos[i];
                    entry.phase_inverts[i] = s.phase_inverts[i];
                }
                entry.routing_preset = s.routing_preset;
                entry.experiment_mode = s.experiment_mode;
                entry.experiment_bit_depth = s.experiment_bit_depth;
                entry.experiment_dither = s.experiment_dither;

                bool updated = false;
                for (auto& cp : s.custom_dsp_profiles) {
                    if ((!pid.empty() && cp.id == pid) || cp.name == pname) {
                        entry.id = cp.id;
                        cp = entry;
                        updated = true;
                        break;
                    }
                }
                if (!updated) {
                    entry.id = !pid.empty() ? pid : ("cust_" + std::to_string(GetTickCount64()));
                    if (s.custom_dsp_profiles.size() >= 12) {
                        s.custom_dsp_profiles.erase(s.custom_dsp_profiles.begin());
                    }
                    s.custom_dsp_profiles.push_back(entry);
                }
                s.bit_perfect_mode = false;
                s.active_profile = "Custom";
                s.active_custom_profile_id = entry.id;
                chosen_id = entry.id;
            });
            SaveConfigToDisk();
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Profiles", "Saved custom DSP profile: " + pname + " (" + chosen_id + ")");
        }
    }
    else if (action == "apply_custom_profile") {
        std::string pid = webview::detail::json_parse(json, "id", 0);
        std::string pname = SanitizePresetName(webview::detail::json_parse(json, "name", 0));
        bool found = false;
        g_State.UpdateSettings([&](ht306::AppSettings& s) {
            for (const auto& cp : s.custom_dsp_profiles) {
                if ((!pid.empty() && cp.id == pid) || (!pname.empty() && cp.name == pname)) {
                    s.bit_perfect_mode = false;
                    s.active_profile = "Custom";
                    s.active_custom_profile_id = cp.id;
                    s.limiter_enabled = cp.limiter_enabled;
                    s.lip_sync_delay_ms = cp.lip_sync_delay_ms;
                    for (int i = 0; i < 6; ++i) {
                        s.trims[i] = cp.trims[i];
                        s.mutes[i] = cp.mutes[i];
                        s.solos[i] = cp.solos[i];
                        s.phase_inverts[i] = cp.phase_inverts[i];
                    }
                    s.routing_preset = cp.routing_preset;
                    s.experiment_mode = cp.experiment_mode;
                    s.experiment_bit_depth = cp.experiment_bit_depth;
                    s.experiment_dither = cp.experiment_dither;
                    found = true;
                    break;
                }
            }
        });
        if (found) {
            auto snap = g_State.GetSettingsSnapshot();
            g_State.telemetry.bit_depth.store(snap.experiment_mode ? static_cast<uint32_t>(snap.experiment_bit_depth) : 24u);
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Profiles", "Applied custom DSP profile: " + (!pname.empty() ? pname : pid));
        }
    }
    else if (action == "delete_custom_profile") {
        std::string pid = webview::detail::json_parse(json, "id", 0);
        std::string pname = SanitizePresetName(webview::detail::json_parse(json, "name", 0));
        g_State.UpdateSettings([&](ht306::AppSettings& s) {
            s.custom_dsp_profiles.erase(
                std::remove_if(s.custom_dsp_profiles.begin(), s.custom_dsp_profiles.end(),
                    [&](const ht306::CustomDspProfile& cp) {
                        return (!pid.empty() && cp.id == pid) || (!pname.empty() && cp.name == pname);
                    }),
                s.custom_dsp_profiles.end());
            if (!pid.empty() && s.active_custom_profile_id == pid) {
                s.active_custom_profile_id.clear();
            }
        });
        SaveConfigToDisk();
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Profiles", "Deleted custom DSP profile");
    }
    else if (action == "set_routing_preset") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        std::string preset = webview::detail::json_parse(json, "preset", 0);
        if (preset == "standard" || preset == "discrete") {
            g_State.UpdateSettings([](ht306::AppSettings& s) {
                s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                int m[6] = { 0, 1, 2, 3, 4, 5 };
                for (int i = 0; i < 6; ++i) s.routing_map[i] = m[i];
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Applied routing preset: standard (1-to-1 Discrete)");
        } else if (preset == "swapped") {
            g_State.UpdateSettings([](ht306::AppSettings& s) {
                s.routing_preset = ht306::RoutingPreset::DISCRETE_1TO1;
                int m[6] = { 0, 1, 2, 3, 5, 4 };
                for (int i = 0; i < 6; ++i) s.routing_map[i] = m[i];
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Applied routing preset: swapped (SL <-> SR)");
        } else if (preset == "all-stereo") {
            g_State.UpdateSettings([](ht306::AppSettings& s) {
                s.routing_preset = ht306::RoutingPreset::DUAL_MONO;
                int m[6] = { 0, 1, 2, 3, 4, 5 };
                for (int i = 0; i < 6; ++i) s.routing_map[i] = m[i];
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Applied routing preset: all-stereo (Dual Mono)");
        } else if (preset == "stereo-upmix" || preset == "stereo" || preset == "upmix") {
            g_State.UpdateSettings([](ht306::AppSettings& s) {
                s.routing_preset = ht306::RoutingPreset::STEREO_UPMIX;
                int m[6] = { 0, 1, 2, 3, 4, 5 };
                for (int i = 0; i < 6; ++i) s.routing_map[i] = m[i];
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Applied routing preset: stereo-upmix (Stereo Upmix)");
        }
    }
    else if (action == "set_routing") {
        auto cur_settings = g_State.GetSettingsSnapshot();
        if (cur_settings.bit_perfect_mode) return;
        int parsed_map[6];
        for (int i = 0; i < 6; ++i) {
            parsed_map[i] = cur_settings.routing_map[i];
        }
        if (ParseRoutingMap(json, parsed_map)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                for (int i = 0; i < 6; ++i) {
                    s.routing_map[i] = (std::clamp)(parsed_map[i], 0, 5);
                }
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Updated 6x6 channel routing matrix");
        }
    }
    else if (action == "swap_surround_channels") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        g_State.UpdateSettings([](ht306::AppSettings& s) {
            std::swap(s.routing_map[4], s.routing_map[5]);
        });
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Swapped surround channels (SL <-> SR)");
    }
    else if (action == "set_output_topology") {
        std::string topo_str = webview::detail::json_parse(json, "topology", 0);
        ht306::OutputTopology next_topo = ht306::OutputTopology::TOPO_5_1;
        if (ht306::ParseOutputTopology(topo_str, next_topo)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.output_topology = next_topo;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", std::string("Output channel topology: ") + ht306::OutputTopologyToString(next_topo));
        }
    }
    else if (action == "set_time_alignment") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        bool ta = false;
        if (JsonGetBool(json, "enabled", ta) || JsonGetBool(json, "time_alignment_enabled", ta)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.time_alignment_enabled = ta;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", ta ? "Time-Alignment (343 m/s) enabled" : "Time-Alignment disabled (0.0 ms)");
        }
    }
    else if (action == "reset_routing_layout") {
        g_State.UpdateSettings([](ht306::AppSettings& s) {
            s.output_topology = ht306::OutputTopology::TOPO_5_1;
            s.time_alignment_enabled = false;
            float d_def[6] = { 2.50f, 2.50f, 2.50f, 2.50f, 2.50f, 2.50f };
            float a_def[6] = { -45.0f, 45.0f, 0.0f, -25.0f, -135.0f, 135.0f };
            for (int i = 0; i < 6; ++i) {
                s.speaker_distances_m[i] = d_def[i];
                s.speaker_angles_deg[i] = a_def[i];
                s.routing_map[i] = i;
            }
        });
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Reset routing layout & spatial coordinates to default 5.1");
    }
    else if (action == "set_language") {
        std::string lang = webview::detail::json_parse(json, "lang", 0);
        if (lang == "id" || lang == "en" || lang == "ja") {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.ui_language = lang;
            });
            SaveConfigToDisk();
        }
    }
    else if (action == "set_speaker_layout") {
        auto cur_settings = g_State.GetSettingsSnapshot();
        float dists[6];
        float angles[6];
        for (int i = 0; i < 6; ++i) {
            dists[i] = cur_settings.speaker_distances_m[i];
            angles[i] = cur_settings.speaker_angles_deg[i];
        }
        bool has_d = ParseFloatArray6(json, "distances_m", dists);
        bool has_a = ParseFloatArray6(json, "angles_deg", angles);
        if (has_d || has_a) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                for (int i = 0; i < 6; ++i) {
                    if (has_d) s.speaker_distances_m[i] = (std::clamp)(dists[i], 0.50f, 8.00f);
                    if (has_a) s.speaker_angles_deg[i] = (std::clamp)(angles[i], -180.0f, 180.0f);
                }
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Speaker spatial distances & time-alignment updated");
        }
    }
    else if (action == "save_speaker_preset") {
        std::string pname = SanitizePresetName(webview::detail::json_parse(json, "name", 0));
        if (!pname.empty()) {
            auto cur_settings = g_State.GetSettingsSnapshot();
            ht306::CustomSpeakerPreset entry;
            entry.name = pname;
            for (int i = 0; i < 6; ++i) {
                entry.distances_m[i] = cur_settings.speaker_distances_m[i];
                entry.angles_deg[i] = cur_settings.speaker_angles_deg[i];
            }
            if (ParseFloatArray6(json, "distances_m", entry.distances_m)) {
                for (int i = 0; i < 6; ++i) entry.distances_m[i] = (std::clamp)(entry.distances_m[i], 0.50f, 8.00f);
            }
            if (ParseFloatArray6(json, "angles_deg", entry.angles_deg)) {
                for (int i = 0; i < 6; ++i) entry.angles_deg[i] = (std::clamp)(entry.angles_deg[i], -180.0f, 180.0f);
            }
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                for (int i = 0; i < 6; ++i) {
                    s.speaker_distances_m[i] = entry.distances_m[i];
                    s.speaker_angles_deg[i] = entry.angles_deg[i];
                }
                bool updated = false;
                for (auto& p : s.custom_speaker_presets) {
                    if (p.name == entry.name) { p = entry; updated = true; break; }
                }
                if (!updated) {
                    if (s.custom_speaker_presets.size() >= 8) s.custom_speaker_presets.erase(s.custom_speaker_presets.begin());
                    s.custom_speaker_presets.push_back(entry);
                }
            });
            SaveConfigToDisk();
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Saved custom speaker layout preset: " + pname);
        }
    }
    else if (action == "delete_speaker_preset") {
        std::string pname = SanitizePresetName(webview::detail::json_parse(json, "name", 0));
        if (!pname.empty()) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.custom_speaker_presets.erase(
                    std::remove_if(s.custom_speaker_presets.begin(), s.custom_speaker_presets.end(),
                        [&](const ht306::CustomSpeakerPreset& p) { return p.name == pname; }),
                    s.custom_speaker_presets.end());
            });
            SaveConfigToDisk();
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Routing", "Deleted custom speaker layout preset: " + pname);
        }
    }
    else if (action == "set_device" || action == "set_audio_device") {
        int dev_idx = 0;
        if (JsonGetInt(json, "device_index", dev_idx) || JsonGetInt(json, "index", dev_idx) || JsonGetInt(json, "dev", dev_idx)) {
            std::string dev_name;
            if (g_State.SelectDeviceByIndex(dev_idx, &dev_name)) {
                g_State.RequestCaptureReinit();
                g_State.AddLog(ht306::LogLevel::LOG_INFO, "AudioDevice", "Active device changed to [" + std::to_string(dev_idx) + "]: " + dev_name);
            } else {
                g_State.AddLog(ht306::LogLevel::LOG_WARN, "AudioDevice", "Invalid audio device index: " + std::to_string(dev_idx));
            }
        }
    }
    else if (action == "select_sample_rate" || action == "set_sample_rate") {
        std::string mode = webview::detail::json_parse(json, "mode", 0);
        int rate = 0;
        JsonGetInt(json, "rate", rate);
        std::string mode_lower = mode;
        std::transform(mode_lower.begin(), mode_lower.end(), mode_lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        ht306::SampleRatePreference pref = ht306::SampleRatePreference::LOCK_96K;
        std::string label = "96 kHz (Lock)";
        if (mode_lower == "auto") {
            pref = ht306::SampleRatePreference::AUTO;
            label = "Auto (<=96 kHz)";
        } else if (mode_lower == "48k" || mode_lower == "48000" || mode_lower == "lock_48k" || (mode_lower.empty() && rate == 48000)) {
            pref = ht306::SampleRatePreference::LOCK_48K;
            label = "48 kHz (Lock)";
        }

        g_State.sample_rate_mode.store(pref);
        EnqueuePolicyAction(PolicyCmd::NONE, static_cast<int>(pref), false);
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Format", "Sample rate mode: " + label);
    }
    else if (action == "set_limiter") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        bool lim = true;
        if (JsonGetBool(json, "limiter_enabled", lim) || JsonGetBool(json, "enabled", lim) || JsonGetBool(json, "limiter", lim)) {
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.limiter_enabled = lim;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "DSP", lim ? "Master peak limiter enabled" : "Master peak limiter disabled");
        }
    }
    else if (action == "set_lipsync" || action == "set_delay") {
        if (g_State.GetSettingsSnapshot().bit_perfect_mode) return;
        int delay = 0;
        if (JsonGetInt(json, "lip_sync_delay_ms", delay) || JsonGetInt(json, "delay_ms", delay) || JsonGetInt(json, "lipsync_ms", delay) || JsonGetInt(json, "delay", delay)) {
            if (delay < 0) delay = 0;
            if (delay > 200) delay = 200;
            g_State.UpdateSettings([&](ht306::AppSettings& s) {
                s.lip_sync_delay_ms = delay;
            });
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "DSP", "Lip-sync delay set to " + std::to_string(delay) + " ms");
        }
    }
    else if (action == "factory_reset" || action == "reset_defaults") {
        g_State.UpdateSettings([](ht306::AppSettings& s) {
            s = ht306::AppSettings();
        });
        g_State.sample_rate_mode.store(ht306::SampleRatePreference::LOCK_96K);
        g_State.SelectDeviceByIndex(0);
        SaveConfigToDisk();
        EnqueuePolicyAction(PolicyCmd::NONE, static_cast<int>(ht306::SampleRatePreference::LOCK_96K), true);
        g_State.AddLog(ht306::LogLevel::LOG_WARN, "Config", "Settings reset to factory defaults");
    }
    else if (action == "save_config") {
        bool ok = SaveConfigToDisk();
        g_State.AddLog(ok ? ht306::LogLevel::LOG_INFO : ht306::LogLevel::LOG_WARN, "Config",
            ok ? "Configuration saved to %APPDATA%\\HT306Bridge\\config.json" : "Failed to save config.json");
    }
    else if (action == "reset_buffer") {
        g_State.telemetry.underrun_count.store(0);
        g_State.AddLog(ht306::LogLevel::LOG_INFO, "Buffer", "Audio FIFO buffer and telemetry counters reset");
    }
    else if (action == "reset_peaks") {
        g_State.ResetMeterPeaks();
    }
    else if (action == "clear_logs") {
        g_State.ClearLogs();
    }
    else if (action == "set_vu_log_stream") {
        bool rec = false;
        if (JsonGetBool(json, "enabled", rec)) {
            g_State.record_vu_in_log.store(rec);
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "CDC",
                rec ? "Recording live [VU 5.1] stream into terminal buffer enabled"
                    : "Recording live [VU 5.1] stream into terminal buffer disabled (pinned strip active)");
        }
    }
    else if (action == "open_log_folder") {
        FlushDiskLogs(true);
        std::string logs_dir = GetLogsDirPath(true);
        if (!logs_dir.empty()) {
            ShellExecuteA(NULL, "open", logs_dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
        }
    }
    else if (action == "export_logs") {
        std::string exp_path = ExportLogsSnapshotFile();
        if (!exp_path.empty()) {
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Config", "Exported diagnostic log snapshot: " + exp_path);
            std::string arg = "/select,\"" + exp_path + "\"";
            ShellExecuteA(NULL, "open", "explorer.exe", arg.c_str(), NULL, SW_SHOWNORMAL);
        } else {
            g_State.AddLog(ht306::LogLevel::LOG_WARN, "Config", "Failed to export diagnostic log file");
        }
    }
    else if (action == "window_minimize") {
        if (g_pWebview) {
            HWND hwnd = (HWND)g_pWebview->get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_UI_WINDOW);
            if (hwnd) { ShowWindow(hwnd, SW_MINIMIZE); TrimWorkingSetTree(); }
        }
    }
    else if (action == "window_maximize") {
        if (g_pWebview) {
            HWND hwnd = (HWND)g_pWebview->get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_UI_WINDOW);
            if (hwnd) {
                if (IsZoomed(hwnd)) {
                    ShowWindow(hwnd, SW_RESTORE);
                } else {
                    ShowWindow(hwnd, SW_MAXIMIZE);
                }
            }
        }
    }
    else if (action == "window_close") {
        if (g_pWebview) {
            HWND hwnd = (HWND)g_pWebview->get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_UI_WINDOW);
            if (hwnd) PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
    }
    else if (action == "window_drag") {
        if (g_pWebview) {
            HWND hwnd = (HWND)g_pWebview->get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_UI_WINDOW);
            if (hwnd) {
                ReleaseCapture();
                SendMessage(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            }
        }
    }
    else if (action == "app_ready") {
        g_UsbTransport.TriggerCheck();
        // Preempt any prior post-boot trim thread cleanly so rapid/duplicate app_ready never blocks UI thread
        uint32_t my_gen = 0;
        {
            std::lock_guard<std::mutex> trim_lk(g_PostBootTrimMutex);
            my_gen = g_PostBootTrimGen.fetch_add(1) + 1;
        }
        g_PostBootTrimCv.notify_all();
        std::thread prev_trim;
        {
            std::lock_guard<std::mutex> lock(g_AuxThreadMutex);
            if (g_PostBootTrimThread.joinable()) {
                prev_trim = std::move(g_PostBootTrimThread);
            }
            g_PostBootTrimThread = std::thread([my_gen]() {
                const int delays_ms[3] = { 600, 1200, 2000 };
                for (int delay : delays_ms) {
                    std::unique_lock<std::mutex> lk(g_PostBootTrimMutex);
                    g_PostBootTrimCv.wait_for(lk, std::chrono::milliseconds(delay), [my_gen]() {
                        return !g_Running.load() || g_PostBootTrimGen.load() != my_gen;
                    });
                    if (!g_Running.load() || g_PostBootTrimGen.load() != my_gen) return;
                    lk.unlock();
                    TrimWorkingSetTree();
                }
            });
        }
        if (prev_trim.joinable()) {
            prev_trim.join();
        }
    }
    g_TelemetryDirty.store(true);
    g_FullSnapshotDirty.store(true);
}

// ----------------------------------------------------------------------------
// Windows System Tray, Power Resume, & Unicode Subclassing
// ----------------------------------------------------------------------------
#define WM_TRAYICON (WM_USER + 100)
#define ID_TRAY_RESTORE 1001
#define ID_TRAY_TOGGLE_STREAM 1002
#define ID_TRAY_BITPERFECT 1003
#define ID_TRAY_EXIT 1004
#define ID_TRAY_DEBUG_AUDIO 1005

static WNDPROC g_OrigWndProc = NULL;
static NOTIFYICONDATAA g_Nid = { 0 };

LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_TRAYICON) {
        if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
            ShowWindow(hwnd, SW_SHOW);
            ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
            g_TelemetryDirty.store(true);
            return 0;
        } else if (lParam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            if (hMenu) {
                InsertMenuA(hMenu, -1, MF_BYPOSITION | MF_STRING, ID_TRAY_RESTORE, "Restore Window");
                InsertMenuA(hMenu, -1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);

                bool streaming = g_State.is_streaming.load();
                InsertMenuA(hMenu, -1, MF_BYPOSITION | MF_STRING, ID_TRAY_TOGGLE_STREAM,
                            streaming ? "Stop Stream" : "Start Stream");

                bool bitperfect = g_State.GetSettingsSnapshot().bit_perfect_mode;
                UINT bpFlags = MF_BYPOSITION | MF_STRING | (bitperfect ? MF_CHECKED : MF_UNCHECKED);
                InsertMenuA(hMenu, -1, bpFlags, ID_TRAY_BITPERFECT, "Bit-Perfect Mode");

                bool debugAudio = ht306::audio::AudioPolicyManager::Instance().GetManualVisibilityOverride();
                UINT dbgFlags = MF_BYPOSITION | MF_STRING | (debugAudio ? MF_CHECKED : MF_UNCHECKED);
                InsertMenuA(hMenu, -1, dbgFlags, ID_TRAY_DEBUG_AUDIO, "Debug: Aktifkan Audio Tanpa RP2350");

                InsertMenuA(hMenu, -1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
                InsertMenuA(hMenu, -1, MF_BYPOSITION | MF_STRING, ID_TRAY_EXIT, "Exit");

                SetForegroundWindow(hwnd);
                int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(hMenu);

                if (cmd == ID_TRAY_RESTORE) {
                    ShowWindow(hwnd, SW_SHOW);
                    ShowWindow(hwnd, SW_RESTORE);
                    SetForegroundWindow(hwnd);
                    g_TelemetryDirty.store(true);
                } else if (cmd == ID_TRAY_TOGGLE_STREAM) {
                    HandleNativeCommand("{\"action\":\"toggle_stream\"}");
                } else if (cmd == ID_TRAY_BITPERFECT) {
                    bool new_bp = !g_State.GetSettingsSnapshot().bit_perfect_mode;
                    std::string cmd_str = "{\"action\":\"set_mode\",\"bit_perfect_mode\":" + std::string(new_bp ? "true" : "false") + "}";
                    HandleNativeCommand(cmd_str);
                } else if (cmd == ID_TRAY_DEBUG_AUDIO) {
                    HandleNativeCommand("{\"action\":\"toggle_debug_audio\"}");
                } else if (cmd == ID_TRAY_EXIT) {
                    PostMessage(hwnd, WM_CLOSE, 0, 0);
                }
            }
            return 0;
        }
    } else if (uMsg == WM_POWERBROADCAST) {
        if (wParam == PBT_APMSUSPEND) {
            g_State.AddLog(ht306::LogLevel::LOG_INFO, "Power", "Windows entering sleep/suspend.");
        } else if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) {
            static ULONGLONG s_last_resume_ms = 0;
            ULONGLONG now_ms = GetTickCount64();
            if (now_ms - s_last_resume_ms >= 1500) {
                s_last_resume_ms = now_ms;
                g_UsbTransport.HandleSystemResume();
                g_State.RequestCaptureReinit();
                EnqueuePolicyAction(PolicyCmd::NONE, -1, true);
                g_TelemetryDirty.store(true);
            }
        }
        return TRUE;
    } else if (uMsg == WM_DEVICECHANGE) {
        if (wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE) {
            // USB hardware plugged in or removed - trigger instant connection check
            g_UsbTransport.TriggerCheck();
        }
        if (wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE || wParam == DBT_DEVNODES_CHANGED) {
            static ULONGLONG s_last_dev_refresh_ms = 0;
            ULONGLONG now_ms = GetTickCount64();
            if (now_ms - s_last_dev_refresh_ms >= 250) {
                s_last_dev_refresh_ms = now_ms;
                EnqueuePolicyAction(PolicyCmd::NONE, -1, true);
            }
        }
        return TRUE;
    } else if (uMsg == WM_DESTROY) {
        Shell_NotifyIconA(NIM_DELETE, &g_Nid);
    }
    return CallWindowProcW(g_OrigWndProc, hwnd, uMsg, wParam, lParam);
}

// ----------------------------------------------------------------------------
// Background Telemetry Thread
// ----------------------------------------------------------------------------
void TelemetryLoop() {
    auto rateModeToString = [](ht306::SampleRatePreference pref) -> const char* {
        switch (pref) {
            case ht306::SampleRatePreference::LOCK_96K: return "96k";
            case ht306::SampleRatePreference::LOCK_48K: return "48k";
            default: return "auto";
        }
    };
    auto capturePathToString = [](ht306::CapturePathMode mode) -> const char* {
        switch (mode) {
            case ht306::CapturePathMode::LOOPBACK: return "loopback";
            case ht306::CapturePathMode::VBCABLE_CAPTURE: return "vbcable_capture";
            case ht306::CapturePathMode::SWEEP_ONLY: return "sweep_only";
            default: return "disconnected";
        }
    };

    uint32_t counter = 0;
    ULONGLONG last_hidden_trim_ms = 0;
    bool was_hidden = false;
    bool last_detected = false;
    bool last_usb_open = false;
    std::string last_com_port;
    std::string last_hb;
    uint64_t last_log_rev = UINT64_MAX;
    uint64_t last_live_vu_rev = UINT64_MAX;
    uint64_t last_settings_rev = UINT64_MAX;
    uint64_t last_devices_rev = UINT64_MAX;
    ht306::audio::AudioDriverStatus cached_drv_status{};
    bool cached_drv_debug = false;
    bool last_drv_installed = false;
    bool last_drv_visible = false;
    bool last_drv_default = false;
    bool last_drv_debug = false;
    std::string last_drv_name;
    uint32_t last_out_rate = 0;
    uint32_t last_in_rate = 0;
    uint32_t last_bit_depth = 24;
    bool last_rate_clamped = false;
    uint8_t last_sr_mode = 255;
    uint8_t last_cap_path = 255;
    int last_dev_idx = -1;
    bool last_sweep_run = false;
    int last_sweep_ch = -1;

    while (g_Running.load()) {
        HWND main_hwnd = g_MainHwnd.load(std::memory_order_acquire);
        bool is_hidden_now = (main_hwnd != NULL) && (!IsWindowVisible(main_hwnd) || IsIconic(main_hwnd));
        bool active_stream = g_State.is_streaming.load() || g_State.sweep_running.load();
        // Sleep dynamically: 250ms when hidden or idle (0% CPU/GPU), 35ms when visible & streaming
        int sleep_ms = is_hidden_now ? 250 : (active_stream ? 35 : 250);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        if (!g_Running.load() || !g_pWebview) continue;

        counter++;

        FlushDiskLogs(false);

        main_hwnd = g_MainHwnd.load(std::memory_order_acquire);
        bool is_hidden = (main_hwnd != NULL) && (!IsWindowVisible(main_hwnd) || IsIconic(main_hwnd));
        if (is_hidden) {
            was_hidden = true;
            ULONGLONG now_trim = GetTickCount64();
            if (last_hidden_trim_ms == 0 || (now_trim - last_hidden_trim_ms >= 30000ULL)) {
                last_hidden_trim_ms = now_trim;
                TrimWorkingSetTree();
            }
            continue;
        }
        last_hidden_trim_ms = 0;
        bool resumed_visible = was_hidden;
        was_hidden = false;

        const bool force_full = g_FullSnapshotDirty.exchange(false) || resumed_visible || (counter <= 2);

        bool drv_changed = false;
        if (force_full || counter % 16 == 0) {
            cached_drv_status = ht306::audio::AudioPolicyManager::Instance().GetCachedDriverStatus();
            cached_drv_debug = ht306::audio::AudioPolicyManager::Instance().GetManualVisibilityOverride();
            if (cached_drv_status.installed != last_drv_installed ||
                cached_drv_status.endpoint_visible != last_drv_visible ||
                cached_drv_status.is_default != last_drv_default ||
                cached_drv_debug != last_drv_debug ||
                cached_drv_status.endpoint_name != last_drv_name) {
                last_drv_installed = cached_drv_status.installed;
                last_drv_visible = cached_drv_status.endpoint_visible;
                last_drv_default = cached_drv_status.is_default;
                last_drv_debug = cached_drv_debug;
                last_drv_name = cached_drv_status.endpoint_name;
                drv_changed = true;
            }
        }

        const uint64_t cur_log_rev = g_State.GetLogRevision();
        uint64_t cur_live_vu_rev = 0;
        const std::string live_vu_line = g_State.GetLiveVuSerialSnapshot(&cur_live_vu_rev);
        const uint64_t cur_settings_rev = g_State.GetSettingsRevision();
        const uint64_t cur_devices_rev = g_State.GetDevicesRevision();
        const bool logs_changed = (cur_log_rev != last_log_rev) || force_full;
        const bool live_vu_changed = (cur_live_vu_rev != last_live_vu_rev) || force_full;
        const bool settings_changed = (cur_settings_rev != last_settings_rev) || force_full;
        const bool devices_changed = (cur_devices_rev != last_devices_rev) || force_full;
        const bool send_driver = drv_changed || force_full;
        const bool fast_dirty = active_stream || force_full || drv_changed || logs_changed || live_vu_changed ||
                                settings_changed || devices_changed ||
                                g_TelemetryDirty.exchange(false);

        const ht306::HardwareInfo hw = g_State.GetHwInfoSnapshot();
        bool cur_detected = hw.detected;
        bool cur_usb_open = g_UsbTransport.IsOpen();
        const std::string& cur_com = hw.com_port;
        const std::string& cur_hb = hw.last_heartbeat_text;
        uint32_t cur_out_rate = g_State.telemetry.sample_rate.load();
        uint32_t cur_in_rate = g_State.telemetry.input_sample_rate.load();
        uint32_t cur_bit_depth = g_State.telemetry.bit_depth.load();
        uint32_t cur_channels = g_State.telemetry.channels.load();
        bool cur_rate_clamped = g_State.telemetry.rate_clamped.load();
        auto cur_sr_enum = g_State.sample_rate_mode.load();
        auto cur_cap_enum = g_State.telemetry.capture_path.load();
        uint8_t cur_sr_mode = static_cast<uint8_t>(cur_sr_enum);
        uint8_t cur_cap_path = static_cast<uint8_t>(cur_cap_enum);
        int cur_dev_idx = g_State.active_device_index.load();
        bool cur_sweep_run = g_State.sweep_running.load();
        int cur_sweep_ch = g_State.sweep_active_channel.load();

        bool hw_changed = (cur_detected != last_detected) ||
                          (cur_usb_open != last_usb_open) ||
                          (cur_com != last_com_port) ||
                          (cur_hb != last_hb) ||
                          (cur_out_rate != last_out_rate) ||
                          (cur_in_rate != last_in_rate) ||
                          (cur_bit_depth != last_bit_depth) ||
                          (cur_rate_clamped != last_rate_clamped) ||
                          (cur_sr_mode != last_sr_mode) ||
                          (cur_cap_path != last_cap_path) ||
                          (cur_dev_idx != last_dev_idx) ||
                          (cur_sweep_run != last_sweep_run) ||
                          (cur_sweep_ch != last_sweep_ch);
        bool should_push = fast_dirty || hw_changed;

        if (!should_push) {
            if (counter == 5 || counter == 12 || counter == 20 || counter % 40 == 0) {
                TrimWorkingSetTree();
            }
            continue;
        }

        last_detected = cur_detected;
        last_usb_open = cur_usb_open;
        last_com_port = cur_com;
        last_hb = cur_hb;
        last_log_rev = cur_log_rev;
        last_live_vu_rev = cur_live_vu_rev;
        last_settings_rev = cur_settings_rev;
        last_devices_rev = cur_devices_rev;
        last_out_rate = cur_out_rate;
        last_in_rate = cur_in_rate;
        last_bit_depth = cur_bit_depth;
        last_rate_clamped = cur_rate_clamped;
        last_sr_mode = cur_sr_mode;
        last_cap_path = cur_cap_path;
        last_dev_idx = cur_dev_idx;
        last_sweep_run = cur_sweep_run;
        last_sweep_ch = cur_sweep_ch;

        // Always report DISCONNECTED when hardware is not detected
        std::string state_str = "DISCONNECTED";
        if (hw.detected) {
            state_str = g_State.is_streaming.load() ? "STREAMING" : "READY";
        }

        ht306::ChannelMeters meters[6];
        g_State.GetMetersSnapshot(meters);

        const char* sr_mode_str = rateModeToString(cur_sr_enum);
        const char* cap_path_str = capturePathToString(cur_cap_enum);
        float cur_throughput = SafeJsonFloat(g_State.telemetry.throughput_kbs.load(), 0.0f);
        uint32_t cur_underruns = g_State.telemetry.underrun_count.load();

        std::ostringstream ss;
        ss << std::fixed << std::setprecision(1);

        ss << "{"
           << "\"state\":\"" << state_str << "\","
           << "\"is_streaming\":" << (g_State.is_streaming.load() ? "true" : "false") << ","
           << "\"format\":{\"rate\":" << cur_out_rate << ",\"bits\":" << cur_bit_depth << ",\"channels\":" << cur_channels << "},"
           << "\"dBFS\":[";
        for (int i = 0; i < 6; ++i) {
            ss << SafeJsonFloat(meters[i].peak_db, -60.0f) << (i < 5 ? "," : "");
        }
        ss << "],\"peak_hold_db\":[";
        for (int i = 0; i < 6; ++i) {
            ss << SafeJsonFloat(meters[i].peak_hold_db, -60.0f) << (i < 5 ? "," : "");
        }
        ss << "],\"clipped\":[";
        for (int i = 0; i < 6; ++i) {
            ss << (meters[i].clipped ? "true" : "false") << (i < 5 ? "," : "");
        }
        ss << "],"
           << "\"hw_info\":{"
           << "\"uptime_sec\":" << hw.uptime_sec << ","
           << "\"com_port\":\"" << EscapeJsonString(hw.com_port) << "\","
           << "\"vid\":" << hw.vid << ","
           << "\"pid\":" << hw.pid << ","
           << "\"pio_ready\":" << (hw.pio_ready ? "true" : "false") << ","
           << "\"mux_high\":" << (hw.mux_high ? "true" : "false") << ","
           << "\"dsp_locked\":" << (hw.dsp_locked ? "true" : "false") << ","
           << "\"pll_freq_hz\":" << hw.pll_freq_hz << ","
           << "\"fw_version\":\"" << EscapeJsonString(hw.fw_version) << "\","
           << "\"heartbeat_text\":\"" << EscapeJsonString(hw.last_heartbeat_text) << "\""
           << "},"
           << "\"telemetry\":{"
           << "\"throughput_kbs\":" << cur_throughput << ","
           << "\"underrun_count\":" << cur_underruns << ","
           << "\"i2s_underrun_count\":" << g_State.telemetry.i2s_underrun_count.load() << ","
           << "\"usb_queued_blocks\":" << g_State.telemetry.usb_queued_blocks.load() << ","
           << "\"usb_ring_capacity\":" << g_State.telemetry.usb_ring_capacity.load() << ","
           << "\"asrc_drift_ppm\":" << SafeJsonFloat(g_State.telemetry.asrc_drift_ppm.load(), 0.0f) << ","
           << "\"codec_compression_pct\":" << SafeJsonFloat(g_State.telemetry.codec_compression_pct.load(), 100.0f) << ","
           << "\"sweep_running\":" << (cur_sweep_run ? "true" : "false") << ","
           << "\"sweep_active_channel\":" << cur_sweep_ch << ","
           << "\"sweep_auto_loop\":" << (g_State.sweep_auto_loop.load() ? "true" : "false") << ","
           << "\"test_signal_type\":" << g_State.test_signal_type.load() << ","
           << "\"test_level_dbfs\":" << SafeJsonFloat(g_State.test_level_dbfs.load(), -20.0f) << ","
           << "\"sample_rate\":" << cur_out_rate << ","
           << "\"input_sample_rate\":" << cur_in_rate << ","
           << "\"bit_depth\":" << cur_bit_depth << ","
           << "\"channels\":" << cur_channels << ","
           << "\"rate_clamped\":" << (cur_rate_clamped ? "true" : "false") << ","
           << "\"sample_rate_mode\":\"" << sr_mode_str << "\","
           << "\"capture_path\":\"" << cap_path_str << "\""
           << "}";

        if (send_driver) {
            ss << ",\"audio_driver\":{"
               << "\"installed\":" << (cached_drv_status.installed ? "true" : "false") << ","
               << "\"visible\":" << (cached_drv_status.endpoint_visible ? "true" : "false") << ","
               << "\"is_default\":" << (cached_drv_status.is_default ? "true" : "false") << ","
               << "\"debug_override\":" << (cached_drv_debug ? "true" : "false") << ","
               << "\"name\":\"" << EscapeJsonString(cached_drv_status.endpoint_name) << "\""
               << "}";
        }

        if (devices_changed) {
            auto devices_snapshot = g_State.GetAvailableDevicesSnapshot();
            ss << ",\"active_device_index\":" << cur_dev_idx << ",\"devices\":[";
            for (size_t i = 0; i < devices_snapshot.size(); ++i) {
                if (i > 0) ss << ",";
                ss << "{\"index\":" << i << ",\"name\":\"" << EscapeJsonString(devices_snapshot[i].name) << "\""
                   << ",\"is_default\":" << (devices_snapshot[i].is_default ? "true" : "false") << "}";
            }
            ss << "]";
        }

        if (live_vu_changed) {
            ss << ",\"live_vu_line\":\"" << EscapeJsonString(live_vu_line) << "\"";
        }

        if (logs_changed) {
            auto recent_logs = g_State.GetRecentLogsSnapshot(250);
            ss << ",\"logs\":[";
            for (size_t i = 0; i < recent_logs.size(); ++i) {
                if (i > 0) ss << ",";
                const auto& entry = recent_logs[i];
                const char* lvl_tag = (entry.level == ht306::LogLevel::LOG_ERROR) ? "error"
                                    : (entry.level == ht306::LogLevel::LOG_WARN) ? "warn"
                                    : (entry.level == ht306::LogLevel::LOG_DEBUG) ? "debug"
                                    : "info";
                ss << "{\"seq\":" << entry.seq
                   << ",\"t\":\"" << EscapeJsonString(entry.timestamp) << "\""
                   << ",\"ft\":\"" << EscapeJsonString(entry.full_timestamp) << "\""
                   << ",\"lvl\":\"" << lvl_tag << "\""
                   << ",\"sub\":\"" << EscapeJsonString(entry.subsystem) << "\""
                   << ",\"msg\":\"" << EscapeJsonString(entry.message) << "\""
                   << ",\"rep\":" << entry.repeat_count
                   << "}";
            }
            ss << "]";
        }

        if (settings_changed) {
            const ht306::AppSettings settings = g_State.GetSettingsSnapshot();
            ss << ",\"config\":{"
               << "\"mode\":\"" << (settings.bit_perfect_mode ? "bitperfect" : "desktop") << "\","
               << "\"profile\":\"" << EscapeJsonString(settings.active_profile) << "\","
               << "\"active_custom_profile_id\":\"" << EscapeJsonString(settings.active_custom_profile_id) << "\","
               << "\"ui_language\":\"" << EscapeJsonString(settings.ui_language) << "\","
               << "\"output_topology\":\"" << ht306::OutputTopologyToString(settings.output_topology) << "\","
               << "\"time_alignment_enabled\":" << (settings.time_alignment_enabled ? "true" : "false") << ","
               << "\"routing_preset\":" << static_cast<int>(settings.routing_preset) << ","
               << "\"master_volume_db\":" << SafeJsonFloat(settings.master_volume_db, 0.0f) << ","
               << "\"mute_master\":" << (settings.mute_master ? "true" : "false") << ","
               << "\"sample_rate_mode\":\"" << sr_mode_str << "\","
               << "\"limiter_enabled\":" << (settings.limiter_enabled ? "true" : "false") << ","
               << "\"lip_sync_delay_ms\":" << settings.lip_sync_delay_ms << ","
               << "\"experiment_mode\":" << (settings.experiment_mode ? "true" : "false") << ","
               << "\"experiment_bit_depth\":" << (std::clamp)(settings.experiment_bit_depth, 1, 24) << ","
               << "\"experiment_dither\":" << (settings.experiment_dither ? "true" : "false") << ","
               << "\"active_device_index\":" << cur_dev_idx << ","
               << "\"trims_db\":[";
            for (int i = 0; i < 6; ++i) {
                ss << SafeJsonFloat(settings.trims[i], 0.0f) << (i < 5 ? "," : "");
            }
            ss << "],\"mutes\":[";
            for (int i = 0; i < 6; ++i) {
                ss << (settings.mutes[i] ? "true" : "false") << (i < 5 ? "," : "");
            }
            ss << "],\"solos\":[";
            for (int i = 0; i < 6; ++i) {
                ss << (settings.solos[i] ? "true" : "false") << (i < 5 ? "," : "");
            }
            ss << "],\"phase_inverts\":[";
            for (int i = 0; i < 6; ++i) {
                ss << (settings.phase_inverts[i] ? "true" : "false") << (i < 5 ? "," : "");
            }
            ss << "],\"routing_map\":[";
            for (int i = 0; i < 6; ++i) {
                ss << settings.routing_map[i] << (i < 5 ? "," : "");
            }
            ss << "],\"speaker_distances_m\":[";
            for (int i = 0; i < 6; ++i) {
                ss << SafeJsonFloat((std::clamp)(settings.speaker_distances_m[i], 0.50f, 8.00f), 2.50f) << (i < 5 ? "," : "");
            }
            ss << "],\"speaker_angles_deg\":[";
            for (int i = 0; i < 6; ++i) {
                ss << SafeJsonFloat((std::clamp)(settings.speaker_angles_deg[i], -180.0f, 180.0f), 0.0f) << (i < 5 ? "," : "");
            }
            ss << "],\"custom_speaker_presets\":";
            WriteCustomSpeakerPresetsJson(ss, settings.custom_speaker_presets);
            ss << ",\"custom_dsp_profiles\":";
            WriteCustomDspProfilesJson(ss, settings.custom_dsp_profiles);
            ss << "}";
        }
        ss << "}";

        std::string json_str = ss.str();
        std::wstring wjson;
        if (g_pCoreWebView2) {
            int len = MultiByteToWideChar(CP_UTF8, 0, json_str.c_str(), -1, NULL, 0);
            if (len > 0) {
                wjson.resize(static_cast<size_t>(len), L'\0');
                MultiByteToWideChar(CP_UTF8, 0, json_str.c_str(), -1, &wjson[0], len);
            }
        }
        if (g_pWebview) {
            g_pWebview->dispatch([json_str = std::move(json_str), wjson = std::move(wjson)]() {
                if (!g_Running.load() || !g_pWebview) return;
                if (g_pCoreWebView2 && !wjson.empty()) {
                    g_pCoreWebView2->PostWebMessageAsJson(wjson.c_str());
                } else {
                    std::string js = "if(window.handleNativeTelemetry) window.handleNativeTelemetry(" + json_str + ");";
                    g_pWebview->eval(js);
                }
            });
        }
        if (!active_stream) {
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            TrimWorkingSetTree();
        }
    }
}

// ----------------------------------------------------------------------------
// Windows 11 EcoQoS Opt-Out (prevent 15.6 ms timer coalescing when minimized)
// ----------------------------------------------------------------------------
static void DisableWin11TimerThrottling() {
    struct HT306_PROCESS_POWER_THROTTLING_STATE {
        ULONG Version;
        ULONG ControlMask;
        ULONG StateMask;
    };
    constexpr int kProcessPowerThrottling = 4;
    constexpr ULONG kPowerThrottlingCurrentVersion = 1;
    constexpr ULONG kExecutionSpeed = 0x1;        // PROCESS_POWER_THROTTLING_EXECUTION_SPEED
    constexpr ULONG kIgnoreTimerResolution = 0x4; // PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION

    using SetProcessInformationFn = BOOL (WINAPI*)(HANDLE, int, LPVOID, DWORD);
    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    if (!hKernel32) return;
    auto pSetProcessInformation = reinterpret_cast<SetProcessInformationFn>(
        GetProcAddress(hKernel32, "SetProcessInformation")
    );
    if (!pSetProcessInformation) return;

    HT306_PROCESS_POWER_THROTTLING_STATE throttling{};
    throttling.Version = kPowerThrottlingCurrentVersion;
    throttling.ControlMask = kExecutionSpeed | kIgnoreTimerResolution;
    throttling.StateMask = 0; // Opt out of EcoQoS & timer resolution throttling while minimized
    pSetProcessInformation(GetCurrentProcess(), kProcessPowerThrottling, &throttling, sizeof(throttling));
}

// ----------------------------------------------------------------------------
// WinMain & Application Entry Point
// ----------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    // 0. Ensure single instance in user session so second launch activates existing window
    HANDLE hMutex = CreateMutexW(NULL, TRUE, L"Local\\HT306AudioBridgeSingleInstanceMutex");
    if (hMutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existingHwnd = FindWindowW(NULL, L"LG HT306 Audio Bridge \u2014 Direct I2S 96kHz Lossless");
        if (existingHwnd) {
            ShowWindow(existingHwnd, SW_SHOW);
            ShowWindow(existingHwnd, SW_RESTORE);
            SetForegroundWindow(existingHwnd);
        }
        CloseHandle(hMutex);
        return 0;
    }

    // Bind our process tree to a Job Object so Windows cleanly terminates only our own
    // child WebView2 processes when the OS closes our handle table at final process teardown.
    // IMPORTANT: Never call CloseHandle(hJob) manually while our process is still running,
    // because KILL_ON_JOB_CLOSE would synchronously terminate our own process before destructors run.
    HANDLE hJob = CreateJobObjectW(NULL, NULL);
    if (hJob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli)) ||
            !AssignProcessToJobObject(hJob, GetCurrentProcess())) {
            CloseHandle(hJob);
            hJob = NULL;
        }
    }

    // Opt out of Windows 11 EcoQoS timer coalescing so minimized tray streaming never stutters
    DisableWin11TimerThrottling();

    // 1. Initialize audio endpoint helper and sync visibility when RP2350 is absent
    // (When RP2350 is present, UsbTransport::WorkerLoop performs Open + SwitchToHT306 + EnumerateDevices once)
    ht306::audio::AudioPolicyManager::Instance().SyncEndpointNames();
    if (!g_UsbTransport.CheckHardwarePresence()) {
        ht306::audio::AudioPolicyManager::Instance().RestorePreviousDefault(g_State);
        ht306::audio::AudioEndpointHelper::EnumerateDevices(g_State);
    }
    LoadConfigFromDisk();
    {
        const uint32_t startup_sr = (g_State.sample_rate_mode.load() == ht306::SampleRatePreference::LOCK_48K) ? 48000u : 96000u;
        ht306::audio::AudioPolicyManager::Instance().ApplySampleRateToHT306Endpoints(g_State, startup_sr);
    }
    LogStartupSnapshot();
    FlushDiskLogs(true);
    g_UsbTransport.StartWorker();
    g_AudioCapture.Start();
    g_State.is_streaming.store(true);

    // 2. Start background policy worker thread (telemetry starts only after WebView2 is ready!)
    std::thread policy_thread(PolicyWorkerLoop);
    std::thread telemetry_thread;
    HDEVNOTIFY hDevNotify = NULL;

    // 3. Initialize WebView2 with low-RAM parameters
    try {
        // Enforce lowest possible memory constraints on Chromium WebView2
        SetEnvironmentVariableA("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
            "--disable-gpu "
            "--disable-gpu-compositing "
            "--disk-cache-size=1 --media-cache-size=1 --js-flags=\"--max-old-space-size=16 --optimize_for_size --lite-mode\" "
            "--renderer-process-limit=1 "
            "--disable-background-networking "
            "--disable-component-update "
            "--disable-sync "
            "--disable-features=TranslateUI,AutofillServerCommunication,CalculateNativeWinOcclusion,SpareRendererForSitePerProcess "
            "--disable-default-apps "
            "--disable-extensions --allow-file-access-from-files"
        );

        // debug = false to disable full Chromium DevTools backend (~60MB RAM savings)
        webview::webview w(false, nullptr);
        g_pWebview = &w;

        HICON hIconBig = NULL;
        HICON hIconSmall = NULL;

        // RAII guard ensures telemetry_thread joins & g_pCoreWebView2 releases BEFORE ~webview() calls CoUninitialize()
        struct WebViewComGuard {
            std::thread& telemetry;
            HDEVNOTIFY& dev_notify;
            HICON& icon_big;
            HICON& icon_small;
            ~WebViewComGuard() {
                SignalShutdown();
                if (telemetry.joinable()) {
                    telemetry.join();
                }
                g_MainHwnd.store(NULL, std::memory_order_release);
                g_pWebview = nullptr;
                if (g_pCoreWebView2) {
                    g_pCoreWebView2->Release();
                    g_pCoreWebView2 = nullptr;
                }
                if (dev_notify) {
                    UnregisterDeviceNotification(dev_notify);
                    dev_notify = NULL;
                }
                Shell_NotifyIconA(NIM_DELETE, &g_Nid);
                if (icon_big) { DestroyIcon(icon_big); icon_big = NULL; }
                if (icon_small) { DestroyIcon(icon_small); icon_small = NULL; }
            }
        } webview_guard{ telemetry_thread, hDevNotify, hIconBig, hIconSmall };

        w.set_title("LG HT306 Audio Bridge \xE2\x80\x94 Direct I2S 96kHz Lossless");
        w.set_size(1280, 840, WEBVIEW_HINT_NONE);

        HWND hwnd = (HWND)w.get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_UI_WINDOW);
        g_MainHwnd.store(hwnd, std::memory_order_release);
        if (hwnd) {
            constexpr WORD kAppIconId = 101;
            HINSTANCE hInst = GetModuleHandleW(NULL);
            hIconBig = static_cast<HICON>(LoadImageW(
                hInst, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
            hIconSmall = static_cast<HICON>(LoadImageW(
                hInst, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
            if (hIconBig) {
                SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIconBig));
                SetClassLongPtrW(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(hIconBig));
            }
            if (hIconSmall) {
                SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIconSmall));
                SetClassLongPtrW(hwnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(hIconSmall));
            }

            EnableImmersiveDarkMode(hwnd);

            // Frameless window: remove standard OS caption bar so only the inner UI header displays
            LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
            style &= ~WS_CAPTION;
            style &= ~WS_THICKFRAME;
            SetWindowLongPtrW(hwnd, GWL_STYLE, style);
            SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

            // Subclass main window (Unicode) to handle system tray, hotplug, and Sleep/Wake
            g_OrigWndProc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)TrayWndProc);

            // Register Shell_NotifyIconA
            ZeroMemory(&g_Nid, sizeof(g_Nid));
            g_Nid.cbSize = sizeof(NOTIFYICONDATAA);
            g_Nid.hWnd = hwnd;
            g_Nid.uID = 1;
            g_Nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
            g_Nid.uCallbackMessage = WM_TRAYICON;
            g_Nid.hIcon = hIconSmall ? hIconSmall : (hIconBig ? hIconBig : LoadIconA(NULL, IDI_APPLICATION));
            strcpy_s(g_Nid.szTip, sizeof(g_Nid.szTip), "LG HT306 Audio Bridge - 96kHz Lossless");
            Shell_NotifyIconA(NIM_ADD, &g_Nid);

            // Register for USB device hotplug notifications
            DEV_BROADCAST_DEVICEINTERFACE_A notificationFilter{};
            notificationFilter.dbcc_size = sizeof(DEV_BROADCAST_DEVICEINTERFACE_A);
            notificationFilter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
            hDevNotify = RegisterDeviceNotificationA(hwnd, &notificationFilter, DEVICE_NOTIFY_ALL_INTERFACE_CLASSES);
        }

        ICoreWebView2Controller* ctrl = (ICoreWebView2Controller*)w.get_native_handle(WEBVIEW_NATIVE_HANDLE_KIND_BROWSER_CONTROLLER);
        if (ctrl) {
            ctrl->get_CoreWebView2(&g_pCoreWebView2);
            if (g_pCoreWebView2) {
                ICoreWebView2_19* core19 = nullptr;
                if (SUCCEEDED(g_pCoreWebView2->QueryInterface(IID_ICoreWebView2_19, (void**)&core19)) && core19) {
                    core19->put_MemoryUsageTargetLevel(COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW);
                    core19->Release();
                }
            }
        }

        w.bind("nativePostCommand", [](std::string req) -> std::string {
            HandleNativeCommand(req);
            return "{\"status\":\"ok\"}";
        });

        std::string ui_path = ResolveUiHtmlPath();
        std::string ui_url = PathToUrl(ui_path);
        w.navigate(ui_url);

        // Start telemetry thread AFTER g_pWebview and g_pCoreWebView2 are fully initialized
        telemetry_thread = std::thread(TelemetryLoop);

        w.run();
        // WebViewComGuard stops telemetry, releases COM interface, unregisters notifications & tray BEFORE ~webview() calls CoUninitialize
    } catch (const webview::exception& e) {
        std::cerr << "WebView error: " << e.what() << std::endl;
        std::string err = e.what();
        if (err.empty()) {
            err = "Tidak dapat menginisialisasi WebView2 runtime.\nPastikan Microsoft Edge WebView2 Runtime terpasang dan tidak ada proses aplikasi yang menggantung.";
        }
        MessageBoxA(NULL, err.c_str(), "LG HT306 Audio Bridge", MB_ICONWARNING | MB_OK);
    } catch (const std::exception& e) {
        std::cerr << "Standard error: " << e.what() << std::endl;
        MessageBoxA(NULL, e.what(), "Application Error", MB_ICONERROR | MB_OK);
    }

    // 4. Final cleanup of non-WebView worker threads upon exit
    (void)SaveConfigToDisk();
    FlushDiskLogs(true);
    SignalShutdown();
    if (policy_thread.joinable()) {
        policy_thread.join();
    }
    JoinAuxThreads();

    g_AudioCapture.Stop();
    g_UsbTransport.StopWorker();
    g_UsbTransport.Close();

    // Restore Windows default playback ONCE during final cleanup (after workers have stopped)
    ht306::audio::AudioPolicyManager::Instance().SetManualVisibilityOverride(false);
    ht306::audio::AudioPolicyManager::Instance().RestorePreviousDefault(g_State);

    // Intentionally keep hJob open until final kernel process teardown so return 0 & C++ destructors run cleanly.
    (void)hJob;
    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }

    return 0;
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    return WinMain(GetModuleHandle(NULL), NULL, GetCommandLineA(), SW_SHOW);
}
