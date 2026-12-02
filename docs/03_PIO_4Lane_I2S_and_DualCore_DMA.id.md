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
    subgraph CORE0["Core 0 (USB & Kontrol — SRAM copy_to_ram)"]
        USB_IRQ["USBCTRL_IRQ (Prioritas Tertinggi 0x00)\nCFG_TUD_VENDOR_EPSIZE = 512B Multi-Packet RX"]
        USB_TASK["ht306_usb_task() + EP 0x83 TX\nFIFO RX TinyUSB 8192B | ACK via tud_vendor_tx_cb()\nLog CDC [VU 5.1] mengalah saat tud_vendor_available > 0"]
        REASM["ht306_usb_process_vendor_stream()\nReassembler Streaming (min_pkt_len = 14B\nreq <= free_slots * 14B)"]
        USB_IRQ --> USB_TASK --> REASM
    end

    subgraph SPSC1["Antrean Wait-Free 1"]
        PKT_Q["g_packet_queue[64]\ng_pkt_write_count / g_pkt_read_count\n+ __dmb()"]
    end

    subgraph CORE1["Core 1 (Unpacker Dedikasi di SRAM)"]
        DEC["ht306_lossless_decode_frame_ex()\n(Opsi B: Mid-Side, Silent 0x7F, Fine-Shift 0..15\nPacked Verbatim 32/24/16/12/10b + CRC-8)"]
        INT["ht306_i2s_write_frames_6ch()\n(LUT 4-Lane Nibble 1.024 B)"]
        DEC --> INT
    end

    subgraph SPSC2["Antrean Wait-Free 2"]
        PIO_RB["g_pio_ring_buffer[128 Blok]\nPrefill 64 Blok | Fast-Refill 16 Blok\ng_ring_block_rate[128] + __dmb()"]
    end

    subgraph HW_DMA["Hardware DMA & PIO0"]
        DMA_AB["Chained DMA Channel A <-> B\nht306_dma_irq_handler + Fade-In Q16 48-Frame\n+ Hysteretic PLL / Integer Clock Lock"]
        SIL["g_silence_block (Zero Fallback)"]
        PIO_SM["PIO0_SM0 (GP2..GP7) | PIO1 (WS2812 GP16)"]
        DMA_AB --> PIO_SM
        SIL -.->|"Saat Underrun / Idle"| DMA_AB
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

```mermaid
flowchart TD
    USB_RX["Aliran WinUSB Bulk Masuk (EP 0x03 OUT)\nPaket USB 1.1 64B -> Buffer IRQ 512B -> FIFO 8192B"]
    PARS{"Sync Word == 0xA55A\n& CRC-8 (poly 0x07) Valid?"}
    DROP["Buang Byte Rusak / Catat Err\nPertahankan Penyelarasan Sync"]
    Q1["Dorong ke Antrean Core 0 -> Core 1\ng_packet_queue[64] via __sev()"]

    C1_DEC["Dekoder SRAM Statis Core 1 (< 0,03 ms)\nRekonstruksi Mid-Side + Rice Unpack -> Interleave 4-Lane"]
    RB_CHK{"Status Putar & Isi Ring Buffer\n(g_pio_ring_buffer[128])"}

    PREFILL["Mulai Awal IDLE:\nTunggu Isi >= 64 Blok Terkumpul\nKeluarkan g_silence_block Sementara"]
    FAST_RE["Pemulihan Underrun:\nFast-Refill >= 16 Blok (8 ms @ 96k)\nLanjutkan Pemutaran Lebih Cepat"]
    ZERO_FB["Ring Kosong / Jeda Host:\nAlihkan Pointer DMA -> g_silence_block\nAktifkan Tanda g_need_fade_in = true"]

    FADE{"g_need_fade_in Aktif?\n(Blok Pertama Pasca-Diam/Underrun)"}
    RAMP["Filter Fade-In Linear Q16 (48 Sampel)\nKalikan Amplitudo x (i / 48) via Ramp Block"]

    CLK{"Mode Kontrol Clock?\nInteger Boundary & g_host_asrc_active"}
    INT_CLK["Integer Clock Lock Tetap:\ndiv_int = 12 (96k) / 24 (48k), frac8 = 0\nLapor Level Q lewat EP 0x83 ke ASRC PC"]
    HYST_PLL["Schmitt-Trigger Hysteretic PLL:\n< 24 Lambat | > 104 Cepat | Reset @ 64\nstep = 2 (48k) / 1 (96k)"]

    PIO_OUT["PIO0_SM0 Falling-Edge BCK\nGP2 (LRCK), GP3 (BCK), GP4..GP6 (ADATA0..2)"]

    USB_RX --> PARS
    PARS -->|"Tidak"| DROP --> USB_RX
    PARS -->|"Ya"| Q1 --> C1_DEC --> RB_CHK

    RB_CHK -->|"Start Awal & Q < 64"| PREFILL --> ZERO_FB
    RB_CHK -->|"Pemulihan & Q < 16"| FAST_RE --> ZERO_FB
    RB_CHK -->|"Kosong (Q == 0)"| ZERO_FB --> CLK
    RB_CHK -->|"Siap (Q >= Target)"| FADE

    FADE -->|"Ya"| RAMP --> CLK
    FADE -->|"Tidak (Kontinu)"| CLK

    CLK -->|"ASRC PC Aktif"| INT_CLK --> PIO_OUT
    CLK -->|"Bit-Perfect Direct"| HYST_PLL --> PIO_OUT
```

