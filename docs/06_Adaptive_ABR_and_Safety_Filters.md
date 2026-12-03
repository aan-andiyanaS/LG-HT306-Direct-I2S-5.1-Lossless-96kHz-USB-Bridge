# 6. Adaptive USB Bandwidth Safety Filters (`AdaptiveUsbBudgetController` & Mode Experiment)

🌐 **Language:** **English** | [Bahasa Indonesia](./06_Adaptive_ABR_and_Safety_Filters.id.md)

[⬅️ Back to Main README](../README.md) · Previous: **[5. Lossless Codec Specification](./05_Lossless_Codec_Specification.md)** · Next: **[7. RP2350 PIO 4-Lane I2S & DMA](./07_RP2350_PIO_I2S_and_DualCore_DMA.md)**

This specification documents the host-side bandwidth protection, stall detection, and manual override quantizer implemented across [`pc_stream_app/src/audio_capture.cpp`](../pc_stream_app/src/audio_capture.cpp), [`pc_stream_app/src/audio_rate_dsp.h`](../pc_stream_app/src/audio_rate_dsp.h), and [`pc_stream_app/src/usb_transport.cpp`](../pc_stream_app/src/usb_transport.cpp).

---

## 6.1. Why Hybrid Adaptive Rate Control is Required

USB 1.1 Full-Speed (`12 Mbps`) has a real physical throughput wall near **`1,000 KB/s`** (including USB Host Controller / Transaction Translator overhead). While typical multichannel audio compresses losslessly to ~`716.1 KB/s`, worst-case full-scale noise or complex passages can temporarily spike near verbatim size (`878 B` per `0.5 ms` block = `1,715 KB/s` at `96 kHz`), saturating the OS WinUSB bulk queue or draining the microcontroller's `64 ms` ring buffer (`128` blocks).

Instead of permanently degrading bit depth or hard-clipping audio, the PC companion runs a **per-block (`0.5 ms`) deterministic safety pipeline** targeting **`<= 960 KB/s`**:
1. **Default Lossless Operation (`24-bit`):** Passes full `24-bit` bit-exact PCM whenever wire headroom and queue stability allow (`shift = 0`).
2. **Smooth `1-Bit` Graceful Degradation (`23..16 bit`):** Steps down in `1-bit` increments (with `TPDF` dither) only when bandwidth/queue/stall guards fire, enforced strictly at a **`16-bit` CD-quality floor (`kMaxAutoShiftBits = 8`)**.
3. **Calm Recovery (`1,500 ms` Hold + Speculative Probe):** Waits for `1,500 ms` of stable headroom before probing upward `1 bit` at a time until `24-bit` bit-exact operation resumes.

---

## 6.2. Unified Sensor Arbitration & Bit-Depth State Machine

Every `48`-frame block evaluates four priority levels inside `AdaptiveUsbBudgetController::UpdateAfterEncode()` before updating `active_shift_bits` for the next subframe (`P1` Emergency → `P2` Fast VBV Debt → `P3` Slow EWMA / Moderate Queue → `P4` Calm Step-Up Accumulation):

```mermaid
flowchart TD
    M["Encoded Packet Metrics & Hardware Telemetry"] --> S1["VBV Debt Accumulator\n+packet_len - 960 KB/s drain"]
    M --> S2["Slow EWMA Filter\nAverage Throughput KB/s"]
    M --> S3["RP2350 BBA Sensor\nusb_queued_blocks (EP 0x83)"]
    M --> S4["QPC WinUSB Sensor\nOVERLAPPED TX Wait Debt"]

    S1 --> G1
    S2 --> G1
    S3 --> G1
    S4 --> G1

    G1{"P1 Emergency?\n(Q < 12 or New QPC Stall) & Rate >= 650 KB/s\n(Outside 250 ms Grace)"}
    G2{"P2 / Fast Overload?\nVBV >= 16 KB (+2b) or >= 8 KB (+1b)\nor (Q < 24 & Rate >= 700 KB/s)"}
    G3{"P3 Sustained Overload?\nEWMA > 1,040 KB/s (> 60 ms)"}

    DN["Trigger Shift Step-Down (+1 or +2 bit)\nApply TPDF Dither | Floor = 16-Bit (shift <= 8)"]
    OK["No Overload Active\nUpdate Green-Zone Recovery Counter"]

    G1 -->|"Yes"| DN
    G1 -->|"No"| G2
    G2 -->|"Yes"| DN
    G2 -->|"No"| G3
    G3 -->|"Yes"| DN
    G3 -->|"No"| OK
```

