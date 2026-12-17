#!/usr/bin/env python3
"""OSHTRO — builds a self-contained HTML preview of the front panel.

usage:  oshtro_layout "Blade Brass" > layout.json
        python3 make_preview.py layout.json PanelPreview.html [screenshot.png]
"""
import json, pathlib, sys

layout_path, out_html = sys.argv[1], sys.argv[2]
layout = json.loads(pathlib.Path(layout_path).read_text())
layout.setdefault("presetName", "Blade Brass")
layout.setdefault("presetCategory", "Brass")
js = (pathlib.Path(__file__).parent / "panel_preview.js").read_text()

html = f"""<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>OSHTRO — front panel preview</title>
<style>html,body{{margin:0;background:#2e3132;}} canvas{{display:block;}}</style></head>
<body><canvas id="panel"></canvas>
<script>const LAYOUT = {json.dumps(layout)};</script>
<script>{js}</script></body></html>"""
pathlib.Path(out_html).write_text(html)

if len(sys.argv) > 3:
    from playwright.sync_api import sync_playwright
    with sync_playwright() as p:
        b = p.chromium.launch()
        page = b.new_page(viewport={"width": layout["width"], "height": layout["height"]}, device_scale_factor=2)
        page.goto(pathlib.Path(out_html).resolve().as_uri())
        page.wait_for_function("window.__drawn === true")
        page.screenshot(path=sys.argv[3])
        b.close()