### Penjelasan Filter Pengaman Hardware Per Bagian
1. **Filter Framing Sync-Word & `CRC-8` (`USB Reassembler`):** Memindai aliran 64-byte USB untuk mendeteksi kepala paket `0xA55A` dan menghitung checksum `CRC-8` atas header `[2..12]` serta seluruh isi data. Paket cacat langsung dibuang tanpa memicu bunyi bising digital di DAC/PWM.
2. **Penjaga Prefill Awal (`64`) vs Pemulihan Cepat (`16`):** Saat aliran audio pertama kali dimulai, DMA memutar angka nol sembari menunggu 64 blok (`32 ms @ 96 kHz`) terkumpul agar tersedia cadangan anti-jitter setengah penuh. Jika di tengah jalan sempat terjadi underrun sesaat, sistem hanya perlu menabung `16 blok` (`8 ms @ 96 kHz`) sebelum langsung berbunyi lagi agar jeda hening seminimal mungkin.
3. **Filter Pelembut Bangun `Q16` (`48` Sampel):** Setiap kali aliran bangkit dari hening atau underrun, `ht306_i2s_build_fade_in_block()` menaikkan amplitudo 48 sampel perdana secara linear dari `0%` menuju `100%` sehingga transisi tegangan instan tidak terdengar sebagai bunyi klik/pop pada speaker.
4. **Filter Penyelaras Clock Ganda (`Hysteretic PLL` vs `Integer Clock Lock`):** Mengatasi selisih alami antara clock USB PC dan kristal internal RP2350 (`147,428571 MHz`). Di mode **Bit-Perfect**, mikrokontroler menyesuaikan divider PIO secara bertingkat dengan zona aman histeresis (`< 24` atau `> 104` menuju `64`). Saat **Micro-ASRC** PC aktif (`EP 0x83`), RP2350 mengunci divider PIO pada bilangan bulat persis (`div_frac8 = 0`) agar keluaran clock I2S bersih tanpa modulasi fraksional, sementara sisi PC yang menginterpolasi tempo mengikuti laporan antrean.
5. **Pengaman Hening Nol (`Zero-Silence Fallback`):** Ketika tidak ada paket masuk, I2S tetap mengirim detak `BCK`/`LRCK` dengan data `0x00000000` supaya `IC602 (Pulsus PS9850)` tidak kehilangan sinkronisasi clock maupun mengaktifkan relai mute berulang-ulang.
