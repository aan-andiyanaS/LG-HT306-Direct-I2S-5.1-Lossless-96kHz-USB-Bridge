# 3. Arsitektur Mesin `PIO0` 4-Lane Synchronous I2S & Dual-Core Wait-Free DMA

🌐 **Bahasa:** [English](./03_PIO_4Lane_I2S_and_DualCore_DMA.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md)

Dokumen ini menjelaskan cara kerja generator sinyal I2S multi-lane pada [`firmware/src/i2s_multi.pio`](../firmware/src/i2s_multi.pio), [`firmware/src/i2s_engine.c`](../firmware/src/i2s_engine.c), dan orkestrasi Dual-Core Cortex-M33 pada [`firmware/src/main.c`](../firmware/src/main.c).

---

## 3.1. Sekuens Timing `PIO0` 4-Lane Synchronous I2S (`i2s_multi.pio`)

Berbeda dengan DAC stereo biasa yang hanya memiliki 1 jalur data, chip **`Pulsus PS9850` (`IC602`)** menerima **3 jalur data I2S paralel (`ADATA0`, `ADATA1`, `ADATA2`)** yang berbagi satu **`BCK`** dan satu **`LRCK`**.

Di dalam [`i2s_multi.pio`](../firmware/src/i2s_multi.pio), satu *State Machine* (`PIO0_SM0`, drive strength **`8 mA`** pada `GP2..GP7`) mengeluarkan keempat jalur data (`GP4..GP7`) secara serentak menggunakan instruksi `out pins, 4` dengan *side-set* 2-bit untuk `LRCK` (`GP2`) dan `BCK` (`GP3`):

```mermaid
sequenceDiagram
    participant DMA as DMA Ping-Pong (SRAM)
    participant OSR as PIO0 OSR (Autopull 32-bit)
    participant BCK as GP2 (LRCK) & GP3 (BCK)
    participant DATA as GP4..GP7 (ADATA0..3)
    participant PS as IC602 (Pulsus PS9850)

    Note over DMA,PS: Setiap 1 Frame Waktu (1/Fs) = 128 Siklus PIO (64 Siklus BCK @ 50% Duty Cycle)
    DMA->>OSR: Kirim 4x Word 32-bit (Sub-frame Kiri: SL, FL, C, 0)
    loop 32 Bit Kiri (MSB ke LSB)
        OSR->>DATA: out pins, 4 (Set GP4..GP7 serentak)
        BCK->>PS: side 0b00 (Falling Edge BCK — Data Stabil)
        BCK->>PS: side 0b10 (Rising Edge BCK — PS9850 Mencuplik Bit!)
    end
    DMA->>OSR: Kirim 4x Word 32-bit (Sub-frame Kanan: FR, SR, LFE, 0)
    loop 32 Bit Kanan (MSB ke LSB)
        OSR->>DATA: out pins, 4 (Set GP4..GP7 serentak)
        BCK->>PS: side 0b01 (Falling Edge BCK — Data Stabil)
        BCK->>PS: side 0b11 (Rising Edge BCK — PS9850 Mencuplik Bit!)
    end
```

### Karakteristik Timing Presisi:
* **128 Siklus PIO per Frame Stereo (`64 × BCK` @ 50% Duty Cycle):**
  * Pada `Fs = 48 kHz`: `PIO Clock = 6,144 MHz`, `BCK = 3,072 MHz`, `LRCK = 48,00 kHz`.
  * Pada `Fs = 96 kHz`: `PIO Clock = 12,288 MHz`, `BCK = 6,144 MHz`, `LRCK = 96,00 kHz`.
* **Perubahan Data Tepat pada *Falling Edge* `BCK`:** Seluruh 32 bit Kiri (`side 0b00`) dan 32 bit Kanan (`side 0b01`) dikeluarkan saat `BCK = 0`, sehingga sinyal pada `GP4..GP7` sudah stabil sepenuhnya ketika `BCK` naik ke `1` (`side 0b10` / `side 0b11`) saat `Pulsus PS9850` mencuplik bit.

---

## 3.2. Bit-Interleaving 4-Lane (`ht306_interleave_4lanes_to_pio_words`)

