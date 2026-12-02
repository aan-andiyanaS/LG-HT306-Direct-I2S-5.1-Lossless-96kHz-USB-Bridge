# PRD & Technical Architecture: HT306 PC Audio Bridge Companion

🌐 **Language:** **English** | [Bahasa Indonesia](./05_PC_Audio_Bridge_PRD_and_Architecture.id.md)

[⬅️ Back to Main README](../README.md) | [Hardware & Mod Guide](./01_Hardware_Architecture_and_Mod_Guide.md) | [96 kHz Codec](./02_Lossless_96kHz_Codec_Specification.md) | [PIO 4-Lane & DMA](./03_PIO_4Lane_I2S_and_DualCore_DMA.md) | [JRiver Audio Topology](./06_JRiver_Audio_Data_Topology.md) | [Complete Architecture](./07_Complete_Architecture_and_Topology.md) | [Credits & Tech Stack](./08_Credits_and_Acknowledgments.md)

> [!NOTE]
> **PC Host Implementation Evolution:**
> This PRD defines the requirements and logical dataflow established during the initial Python prototype (`pc_streamer/`). For production, the desktop host has evolved into a high-performance C++17 native companion with a modern WebView2 interface (`pc_stream_app/`), documented in [ADR-003](./decisions/ADR-003_JUCE8_WebView2_Modern_Desktop_UI.md), [06. JRiver Audio Data Topology](./06_JRiver_Audio_Data_Topology.md), and [07. Complete Architecture and Topology](./07_Complete_Architecture_and_Topology.md).

---

## 1. Objective & Product Vision

Build an ultra-lightweight, high-performance **PC Companion Audio Bridge (`HT306 Audio Bridge`)** for Windows 10/11 that bridges desktop system audio and audiophile media players (JRiver, Foobar2000, Tidal) to the **LG HT306 Home Theater** powered by the **Waveshare RP2350-Zero** via an asynchronous **WinUSB Bulk Pipe**.

### The Core Problem Solved
Native USB Audio Class 2.0 (UAC2) over Full-Speed USB (12 Mbps) causes severe Windows DPC latency, whole-OS UI freezing, and audio engine crashes due to `usbaudio2.sys` timeout bugs. The **HT306 PC Audio Bridge** solves this permanently:
- **Zero Kernel Hang:** Communicates via standard Microsoft `WinUSB` (`winusb.sys`) in user-space.
- **Normal Windows Audio Experience:** Windows detects a dedicated playback endpoint (*"Speakers (LG HT306 Home Theater)"* via Virtual Audio Device / WASAPI Loopback). Users control volume via the Windows taskbar slider, keyboard media keys, and per-app volume mixer.
- **100% Bit-Perfect 96 kHz 5.1 Surround:** Employs real-time differential Golomb-Rice lossless packing (~716 KB/s vs 1.728 KB/s raw) with hardware ACK/NAK flow control and `< 5 ms` end-to-end latency.

---

## 2. System Architecture & End-to-End Data Flow

