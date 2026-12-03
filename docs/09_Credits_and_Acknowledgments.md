# 9. Project Credits, Inspirations & Technology Stack

🌐 **Language:** **English** | [Bahasa Indonesia](./09_Credits_and_Acknowledgments.id.md)

[⬅️ Back to Main README](../README.md) · Previous: **[8. Build, Flash & Host Setup](./08_Build_Flash_and_Host_Setup.md)** · [System Topology](./01_System_Architecture_and_Topology.md) · [Hardware Mod](./02_Hardware_Architecture_and_Mod_Guide.md) · [Codec Spec](./05_Lossless_Codec_Specification.md) · [ABR Filters](./06_Adaptive_ABR_and_Safety_Filters.md)

This document records the foundational inspirations, prior-art projects, architectural design rationale, and the complete inventory of hardware silicon, embedded software, PC libraries, visual/UI assets (icons & typography), and developer toolchains utilized to build the **LG HT306 USB Direct-I2S Hi-Res Audio Bridge**.

---

## 9.1. 💡 Project Background, Inspirations & Prior Art

### 1. Upcycling & Preserving Classic Home Theater Systems
5.1-channel DVD Home Theater systems from the 2010s, such as the **LG HT306 (`HT306PD` / `HT306SU` / `HT306SF`)**, feature discrete, high-performance Class-D power stages and digital audio signal processors:
* The mainboard couples a **Pulsus PS9850** digital processor (featuring internal 32-bit math, a 69-band biquad parametric EQ, and multi-channel PWM modulation) with a pair of **Texas Instruments TAS5352** power stage amplifiers driven by a high-voltage rail ($P_{\text{VDD}} \approx 35\text{V}$).
* Despite this robust acoustic hardware, these units are frequently discarded or left idle because **they lack modern HDMI ARC, optical S/PDIF, or USB multi-channel digital audio inputs**. Their sole external input is an analog stereo RCA pair (2.0) on the rear panel, drastically limiting their true 5.1 potential.
* **Core Inspiration:** Trace the official schematic of the **LG EAX63554302** mainboard, physically decouple the outdated MediaTek DVD processor from the I2S lines, and inject pure, bit-exact digital audio directly from a modern PC without double ADC-DAC conversion losses. This project transforms a vintage home theater system into a high-grade **Studio Master 5.1 Surround Sound Card (96 kHz 24-bit)** without requiring expensive modern AV receivers.