Karena instruksi `out pins, 4` menggeser 4 bit sekaligus dari *Output Shift Register* (`OSR`) menuju pin `GP4..GP7` pada setiap siklus `BCK`, fungsi `ht306_interleave_4lanes_to_pio_words()` di [`i2s_engine.c`](../firmware/src/i2s_engine.c) menyusun setiap bit ke-$b \in \lbrace 31, \dots, 0 \rbrace$ dari 4 kanal ke dalam satu *nibble* 4-bit:

* **Bit 0 (`GP4` - `ADATA0`):** `Surround Left (SL)` (saat `LRCK=0`) / `Front Right (FR)` (saat `LRCK=1`)
* **Bit 1 (`GP5` - `ADATA1`):** `Front Left (FL)` (saat `LRCK=0`) / `Surround Right (SR)` (saat `LRCK=1`)
* **Bit 2 (`GP6` - `ADATA2`):** `Center (C)` (saat `LRCK=0`) / `Subwoofer (LFE)` (saat `LRCK=1`)
* **Bit 3 (`GP7` - `ADATA3`):** `0` (Cadangan 7.1 `Back Left` / `Back Right`)

Setiap 1 waktu cuplik ($1/F_s$) menghasilkan **8 word 32-bit (`32 Byte`)** di dalam *Ring Buffer* DMA (4 word untuk sub-frame Kiri + 4 word untuk sub-frame Kanan).

---

## 3.3. Orkestrasi Dual-Core & Wait-Free SPSC Chained Ping-Pong DMA

Untuk menjamin aliran audio bebas *glitch* tanpa pernah mematikkan interupsi global (`__disable_irq`):

```mermaid
flowchart LR
    subgraph CORE0["Core 0 (USB & Kontrol — SRAM)"]
        USB_IRQ["USBCTRL_IRQ (Prio 0)"] --> USB_TASK["ht306_usb_task + EP 0x83"] --> REASM["Reassembler Streaming 14B"]
    end

    subgraph SPSC1["Antrean SPSC 1"]
        PKT_Q["g_packet_queue[64]"]
    end

    subgraph CORE1["Core 1 (Unpacker SRAM)"]
        DEC["Dekoder Lossless Adaptif"] --> INT["LUT 4-Lane Nibble"]
    end

    subgraph SPSC2["Antrean SPSC 2"]
        PIO_RB["g_pio_ring_buffer[128]"]
    end

    subgraph HW_DMA["Hardware DMA & PIO0"]
        DMA_AB["Chained DMA (A <-> B)"] --> PIO_SM["PIO0_SM0 (GP2..GP6)"]
        SIL["g_silence_block"] -.->|"Underrun"| DMA_AB
    end

    REASM --> PKT_Q --> DEC
    INT --> PIO_RB --> DMA_AB
```

1. **Bebas *Race Condition* (`Wait-Free Monotonic SPSC`):**
   * Baik antrean paket (`Core 0` $\rightarrow$ `Core 1`) maupun *Ring Buffer* I2S (`Core 1` $\rightarrow$ `DMA_IRQ_0`) menggunakan *counter* monotonik terpisah (`write_count` hanya ditulis oleh *Producer*, `read_count` hanya ditulis oleh *Consumer*) yang dipadukan dengan instruksi *Data Memory Barrier* (`__dmb()`).
   * Seluruh biner firmware dikompilasi dengan `pico_set_binary_type(..., copy_to_ram)` sehingga eksekusi dekompresi dan handler interupsi bebas sepenuhnya dari jeda *cache-miss* memori Flash QSPI (XIP).
2. **Keamanan Stack & Prioritas Layanan USB Tertinggi:**
   * Seluruh buffer dekode (`g_core1_decoded_i2s32`) dialokasikan secara statis di SRAM global, menjaga keamanan stack `Core 1` (`2 KB`) dari *stack overflow*.
   * `USBCTRL_IRQ` dijalankan pada prioritas **`PICO_HIGHEST_IRQ_PRIORITY`** berpasangan dengan **`CFG_TUD_VENDOR_EPSIZE = 512U`** (buffer transfer internal multi-paket di `USBCTRL_IRQ` sementara deskriptor kawat tetap `wMaxPacketSize = 64 B` standar USB 1.1).
   * Fungsi `ht306_usb_process_vendor_stream()` membatasi pembacaan streaming berdasarkan `(free_slots * 14U)` (`min_pkt_len = 14U`), sementara cetak log `[VU 5.1]` via CDC Serial otomatis mengalah ketika `tud_vendor_available() > 0U`.
