# 1. System Architecture & End-to-End Topology (`LG HT306 Direct-I2S`)

🌐 **Language:** **English** | [Bahasa Indonesia](./01_System_Architecture_and_Topology.id.md)

[⬅️ Back to Main README](../README.md) · Next: **[2. Hardware Architecture & Mod Guide](./02_Hardware_Architecture_and_Mod_Guide.md)** · [PC Bridge](./03_PC_Audio_Bridge_Architecture.md) · [PC Audio DSP](./04_PC_Audio_DSP_and_Player_Topology.md) · [Codec Spec](./05_Lossless_Codec_Specification.md) · [ABR Safety Filters](./06_Adaptive_ABR_and_Safety_Filters.md) · [RP2350 PIO & DMA](./07_RP2350_PIO_I2S_and_DualCore_DMA.md)

This document provides the top-level **end-to-end architecture** of the entire system — covering Windows 10/11 host audio routing, USB transport on the `Waveshare RP2350-Zero`, the **Anti-Backpowering** electrical protection layer, and verified schematics of the **LG HT306PD (`EAX63554302`)** mainboard based on the official *Service Manual*.

---

## 1.1. End-to-End System Topology (Hardware & Software Architecture)

The following diagram maps the 6-channel audio signal flow (`FL, FR, C, LFE, SL, SR`), control/telemetry pathways, and power domain boundaries from the PC down to the 6 physical speakers:

```mermaid
flowchart TB
    subgraph PC["1. HOST PC WINDOWS 10/11 (pc_stream_app)"]
        direction TB
        APPS["Playback Apps\n(JRiver / Desktop)"] --> VDEV["VB-Cable Virtual Sink\n(48 / 96 kHz 5.1)"]
        APM["AudioPolicyManager\n(COM Endpoint Switch)"] -.->|"Config"| VDEV
        VDEV --> CAP["AudioCapture\n(DSP Chain — Doc 04 §4.5)"] --> ENC["Adaptive Codec + ABR\n(Doc 05 & Doc 06)"] --> USBTX["UsbTransport (8-Slot)\n(EP 0x03 OUT / 0x83 IN)"]
        USBTX <-->|"Telemetry"| WEBUI["Hallmark Swiss Console\n(WebView2 6-Tab SPA)"]
    end

    subgraph MCU["2. WAVESHARE RP2350-ZERO (SRAM copy_to_ram)"]
        direction LR
        TUSB["TinyUSB Stack\n(IRQ Prio 0 | 512B)"] --> REASM["Core 0: Reassembler\n& EP 0x83 Feedback"] --> Q1["g_packet_queue[64]"] --> UNPK["Core 1: Adaptive\nUnpacker (< 0.03 ms)"] --> Q2["g_pio_ring_buffer[128]"] --> DMA["Chained DMA\n(Sync — Doc 07 §7.4)"] --> PIO["PIO0_SM0\n(4-Lane I2S)"]
        REASM -.->|"VU / Stats"| TUSB
    end

    subgraph PROT["3. ANTI-BACKPOWERING ISOLATION (See §1.3)"]
        direction TB
        OPT_IC["Hardware I_off Buffer\n(SN74LVC244A on VCC33)"]
        OPT_FW["Firmware GP10 Auto-Hi-Z\n(Zero-IC Fallback)"]
    end

    subgraph HT["4. LG HT306PD MAINBOARD (PCB EAX63554302)"]
        direction TB
        INJ["Lifted SMD Pads (Pad B)\nR648, R647, R631..R633"] --> PS["IC602: Pulsus PS9850\n(69-Band EQ + PWM)"] --> AMP["IC701/702: TI TAS5352\n(330W Class-D)"] --> SPK["6 Speakers (5.1)"]
        MICOM["IC101: MICOM (LC87F5M64A)"] -->|"I2C Intact"| PS
    end

    USBTX ==>|"USB Bulk + CDC"| TUSB
    PIO ==>|"GP2..GP6 (33R Series)"| PROT ==> INJ
```

---

## 1.2. Mainboard Schematic Topology (`IC501` ↔ `IC201` ↔ `IC602` Injection Point)

Based on official schematic verification from the *LG HT306PD Service Manual* (`MAIN & AMP (#1)` & `(#2)`), there are **two groups of series damping resistors** along the I2S signal traces. The resistors that **must be desoldered/lifted** are the five resistors directly in front of **`IC602` (`R648, R647, R631, R632, R633`)** so that the ADC **`IC201 (CS5346)`** remains safely isolated alongside `IC501`.

