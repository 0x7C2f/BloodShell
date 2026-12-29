#!/usr/bin/env python3
"""Rebuild docs/wiki.html's embedded PAGES JSON from wiki/*.md."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WIKI_DIR = ROOT / "wiki"
OUT_HTML = ROOT / "docs" / "wiki.html"

PAGE_SPECS = [
    ("home", "Home", "GETTING STARTED", "Home.md"),
    ("installation", "Installation", "GETTING STARTED", "Installation.md"),
    ("configuration", "Configuration", "GUIDES", "Configuration.md"),
    ("scripting-and-cli", "Scripting & CLI", "GUIDES", "Scripting-and-CLI.md"),
    ("startup-splash", "Startup Splash", "ARCHITECTURE", "Startup-Splash.md"),
    ("security-and-scanning", "Security & Scanning", "ARCHITECTURE", "Security-and-Scanning.md"),
]


def main():
    pages = []
    for pid, title, group, fname in PAGE_SPECS:
        md = (WIKI_DIR / fname).read_text(encoding="utf-8").replace("\u2014", "-")
        pages.append({"id": pid, "title": title, "group": group, "file": fname, "md": md})
    payload = json.dumps(pages, ensure_ascii=False).replace("</", "<\\/")

    html = OUT_HTML.read_text(encoding="utf-8")
    new_html, count = re.subn(
        r"const PAGES = \[.*?\];",
        lambda _: f"const PAGES = {payload};",
        html,
        count=1,
        flags=re.S,
    )
    if count != 1:
        raise RuntimeError("Could not locate 'const PAGES = [...];' in docs/wiki.html")
    OUT_HTML.write_text(new_html, encoding="utf-8")
    print(f"Rebuilt docs/wiki.html from {len(pages)} wiki markdown files")


if __name__ == "__main__":
    main()
