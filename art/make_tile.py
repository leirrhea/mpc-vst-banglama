#!/usr/bin/env python3
"""Render ports/baglama/art/tile.svg to art/tile.png (270x110, the Instruments-browser tile) with Chromium.
Needs Playwright (pip install playwright; python -m playwright install chromium). Run:
    python ports/baglama/art/make_tile.py"""
import os
from pathlib import Path
from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parent
svg = (HERE / "tile.svg").read_text(encoding="utf-8")
html = "<!doctype html><html><body style='margin:0;background:#000'>" + svg + "</body></html>"
with sync_playwright() as pw:
    b = pw.chromium.launch()
    pg = b.new_page(viewport={"width": 270, "height": 110}, device_scale_factor=1)
    pg.set_content(html)
    pg.screenshot(path=str(HERE / "tile.png"), clip={"x": 0, "y": 0, "width": 270, "height": 110})
    b.close()
print("wrote", HERE / "tile.png")