```mermaid
flowchart LR
    subgraph MT["IC501: MediaTek MT1389FE/MH (DVD SoC)"]
        P156["Pin 156 LFE/GPIO -> R545 (100R)"]
        P158["Pin 158 AR/GPIO -> R547 (33R)"]
        P161["Pin 161 ALS/GPIO -> R550 (100R)"]
        P162["Pin 162 CENTER -> R551 (33R)"]
        P160["Pin 160 AL/GPIO1 -> R549 (33R)"]
        P157["Pin 157 ARS/GPIO -> R546 (100R)"]
    end

    subgraph ADC["IC201: CS5346-CQZ (Stereo ADC AUX/Tuner)"]
        A44["Pin 44 MCLK <- R205 (22R)"]
        A42["Pin 42 SCLK <- R203 (22R)"]
        A43["Pin 43 LRCK <- R202 (22R)"]
        A41["Pin 41 SDOUT -> R204 (22R) -> ADC_DATA"]
    end

    subgraph TP["Upstream Test Points (Pad A — Disconnected from IC602)"]
        T_BCK["TP609: BCK\n[R648 47R LIFTED]"]
        T_LRCK["TP608: LRCK\n[R647 47R LIFTED]"]
        T_D0["TP610: ADATA0\n[R631 100R LIFTED]"]
        T_D1["TP611: ADATA1\n[R632 100R LIFTED]"]
        T_D2["TP612: ADATA2\n[R633 100R LIFTED]"]
    end

    subgraph RP["RP2350-Zero Injection (+ Buffer/33R)"]
        G2["GP2 (LRCK) -> 33R"]
        G3["GP3 (BCK) -> 33R"]
        G4["GP4 (ADATA0 SL/FR) -> 33R"]
        G5["GP5 (ADATA1 FL/SR) -> 33R"]
        G6["GP6 (ADATA2 C/LFE) -> 33R"]
        G7["GP7 (ADATA3 7.1) — NOT CONNECTED"]
    end

    subgraph PS["IC602: Pulsus PS9850 (VDD_IO 3.26V | Core 1.25V)"]
        PS4["Pin 4: SBCK (Pad B)"]
        PS5["Pin 5: SLRCK (Pad B)"]
        PS6["Pin 6: SSDIN0 (Pad B)"]
        PS7["Pin 7: SSDIN1 (Pad B)"]
        PS8["Pin 8: SSDIN2 (Pad B)"]
        PS9["Pin 9: SSDIN3 (NC on PCB)"]
        PS_CTL["Pin 50 SO_SDA, 51 SCK_SCL, 53 nRESET"]
        PS_CLK["Pin 55 XIN, 56 XOUT <-> Crystal X602 (19.2 MHz)"]
    end

    subgraph CTRL["IC101: Audio MICOM (LC87F5M64A)"]
        C_I2C["PWM_DAT -> R638 (100R)\nPWM_CLK -> R637 (100R)\n9830_RESET -> R636 (100R / TP613)"]
        C_IR["RCU_IN (CN103 Pin 5 <- Front IR RC301)"]
    end

    P156 -->|"MCLK"| A44
    P158 -->|"BCK"| A42
    P161 -->|"LRCK"| A43

    P158 --> T_BCK
    P161 --> T_LRCK
    P162 --> T_D0
    P160 --> T_D1
    P157 --> T_D2

    T_BCK -.-x|"Physical Cut"| PS4
    T_LRCK -.-x|"Physical Cut"| PS5
    T_D0 -.-x|"Physical Cut"| PS6
    T_D1 -.-x|"Physical Cut"| PS7
    T_D2 -.-x|"Physical Cut"| PS8

    G2 ==>|"Pad B"| PS5
    G3 ==>|"Pad B"| PS4
    G4 ==>|"Pad B"| PS6
    G5 ==>|"Pad B"| PS7
    G6 ==>|"Pad B"| PS8

    C_I2C ==>|"INTACT (EQ, Vol, Unmute)"| PS_CTL
```

> **Crucial Schematic Notes:**
> * For Dual-Mode setups (`74LVC157`), Input `A` (stock DVD signal) can be tapped from **`TP609`, `TP608`, `TP610`, `TP611`, `TP612`** or `Pad A` of lifted `R648..R633` (requires **2× `74LVC157`** ICs for 5 lines).
> * **`GP9` (`REMOCON_TX`)** on `firmware/include/ht306_control.h` is left unconnected in the initial injection stage because the `RCU_IN` line connects to the `3.7VA` standby rail.

