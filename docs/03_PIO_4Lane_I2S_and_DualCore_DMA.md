# 3. `PIO0` 4-Lane Synchronous I2S Engine & Dual-Core Wait-Free DMA Architecture

🌐 **Language:** **English** | [Bahasa Indonesia](./03_PIO_4Lane_I2S_and_DualCore_DMA.id.md)

[⬅️ Back to Main README](../README.md)

This document explains the inner workings of the multi-lane I2S signal generator in [`firmware/src/i2s_multi.pio`](../firmware/src/i2s_multi.pio), the hardware driver in [`firmware/src/i2s_engine.c`](../firmware/src/i2s_engine.c), and the Dual-Core Cortex-M33 orchestration in [`firmware/src/main.c`](../firmware/src/main.c).

---

## 3.1. Precision Timing Sequence: `PIO0` 4-Lane Synchronous I2S (`i2s_multi.pio`)

Unlike conventional stereo audio DACs that accept only a single data lane, the **`Pulsus PS9850` (`IC602`)** processor receives **3 synchronous parallel I2S data lanes (`ADATA0`, `ADATA1`, `ADATA2`)** sharing a common **`BCK`** and **`LRCK`**.

Within [`i2s_multi.pio`](../firmware/src/i2s_multi.pio), a single PIO State Machine (`PIO0_SM0`, **`8 mA` drive strength** on `GP2..GP7`) drives all four data lines (`GP4..GP7`) simultaneously using the `out pins, 4` instruction, paired with a 2-bit side-set configuration for `LRCK` (`GP2`) and `BCK` (`GP3`):

```mermaid
sequenceDiagram
    participant DMA as DMA Ping-Pong (SRAM)
    participant OSR as PIO0 OSR (Autopull 32-bit)
    participant BCK as GP2 (LRCK) & GP3 (BCK)
    participant DATA as GP4..GP7 (ADATA0..3)
    participant PS as IC602 (Pulsus PS9850)

    Note over DMA,PS: Each 1 Time Frame (1/Fs) = 128 PIO Clock Cycles (64 BCK Cycles @ 50% Duty Cycle)
    DMA->>OSR: Send 4x 32-bit Words (Left Sub-frame: SL, FL, C, 0)
    loop 32 Left Bits (MSB to LSB)
        OSR->>DATA: out pins, 4 (Drive GP4..GP7 simultaneously)
        BCK->>PS: side 0b00 (Falling Edge BCK — Lines Settle)
        BCK->>PS: side 0b10 (Rising Edge BCK — PS9850 Samples Bits!)
    end
    DMA->>OSR: Send 4x 32-bit Words (Right Sub-frame: FR, SR, LFE, 0)
    loop 32 Right Bits (MSB to LSB)
        OSR->>DATA: out pins, 4 (Drive GP4..GP7 simultaneously)
        BCK->>PS: side 0b01 (Falling Edge BCK — Lines Settle)
        BCK->>PS: side 0b11 (Rising Edge BCK — PS9850 Samples Bits!)
    end
```

### Key Timing Characteristics:
* **128 PIO Cycles per Audio Frame (`64 × BCK` at 50% Duty Cycle):**
  * At `Fs = 48 kHz`: `PIO Clock = 6.144 MHz`, `BCK = 3.072 MHz`, `LRCK = 48.00 kHz`.
  * At `Fs = 96 kHz`: `PIO Clock = 12.288 MHz`, `BCK = 6.144 MHz`, `LRCK = 96.00 kHz`.
* **Zero Inter-Channel Skew on Falling Edge `BCK`:** All 32 Left bits (`side 0b00`) and 32 Right bits (`side 0b01`) are driven when `BCK = 0`, ensuring data lines `GP4..GP7` are completely stabilized before `BCK` rises to `1` (`side 0b10` / `side 0b11`) where the `Pulsus PS9850` latches each bit.

---

## 3.2. 4-Lane Bit-Interleaving (`ht306_interleave_4lanes_to_pio_words`)