```mermaid
flowchart TD
    subgraph WIN["Windows 10/11 Host Audio Subsystem"]
        APP["Any Windows Application\n(YouTube, Spotify, Games, VLC, JRiver)"]
        VOL["Windows Audio Control\n(Taskbar Volume Slider & Media Keys)"]
        VDEV["Default Playback Device / Virtual Sink\n('LG HT306 Home Theater' via VB-Cable / WASAPI)"]
        APP --> VOL --> VDEV
    end

    subgraph BRIDGE["HT306 PC Audio Bridge Application (Native C++17 User Space — pc_stream_app)"]
        CAP["WASAPI Real-Time Capture + DSP Chain\n(48k/96k Sinc+ASRC, StudioSurroundShaper, Limiter,\nTime-Alignment 0..25ms, Lip-Sync 0..200ms, Topology)"]
        ENC["Opsi B Lossless Encoder & Hybrid ABR\n(Mid-Side, 0x7F Skip, Fine-Shift 1-bit, Verbatim 32..10b\nVBV 960 KB/s + EWMA + BBA + QPC Guard | Experiment Mode)"]
        USB_TX["WinUSB Async Bulk Transmitter (8-Slot OVERLAPPED)\n(Batch <= 6 Subframes / 3,584 B, EP 0x03 OUT + EP 0x83 IN)"]
        MON["Serial Diagnostic & Feedback Client\n(COMx CDC ACM + QPC Stall & Ring Telemetry)"]
        UI["Hallmark Swiss Console WebView2 (6 Tabs + 3D Stage)\n(%APPDATA%\\HT306Bridge\\config.json + System Tray)"]

        VDEV -->|"Audio Stream"| CAP
        CAP -->|"PCM24 Frames"| ENC
        ENC -->|"Lossless Packets (0xA55A)"| USB_TX
        MON <-->|"Telemetry & Controls"| UI
    end

    subgraph RP2350["Waveshare RP2350-Zero (USB Bridge Hardware — copy_to_ram SRAM)"]
        EP["WinUSB Bulk EP 0x03 OUT / EP 0x83 IN + CDC ACM"]
        C0["Core 0: USBCTRL_IRQ (512B RX Buf), 14B Stream Reassembler & EP 0x83 ACK"]
        C1["Core 1: Opsi B Lossless Unpacker (< 0.03 ms in SRAM)"]
        DMA["Chained Ping-Pong DMA (128 Blocks, Fast-Refill 16, Q16 Fade-In)"]
        PIO["PIO0 4-Lane Synchronous I2S (147.43 MHz Exact Integer Clock Lock)"]

        USB_TX -->|"USB Cable (WinUSB)"| EP
        EP --> C0 --> C1 --> DMA --> PIO
        C0 -.->|"Queue Feedback & Stats"| MON
    end

    subgraph HT306["LG HT306 Home Theater Hardware"]
        PS["IC602: Pulsus PS9850 (69-Band EQ + ASRC 192kHz)"]
        TAS["IC701/IC702: TI TAS5352 (330W RMS Class-D)"]
        SPK["6x Speakers: Front L/R, Surround L/R, Center, Subwoofer (5.1)"]

        PIO -->|"BCK, LRCK, ADATA0/1/2/3"| PS
        PS --> TAS --> SPK
    end
```

---

## 3. Functional Specifications (FR)

### FR-01: Windows Audio Capture Engine (WASAPI)
* **Modes Supported:**
  1. **Virtual Device Sink Mode (Recommended):** Captures from a virtual endpoint (e.g. VB-CABLE WHQL driver) mapped as default playback device. Isolates HT306 audio from laptop/monitor speakers.
  2. **System Loopback Mode (Zero-Install):** Captures audio directly from the active default audio render endpoint via `AUDCLNT_STREAMFLAGS_LOOPBACK`.
* **Latency Profile:** Uses event-driven buffering with buffer durations between `3 ms` and `10 ms`.
* **Formats Handled:** Accepts 48.000 Hz and 96.000 Hz, 16-bit, 24-bit, and 32-bit float PCM; normalizes seamlessly to 24-bit signed PCM integers for the encoder.

### FR-02: Device Auto-Discovery & 8-Slot Async WinUSB Bulk Transport
* **Target Hardware ID:** `VID: 0x2E8A`, `PID: 0x4306`.
* **Interface:** Interface 2 (Vendor Class), Endpoint `0x03` OUT (Audio Bulk Transfer, **`8` asynchronous `OVERLAPPED` TX slots**, batched up to **`6 subframes / 3,584 B`**) and Endpoint `0x83` IN (USB Feedback for *closed-loop Micro-ASRC*, *Integer Clock Lock*, and BBA queue control).
* **Connection & Stall Lifecycle:**
  - Auto-detects device insertion, removal, and Windows Sleep/Resume transitions (`HandleSystemResume()` cancels/drains pending `OVERLAPPED` I/O safely).
  - Measures USB host scheduling stall debt via `QueryPerformanceCounter` (`>= 10 ms` cumulative / `>= 16 ms` single wait, `-3 ms` decay).