---

## 1.3. Electrical Topology, Power Domains, & Anti-Backpowering Protection

The diagram below highlights the root cause of *back-powering* (the `VCC33` rail drops to `0V` when HT306 is in Standby/Off while RP2350-Zero receives continuous `5V` from PC USB) alongside the two isolation mechanisms that prevent hardware damage:

### Power Domain Architecture (`PC Always-On` vs `HT306 Switched VCC33`)

```mermaid
flowchart LR
    subgraph PWR_PC["PC Domain (Always-On)"]
        USB5["USB VBUS (5V)"] --> RP33["RP2350 LDO (3.3V)"] --> RP_IO["GP2..GP6 Outputs"]
    end

    subgraph PWR_HT["LG HT306 Domain (SMPS -> Mainboard)"]
        AC["Mains AC 220V"] --> T901["Standby T901\n(3.7VA Rail)"]
        AC --> T902["Main T902\n(VCC50 / PVDD 34.8V)"]
        T901 --> MIC_P["IC101 MICOM (~3.48V)"]
        T901 --> IC102["IC102 Reg 278R33"]
        MIC_P -->|"V33_CTL\n(ON=HIGH)"| IC102
        IC102 -->|"3.28V ON / 0V Stby"| VCC33["VCC33 -> IC602 VDD_IO"]
    end

    GND_BUS["Star Ground: RP2350 GND <==> HT306 DGND"]
```

### How Both Isolation Schemes Prevent `IC602` Back-Powering
* **Primary Scheme — Hardware `I_off` Buffer (`SN74LVC244A`, Recommended):**
  * Power the octal buffer IC exclusively from the **HT306 switched `VCC33` rail (`C146+`)**, not the PC's USB `3.3V`. Tie enable pins `1OE#` and `2OE#` to `GND`, route `RP2350` `GP2..GP6` to buffer inputs (`A`), and wire outputs (`Y`) through `33 Ω` series resistors to `IC602` Pins `4..8`.
  * **Electrical behavior:** When HT306 is **ON (`VCC33 = 3.28V`)**, all 5 I2S signals pass with clean TTL/CMOS drive; when HT306 enters **Standby/Off (`VCC33 = 0V`)**, TI `SN74LVC244A` partial-power-down (`I_off`) circuitry puts all `Y` outputs into **true high-impedance isolation (`Hi-Z`)**, blocking any leakage current into the unpowered `IC602`.
* **Zero-IC Alternative — `GP10` Voltage Sense + Firmware Auto-Hi-Z:**
  * Sample `HT306 VCC33` through a resistive voltage divider (**`10 kΩ` series resistor** from `C146+` + **`100 kΩ` pull-down** to `GND`) connected to **`RP2350 GP10`** (protects `GP10` ESD diodes while yielding `~3.0V` logic `HIGH` when HT306 is ON and `0V` when Standby).
  * **Firmware behavior:** While `GP10 == LOW`, firmware holds `GP2..GP8` in floating input state (`Hi-Z`) with the Blue LED lit. When `GP10` rises `HIGH`, firmware enforces a `400 ms` boot delay so `IC101` completes `I2C` initialization of `IC602` before switching `PIO0` active; returning to Standby immediately floats all pins back to `Hi-Z`.

---

## 1.4. Safe Power Sequencing State Machine

```mermaid
stateDiagram-v2
    [*] --> BOOT_HIZ: USB Connected
    BOOT_HIZ: I2S Pins Hi-Z / Isolated\nBlue Standby LED | USB Active

    BOOT_HIZ --> WAIT_HT306_ON: Monitor VCC33 / GP10
    WAIT_HT306_ON --> HT306_BOOT_DELAY: HT306 ON (VCC33 = 3.28V)
    HT306_BOOT_DELAY: Wait 300-500 ms\nIC101 I2C Init Complete
    HT306_BOOT_DELAY --> I2S_IDLE_ZERO: Enable I2S Buffer\nStream g_silence_block

    I2S_IDLE_ZERO --> STREAMING_ACTIVE: EP 0x03 Packets Active
    STREAMING_ACTIVE: 48k (Green) / 96k (Purple)\nPIO0 4-Lane + Clock Lock

    STREAMING_ACTIVE --> I2S_IDLE_ZERO: PC Stopped -> Zero Silence
    STREAMING_ACTIVE --> SAFE_ISOLATE: HT306 Standby (VCC33 = 0V)
    I2S_IDLE_ZERO --> SAFE_ISOLATE: HT306 Standby (VCC33 = 0V)

    SAFE_ISOLATE: Instant I_off / Firmware Hi-Z\nUSB Link Stays Connected
    SAFE_ISOLATE --> WAIT_HT306_ON: Ready for Next Power-On
```