### 2. Open-Source Prior Art & Codec Foundations
* 🔌 **[`tierneytim/Pico-USB-audio`](https://github.com/tierneytim/Pico-USB-audio):** Pioneered 8-channel multi-lane I2S transmission on Raspberry Pi Pico (`48 kHz`), which we expanded with a `Core 1` SRAM lossless unpacker to sustain **`96 kHz / 24-bit 5.1`** over USB 1.1 Full-Speed.
* 🗜️ **[`xiph/flac`](https://github.com/xiph/flac) & [`dbry/WavPack`](https://github.com/dbry/WavPack):** Provided the mathematical foundations for fixed linear polynomial prediction (`Order 0/1/2/4`), *Mid-Side* stereo correlation, *Wasted-Bits* removal, and *Golomb-Rice* entropy residual coding.
* ⚡ **[`raspberrypi/pico-extras`](https://github.com/raspberrypi/pico-extras) & [`hathach/tinyusb`](https://github.com/hathach/tinyusb):** Reference architecture for *Chained Ping-Pong DMA + PIO* audio buffering and composite WinUSB/CDC device descriptors on the `RP2350`.

### 3. Bit-Perfect Audiophile Standards & JRiver Media Center
* Driven by the audiophile standard for absolute signal fidelity (*bit-exact playback*), this system preserves data integrity from the PC playback engine down to the speaker PWM stage.
* **JRiver Media Center**—with its **64-bit float DSP Studio**, parametric EQ, and bass management (*Room Correction*)—served as the reference player for verifying dynamic range, WASAPI Exclusive decoupling, and 6-channel mapping accuracy.

---

## 9.2. 🛠️ Comprehensive Technology Stack

### 🔌 A. Hardware & Silicon Platform

| Component / Silicon | Manufacturer / Specifications | Project Role |
| :--- | :--- | :--- |
| **RP2350-Zero** | Waveshare / Raspberry Pi Ltd | Primary microcontroller: Dual ARM Cortex-M33 @ 150 MHz (`147.428571 MHz` exact audio lock), 520 KB SRAM, USB 1.1 Full-Speed controller, dual-core execution, PIO hardware state machines. |
| **Pulsus PS9850** (`IC602`) | Pulsus Technologies | Digital Audio Processor & 6-Ch PWM Modulator on the HT306 mainboard: Direct 4-lane I2S input, 69-band biquad EQ, master/channel volume control, 19.2 MHz crystal (`X602`). |
| **TAS5352** (`IC701`, `IC702`) | Texas Instruments | Dual High-Performance Class-D Power Stage Amplifiers powered by $P_{\text{VDD}} = 34.8\text{V}$–$37.35\text{V}$ DC rails (`330W RMS` total system output). |
| **SN74LVC244A** | Texas Instruments | Octal Buffer/Line Driver with 3-state outputs and $I_{\text{off}}$ partial-power-down protection: Isolates `IC602` from parasitic back-powering when the HT306 is off or in standby. |
| **74LVC157** *(Dual-Mode Option)* | NXP / TI | Quad 2-input high-speed multiplexer for seamless hardware switching between the factory DVD player and PC USB mode via `GP8`. |
| **MediaTek MT1389** (`IC501`) | MediaTek Inc | Factory DVD SoC: I2S outputs disconnected via lifted damping resistors (`R648, R647, R631..R633`) while keeping `I2C` control active for remote EQ & volume. |
| **CS5346-CQZ** (`IC201`) & **`278R33`** (`IC102`) | Cirrus Logic / KEC | Mainboard stereo AUX/Tuner ADC (`IC201`, cleanly bypassed during PC Direct-I2S) and switched `VCC33` (`3.28V`) regulator (`IC102`) monitored for anti-backpowering protection. |
| **LC87F5M64A** (`IC101`) | Sanyo / ON Semiconductor | Mainboard Audio MICOM: Manages power sequencing, IR remote decoding, `AUX` mode switching, and `I2C` register setup of `IC602`. |
| **WS2812B Smart RGB LED** | Worldsemi | Onboard status indicator on pin `GP16` (🔵 Blue = Standby, 🟢 Green = 48 kHz, 🟣 Purple = 96 kHz, 🔴 Red = Error). |

---

### ⚙️ B. Embedded Firmware Architecture (`firmware/`)

| Technology / Library | Version / License | Project Role |
| :--- | :--- | :--- |
| **Raspberry Pi Pico SDK** | v2.3.1 (`BSD-3-Clause`) | Core C/C++ firmware foundation, HAL, memory barriers (`__dmb()`), `copy_to_ram` SRAM execution, and dual-core orchestration (`multicore_launch_core1`). |
| **TinyUSB** | v0.18.0+ (`MIT License`) | Lightweight open-source USB device stack implementing USB Composite Device (`WinUSB` Vendor Bulk + `CDC ACM` Serial Monitor). |
| **Microsoft OS 2.0 Descriptors** | Microsoft Standard | Embedded BOS & MS OS 2.0 platform descriptors enabling automatic Windows 10/11 PnP binding to `winusb.sys` without Zadig. |
| **Adaptive Multi-Stage Codec** | Custom Open-Source (`MIT`) | Real-time lossless compression: `16-in-24` auto-shift, `Order-4/1/2/0` predictors, `0x7F` Silent Skip, Pairwise Mid-Side Stereo, `0..15` 1-bit Fine-Shift, and Packed Verbatim (`32..10-bit`). |
| **PIO Assembly (`i2s_multi.pio` & `ws2812.pio`)** | Custom Assembly (Pico PIO) | Cycle-exact 32-bit state machines driving 4-lane synchronous I2S on falling `BCK` (`64 × Fs`) and single-wire `WS2812B` RGB LED signaling. |
| **Chained Ping-Pong DMA** | RP2350 Hardware DMA | Circular SPSC DMA chaining (`Prefill 64`, `Fast-Refill 16`, `Q16` Fade-In, `g_silence_block`, Hysteretic PLL vs Integer Clock Lock). |

---

### 💻 C. Host Desktop Application (`pc_stream_app/`)

| Component / Subsystem | Technology / License | Project Role |
| :--- | :--- | :--- |
| **C++17 Desktop Companion** | Native Win32 / C++17 | Standalone, thread-safe host bridge with minimal footprint (`< 35 MB` RAM) compiled natively via GCC/MSVC without heavy GUI frameworks. |
| **`webview/webview`** | **MIT License** *(Serge Zaitsev & Steffen André Langnes)* | Lightweight header-only C/C++ wrapper ([`third_party/webview/webview.h`](../pc_stream_app/third_party/webview/webview.h)) binding the native Win32 window to Microsoft Edge WebView2. |
| **Microsoft Edge WebView2 SDK** | Microsoft (`WebView2` License) | Embedded Chromium GUI runtime using Windows 10/11's system WebView2 (`third_party/webview2/`). |
| **Windows Core Audio, MMCSS & DWM** | Windows SDK (`ole32`, `mmdeviceapi`, `avrt`, `dwmapi`) | Event-driven WASAPI capture (`IAudioCaptureClient`), MMCSS **`Pro Audio`** real-time thread priority (`avrt.dll`), and native dark window chrome (`dwmapi.dll`). |
| **Microsoft WinUSB (`winusb.dll`)** | Windows Kernel Usermode API | Direct **`8-slot` asynchronous `OVERLAPPED`** transfer on `EP 0x03 OUT` + `EP 0x83 IN` feedback with QPC stall debt tracking, bypassing `usbaudio2.sys`. |
| **VB-Audio Virtual Cable** | VB-Audio Software | Virtual audio tunnel separating the playback endpoint (`eRender`) for player exclusive locks from the recording loopback endpoint (`eCapture`). |
| **Windows Audio Policy Manager** | COM `IPolicyConfig` & Registry | Internal C++ module managing endpoint names, forcing capture pins active, and handling automatic default device switching on hotplug. |
| **Multi-Channel DSP & Hybrid ABR Engine** | Pure C++17 (`audio_rate_dsp.h`) | Multi-format decoder (`F32/PCM16/24/32`), 64-phase Polyphase Blackman Sinc + Micro-ASRC, `StudioSurroundShaper` Butterworth biquads + `15 ms` Haas, `ApplyOutputTopology`, `tanh()` soft limiter, Time-Alignment, and **7-Stage Hybrid ABR + Experiment Mode**. |

---

### 🎨 D. Icons, UI Design System & Typography

| Visual Asset / Design Element | Origin / License | Usage in Project |
| :--- | :--- | :--- |
| **Custom Inline `<svg>` Iconography & Logo** | In-House Vector Assets (`MIT`) | Offline zero-dependency SVG brand mark (`#brand-logo-svg`), channel indicators, mixer/routing icons, and telemetry glyphs embedded cleanly inside `pc_stream_app/ui/`. |
| **Desktop Application Icon (`ht306.ico`)** | Custom Resource (`ht306.rc`) | Native Win32 executable, taskbar, and window titlebar icon ([`pc_stream_app/resources/ht306.ico`](../pc_stream_app/resources/ht306.ico)). |
| **Hallmark v2.0.0 Swiss Console (`SPA`)** | HTML5 / CSS3 (`oklch`) / Vanilla ES6 JS | 6-tab responsive console (`Dashboard`, `Mixer`, `Routing Matrix`, `3D LiDAR Stage`, `Profiles & Experiment Mode`, `System & Logs`) assembled single-file via `bundle_ui.py`. |
| **Typography (`Plus Jakarta Sans` & `JetBrains Mono`)** | SIL Open Font License (`OFL 1.1`) | Primary Swiss UI sans-serif & aligned telemetry monospace stack (with clean native OS fallback to `Segoe UI` & `Cascadia Mono` / `Consolas` when offline). |
| **Prototype Icons (`Material Symbols Outlined`) & `Google Stitch`** | Google (`Apache 2.0`) | Used during initial UI prototyping (`pc_streamer/stitch_design_system_implementation/` and `*.prototype.html`) before migrating production UI to offline inline SVGs. |

---

### 🔧 E. Developer Tools, Testing & Verification

| Tool / Framework | Version / Role | Usage in Project |
| :--- | :--- | :--- |
| **Arm GNU Toolchain & Pico Tools** | `arm-none-eabi-gcc` `15.2` / `picotool` | Cross-compilation of ARM Cortex-M33 firmware and `.uf2` image packaging (`firmware/CMakeLists.txt`). |
| **CMake, Ninja & `w64devkit`** | CMake `3.20+` / Ninja / MinGW-w64 GCC | Native Windows C++17 compilation (`ht306_desktop_app.exe`) and build automation without requiring Visual Studio bloat. |
| **Python 3 & NumPy** | Python `3.10+` | End-to-end verification (`tests/verify_end_to_end.py`), UI bundler (`bundle_ui.py`), Mermaid/doc validator, and NumPy prototype (`pc_streamer/`). |
| **CTest & Automated Test Suites** | Host Unit & E2E Suites | C++ DSP/ABR tests (`test_audio_rate_dsp`), C codec/DMA tests (`test_lossless_codec`), and Python bit-exact PIO/USB simulation. |
| **Playwright MCP & Graphify** | Verification & Codebase Audit | Automated headless WebView2 / UI smoke testing and knowledge-graph architecture auditing. |
| **Antigravity AI Agent** | Google DeepMind | Architecture orchestration, specification authoring, surgical implementation, adversarial code review, and documentation verification. |

---

## 9.3. 🎵 Supported Media Players & Ecosystem

This audio bridge has been tested and verified across major playback environments:
1. **JRiver Media Center (DSP Studio):** Bit-perfect streaming via **WASAPI Exclusive**, room acoustic correction, crossover management, and 64-bit float internal processing.
2. **Foobar2000 & Tidal / Hi-Res Players:** Audiophile playback via WASAPI output components or exclusive sinks.
3. **VLC Media Player & Kodi:** High-definition video playback with discrete 5.1 surround PCM output (decoded Dolby Digital, DTS, AAC 5.1, FLAC 5.1).
4. **Daily Streaming & Gaming:** YouTube, Spotify, Netflix, Disney+, and PC games via standard Windows Shared Audio.

---

## 9.4. 🙏 Acknowledgments & Credits

* **Raspberry Pi Foundation:** For engineering the `RP2040` / `RP2350` silicon architecture, Pico SDK, and cycle-accurate PIO subsystem.
* **Waveshare Electronics:** For designing the compact `RP2350-Zero` hardware module used as the USB-to-I2S bridge controller.
* **LG Electronics:** For building the durable Class-D **LG HT306** audio hardware and publishing detailed *Service Manual* schematics (`EAX63554302`).
* **Vincent Burel (VB-Audio Software):** For developing **VB-Audio Virtual Cable**, enabling clean dual-pin audio routing on Windows.
* **Pulsus Technologies, Texas Instruments & Cirrus Logic:** For the **`PS9850`**, **`TAS5352`**, **`SN74LVC244A`**, and **`CS5346`** ICs powering the amplification and protection stages.
* **Open-Source Upstream Authors (`TinyUSB`, `webview/webview`, `Pico-USB-audio`, `FLAC`, `WavPack`):** For foundational open-source libraries, descriptors, and mathematical prior art.

---

## 9.5. 📜 License

All original firmware source code, desktop companion source code, UI icons/assets, test suites, and technical documentation within this repository are released under the:

**[MIT License](../LICENSE)**  
Copyright (c) 2026 LG HT306 Audio Bridge Project Contributors.

*(Third-party components remain under their respective licenses, including `Pico SDK` BSD-3-Clause, `TinyUSB` MIT, `webview/webview` MIT, and `Microsoft.Web.WebView2` SDK license notices under `pc_stream_app/third_party/`.)*
