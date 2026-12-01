# Design: HT306 Digital DDC

The locked system (`Hallmark v2.0.0 · --scope app`). Every UI view, script, and token in `pc_stream_app/ui/` reads this first; change deliberately.

## System
- Genre: modern-minimal
- Shape of the first page: app screen (`--scope app`, fixed header `44px` + left icon rail `64px` + centered `max-w-[960px]` work column)
- Theme: custom (vibe: "obsidian graphite audio console, crimson active signal, tabular telemetry")
- Axes: dark / sans+mono / crimson · posture: restrained · dark only

## Tokens
Source of truth lives at `:root` inside [shell.html](file:///e:/Project/HomeTheather/pc_stream_app/ui/shell.html) and [demo_dashboard_minimalist.html](file:///e:/Project/HomeTheather/pc_stream_app/ui/demo_dashboard_minimalist.html). No literal hex/rgb colors, shadows, or `font-family` strings outside `:root`; no legacy aliases (`surface-container-*`, `primary-container`, `px-space-*`, `text-code-*`, `bg-surface-variant`, `text-icon-gray`).

```css
:root {
  color-scheme: dark;
  --font-body: "Plus Jakarta Sans", system-ui, -apple-system, "Segoe UI", sans-serif;
  --font-mono: "JetBrains Mono", ui-monospace, "Cascadia Mono", Consolas, monospace;
  --color-bg-page: oklch(16.0% 0.005 275);       /* #0E0E10 · bg-background */
  --color-bg-sidebar: oklch(18.0% 0.006 275);    /* #121214 · bg-surface-dim */
  --color-bg-surface: oklch(20.2% 0.006 275);    /* #161618 · bg-surface */
  --color-bg-elevated: oklch(23.6% 0.008 275);   /* #1E1E22 · bg-surface-2 */
  --color-bg-hover: oklch(27.5% 0.009 275);      /* #28282E · bg-surface-3 */
  --color-border-subtle: oklch(24.5% 0.008 275); /* #202026 · border-border-subtle */
  --color-border-default: oklch(30.5% 0.010 275);/* #2D2D35 · border-border */
  --color-text-primary: oklch(96.6% 0.003 275);  /* #F4F4F6 · text-text-primary */
  --color-text-secondary: oklch(70.5% 0.012 275);/* #9E9EA8 · text-text-secondary */
  --color-text-muted: oklch(60.5% 0.014 275);    /* #80808C · text-text-muted */
  --color-accent-solid: oklch(57.5% 0.215 8);    /* #E0245E · bg-primary */
  --color-accent-hover: oklch(51.5% 0.200 8);    /* #C0184C · bg-primary-hover */
  --color-accent-pressed: oklch(44.0% 0.180 8);  /* #9E123D */
  --color-accent-soft: oklch(57.5% 0.215 8 / 0.14);
  --color-status-ok: oklch(69.5% 0.155 162);     /* #10B981 */
  --color-status-ok-peak: oklch(77.5% 0.145 162);/* #34D399 */
  --color-status-warn: oklch(76.5% 0.165 75);    /* #F59E0B */
  --color-status-danger: oklch(63.5% 0.205 25);  /* #EF4444 */
  --color-status-info: oklch(69.0% 0.150 255);   /* #5B9DFF */
  --color-thumb: oklch(100% 0 0);
  --point-lo: oklch(42% 0.04 245);
  --point-mid: oklch(70% 0.04 232);
  --point-hi: oklch(96% 0.02 215);
  --shadow-card: 0 12px 32px -12px oklch(0% 0 0 / 0.55);
  --shadow-thumb: 0 1px 6px oklch(0% 0 0 / 0.55);
}
```

## Controls
- **Primary:** `--color-accent-solid` fill, white ink, `rounded-lg` (`8px`), height `32px–40px`.
- **Secondary:** `--color-bg-elevated` fill + `1px solid var(--color-border-default)`, same radius/height.
- **States:** All interactive buttons, sliders, and matrix nodes support `hover`, `:focus-visible` (`2px solid var(--color-accent-solid)`), `:active` (`scale(0.97)`), and `:disabled` / `aria-disabled` (`opacity: 0.45`).
- **Floor Rules:** `overflow-x: clip` on `html, body`; minimum font size `11px` (`text-[11px]`); sentence-case section headings (no `uppercase` + `tracking-*` eyebrows); no `·` middle-dot metadata strings; no `transition: all` or width/height/left transitions; `<main>` uses `pt-[68px] pb-8 px-6 md:px-8`.

## Motion
- Character: calm telemetry (`<= 150ms` `ease-out`, `transition-colors`, `transition-transform`, `transition-opacity` only). Realtime VU/peak bars update via direct DOM/GPU transforms without layout transitions; `@media (prefers-reduced-motion: reduce)` disables wave pulses and drops motion to `0.01ms`.

## Waivers & Domain Extensions (`--scope app`)
- **Waive 64 (Monospace on audio readouts & unit chips):** Compact dB, kHz, ms, meter, channel tags (`FL/FR/C/LFE/SL/SR`), and I2S pin labels use `--font-mono` with `tabular-nums` for horizontal digit stability.
- **Audio Status LEDs:** Functional link/clipping/I2S-lane dots remain active telemetry indicators (never decorative).
- **3D Speaker Test (`tab_test.html`):** Offline-safe Vantage-style 3D LiDAR point cloud (`--point-lo/mid/hi` depth/height ramp, corner ticks, radial acoustic sweep lighting points, `orbit drag`, camera presets `Isometrik 3D / Atas 2D / Setinggi Telinga`).
- **Flexible Routing (`tab_routing.html` + C++ DSP):** Fixed overhead Vantage-style 3D point cloud stage with draggable speakers (`0.50..8.00 m`) & azimuth, built-in `Standar HT306 (45°/135°)` + `Berhadapan (30°/150°)` + custom saved room presets (`config.json`), auto time-alignment delay ($\Delta t = (d_{\max}-d_i)/343\ \text{s}$) wired to `speaker_distances_m[6]` in C++ DSP alongside the `6×6` crosspoint matrix.

## Exports
Single-file WebView2 bundle via [bundle_ui.py](file:///e:/Project/HomeTheather/pc_stream_app/tools/bundle_ui.py) assembling [shell.html](file:///e:/Project/HomeTheather/pc_stream_app/ui/shell.html) + 7 `views/*.html` + `js/*.js` into `ui/index.html` and `build/ui/index.html`.