```mermaid
stateDiagram-v2
    state "Full 24-Bit" as Full24
    state "ABR Fine-Shift" as DynShift
    state "Wake Grace" as Grace
    state "Mode Experiment" as ExpMode

    [*] --> Full24
    Full24 --> DynShift: Overload
    DynShift --> DynShift: Step or Probe
    DynShift --> Full24: shift = 0
    Full24 --> Grace: Wake or Start
    Grace --> Full24: 250 ms
    Full24 --> ExpMode: Enable
    DynShift --> ExpMode: Enable
    ExpMode --> Full24: Disable
```

* **State Definitions & Transition Rules:**
  * **`Full 24-Bit` (`shift = 0`):** Pure bit-exact `24-bit` pass-through to the lossless encoder. Transitions to `ABR Fine-Shift` on overload triggers (`40–120 ms` cooldown).
  * **`ABR Fine-Shift` (`23..16 bit` | `TPDF ON`):** Inside this state, sustained overload steps down `+1` or `+2` bits (`shift <= 8`, `16-bit` floor). When wire rate stays `<= 950 KB/s` (`<= 915 KB/s` within `600 ms` of QPC stall) and `Q >= 42/128` for `>= 1,500 ms`, the controller probes `-1` step up until `shift = 0` restores `Full 24-Bit`.
  * **`Wake Grace` (`250 ms`):** Suppresses BBA emergency drops for `250 ms` after stream start or Windows wake while RP2350's SRAM ring refills.
  * **`Mode Experiment` (`1..24 bit`):** Bypasses Hybrid ABR completely for manual fixed bit-depth evaluation.

---

## 6.3. Individual Sub-Filter Workflows & Mechanisms (`7` Modules)

### Sub-Filter 1: Silence Gate (`~600 ms`) & Wake/Resume Grace Window (`250 ms`)
**Purpose:** Prevents empty desktop silence from wasting USB transfers, resets stale filter state on pause, and masks empty-queue alarms while the RP2350 SRAM ring refills on playback start/wake.
* **Mechanism (`audio_capture.cpp`):**
  1. Tracks maximum absolute sample amplitude per `48`-frame block (`m_current_block_peak`). If `!is_sweep`, `allow_silence_gate == true`, and `peak < 1e-6f`, increments `m_silent_blocks_streak`; any audio activity resets the streak to `0`.
  2. When `m_silent_blocks_streak > silence_limit` (`((output_rate / 48) * 6) / 10` = `1,200` blocks at `96 kHz` / `600` blocks at `48 kHz`, i.e., `~600 ms`), flushes pending USB batch packets, sets `m_was_in_silence_standby = true`, resets `m_usb_budget.Reset()`, resets ASRC PI state (`0.0 ppm`), and clears `last_queue_update_ms = 0` / `usb_queued_blocks = 0`.
  3. On audio return (`m_was_in_silence_standby == true`), stamps `m_stream_resume_tick_ms = now_ms`. For the next `250 ms` (`in_resume_grace = (now - resume_tick) < 250`), forces `has_q = false` so BBA low-queue drops are suppressed while the buffer refills.

### Sub-Filter 2: Experiment Mode Override & Manual Quantizer (`1..24 bit`)
**Purpose:** Isolates controlled bit-depth evaluation (`1..24 bit`) across all profiles (including Direct Studio) without dynamic ABR intervention.
* **Mechanism (`audio_capture.cpp` & `audio_rate_dsp.h`):**
  1. Clamps `exp_target_bits` to `[1..24]`, calls `m_usb_budget.Reset()`, and computes `exp_shift_bits = clamp(24 - target_bits, 0, 15)`.
  2. **24-bit:** Passes `pcm6ch_block` straight to the encoder with zero dither and `shift_bits = 0`.
  3. **1-bit:** Preserves `s == 0 -> 0` (so `0x7F` Silent-Skip remains active), optionally adds `NextTpdfDither(rng, 23)`, and maps non-zero values to a symmetric mid-riser level (`+/- 2^22`).
  4. **2..23-bit:** Preserves `s == 0 -> 0`, optionally adds `NextTpdfDither(rng, drop_bits)`, applies symmetric rounding `(val +/- half) >> drop_bits`, clamps to `[-(2^(bits-1)), 2^(bits-1)-1]`, left-aligns (`q << drop_bits`), and sends the block to the encoder with `exp_shift_bits`.

### Sub-Filter 3: VBV Leaky-Bucket Wire-Debt Tracker (`wire_debt_bytes`)
**Purpose:** Tracks instantaneous packet excess over sustainable wire capacity (`960 KB/s`), reacting in `30..40 ms` before RP2350's `64 ms` buffer can starve during sudden dense bursts.
* **Equations & Thresholds (`audio_rate_dsp.h`):**
  * `blocks_per_sec = output_rate / 48` (`2,000` at `96 kHz`; `1,000` at `48 kHz`)
  * `budget_bytes = (960.0 * 1024) / blocks_per_sec` (`480 B` at `96 kHz`; `960 B` at `48 kHz`)
  * Debt update per packet:

$$\mathrm{wire\_debt} \leftarrow \mathrm{clamp}\!\left(\mathrm{wire\_debt} + (\mathrm{pkt\_bytes} - \mathrm{budget\_bytes}),\ 0,\ 49152\right)$$

  * **Trigger (Priority 2):** If `wire_debt >= 8,192 B` (`~8 ms` backlog), `down_cooldown == 0`, and `active_shift < 8`: increments `active_shift` by **`+2` bits** when `wire_debt >= 16,384 B` (and `shift + 2 <= 8`) or **`+1` bit** otherwise; sets cooldown `80/40` blocks (`~40 ms`), halves `wire_debt *= 0.5`, and resets `overload_blocks = stable_blocks = 0`.

### Sub-Filter 4: Slow EWMA Throughput Filter (`ewma_kbs`)
**Purpose:** Smooths instantaneous bursts (`alpha = 0.02` at `96 kHz` / `0.04` at `48 kHz`) so brief transients do not trigger drops, while providing quiet-audio noise floors for all downward triggers.
* **Equations & Thresholds (`audio_rate_dsp.h`):**
  * On first block: `ewma_kbs = pkt_kbs`; thereafter: `ewma_kbs += alpha * (pkt_kbs - ewma_kbs)`.
  * **Quiet Signal Floors:** If `ewma_kbs < 650.0 KB/s`, Priority-1 Emergency is blocked; if `< 700.0 KB/s`, Moderate Queue step-down is blocked.
  * **Sustained Overload (Priority 3):** Increments `overload_blocks` while `ewma_kbs > 1,040.0 KB/s` (else resets to `0`). Once `overload_blocks >= 120` (`96 kHz`) / `60` (`48 kHz`) (`~60 ms`), steps down `+1 bit` (`shift < 8`, `cooldown == 0`), sets longer cooldown `240/120` blocks (`~120 ms`), and halves `wire_debt`.

### Sub-Filter 5: RP2350 BBA Ring-Buffer Feedback Filter (`EP 0x83`)
**Purpose:** Reads actual SRAM fill (`usb_queued_blocks` out of `128` blocks returned every `20 ms`) to catch host-to-MCU lag directly.
* **Gates & Decision Zones (`audio_capture.cpp` & `audio_rate_dsp.h`):**
  1. **Freshness & Deduplication:** Telemetry is usable only if `!in_resume_grace` and age `< 1,500 ms` (`has_q`). Actionable downward triggers also require `q_ts_ms != last_q_step_ts_ms` (`IsQueueActionable`) so a single `20 ms` telemetry value never triggers repeated drops across multiple `0.5 ms` audio blocks.
  2. **`Q < 12` & `ewma >= 650` (`q_emergency`):** Fires Priority-1 Emergency (`+2` bits if `ewma > 1020`, else `+1`), `40 ms` cooldown, records `last_q_step_ts_ms`.
  3. **`12 <= Q < 24` & `ewma >= 700` (`q_moderate`):** Fires Priority-3 immediate `+1 bit` step-down, `120 ms` cooldown, records `last_q_step_ts_ms`.
  4. **`24 <= Q < 42`:** Holds active shift (blocks step-up probing).
  5. **`Q >= 42`:** Healthy buffer occupancy (permits step-up timer accumulation).

### Sub-Filter 6: WinUSB QPC Driver TX Stall Filter (`OVERLAPPED` Wait Debt)
Measures high-resolution `QueryPerformanceCounter` waiting latency when rotating through the `8` asynchronous WinUSB bulk TX slots, detecting Windows USB scheduler (`xHCI` / Hub) congestion early before SRAM empties:

```mermaid
flowchart TD
    TX_PRE["Select Next WinUSB Async Slot\n(1 of 8 OVERLAPPED Slots)"] --> PEND{"slot.pending\n== true?"}
    PEND -->|"No (Slot Free)"| DECAY["m_tx_wait_debt_us =\nmax(0, debt - 3,000 us)"]
    PEND -->|"Yes (Host Queue Full)"| WAIT["QueryPerformanceCounter Start/End\nWaitForSingleObject(event, 260 ms) -> wait_us"]

    WAIT --> THR_W{"wait_us >= 1,000 us\n(>= 1 ms Real Stall)?"}
    THR_W -->|"No (< 1 ms)"| DECAY
    THR_W -->|"Yes"| ADD_W["m_tx_wait_debt_us =\nmin(debt + wait_us, 60,000 us)"]

    ADD_W --> STALL{"debt >= 10,000 us (10 ms)\nOR wait_us >= 16,000 us (16 ms)?"}
    STALL -->|"No"| SUBMIT["Submit Next WinUSB Bulk TX"]
    STALL -->|"Yes"| STAMP_TX["Stamp m_last_tx_stall_ms = now_ms\nHalve m_tx_wait_debt_us /= 2"]

    STAMP_TX --> CAPT["Audio Thread Check:\nrecent_tx_stall = (now - tx_stall_ts) < 600 ms\nIf ewma >= 650 & ts != last_tx_stall_ts -> Priority 1 Drop\nBlocks All Step-Up Recovery for 600 ms"]
```