Because `out pins, 4` shifts 4 bits simultaneously from the *Output Shift Register* (`OSR`) to `GP4..GP7` on every bit clock, the function `ht306_interleave_4lanes_to_pio_words()` in [`i2s_engine.c`](../firmware/src/i2s_engine.c) groups bit $b \in \lbrace 31, \dots, 0 \rbrace$ from each channel into a 4-bit nibble:

* **Bit 0 (`GP4` - `ADATA0`):** `Surround Left (SL)` (when `LRCK=0`) / `Front Right (FR)` (when `LRCK=1`)
* **Bit 1 (`GP5` - `ADATA1`):** `Front Left (FL)` (when `LRCK=0`) / `Surround Right (SR)` (when `LRCK=1`)
* **Bit 2 (`GP6` - `ADATA2`):** `Center (C)` (when `LRCK=0`) / `Subwoofer (LFE)` (when `LRCK=1`)
* **Bit 3 (`GP7` - `ADATA3`):** `0` (7.1 Expansion `Back Left` / `Back Right`)

Each audio sample ($1/F_s$) generates **8 32-bit words (`32 Bytes`)** inside the SRAM ring buffer (4 words for the Left sub-frame + 4 words for the Right sub-frame).

---

## 3.3. Dual-Core Orchestration & Wait-Free SPSC Chained Ping-Pong DMA

To deliver glitch-free audio without ever disabling global interrupts (`__disable_irq`):

```mermaid
flowchart LR
    subgraph CORE0["Core 0 (USB & Control — SRAM)"]
        USB_IRQ["USBCTRL_IRQ (Prio 0)"] --> USB_TASK["ht306_usb_task + EP 0x83"] --> REASM["14B Stream Reassembler"]
    end

    subgraph SPSC1["SPSC Queue 1"]
        PKT_Q["g_packet_queue[64]"]
    end

    subgraph CORE1["Core 1 (SRAM Unpacker)"]
        DEC["Adaptive Lossless Decoder"] --> INT["4-Lane Nibble LUT"]
    end

    subgraph SPSC2["SPSC Queue 2"]
        PIO_RB["g_pio_ring_buffer[128]"]
    end

    subgraph HW_DMA["DMA & PIO0"]
        DMA_AB["Chained DMA (A <-> B)"] --> PIO_SM["PIO0_SM0 (GP2..GP6)"]
        SIL["g_silence_block"] -.->|"Underrun"| DMA_AB
    end

    REASM --> PKT_Q --> DEC
    INT --> PIO_RB --> DMA_AB
```

1. **Race-Condition-Free (`Wait-Free Monotonic SPSC`):**
   * Both queues (USB Packet Queue `Core 0` $\rightarrow$ `Core 1` and I2S Ring Buffer `Core 1` $\rightarrow$ `DMA_IRQ_0`) rely on independent monotonic write/read counters paired with ARM Cortex-M33 memory barrier instructions (`__dmb()`).
   * The entire firmware binary compiles with `pico_set_binary_type(..., copy_to_ram)` so zero XIP QSPI flash cache misses can stall `Core 1` unpacking or interrupt handlers.
2. **Deterministic Stack Safety & High-Priority USB Service:**
   * All decoding scratch buffers (`g_core1_decoded_i2s32`) are pre-allocated statically in SRAM, keeping `Core 1`'s `2 KB` stack completely safe.
   * `USBCTRL_IRQ` runs at **`PICO_HIGHEST_IRQ_PRIORITY`** paired with **`CFG_TUD_VENDOR_EPSIZE = 512U`** (enabling multi-packet USB transfer harvesting per IRQ while keeping wire descriptor `wMaxPacketSize = 64 B` USB 1.1 compliant).
   * `ht306_usb_process_vendor_stream()` dynamically bounds reads by `(free_slots * 14U)` (`min_pkt_len = 14U`) so partial chunks never stall behind full queue boundaries, while `[VU 5.1]` CDC serial logs yield automatically whenever `tud_vendor_available() > 0U`.