---

## 1.5. Workbench Quick Reference Table (Pinout, Parts, & Test Points)

| Line / Signal | Pin `RP2350-Zero` | Series Resistor | Original Component on PCB `EAX63554302` (Lifted) | Upstream Test Point (`Pad A`) | Target on `IC602 (PS9850)` (`Pad B`) |
| :--- | :---: | :---: | :--- | :---: | :--- |
| **`I2S_LRCK`** | `GP2` | `33 Ω` series | **`R647`** (`47 Ω`) | `TP608` | **Pin 5** (`SLRCK`) |
| **`I2S_BCK`** | `GP3` | `33 Ω` series | **`R648`** (`47 Ω`) | `TP609` | **Pin 4** (`SBCK`) |
| **`I2S_ADATA0`** (`SL/FR`) | `GP4` | `33 Ω` series | **`R631`** (`100 Ω`) | `TP610` | **Pin 6** (`SSDIN0`) |
| **`I2S_ADATA1`** (`FL/SR`) | `GP5` | `33 Ω` series | **`R632`** (`100 Ω`) | `TP611` | **Pin 7** (`SSDIN1`) |
| **`I2S_ADATA2`** (`C/LFE`) | `GP6` | `33 Ω` series | **`R633`** (`100 Ω`) | `TP612` | **Pin 8** (`SSDIN2`) |
| **Sense `VCC33` *(Firmware Auto-Hi-Z)*** | `GP10` | `10 kΩ` series + `100 kΩ` to `GND` | *(Do not lift any resistor)* | — | **`+` Leg of `C146`** / **`IC102` Pin 2** (`3.28V` ON / `0V` Standby) |
| **`MUX_SELECT` *(Dual-Mode)*** | `GP8` | Pull-down `10 kΩ` to `GND` | *(Uses 2× `74LVC157`, powered by `VCC33`)* | — | Pin `Select` on both `74LVC157` ICs |
| **Common Ground** | `GND` | Short thick wire | `DGND` point near `IC602` | — | Common reference **must be soldered first** |
| **Not Connected** | `GP7`, `GP9` | — | Pin 9 `IC602` (`SSDIN3`) is NC; `RCU_IN` is on `3.7VA` | — | **Do not connect** during initial I2S setup |

---

## 1.6. Bench Testing Direct Injection Guidelines

For bench tests before the permanent `SN74LVC244A` buffer circuit is installed, direct connections from `GP2..GP6` to `Pad B` can be safely conducted under strict rules:

### 1.6.1. Wiring Rules & Series Damping Resistors
* **Mandatory Series Resistors:** Always insert **`33 Ω – 100 Ω`** damping resistors between `GP2..GP6` and `Pad B` (e.g., `47 Ω` for clocks `GP2/GP3` and `100 Ω` for data lines `GP4..GP6`). Never use raw `0 Ω` wire.
* **Short Leads:** Keep wire lengths uniform and **≤ 10 cm**.
* **GND Connection First:** Solder the `GND` line between `RP2350-Zero` and HT306 `DGND` prior to connecting any signal wires.

### 1.6.2. Strict Manual Power-On / Power-Off Sequence
Because the `PIO0` engine on the RP2350 begins outputting active `3.3V` clock signals as soon as it is plugged into the PC, the following sequence **must be obeyed without exception**:

```mermaid
sequenceDiagram
    autonumber
    participant HT as LG HT306 (VCC33)
    participant PS as IC602 (Pulsus PS9850)
    participant RP as Waveshare RP2350-Zero
    participant PC as Host PC (USB)

    Note over HT,PC: POWER-ON PROCEDURE
    HT->>PS: 1. Plug in AC 220V & Turn Power ON -> Set to AUX Mode
    HT->>PS: 2. Wait 2-3 seconds (VCC33 stabilizes at 3.28V, IC101 completes init)
    PC->>RP: 3. ONLY THEN connect USB Type-C to PC (RP2350 boots)
    RP->>PS: 4. PIO0 begins streaming I2S to Pad B (Safe: VCC33 is already live)
    PC->>PS: 5. Play test audio with low volume (VOL 3-5)

    Note over HT,PC: POWER-OFF PROCEDURE
    PC->>RP: 6. Stop audio playback on PC
    PC->>RP: 7. UNPLUG RP2350 USB CABLE FROM PC FIRST (RP2350 powers down to 0V)
    HT->>PS: 8. ONLY THEN turn off or standby the HT306 (VCC33 drops to 0V)
```

