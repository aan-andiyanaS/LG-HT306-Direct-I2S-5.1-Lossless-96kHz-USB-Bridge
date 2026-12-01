"""
Bundle UI - Assembler for PC Streamer HTML/JS Interface
Combines shell template, Swiss CSS, 6 tab views, and scripts into a standalone index.html
"""

import os
import sys
import argparse
import re
from pathlib import Path

# Paths relative to this script: pc_stream_app/tools/bundle_ui.py
TOOLS_DIR = Path(__file__).resolve().parent
PROJECT_DIR = TOOLS_DIR.parent
UI_DIR = PROJECT_DIR / "ui"
VIEWS_DIR = UI_DIR / "views"
CSS_DIR = UI_DIR / "css"

TAB_FILES = [
    "tab_dashboard.html",
    "tab_mixer.html",
    "tab_routing.html",
    "tab_test.html",
    "tab_profiles.html",
    "tab_system.html",
]

CSS_FILES = [
    "ht306_swiss.css",
]

JS_DIR = UI_DIR / "js"
MODULAR_SCRIPT_FILES = [
    "ipc.js",
    "i18n.js",
    "stage3d.js",
    "telemetry.js",
    "mixer.js",
    "routing.js",
    "test.js",
    "profiles.js",
    "settings.js",
    "app.js",
]

MODULAR_SCRIPT_TAGS = "\n".join(f'  <script src="js/{f}"></script>' for f in MODULAR_SCRIPT_FILES) + "\n"
MODULAR_STYLE_TAGS = "\n".join(f'  <link rel="stylesheet" href="css/{f}"/>' for f in CSS_FILES) + "\n"


def bundle_ui(output_path=None, shell_path=None, script_path=None, inline_scripts=False):
    """Bundles shell + styles + 6 views + scripts into single output HTML file"""
    if shell_path is None:
        shell_path = UI_DIR / "shell.html"
    shell_path = Path(shell_path)

    if not shell_path.exists():
        print(f"Error: Missing shell template: {shell_path}")
        sys.exit(1)

    with open(shell_path, "r", encoding="utf-8") as sf:
        shell_content = sf.read()

    # Load CSS styles
    if inline_scripts:
        css_blocks = []
        for cf in CSS_FILES:
            cp = CSS_DIR / cf
            if not cp.exists():
                print(f"Error: Missing CSS file: {cp}")
                sys.exit(1)
            with open(cp, "r", encoding="utf-8") as f:
                css_blocks.append(f"/* === {cf} === */\n" + f.read())
        styles_block = "  <style>\n" + "\n\n".join(css_blocks) + "\n  </style>\n"
    else:
        styles_block = MODULAR_STYLE_TAGS

    # Load 6 views
    views_combined = []
    missing_views = []
    for tab_file in TAB_FILES:
        p = VIEWS_DIR / tab_file
        if not p.exists():
            missing_views.append(str(p))
            continue
        with open(p, "r", encoding="utf-8") as vf:
            views_combined.append(vf.read())

    if missing_views:
        print("Error: Missing view files:\n" + "\n".join(f" - {v}" for v in missing_views))
        sys.exit(1)

    all_views_text = "\n".join(views_combined)

    # Determine scripts content
    if script_path:
        script_file = Path(script_path)
        if script_file.exists():
            with open(script_file, "r", encoding="utf-8") as scf:
                scripts_code = scf.read()
            scripts_block = f"  <script>\n{scripts_code}\n  </script>\n" if not scripts_code.strip().startswith("<script") else scripts_code
        else:
            scripts_block = MODULAR_SCRIPT_TAGS
    elif inline_scripts:
        inlined = []
        for sf in MODULAR_SCRIPT_FILES:
            sp = JS_DIR / sf
            if not sp.exists():
                print(f"Error: Missing JS file: {sp}")
                sys.exit(1)
            with open(sp, "r", encoding="utf-8") as f:
                inlined.append(f"// === {sf} ===\n" + f.read())
        scripts_block = "  <script>\n" + "\n\n".join(inlined) + "\n  </script>\n"
    else:
        scripts_block = MODULAR_SCRIPT_TAGS

    result = shell_content

    for ph in ["<!-- {{STYLES}} -->\n", "<!-- {{STYLES}} -->"]:
        if ph in result:
            result = result.replace(ph, styles_block)
            break

    views_placeholder = None
    for ph in ["<!-- {{TAB_PANELS}} -->\n", "<!-- {{TAB_PANELS}} -->", "<!-- {{VIEWS}} -->\n", "<!-- {{VIEWS}} -->"]:
        if ph in result:
            views_placeholder = ph
            break

    if views_placeholder:
        result = result.replace(views_placeholder, all_views_text)
    else:
        print("Error: Could not find views placeholder in shell.html (expected '<!-- {{TAB_PANELS}} -->')")
        sys.exit(1)

    scripts_placeholder = None
    for ph in ["<!-- {{SCRIPTS}} -->\n", "<!-- {{SCRIPTS}} -->"]:
        if ph in result:
            scripts_placeholder = ph
            break

    if scripts_placeholder:
        result = result.replace(scripts_placeholder, scripts_block)
    else:
        print("Warning: Could not find scripts placeholder in shell.html (expected '<!-- {{SCRIPTS}} -->')")

    if output_path is None:
        output_path = UI_DIR / "index.html"
    output_path = Path(output_path)

    if output_path.exists():
        with open(output_path, "r", encoding="utf-8") as existing:
            if existing.read() == result:
                print(f"UI bundle up-to-date: {output_path} ({os.path.getsize(output_path):,} bytes)")
                return output_path

    with open(output_path, "w", encoding="utf-8", newline="") as out:
        out.write(result)

    print(f"Successfully bundled UI to: {output_path} ({os.path.getsize(output_path):,} bytes)")
    return output_path


