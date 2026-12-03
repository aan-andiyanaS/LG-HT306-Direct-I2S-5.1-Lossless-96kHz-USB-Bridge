# 8. Panduan Build Firmware (`.uf2`), Aplikasi Desktop PC (`.exe`), Flashing `RP2350-Zero`, Pengujian, & Setup Host

🌐 **Bahasa:** [English](./08_Build_Flash_and_Host_Setup.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Sebelumnya: **[7. PIO 4-Lane & DMA RP2350](./07_RP2350_PIO_I2S_and_DualCore_DMA.id.md)** · Berikutnya: **[9. Kredit & Stack Teknologi](./09_Credits_and_Acknowledgments.id.md)**

Dokumen ini berisi panduan langkah demi langkah untuk mengompilasi firmware **`Waveshare RP2350-Zero`** (`.uf2`), mem-*flash* papan, membangun **Aplikasi Desktop Companion PC (`ht306_desktop_app.exe`)**, menjalankan seluruh suite verifikasi, serta mengonfigurasi `VB-Cable` dan **JRiver Media Center (`DSP Studio`)**.

---

## 8.1. Kompilasi Firmware (`.uf2`)

### Prasyarat
* **Raspberry Pi Pico SDK** versi **`2.0.0`** atau lebih baru (mendukung arsitektur `RP2350` / `pico2`).
* **CMake** `>= 3.20`, **Ninja**, dan toolchain **ARM GNU (`arm-none-eabi-gcc`)** — dapat diinstal otomatis menggunakan ekstensi resmi **Raspberry Pi Pico** di Visual Studio Code (biasanya tersimpan di `%USERPROFILE%\.pico-sdk\`).

### Perintah Kompilasi (PowerShell)
```powershell
# (Opsional jika toolchain Pico SDK belum masuk PATH sistem Windows)
$env:PICO_SDK_PATH = "$env:USERPROFILE\.pico-sdk\sdk\2.3.1"
$env:PATH = "$env:USERPROFILE\.pico-sdk\cmake\v4.3.4\bin;$env:USERPROFILE\.pico-sdk\ninja\v1.13.2;$env:USERPROFILE\.pico-sdk\toolchain\15_2_Rel1\bin;$env:PATH"

# 1. Buat direktori build & jalankan CMake untuk target pico2 (RP2350-Zero)
cmake -B firmware/build -S firmware -G Ninja -DPICO_BOARD=pico2 -DCMAKE_BUILD_TYPE=Release

# 2. Compile menjadi file firmware/build/ht306_rp2350_zero.uf2
cmake --build firmware/build -j
```

---

## 8.2. Flash ke Papan `Waveshare RP2350-Zero`

1. Tekan dan tahan tombol **`BOOT`** kecil pada papan `Waveshare RP2350-Zero`.
2. Hubungkan kabel USB Type-C ke PC, lalu lepaskan tombol **`BOOT`**.
   > 💡 **Tip:** Jika firmware HT306 sudah terpasang sebelumnya, Anda juga bisa masuk mode BOOTSEL tanpa mencabut kabel melalui tombol **BOOTSEL** di aplikasi desktop atau mengirim baris perintah `HT306_BOOTSEL` lewat port Serial CDC (`COMx`).
3. Drive baru bernama **`RP2350`** akan muncul di Windows Explorer.
4. Salin (*Drag & Drop*) file **`firmware/build/ht306_rp2350_zero.uf2`** ke dalam drive **`RP2350`**.
5. Papan akan melakukan *reboot* otomatis dan langsung terdeteksi di Windows sebagai **`LG HT306 5.1 Surround Direct-I2S (RP2350-Zero)`** (`VID: 0x2E8A`, `PID: 0x4306`).

---

## 8.3. Kompilasi Aplikasi Desktop PC (`pc_stream_app/` → `ht306_desktop_app.exe`)

### Prasyarat
* **Windows 10 / 11 (64-bit)** dengan **Microsoft Edge WebView2 Runtime** (sudah terpasang bawaan di Windows 11).
* **w64devkit** (MinGW-w64 GCC, misal di `%USERPROFILE%\.w64devkit\w64devkit\bin`) atau **MSVC / Visual Studio Build Tools**.
* **CMake** `>= 3.20` dan **Ninja**.
* **Python 3** (dipanggil otomatis oleh target CMake `bundle_ui` untuk menggabungkan modul UI menjadi `pc_stream_app/ui/index.html`).

### Perintah Kompilasi (PowerShell + w64devkit + Ninja)
```powershell
# 1. Pastikan w64devkit, CMake, dan Ninja ada di PATH
$env:PATH = "$env:USERPROFILE\.w64devkit\w64devkit\bin;$env:USERPROFILE\.pico-sdk\cmake\v4.3.4\bin;$env:USERPROFILE\.pico-sdk\ninja\v1.13.2;$env:PATH"

# 2. Konfigurasi CMake (cukup sekali saat awal atau setelah mengubah CMakeLists.txt)
cmake -B pc_stream_app/build -S pc_stream_app -G Ninja -DCMAKE_BUILD_TYPE=Release

# 3. Build aplikasi desktop (otomatis menjalankan bundle_ui.py) & unit test DSP
cmake --build pc_stream_app/build -j
```

### Hasil Build & Catatan Penting
* **Executable utama:** `pc_stream_app/build/ht306_desktop_app.exe` (beserta salinan `pc_stream_app/build/ui/index.html`).
* **Unit test host C++:** `pc_stream_app/build/test_audio_rate_dsp.exe`.
* **Tutup aplikasi sebelum rebuild:** Pastikan `ht306_desktop_app.exe` tidak sedang berjalan saat kompilasi ulang, karena Windows mengunci file `.exe` aktif dan linker akan gagal dengan `Permission denied`.
* **Pengaturan VB-Cable untuk 96 kHz 5.1:** Buka **`VBCABLE_ControlPanel.exe`** (*Run as Administrator*) → set **`Options → Internal Sampling Rate = 96000 Hz`** dan **`Latency → Set Max Latency = 16384 smp`**, lalu restart Windows / service `Windows Audio` agar tidak terjadi *pull loss* internal pada 6 kanal 96 kHz.

---

## 8.4. Menjalankan Pengujian & Verifikasi Otomatis

```powershell
# 1. Unit test DSP, Resampler, Codec & ABR Controller (16 suite C++)
.\pc_stream_app\build\test_audio_rate_dsp.exe

# 2. Unit test Codec Lossless, I2S Engine & USB Reassembler di host (14 suite C)
$env:PATH = "$env:USERPROFILE\.w64devkit\w64devkit\bin;$env:PATH"
if (-not (Test-Path "scratch")) { New-Item -ItemType Directory -Path "scratch" | Out-Null }
gcc -O2 -Wall -Wextra -Ifirmware/include firmware/src/lossless_codec.c firmware/src/i2s_engine.c firmware/src/usb_descriptors.c firmware/tests/test_lossless_codec.c -o scratch/test_lossless_codec.exe
.\scratch\test_lossless_codec.exe

# 3. Audit integritas bundle UI modular (index.html)
python pc_stream_app/tools/bundle_ui.py --inline-scripts --verify

# 4. Verifikasi & benchmark End-to-End (Codec, PIO 4-Lane, & USB 64-Byte Reassembler)
python tests/verify_end_to_end.py
```

### Output Verifikasi Standar (`verify_end_to_end.py`)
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

## 8.5. Konfigurasi JRiver Media Center (`DSP Studio`)

Agar pemisahan kanal film (**Dolby Digital AC-3, TrueHD, Atmos, DTS-HD**) dan musik terpetakan secara presisi ke 6 speaker LG HT306:

1. Buka **JRiver Media Center** $\rightarrow$ klik menu **`Tools`** $\rightarrow$ **`Options`** $\rightarrow$ **`Audio`**.
2. Pada bagian **`DSP & Output Format`**, buka **`DSP Studio`**:
   * **Output Format:**
     * **Channels:** Pilih **`5.1`** (`6 Channels: FL, FR, C, LFE, SL, SR`).
     * **Sample Rate:**
       * **Opsi Otomatis:** Biarkan default untuk mengikuti frekuensi asli file (`48.000 Hz` untuk AC-3, `96.000 Hz` untuk TrueHD/Hi-Res) — `RP2350-Zero` dan `Pulsus PS9850` akan otomatis menyesuaikan detak `LRCK` & `BCK`.
       * **Opsi Upsampling 96 kHz:** Atur semua input menjadi **`96.000 Hz`** jika Anda ingin JRiver melakukan *upsampling* 64-bit otomatis untuk seluruh sumber suara.
   * **Room Correction:**
     * Atur jarak (*delay*) tiap speaker sesuai posisi duduk Anda, dan aktifkan *Bass Management* (crossover `80 Hz` menuju kanal Subwoofer/LFE).
3. Pada unit **LG HT306**:
   * Pilih mode **`AUX`** menggunakan remote asli.
   * Pilih preset EQ 5.1 seperti **`BASS BLAST`**, **`NATURAL`**, atau **`PLII MOVIE`** agar ke-6 kanal amplifier di dalam `IC602 (Pulsus PS9850)` aktif penuh beserta kurva 69-Band EQ bawaan LG.