> [!CAUTION]
> Never turn off or standby the HT306 while the RP2350 USB cable is still plugged into the PC, and never plug the USB cable in while the HT306 is off. Inverting this sequence will cause `3.3V` logic voltages from the RP2350 to backfeed into the unpowered `IC602` (*parasitic back-powering*), risking permanent silicon degradation.

---

## 1.7. Complete Protection & Signal Filtering Map (Cross-Document Guide)

Every subsystem in the repository enforces dedicated filters and safety gates at its boundary. For parameter breakdowns and architecture details per subsystem, consult:

| Domain Layer | Protection & Filtering Pipelines Covered | Detailed Documentation |
| :--- | :--- | :--- |
| **PC Audio DSP Chain** | Format normalization (`1.0..7.1 -> 5.1`), 64-phase Polyphase Blackman Sinc + Closed-Loop `EP 0x83` Micro-ASRC, `StudioSurroundShaper` Butterworth biquads (`24 Hz / 110 Hz / 120 Hz / 6.5 kHz / 12 kHz`) + `15 ms` Haas delay, `ApplyOutputTopology` fold-down, `tanh()` Soft Limiter (`0.85 -> 0.9885`), Time-Alignment (`0..25 ms`), Lip-Sync (`0..200 ms`), Silence Gate (`~600 ms`). | [04. PC Audio DSP & Player Topology §4.5](./04_PC_Audio_DSP_and_Player_Topology.md#45-complete-pc-audio-dsp--safety-filter-pipeline-pc_stream_app) |
| **Lossless Codec Protocol** | **Adaptive Multi-Stage** compression (`16-in-24` auto-shift, `0x7F` Silent Skip, Pairwise Mid-Side, `0..15` 1-bit Fine-Shift, `Order-4/1/2/0` predictors, Escaped Golomb-Rice + `CRC-8`, Packed Verbatim `32..10b`). | [05. Lossless Codec Specification §5.3](./05_Lossless_Codec_Specification.md#53-multi-stage-encoder-pipeline-order-4120-shift-mid-side--verbatim-guard) |
| **USB Bandwidth Safety Filters (Hybrid ABR)** | **7 Sub-Filter Safety Pipeline**: Silence Gate (`~600 ms`) & Wake Grace (`250 ms`), Experiment Mode (`1..24 bit`), **VBV Leaky-Bucket** (`960 KB/s`), **Slow EWMA** (`1,040 KB/s`), **RP2350 BBA** (`EP 0x83`), **WinUSB QPC TX Stall**, TPDF Dither, `16-bit` floor, & `1,500 ms` Speculative Probe. | [06. Adaptive ABR & Safety Filters §6.2–§6.3](./06_Adaptive_ABR_and_Safety_Filters.md#62-unified-sensor-arbitration--bit-depth-state-machine) |
| **RP2350 Hardware Sync & Wakeup Filters** | `0xA55A` + `CRC-8` streaming reassembly, Prefill (`64`) vs Underrun Fast-Refill (`16`), `Q16` 48-sample wakeup fade-in ramp, `g_silence_block` zero fallback, and Dual Clock Drift Filter (`Hysteretic PLL` vs `Integer Clock Lock` `147.428571 MHz`). | [07. RP2350 PIO I2S & DMA §7.4](./07_RP2350_PIO_I2S_and_DualCore_DMA.md#74-hardware-synchronization--protection-filter-mechanics-rp2350-zero) |
| **Electrical & Power Isolation** | Hardware `I_off` Buffer (`SN74LVC244A` powered by `VCC33`) and Zero-IC `GP10` Voltage Sense (`10 kΩ / 100 kΩ` auto-Hi-Z), stopping `3.3 V` USB back-powering into `IC602` when HT306 is off. | [01. System Topology §1.3 & §1.4](#13-electrical-topology-power-domains--anti-backpowering-protection) |