3. **Chained Ping-Pong DMA + Fast-Refill (`16`) + Q16 Wakeup Fade-In + Strategi Clock Ganda:**
   * Dua kanal DMA (`g_dma_chan_a` dan `g_dma_chan_b`) saling memicu (*chain-to*) secara otomatis di tingkat hardware pada *ring buffer* **128 blok** (`64 ms @ 96 kHz` / `128 ms @ 48 kHz`), dengan ambang **prefill awal 64 blok** (`32 ms @ 96 kHz` / `64 ms @ 48 kHz`).
   * **Fast-Refill (`HT306_UNDERRUN_REFILL_BLOCKS = 16U`):** Saat memulihkan diri dari kondisi kehabisan buffer (`g_underrun_recovery`), DMA segera kembali berputar setelah terisi `16 blok` (`8 ms @ 96 kHz`) tanpa harus menunggu seluruh 64 blok penuh.
   * **Filter Ramp-Up Halus Q16 (`ht306_i2s_build_fade_in_block`):** Saat berpindah dari diam atau underrun (`g_need_fade_in`), blok pertama berisi 48 frame dikalikan ramp linear `i / 48` dalam format `Q16` agar speaker tidak menghasilkan bunyi letupan (*step transient*).
   * **Mode Bit-Perfect (Hysteretic PLL Hardware):** Berjalan dari clock sistem **`147,428571 MHz`** (`1032 MHz / 7 / 1`, `div_int = 12` @ 96 kHz, `24` @ 48 kHz), ISR DMA menjalankan kontrol PLL *Schmitt-trigger* berhisteresis (`< 24` lambat / `> 104` cepat $\rightarrow$ kembali nominal di `64`, `step = 2` @ 48 kHz / `step = 1` @ 96 kHz).
   * **Mode Desktop / Direct Studio (Closed-Loop Micro-ASRC & Integer Clock Lock):** RP2350 mengirim laporan tingkat antrean (*feedback packet* + CRC-8) melalui `EP 0x83` IN (didukung `tud_vendor_tx_cb()`). Saat `g_host_asrc_active` aktif dan divider PIO berada pada integer murni (`div_frac8 == 0`), PLL hardware mengunci divider secara tetap (`HT306_FB_FLAG_INT_CLK_LOCKED`) sedangkan *polyphase resampler* (`RateResampler6Ch`) di PC menyesuaikan tempo secara kontinu.
   * **Zero-Silence Fallback:** Ketika aliran audio berhenti atau buffer kosong, ISR DMA mengalihkan pointer ke `g_silence_block` (seluruh sampel nol) dan `ht306_i2s_mute_and_stop()` membungkam jalur sebelum reset BOOTSEL.

---

## 3.4. Alur Filter & Pengaman Sinkronisasi Hardware (`RP2350-Zero`)

Untuk mencegah *glitch*, bunyi letupan transien, maupun pergeseran frekuensi clock di tingkat mikrokontroler, paket yang masuk melewati empat tahapan filter pengaman deterministik sebelum keluar ke `IC602 (Pulsus PS9850)`:

### Alur Utama Sinkronisasi & Pengaman Hardware (`Ringkasan`)

```mermaid
flowchart LR
    U1["1. Aliran WinUSB\n(EP 0x03 OUT)"] --> U2["2. Filter Sync 0xA55A\n& Checksum CRC-8"]
    U2 --> U3["3. Dekode Core 1\n& Interleave 4-Lane"]
    U3 --> U4["4. Status Ring DMA\n(64 / 16 / Nol)"]
    U4 --> U5["5. Fade-In Q16\n(Ramp 48-Frame)"]
    U5 --> U6["6. Kontrol Clock\n(PLL / Int Lock)"]
    U6 --> U7["7. PIO0_SM0\n(GP2..GP6 I2S)"]
```

#### Pecahan A: Mesin Status Buffer DMA, Fast-Refill (`16`) & Fade-In Bangun (`Q16`)