3. **Chained Ping-Pong DMA + Fast-Refill (`16`) + Q16 Wakeup Fade-In + Dual Clock Strategy:**
   * Two DMA channels (`g_dma_chan_a` and `g_dma_chan_b`) ping-pong continuously in hardware inside a **128-block ring buffer** (`64 ms @ 96 kHz` / `128 ms @ 48 kHz`), with an initial **64-block prefill watermark** (`32 ms @ 96 kHz` / `64 ms @ 48 kHz`).
   * **Fast-Refill (`HT306_UNDERRUN_REFILL_BLOCKS = 16U`):** After a playback underrun recovery (`g_underrun_recovery`), DMA resumes as soon as `16 blocks` (`8 ms @ 96 kHz`) are buffered rather than waiting for all `64` prefill blocks, avoiding elongated silence gaps.
   * **Q16 Linear Wakeup Fade-In (`ht306_i2s_build_fade_in_block`):** On transition from idle/underrun (`g_need_fade_in`), the first 48-frame wakeup block ramps smoothly from `0` to full amplitude (`Q16` slope `i / 48`) to prevent speaker cone step clicks.
   * **Bit-Perfect Mode (Hardware Hysteretic PLL):** Running off **`147.428571 MHz`** (`1032 MHz / 7 / 1`, `div_int = 12 @ 96 kHz`, `24 @ 48 kHz`), the DMA ISR runs a **Schmitt-trigger hysteretic PLL** (`< 24` slow / `> 104` fast $\rightarrow$ nominal at `64`, `step = 2` at `48 kHz` / `step = 1` at `96 kHz`).
   * **Desktop / Direct Studio Mode (Closed-Loop Micro-ASRC & Integer Clock Lock):** RP2350 streams queue telemetry over `EP 0x83` IN (with `tud_vendor_tx_cb()` instant ACK signaling). When `g_host_asrc_active` is true and the PIO divider sits on an integer boundary (`div_frac8 == 0`), hardware PLL trim holds fixed (`HT306_FB_FLAG_INT_CLK_LOCKED`) while PC `RateResampler6Ch` continuously compensates drift via feedback PI control.
   * **Zero-Silence Fallback:** Whenever no valid audio blocks remain in the ring buffer, DMA switches to `g_silence_block` (pure zero words) and `ht306_i2s_mute_and_stop()` engages prior to BOOTSEL resets.

---

## 3.4. Hardware Synchronization & Protection Filter Flow (`RP2350-Zero`)

To prevent buffer drops, transient clicks, or clock slippage inside the microcontroller, incoming packets pass through four deterministic hardware/firmware guard stages before reaching `IC602 (Pulsus PS9850)`:

### Main Protection & Sync Flow (`Overview`)

```mermaid
flowchart LR
    U1["1. WinUSB Stream\n(EP 0x03 OUT)"] --> U2["2. Sync 0xA55A\n& CRC-8 Filter"]
    U2 --> U3["3. Core 1 Unpack\n& 4-Lane Nibble"]
    U3 --> U4["4. DMA Ring State\n(64 / 16 / Zero)"]
    U4 --> U5["5. Q16 Fade-In\n(48-Frame Ramp)"]
    U5 --> U6["6. Clock Controller\n(PLL / Int Lock)"]
    U6 --> U7["7. PIO0_SM0\n(GP2..GP6 I2S)"]
```

#### Sub-Flow A: DMA Ring Buffer State, Fast-Refill (`16`) & Wakeup Fade-In (`Q16`)