### Sub-Filter 7: TPDF Dither Quantizer & Speculative Step-Up Probe (`1,500 ms`)
Applies zero-mean triangular `Xorshift32` dither (`u1 - u2` in `(-2^sb, +2^sb)`, skipped on true zero `s == 0` or emergency `sb >= 12`) and validates upward recovery via a **speculative trial encode** before committing to restore higher bit depth:

```mermaid
flowchart TD
    GATES{"Green-Zone Conditions Met?\nshift > 0 & cooldown == 0 & !recent_tx_stall &\ndebt <= 1,024 B & Q >= 42 & ewma < 915 KB/s"}
    GATES -->|"No"| DEC_ST["If stable_blocks > 0: stable_blocks--\nNormal Encode at chosen_sb"]
    GATES -->|"Yes"| INC_ST["Increment stable_blocks up to\n3,000 @ 96k / 1,500 @ 48k (~1,500 ms)"]

    INC_ST --> READY{"stable_blocks >=\n1,500 ms Hold?"}
    READY -->|"No"| NORM_ENC["Normal Encode Path at chosen_sb"]
    READY -->|"Yes"| PROBE["Speculative Trial Encode\nat cand_sb = chosen_sb - 1 (+1 Bit)"]

    PROBE --> CHK_CAND{"cand_kbs <= 950.0 KB/s?"}
    CHK_CAND -->|"Yes (Headroom Verified)"| COMMIT["Commit Step-Up (active_shift--)\nReset stable_blocks & overload_blocks\nTransmit Trial Packet Directly!"]
    CHK_CAND -->|"No (Too Dense)"| REJECT["Reject Step-Up & Rewind Timer\nstable_blocks = up_hold / 2 (~750 ms)\nRe-Encode Safely at chosen_sb"]

    NORM_ENC --> DITH_GATE{"skip_dither?\n(sb == 0 OR s == 0 OR\n[sb >= 12 & Emergency])"}
    REJECT --> DITH_GATE
    DITH_GATE -->|"Yes"| RAW_CODEC["Pass Samples Directly to Codec"]
    DITH_GATE -->|"No"| ADD_DITH["Add NextTpdfDither = u1 - u2 (Xorshift32)\nClamp [-8,388,608 .. +8,388,607] -> Codec"]
```

---

## 6.4. Quick Reference Parameter Table

| Filter Module | Core Input | Key Code Thresholds, Clamps & Timings |
| :--- | :--- | :--- |
| **1. Silence Gate & Grace** | Block Peak & Tick | Silence `< 1e-6f` for `~600 ms` (`1,200`/`600` blk); Wake grace **`250 ms`**. |
| **2. Experiment Override** | UI `experiment_mode` | Manual **`1..24 bit`**; `shift_bits [0..15]`; resets ABR & optional TPDF. |
| **3. VBV Leaky-Bucket** | `pkt_bytes` | Drain **`960 KB/s`**; `+1 bit` @ **`8,192 B`**, `+2 bit` @ **`16,384 B`**; cap `49,152 B`; `~40 ms` cooldown. |
| **4. Slow EWMA Filter** | `pkt_kbs` | `alpha = 0.02/0.04`; ceiling **`1,040 KB/s`** (`~60 ms`); floors **`650 / 700 KB/s`**; `~120 ms` cooldown. |
| **5. RP2350 BBA Feedback** | `EP 0x83` (`Q / 128`) | Emergency **`Q < 12`**, Moderate **`Q < 24`**, Healthy **`Q >= 42`**, Freshness `< 1,500 ms`. |
| **6. WinUSB QPC Stall** | `WaitForSingleObject` | `>= 1 ms` adds debt (cap `60 ms`); trigger **`>= 10 ms` debt** or **`>= 16 ms` wait**; decay `-3 ms`; **`600 ms`** hold. |
| **7. TPDF & Step-Up Probe** | Trial `cand_sb - 1` | Step-up idle `< 915 KB/s` for **`~1,500 ms`**; accept **`<= 950 KB/s`** (else rewind `50%`); floor **`16-bit`**. |