### FR-03: Opsi B Lossless Compression & Hybrid ABR (`AdaptiveUsbBudgetController`)
* **Frame Size:** 48 samples per channel per sub-frame (`0.5 ms` @ 96 kHz, `1.0 ms` @ 48 kHz).
* **Opsi B Compression Tools:** Adaptive Order `0/1/2/4` predictors, `0x7F` Silent-Channel Skip (`0` bits), Pairwise Mid-Side Stereo (`FL/FR`, `SL/SR`), 1-bit Fine-Shift (`0..15` via `flags[7:5]` + `rice_k[0]` Bit 7), and Packed Verbatim fallback (`32b 1,166 B / 24b 878 B / 16b 590 B / 12b 446 B / 10b 374 B`).
* **Hybrid ABR Guarantee (`<= 960 KB/s`):** Combines **VBV Leaky-Bucket** (`960 KB/s` drain, `8,192 B` 1-bit / `16,384 B` 2-bit step-down), **Slow EWMA** (`> 1,040 KB/s`), **RP2350 BBA** (`Q < 24` / `< 12` / `>= 42`), and **QPC TX Stall** signals. Audio stays **24-bit bit-exact** under normal headroom, trims in **1-bit fine increments with TPDF dither** down to a **`16-bit` floor** under sustained load, and recovers after **`1,500 ms`** stability (`<= 950 / <= 915 KB/s`), with manual **`Mode Experiment` (`1..24 bit`)** bypass available in UI.

### FR-04: Bit-Perfect Integrity, DSP Filter Chain & Persistence
* **Audiophile Pass-Through (Bit-Perfect Mode):** Bypasses gain, biquads, fold-down, time-alignment, and lip-sync delay completely, delegating clock sync to RP2350 hardware **Hysteretic PLL** (`48k step=2`, `96k step=1`).
* **Desktop & Direct DSP Filters:** Includes `StudioSurroundShaper` Butterworth biquads (`LFE 24–110 Hz`, `Surround 120 Hz–6.5 kHz + 15 ms Haas` or discrete `24 Hz HPF + 12 kHz air LPF`), `ApplyOutputTopology` (`2.0..5.1`), `tanh()` soft limiter, spatial Time-Alignment (`0..25 ms`), **AV Lip-Sync Delay (`0–200 ms`)**, and **Micro-ASRC** locked to `EP 0x83`.
* **Configuration Persistence:** Settings persist automatically to `%APPDATA%\HT306Bridge\config.json` (profiles, routing matrix, speaker geometry, `experiment_mode` / `experiment_bit_depth`, sample rate lock, language) and restore on startup.

### FR-05: Real-Time Diagnostic & Serial HUD
* Connects concurrently to CDC ACM Serial (`COM4`) to poll RP2350 real-time status:
  - Hardware heartbeat counter and uptime.
  - Ring buffer watermark percentage and underrun/overrun tally.
  - Active sample rate confirmation (48 kHz vs 96 kHz).

---

## 4. Production Tech Stack & Directory Structure (`pc_stream_app/`)

### Production Tech Stack
* **Native Host & Audio Engine:** C++17 (`ht306_desktop_app.exe`), Win32 + COM (`ole32.dll` / `mmdeviceapi.h` / `audioclient.h`) running on an **MMCSS `Pro Audio`** priority capture thread with `< 35 MB` RAM overhead.
* **USB Communication:** Direct native `winusb.dll` + `setupapi.dll` (**`8-slot` asynchronous `OVERLAPPED` I/O**, driverless via firmware Microsoft OS 2.0 descriptors).
* **Desktop UI:** **Microsoft Edge WebView2** rendering a single-file bundled **Hallmark v2.0.0 Swiss Console** (`6 tabs`: Dashboard, Mixer, Routing Matrix, 3D Point-Cloud Acoustic Test, Profiles & Experiment Mode, System & Diagnostics) assembled via `bundle_ui.py`.
* **Legacy Prototype (`pc_streamer/`):** Python 3.10+ prototype & C test harness kept for protocol verification and reference.