```mermaid
stateDiagram-v2
    [*] --> IdleSilence: Hardware Init (g_silence_block)

    IdleSilence: Idle / Zero Fallback\nOutput g_silence_block | g_need_fade_in = true
    ColdPrefill: Initial Startup Prefill\nWait until Q >= 64 Blocks (32 ms @ 96k)
    UnderrunRecovery: Underrun Fast-Refill\nWait only until Q >= 16 Blocks (8 ms @ 96k)
    FadeInBlock: Q16 Wakeup Fade-In (1 Block)\nLinear ramp i / 48 across 48 frames
    ActiveStream: Continuous DMA Playback\nChained Ping-Pong A <-> B (0-bit mutation)

    IdleSilence --> ColdPrefill: First Packets Arrive
    ColdPrefill --> FadeInBlock: Q >= 64 Reached
    FadeInBlock --> ActiveStream: Ramp Complete
    ActiveStream --> IdleSilence: Ring Empty (Underrun / Host Pause)
    IdleSilence --> UnderrunRecovery: Host Resumes Post-Underrun
    UnderrunRecovery --> FadeInBlock: Q >= 16 Reached
```

#### Sub-Flow B: Dual Clock Synchronization Logic (`Bit-Perfect PLL` vs `Micro-ASRC Lock`)

```mermaid
flowchart TD
    TICK["DMA IRQ Block Complete\nRead Buffered Blocks Q & Mode"] --> MODE{"g_host_asrc_active == true\n& div_frac8 == 0?"}

    MODE -->|"Yes (Desktop / Direct Studio)"| ASRC["Integer Clock Lock Fixed\ndiv_int = 12 (96k) or 24 (48k), frac8 = 0"]
    ASRC --> FB["Report Q & Locked Flag on EP 0x83\nPC RateResampler6Ch Tracks Drift"]

    MODE -->|"No (Bit-Perfect Hardware PLL)"| BAND{"Check Ring Fill Q"}
    BAND -->|"Q < 24"| SLOW["Trim Clock Slower\n(+step frac8)"]
    BAND -->|"Q > 104"| FAST["Trim Clock Faster\n(-step frac8)"]
    BAND -->|"Near Center (64)"| NOM["Return to Nominal Divider\n(step = 1 @ 96k, step = 2 @ 48k)"]
```

### Stage-by-Stage Hardware Filter Explanation
1. **Sync-Word & `CRC-8` Framing Filter (`USB Reassembler`):** Scans incoming 64-byte USB bulk chunks for header `0xA55A` and checks `CRC-8` across header bytes `[2..12]` plus payload before entering `g_packet_queue[64]`. Corrupted frames are discarded cleanly without stalling valid packets or creating loud noise bursts.
2. **Startup Prefill (`64`) vs Underrun Fast-Refill (`16`) Guard:** On initial stream startup, DMA keeps outputting clean zeros until `64` blocks (`32 ms @ 96 kHz`) accumulate—giving half a ring buffer of jitter cushion. If a transient USB interruption drains the ring completely later on, recovery requires only `16` blocks (`8 ms @ 96 kHz`) so playback resumes rapidly.
3. **`Q16` Linear Wakeup Fade-In (`48` Samples):** Whenever audio exits silence or underrun (`g_need_fade_in`), `ht306_i2s_build_fade_in_block()` scales the first 48 frames monotonically from `0%` to `100%` amplitude, eliminating DC-step clicks at speaker cones without distorting subsequent continuous blocks.
4. **Dual Clock Drift Filter (`Hysteretic PLL` vs `Integer Clock Lock`):** Prevents crystal oscillator mismatch between PC USB (`48/96 kHz` nominal) and RP2350 (`147.428571 MHz`). In **Bit-Perfect Mode**, hardware trims `PIO0` fractional divider (`step=1 @ 96k`, `step=2 @ 48k`) using wide hysteresis bounds (`< 24`, `> 104` $\rightarrow$ `64`). When host **Micro-ASRC** (`EP 0x83`) is active, RP2350 locks its divider strictly to integer counts (`div_frac8 = 0`, zero hardware clock modulation jitter) while the PC smoothly tracks drift via polyphase interpolation.
5. **`Zero-Silence` Fallback (`g_silence_block`):** Keeps `BCK`/`LRCK` running cleanly with `0x00000000` data whenever PC playback pauses so `IC602 (Pulsus PS9850)` never loses I2S clock lock or clicks when audio resumes.
