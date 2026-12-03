# 8. Firmware Build (`.uf2`), PC Desktop App Build (`.exe`), RP2350-Zero Flashing, Testing, & Host Setup

🌐 **Language:** **English** | [Bahasa Indonesia](./08_Build_Flash_and_Host_Setup.id.md)

[⬅️ Back to Main README](../README.md) · Previous: **[7. RP2350 PIO 4-Lane I2S & DMA](./07_RP2350_PIO_I2S_and_DualCore_DMA.md)** · Next: **[9. Credits & Acknowledgments](./09_Credits_and_Acknowledgments.md)**

This document provides a step-by-step guide to compiling the **`Waveshare RP2350-Zero`** firmware (`.uf2`), flashing the board, building the native **PC Desktop Companion App (`ht306_desktop_app.exe`)**, running all automated verification test suites, and configuring `VB-Cable` and **JRiver Media Center (`DSP Studio`)** for bit-perfect multichannel playback.

---

## 8.1. Firmware Compilation (`.uf2`)

### Prerequisites
* **Raspberry Pi Pico SDK** version **`2.0.0`** or higher (with native `RP2350` / `pico2` target support).
* **CMake** `>= 3.20`, **Ninja**, and the **ARM GNU Toolchain (`arm-none-eabi-gcc`)** — readily configured via the official **Raspberry Pi Pico** extension in Visual Studio Code (typically under `%USERPROFILE%\.pico-sdk\`).

### Compilation Commands (PowerShell)
```powershell
# (Optional if the Pico SDK toolchain is not on your system PATH)
$env:PICO_SDK_PATH = "$env:USERPROFILE\.pico-sdk\sdk\2.3.1"
$env:PATH = "$env:USERPROFILE\.pico-sdk\cmake\v4.3.4\bin;$env:USERPROFILE\.pico-sdk\ninja\v1.13.2;$env:USERPROFILE\.pico-sdk\toolchain\15_2_Rel1\bin;$env:PATH"

# 1. Generate build tree for pico2 target (Waveshare RP2350-Zero)
cmake -B firmware/build -S firmware -G Ninja -DPICO_BOARD=pico2 -DCMAKE_BUILD_TYPE=Release

# 2. Build the binary firmware artifact firmware/build/ht306_rp2350_zero.uf2
cmake --build firmware/build -j
```

---

## 8.2. Flashing the `Waveshare RP2350-Zero`

1. Press and hold down the tiny **`BOOT`** button on the `Waveshare RP2350-Zero`.
2. Connect the board to your PC via a USB Type-C cable, then release the **`BOOT`** button.
   > 💡 **Tip:** If HT306 firmware is already installed, you can also enter BOOTSEL without unplugging via the desktop app's **BOOTSEL** button or by sending `HT306_BOOTSEL` over the CDC Serial port (`COMx`).
3. A mass-storage drive named **`RP2350`** will mount in Windows Explorer.
4. Drag and drop (or copy) **`firmware/build/ht306_rp2350_zero.uf2`** directly into the **`RP2350`** drive.
5. The MCU will reboot automatically and be recognized by Windows as **`LG HT306 5.1 Surround Direct-I2S (RP2350-Zero)`** (`VID: 0x2E8A`, `PID: 0x4306`).

---

## 8.3. Building the PC Desktop Companion App (`pc_stream_app/` → `ht306_desktop_app.exe`)

### Prerequisites
* **Windows 10 / 11 (64-bit)** with **Microsoft Edge WebView2 Runtime** (pre-installed on Windows 11).
* **w64devkit** (MinGW-w64 GCC, e.g., `%USERPROFILE%\.w64devkit\w64devkit\bin`) or **MSVC / Visual Studio Build Tools**.
* **CMake** `>= 3.20` and **Ninja**.
* **Python 3** (invoked automatically by the `bundle_ui` CMake target to assemble modular UI views/scripts into `pc_stream_app/ui/index.html`).

### Compilation Commands (PowerShell + w64devkit + Ninja)
```powershell
# 1. Put w64devkit, CMake, and Ninja on PATH
$env:PATH = "$env:USERPROFILE\.w64devkit\w64devkit\bin;$env:USERPROFILE\.pico-sdk\cmake\v4.3.4\bin;$env:USERPROFILE\.pico-sdk\ninja\v1.13.2;$env:PATH"

# 2. Configure CMake (once initially, or after editing CMakeLists.txt)
cmake -B pc_stream_app/build -S pc_stream_app -G Ninja -DCMAKE_BUILD_TYPE=Release

# 3. Build the desktop app (automatically runs bundle_ui.py) & DSP unit tests
cmake --build pc_stream_app/build -j
```

### Build Outputs & Practical Notes
* **Main executable:** `pc_stream_app/build/ht306_desktop_app.exe` (with bundled `pc_stream_app/build/ui/index.html`).
* **Host C++ unit test suite:** `pc_stream_app/build/test_audio_rate_dsp.exe`.
* **Close the app before rebuilding:** Ensure `ht306_desktop_app.exe` is closed prior to relinking; otherwise Windows locks the binary and `ld.exe` will report `Permission denied`.
* **VB-Cable setup for 96 kHz 5.1:** Launch **`VBCABLE_ControlPanel.exe`** (*Run as Administrator*) → set **`Options → Internal Sampling Rate = 96000 Hz`** and **`Latency → Set Max Latency = 16384 smp`**, then restart Windows / the `Windows Audio` service to prevent internal 6-channel pull-loss glitches at 96 kHz.

---

## 8.4. Running Automated Tests & End-to-End Verification

```powershell
# 1. DSP, Resampler, Codec & ABR Controller unit tests (16 C++ suites)
.\pc_stream_app\build\test_audio_rate_dsp.exe

# 2. Firmware Lossless Codec, I2S Engine & USB Reassembler host tests (14 C suites)
$env:PATH = "$env:USERPROFILE\.w64devkit\w64devkit\bin;$env:PATH"
if (-not (Test-Path "scratch")) { New-Item -ItemType Directory -Path "scratch" | Out-Null }
gcc -O2 -Wall -Wextra -Ifirmware/include firmware/src/lossless_codec.c firmware/src/i2s_engine.c firmware/src/usb_descriptors.c firmware/tests/test_lossless_codec.c -o scratch/test_lossless_codec.exe
.\scratch\test_lossless_codec.exe

# 3. Audit modular UI bundle integrity (index.html)
python pc_stream_app/tools/bundle_ui.py --inline-scripts --verify

# 4. End-to-End verification & benchmark (Codec, 4-Lane PIO, & 64-Byte USB Reassembler)
python tests/verify_end_to_end.py
```

### Reference Test Suite Output (`verify_end_to_end.py`)
```text
=== [TEST 1A] Verifikasi Bit-Perfect Codec 96 kHz 24-bit 5.1 (RP2350-Zero) ===
  -> Bit-Exactness : LULUS 100% (0 bit error dari 115.200 sampel 24-bit)
  -> Data Mentah   : 1728.0 KB/detik
  -> Data USB Pico : 716.1 KB/detik (41.4% dari ukuran asli, Batas Aman USB = 1000 KB/dtk)
  -> Paket Maks    : 812 Byte / 0.5 ms

=== [TEST 1B] Verifikasi Bit-Perfect Codec 96 kHz 32-bit 5.1 (True 32-bit Studio Master) ===
  -> Bit-Exactness : LULUS 100% (0 bit error dari 115.200 sampel 32-bit)
  -> Data Mentah   : 2304.0 KB/detik (2.3 MB/s)
  -> Data USB Pico : 1246.5 KB/detik (54.1% rasio kompresi)
  -> Paket Maks    : 1099 Byte / 0.5 ms

=== [TEST 2] Verifikasi Simulasi Hardware PIO 4-Lane I2S (GP4..GP7 -> PS9850) ===
  -> ADATA0 (GP4 Front)  : 0x12345678 == 0x12345678 [OK]
  -> ADATA1 (GP5 Rear)   : 0x9ABCDEF0 == 0x9ABCDEF0 [OK]
  -> ADATA2 (GP6 C/Sub)  : 0x13579BDF == 0x13579BDF [OK]
  -> ADATA3 (GP7 7.1)    : 0x2468ACE0 == 0x2468ACE0 [OK]

=== [TEST 3] Verifikasi Siklus Clock & Edge Timing i2s_multi.pio ===
  -> Semua 32 bit Kiri & 32 bit Kanan di-output tepat pada FALLING edge BCK [OK]
  -> Total Siklus per Frame Stereo = 128 siklus PIO (64 BCK @ 50% duty cycle) [OK]

=== [TEST 4] Verifikasi Reassembly Stream USB Bulk 64-Byte (ht306_usb_process_vendor_stream) ===
  -> 10 paket variabel (24-bit & 32-bit) berhasil disatukan kembali [OK]

[SEMUA VERIFIKASI & AUDIT LULUS 100%]
```

---

## 8.5. JRiver Media Center (`DSP Studio`) Configuration

To route discrete movie audio (**Dolby Digital AC-3, TrueHD, Atmos, DTS-HD MA**) and music accurately across the 6 physical HT306 speakers:

1. In **JRiver Media Center**, navigate to **`Tools`** $\rightarrow$ **`Options`** $\rightarrow$ **`Audio`**.
2. Under **`DSP & Output Format`**, open **`DSP Studio`**:
   * **Output Format:**
     * **Channels:** Select **`5.1`** (`6 Channels: FL, FR, C, LFE, SL, SR`).
     * **Sample Rate:**
       * **Automatic Matching:** Keep default to follow source content rate (`48,000 Hz` for AC-3, `96,000 Hz` for TrueHD/Hi-Res) — `RP2350-Zero` and `Pulsus PS9850` will adjust `LRCK` and `BCK` clocking automatically.
       * **96 kHz Upsampling:** Set target output to **`96,000 Hz`** if you prefer JRiver's 64-bit engine to upsample all audio streams consistently.
   * **Room Correction:**
     * Set speaker distance delays to align with your listening position, and enable *Bass Management* (crossover at `80 Hz` routed to Subwoofer/LFE).
3. On the **LG HT306 Unit**:
   * Select **`AUX`** mode using the stock remote control.
   * Choose a 5.1 sound preset such as **`BASS BLAST`**, **`NATURAL`**, or **`PLII MOVIE`** to keep all 6 amplifier stages unmuted in `IC602 (Pulsus PS9850)` with LG's custom 69-Band EQ tuning enabled.