```mermaid
stateDiagram-v2
    [*] --> IdleSilence: Inisialisasi Hardware (g_silence_block)

    IdleSilence: Idle / Fallback Hening\nKirim g_silence_block | g_need_fade_in = true
    ColdPrefill: Prefill Awal Stream\nTunggu Q >= 64 Blok (32 ms @ 96k)
    UnderrunRecovery: Pemulihan Cepat (Fast-Refill)\nCukup Tunggu Q >= 16 Blok (8 ms @ 96k)
    FadeInBlock: Blok Fade-In Q16 (1 Blok)\nRamp linear i / 48 untuk 48 frame perdana
    ActiveStream: Pemutaran DMA Kontinyu\nChained Ping-Pong A <-> B (0 mutasi bit)

    IdleSilence --> ColdPrefill: Paket Awal Masuk
    ColdPrefill --> FadeInBlock: Q >= 64 Tercapai
    FadeInBlock --> ActiveStream: Ramp Selesai
    ActiveStream --> IdleSilence: Ring Kosong (Underrun / Jeda Host)
    IdleSilence --> UnderrunRecovery: Host Mengirim Ulang Pasca-Underrun
    UnderrunRecovery --> FadeInBlock: Q >= 16 Tercapai
```

#### Pecahan B: Logika Kendali Clock Ganda (`Bit-Perfect PLL` vs `Micro-ASRC Lock`)

```mermaid
flowchart TD
    TICK["Interupsi DMA Selesai Blok\nBaca Isi Antrean Q & Mode"] --> MODE{"g_host_asrc_active == true\n& div_frac8 == 0?"}

    MODE -->|"Ya (Desktop / Direct Studio)"| ASRC["Integer Clock Lock Tetap\ndiv_int = 12 (96k) / 24 (48k), frac8 = 0"]
    ASRC --> FB["Kirim Q & Flag Lock lewat EP 0x83\nRateResampler6Ch PC Menyesuaikan Drift"]

    MODE -->|"Tidak (Bit-Perfect PLL)"| BAND{"Cek Posisi Isi Ring Q"}
    BAND -->|"Q < 24"| SLOW["Perlambat Clock I2S\n(+step frac8)"]
    BAND -->|"Q > 104"| FAST["Percepat Clock I2S\n(-step frac8)"]
    BAND -->|"Sekitar Tengah (64)"| NOM["Kembali ke Divider Nominal\n(step = 1 @ 96k, step = 2 @ 48k)"]
```

### Penjelasan Filter Pengaman Hardware Per Bagian
1. **Filter Framing Sync-Word & `CRC-8` (`USB Reassembler`):** Memindai aliran 64-byte USB untuk mendeteksi kepala paket `0xA55A` dan menghitung checksum `CRC-8` atas header `[2..12]` serta seluruh isi data. Paket cacat langsung dibuang tanpa memicu bunyi bising digital di DAC/PWM.
2. **Penjaga Prefill Awal (`64`) vs Pemulihan Cepat (`16`):** Saat aliran audio pertama kali dimulai, DMA memutar angka nol sembari menunggu 64 blok (`32 ms @ 96 kHz`) terkumpul agar tersedia cadangan anti-jitter setengah penuh. Jika di tengah jalan sempat terjadi underrun sesaat, sistem hanya perlu menabung `16 blok` (`8 ms @ 96 kHz`) sebelum langsung berbunyi lagi agar jeda hening seminimal mungkin.
3. **Filter Pelembut Bangun `Q16` (`48` Sampel):** Setiap kali aliran bangkit dari hening atau underrun, `ht306_i2s_build_fade_in_block()` menaikkan amplitudo 48 sampel perdana secara linear dari `0%` menuju `100%` sehingga transisi tegangan instan tidak terdengar sebagai bunyi klik/pop pada speaker.
4. **Filter Penyelaras Clock Ganda (`Hysteretic PLL` vs `Integer Clock Lock`):** Mengatasi selisih alami antara clock USB PC dan kristal internal RP2350 (`147,428571 MHz`). Di mode **Bit-Perfect**, mikrokontroler menyesuaikan divider PIO secara bertingkat dengan zona aman histeresis (`< 24` atau `> 104` menuju `64`). Saat **Micro-ASRC** PC aktif (`EP 0x83`), RP2350 mengunci divider PIO pada bilangan bulat persis (`div_frac8 = 0`) agar keluaran clock I2S bersih tanpa modulasi fraksional, sementara sisi PC yang menginterpolasi tempo mengikuti laporan antrean.
5. **Pengaman Hening Nol (`Zero-Silence Fallback`):** Ketika tidak ada paket masuk, I2S tetap mengirim detak `BCK`/`LRCK` dengan data `0x00000000` supaya `IC602 (Pulsus PS9850)` tidak kehilangan sinkronisasi clock maupun mengaktifkan relai mute berulang-ulang.