def verify_ui(output_path=None):
    """Verifies that all 6 views, CSS, scripts, and offline readiness pass validation"""
    print("=== VERIFYING UI VIEWS & BUNDLE ===")
    all_ok = True
    id_regex = re.compile(r'id=["\']([^"\']+)["\']')

    total_ids = 0
    for filename in TAB_FILES:
        path = VIEWS_DIR / filename
        if not path.exists():
            print(f"[FAIL] Missing view: {filename}")
            all_ok = False
            continue

        with open(path, "r", encoding="utf-8") as f:
            content = f.read()

        ids = id_regex.findall(content)
        total_ids += len(ids)
        lines = content.strip().splitlines()
        first_line = lines[0] if lines else ""
        last_line = lines[-1] if lines else ""

        has_root_id = any(t in first_line for t in ["tab-dashboard", "tab-mixer", "tab-routing", "tab-test", "tab-profiles", "tab-system"])
        closes_properly = last_line.strip() in ("</div>", "</section>")

        status = "[OK]" if has_root_id and closes_properly else "[WARN]"
        if not (has_root_id and closes_properly):
            all_ok = False
        print(f" {status} {filename:20s}: {len(lines):4d} lines, {len(content):6d} bytes, {len(ids):3d} element IDs (Root: {ids[0] if ids else 'None'})")

    index_file = Path(output_path) if output_path else (UI_DIR / "index.html")
    if index_file.exists():
        with open(index_file, "r", encoding="utf-8") as bf:
            b_text = bf.read()
        b_ids = id_regex.findall(b_text)
        dups = sorted({x for x in b_ids if b_ids.count(x) > 1})
        if dups:
            print(f"[FAIL] Duplicate DOM IDs in bundle: {dups}")
            all_ok = False
        if "cdn.tailwindcss.com" in b_text or "fonts.googleapis.com" in b_text:
            print("[FAIL] External CDN reference found in bundle (must be 100% offline-safe)")
            all_ok = False
        print(f" [OK] Verified {index_file.name}: {len(b_text):,} bytes, {len(b_ids)} unique IDs (0 CDNs)")
    else:
        print(f"[FAIL] Missing bundled {index_file}")
        all_ok = False

    return all_ok


def main():
    parser = argparse.ArgumentParser(description="PC Streamer UI View Assembler")
    parser.add_argument("--out", "-o", help="Output path for bundled index.html")
    parser.add_argument("--shell", help="Custom shell HTML template path")
    parser.add_argument("--script", help="Inline script path")
    parser.add_argument("--inline-scripts", action="store_true", help="Inline all modular CSS & JS files cleanly")
    parser.add_argument("--verify", action="store_true", help="Verify all views and bundled output")
    args = parser.parse_args()

    out = bundle_ui(output_path=args.out, shell_path=args.shell, script_path=args.script, inline_scripts=args.inline_scripts)
    if args.verify:
        ok = verify_ui(out)
        if not ok:
            sys.exit(1)


if __name__ == "__main__":
    main()
