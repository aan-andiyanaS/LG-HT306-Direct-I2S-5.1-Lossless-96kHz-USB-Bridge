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

    subgraph BRIDGE["HT306 PC Audio Bridge Application (User Space)"]
        CAP["WASAPI Real-Time Capture Client\n(Event-Driven, 48k/96k PCM, Micro-ASRC & Lip-Sync 0..200 ms)"]
        ENC["Real-Time Adaptive Delta-Rice Encoder\n(Order 0/1/2/4 + Wasted-Bits + TPDF Guard, 48 Samples, CRC-8)"]
        USB_TX["WinUSB Async Bulk Transmitter (4-Slot Overlapped)\n(Batch: 10 Subframes / 4096 B, EP 0x03 OUT + EP 0x83 IN Feedback)"]
        MON["Serial Diagnostic & Heartbeat Client\n(Reads COM4 CDC ACM, Real-time Watermark & Stats)"]
        UI["WebView2 UI / System Tray + config.json\n(Sample Rate, Throughput, Volume, Delay, Buffer Health)"]

        VDEV -->|"Audio Stream"| CAP
        CAP -->|"Raw PCM Frames"| ENC
        ENC -->|"Lossless Packets (0xA55A)"| USB_TX
        MON <-->|"Diagnostics"| UI
    end

    subgraph RP2350["Waveshare RP2350-Zero (USB Bridge Hardware)"]
        EP["WinUSB Bulk EP 0x03 OUT / 0x83 IN + CDC ACM"]
        C0["Core 0: USB Task, Feedback Queue & 64-Byte Reassembler"]
        C1["Core 1: Lossless Unpacker (< 0.03 ms in SRAM)"]
        DMA["Chained Ring Buffer DMA Ping-Pong (128 Blocks)"]
        PIO["PIO0 4-Lane Synchronous I2S Engine (48 / 96 kHz)"]

        USB_TX -->|"USB Cable (WinUSB)"| EP
        EP --> C0 --> C1 --> DMA --> PIO
        C0 -.->|"Heartbeat & Stats"| MON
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

### FR-02: Device Auto-Discovery & WinUSB Bulk Transport
* **Target Hardware ID:** `VID: 0x2E8A`, `PID: 0x4306`.
* **Interface:** Interface 2 (Vendor Class), Endpoint `0x03` OUT (Audio Bulk Transfer, batched up to 10 subframes / 4096 B) and Endpoint `0x83` IN (USB Feedback for *closed-loop Micro-ASRC* in Desktop Mode).
* **Connection Lifecycle:**
  - Auto-detects device insertion and removal.
  - Automatically re-establishes pipe without crashing if USB cable is detached.
  - Employs non-blocking asynchronous I/O with circular chunk buffer and safe async drain guards.

### FR-03: Real-Time Delta-Rice Lossless Packing
* **Frame Size:** 48 samples per channel per sub-frame (`0.5 ms` @ 96 kHz, `1.0 ms` @ 48 kHz).
* **Packet Structure (`HT306_LosslessHeader_t` — 14 Bytes):**
  ```
  [Sync Word: 0xA55A (2B)] [Packet Len (2B)] [Seq (1B)] [Flags (1B)] [NumFrames (1B)]
  [Rice K: 6B] [Payload CRC-8: 1B] [Anchor Samples: 18B] [Bitstream Residuals: ~300-450B]
  ```
* **Throughput Guarantee (`<= 680 KiB/s`):** Enforces USB 1.1 TT ceiling at `<= 348 B/pkt @ 96 kHz` and `<= 696 B/pkt @ 48 kHz`. Within the ceiling, audio streams at **full 24-bit (*bit-exact*)**; during dense extreme transients exceeding the ceiling, the encoder steps down in 2-bit increments (`shift_code 1..7`, e.g., `22-bit` / `20-bit`) with **TPDF dither** and **~60 ms hysteresis**, automatically recovering to full 24-bit afterward.

### FR-04: Bit-Perfect Integrity, Synchronization & Persistence
* **Audiophile Pass-Through (Bit-Perfect Mode):** Samples bypass gain/DSP/lip-sync delay completely, while clock synchronization is driven by RP2350 hardware **Hysteretic PLL** (`48k step=2`, `96k step=1`).
* **Desktop Mode Processing:** Supports per-channel gain, *Studio Surround Shaper*, **AV Lip-Sync Delay (`0–200 ms`, 6-ch circular buffer)**, and **Micro-ASRC** driven by EP `0x83` queue feedback.
* **Configuration Persistence:** Application settings (mode, profile, `active_device_id`, volume, sample rate mode, limiter, `lip_sync_delay_ms`, routing preset/map, trims/mutes/solos/phase) persist automatically to `%APPDATA%\HT306Bridge\config.json` and restore on startup.

### FR-05: Real-Time Diagnostic & Serial HUD
* Connects concurrently to CDC ACM Serial (`COM4`) to poll RP2350 real-time status:
  - Hardware heartbeat counter and uptime.
  - Ring buffer watermark percentage and underrun/overrun tally.
  - Active sample rate confirmation (48 kHz vs 96 kHz).

---

## 4. Tech Stack & Directory Structure

### Tech Stack
* **Language & Core:** Python 3.10+ (Primary CLI/GUI Engine) with C++20 fallback core (`pc_streamer`).
* **Audio Capture:** Windows Native WASAPI via `ctypes` (direct `ole32.dll` / `mmdeviceapi.h` COM interface) or lightweight `soundcard`.
* **USB Communication:** Direct `winusb.dll` and `setupapi.dll` (100% native Windows built-in; **no external drivers or zadig required**).
* **Executable Build:** Standalone single-file `.exe` via PyInstaller (Zero Python installation required for end-users).

### Project Layout
```text
pc_streamer/
├── CMakeLists.txt                 # Native C++ build configuration
├── src/
│   ├── main.c                     # Standalone C streamer test harness
│   └── (C++ implementation)
├── ht306_bridge/                  # Python-based Companion Application
│   ├── __init__.py
│   ├── app.py                     # Main application entry point & CLI/GUI
│   ├── audio_capture.py           # WASAPI Loopback / Virtual Sink capture client
│   ├── lossless_encoder.py        # Real-time Delta-Rice 96 kHz 24-bit encoder
│   ├── winusb_transport.py        # Native winusb.dll wrapper for RP2350 bulk endpoint
│   ├── cdc_monitor.py             # COM4 serial diagnostics reader
│   └── ui_tray.py                 # System Tray icon & status HUD
├── run_bridge.bat                 # One-click launch script
└── tests/
    └── test_bridge_loopback.py    # Automated audio loopback pipeline test
```

---

## 5. Commands

```powershell
# 1. Run Bridge Application in development mode
python pc_streamer/ht306_bridge/app.py

# 2. Run with specific mode (e.g. System Loopback or Virtual Cable)
python pc_streamer/ht306_bridge/app.py --device "CABLE Output" --rate 96000

# 3. Verify End-to-End Encoding & USB Pipe
python tests/verify_end_to_end.py

# 4. Package into standalone Windows Executable (ht306_bridge.exe)
pyinstaller --onefile --name "HT306_Audio_Bridge" pc_streamer/ht306_bridge/app.py
```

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
