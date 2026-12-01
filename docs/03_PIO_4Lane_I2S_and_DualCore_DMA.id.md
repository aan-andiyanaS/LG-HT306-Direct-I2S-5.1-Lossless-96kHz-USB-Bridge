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
    subgraph CORE0["Core 0 (USB & Control)"]
        USB_TASK["ht306_usb_task()\n(TinyUSB 8192B RX FIFO, Read <=256B\n+ EP 0x83 IN Feedback Queue)"]
        REASM["ht306_usb_process_vendor_stream()\n(Bulk memcpy Reassembler)"]
        USB_TASK --> REASM
    end

    subgraph SPSC1["Wait-Free Queue 1"]
        PKT_Q["g_packet_queue[64]\ng_pkt_write_count / g_pkt_read_count\n+ __dmb()"]
    end

    subgraph CORE1["Core 1 (Dedicated Unpacker in SRAM)"]
        DEC["ht306_lossless_decode_frame_ex()\n(LUT CRC-8 256 B + Adaptive/Verbatim)"]
        INT["ht306_i2s_write_frames_6ch()\n(4-Lane LUT 1.024 B)"]
        DEC --> INT
    end

    subgraph SPSC2["Wait-Free Queue 2"]
        PIO_RB["g_pio_ring_buffer[128 Blok]\ng_write_blocks / g_dma_queued_blocks / g_read_blocks\n+ g_ring_block_rate[128] + Prefill 64 + __dmb()"]
    end

    subgraph HW_DMA["DMA & PIO0 Hardware"]
        DMA_AB["Chained DMA Channel A <-> B\n(ht306_dma_irq_handler + Hysteretic PLL / ASRC Lock + Soft-Ramp)"]
        SIL["g_silence_block (Zero Fallback)"]
        PIO_SM["PIO0_SM0 (GP2..GP7) | PIO1 (WS2812 GP16)"]
        DMA_AB --> PIO_SM
        SIL -.->|"Saat Underrun"| DMA_AB
    end

    REASM --> PKT_Q --> DEC
    INT --> PIO_RB --> DMA_AB
```

1. **Bebas *Race Condition* (`Wait-Free Monotonic SPSC`):**
   * Baik antrian paket (`Core 0` $\rightarrow$ `Core 1`) maupun *Ring Buffer* I2S (`Core 1` $\rightarrow$ `DMA_IRQ_0`) menggunakan *counter* monotonik terpisah (`write_count` hanya ditulis oleh *Producer*, `read_count` hanya ditulis oleh *Consumer*) yang dipadukan dengan instruksi *Data Memory Barrier* (`__dmb()`).
2. **Keamanan Stack Core 1 (`Static SRAM Allocation`):**
   * Seluruh buffer dekode (`g_core1_decoded_i2s32`) dialokasikan secara statis di SRAM global, sehingga stack `Core 1` (`2 KB`) tetap aman dari *stack overflow*.
3. **Chained Ping-Pong DMA + *Hysteretic PLL* / *Closed-Loop Micro-ASRC* + *Zero-Silence Fallback*:**
   * Dua kanal DMA (`g_dma_chan_a` dan `g_dma_chan_b`) saling memicu (*chain-to*) secara otomatis di tingkat hardware tanpa jeda siklus clock, dengan *pre-fill watermark* **64 blok** (`32 ms @ 96 kHz` / `64 ms @ 48 kHz`) di tengah *ring buffer* **128 blok** (`64 ms @ 96 kHz` / `128 ms @ 48 kHz`).
   * **Mode Bit-Perfect (Hysteretic PLL Hardware):** Dengan clock sistem **`147,428571 MHz`** (`div_int = 12` @ 96 kHz, `div_int = 24` @ 48 kHz, baseline `-186 ppm`), ISR DMA menjalankan kontrol PLL *Schmitt-trigger* berhisteresis (`< 24` lambat / `> 104` cepat $\rightarrow$ kembali nominal di `64`). Langkah trim disesuaikan per rate: **`step = 2` pada 48 kHz** (`+139,55 ppm` net, simetris dengan 96 kHz) dan **`step = 1` pada 96 kHz**, menjaga aliran 48 kHz & 96 kHz Bit-Perfect tetap sinkron tanpa overflow maupun *resampler* di PC.
   * **Mode Desktop (Closed-Loop Micro-ASRC):** RP2350 mengirim laporan tingkat antrean (*feedback packet* + CRC-8) melalui USB Vendor IN (`EP 0x83`) ke PC. Saat `g_host_asrc_active` aktif dan divider PIO berada pada integer murni (`div_frac8 == 0`), PLL hardware mengunci clock tetap dan *polyphase resampler* (`RateResampler6Ch`) di PC menyesuaikan tempo secara halus tanpa memutus aliran.
   * **Zero-Silence Fallback:** Jika aliran USB dari PC berhenti, ISR DMA otomatis mengarahkan pembacaan ke `g_silence_block` (berisi nol) agar speaker tidak mengeluarkan bunyi *buzz/pop*. Log CDC `[VU 5.1]` melaporkan `U:` (underrun), `O:` (overrun), dan `Q:` (blok tersimpan).