### Production Host Layout
```text
pc_stream_app/
├── CMakeLists.txt                   # C++17 desktop companion + GoogleTest-free CTest unit targets
├── src/
│   ├── main_webview.cpp             # Win32 host window, WebView2 JSON-RPC, PolicyWorker, Sleep/Wake hooks
│   ├── app_state.h / .cpp           # Thread-safe POD DSP snapshots, telemetry, logs & config persistence
│   ├── audio_capture.h / .cpp       # WASAPI eCapture/eRender loop, 6-ch filter chain & USB batch dispatch
│   ├── audio_rate_dsp.h             # Polyphase Blackman Sinc/ASRC, StudioSurroundShaper, Hybrid ABR
│   ├── usb_transport.h / .cpp       # 8-slot async OVERLAPPED WinUSB EP 0x03/0x83 + QPC stall + CDC monitor
│   ├── audio_policy_manager.h/.cpp  # COM IPolicyConfig VB-Cable auto-activation & hotplug default switch
│   └── audio_endpoint_helper.h/.cpp # Windows MMDevice endpoint enumeration
├── tools/bundle_ui.py               # CSS/JS minifying & single-file index.html verifier/assembler
├── ui/                              # Swiss Console HTML/CSS/JS modular source (6 tabs + 3D Stage Canvas)
└── tests/test_audio_rate_dsp.cpp    # Unit tests: resampler, shaper, ABR VBV/EWMA/BBA/QPC & codec
```

---

## 5. Build & Verification Commands

```powershell
# 1. Configure & build Native C++17 Desktop App (w64devkit / Ninja)
cmake -B pc_stream_app/build -S pc_stream_app -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build pc_stream_app/build --target ht306_desktop_app test_audio_rate_dsp

# 2. Bundle single-file UI & verify asset integrity
python pc_stream_app/tools/bundle_ui.py --inline-scripts --verify

# 3. Run C++ DSP/ABR/Codec unit tests + End-to-End Python codec/PIO suite
ctest --test-dir pc_stream_app/build --output-on-failure
python tests/verify_end_to_end.py
```

*(See [04. Build, Flash, and JRiver Setup](./04_Build_Flash_and_JRiver_Setup.md) for complete `PATH` instructions including `arm-none-eabi-gcc` firmware builds and `test_lossless_codec`.)*

---

## 6. Code Style Conventions

- **Clean Code:** Small functions doing one thing at one abstraction level. Verb naming for operations, noun naming for state contexts.
- **Ponytail Ladder:** Leverage native Windows DLLs (`winusb.dll`, `ole32.dll`) before installing third-party frameworks. Minimal footprint, maximum reliability.
- **Type Annotations:** Full type hints on all public functions.

```python
# Example: Non-blocking WinUSB write chunk
def write_bulk_packet(pipe_handle: int, packet_bytes: bytes, timeout_ms: int = 50) -> bool:
    """Send a single lossless audio packet to RP2350 Vendor Bulk OUT endpoint."""
    if not packet_bytes:
        return False
    # ponytail: direct WinUsb_WritePipe call avoids external libusb runtime dependency
    bytes_written = ctypes.c_ulong(0)
    success = winusb.WinUsb_WritePipe(
        pipe_handle,
        ENDPOINT_VENDOR_OUT,
        packet_bytes,
        len(packet_bytes),
        ctypes.byref(bytes_written),
        None
    )
    return bool(success and bytes_written.value == len(packet_bytes))
```

---

## 7. Boundaries

| Category | Rules |
| :--- | :--- |
| **Always Do** | Verify CRC-8 on generated packets; flush buffers on sample rate switch; handle USB unplug gracefully; report dropped frame count. |
| **Ask First** | Adding external heavy audio frameworks (e.g. PortAudio / JUCE); changing sync word (`0xA55A`); modifying channel mapping order. |
| **Never Do** | Perform lossy compression; perform audio mixing/upmixing (must preserve direct bit-perfect pass-through); install unsigned kernel drivers. |

---

## 8. Success Criteria & Definition of Done

1. **Zero PC Lag:** Running the bridge application causes 0% Windows UI stutter, zero DPC latency spikes, and 0 dropped frames during 2 hours of continuous playback.
2. **Audio Bit-Perfectness:** Verified mathematically with 0 bit errors on test sweeps.
3. **Latency:** End-to-end sound delivery delay is under `10 ms` (imperceptible lipsync delay in movies).
4. **Bandwidth:** USB transfer throughput remains strictly below `850 KB/s`.
5. **Windows Integration:** Volume slider and mute buttons on Windows control the audio volume seamlessly.
