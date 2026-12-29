#!/usr/bin/env python3
"""Generate CHANGELOG.md and docs/changelog.html from git history."""
import html
import json
import subprocess
from collections import defaultdict
from pathlib import Path

import re

ROOT = Path(__file__).resolve().parent.parent

# Product files whose changes belong in the public changelog.
PRODUCT_FILES = {"main.blood", "package.blood", "package.lock", "install.sh"}

# Skip housekeeping/docs/site/packaging subjects even if they touch a product file.
SKIP_SUBJECT_RE = re.compile(
    r"(emdash|pre-commit|commit-msg|hook|changelog|wiki|sidebar|badge|banner|"
    r"pages|index\.html|aur|packaging|readme|license|security\.md|screenshot|link overview)",
    re.IGNORECASE,
)


def commit_touches_product(sha):
    out = subprocess.check_output(
        ["git", "diff-tree", "--no-commit-id", "--name-only", "-r", sha],
        cwd=ROOT,
        text=True,
    )
    files = {line.strip() for line in out.splitlines() if line.strip()}
    return bool(files & PRODUCT_FILES)


def git_commits():
    out = subprocess.check_output(
        ["git", "log", "--pretty=format:%h\t%ad\t%s\t%D", "--date=short"],
        cwd=ROOT,
        text=True,
    )
    rows = []
    for line in out.splitlines():
        if not line.strip():
            continue
        parts = line.split("\t", 3)
        if len(parts) < 3:
            continue
        sha, date, subject = parts[0], parts[1], parts[2].replace("\u2014", "-")
        refs = parts[3] if len(parts) > 3 else ""
        tag = None
        for r in refs.split(","):
            r = r.strip()
            if r.startswith("tag: "):
                tag = r[5:]
                break
        if SKIP_SUBJECT_RE.search(subject):
            continue
        if not tag and not commit_touches_product(sha):
            continue
        rows.append({"sha": sha, "date": date, "subject": subject, "tag": tag})
    return rows


def group_commits(rows):
    groups = []
    cur_label = "Unreleased"
    cur_date = rows[0]["date"] if rows else ""
    cur_items = []
    for row in rows:
        if row["tag"]:
            if cur_items:
                groups.append({"version": cur_label, "date": cur_date, "items": cur_items})
            cur_label = row["tag"]
            cur_date = row["date"]
            cur_items = [row]
        else:
            cur_items.append(row)
    if cur_items:
        groups.append({"version": cur_label, "date": cur_date, "items": cur_items})
    return groups


def write_markdown(groups):
    lines = [
        "# Changelog",
        "",
        "Notable changes to BloodShell (`bs`).",
        "",
    ]
    for g in groups:
        heading = f"## {g['version']} ({g['date']})" if g["date"] else f"## {g['version']}"
        lines.append(heading)
        lines.append("")
        for item in g["items"]:
            url = f"https://github.com/0x7C2f/bloodshell/commit/{item['sha']}"
            lines.append(f"- {item['subject']} ([`{item['sha']}`]({url}))")
        lines.append("")
    (ROOT / "CHANGELOG.md").write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")


def write_html(groups):
    sections = []
    for g in groups:
        badge_cls = "rel-tag" if g["version"] != "Unreleased" else "rel-tag unreleased"
        items_html = []
        for item in g["items"]:
            subj = html.escape(item["subject"])
            sha = html.escape(item["sha"])
            date = html.escape(item["date"])
            items_html.append(
                f'          <li>'
                f'<span class="cl-msg">{subj}</span>'
                f'<span class="cl-meta">'
                f'<span class="cl-date">{date}</span>'
                f'<a class="cl-sha" href="https://github.com/0x7C2f/bloodshell/commit/{sha}" target="_blank" rel="noopener">{sha}</a>'
                f'</span>'
                f'</li>'
            )
        sections.append(
            f'      <section class="release">\n'
            f'        <div class="rel-head">\n'
            f'          <span class="{badge_cls}">{html.escape(g["version"])}</span>\n'
            f'          <span class="rel-date">{html.escape(g["date"])}</span>\n'
            f'          <span class="rel-count">{len(g["items"])} commits</span>\n'
            f'        </div>\n'
            f'        <ul class="cl-list">\n'
            + "\n".join(items_html)
            + "\n        </ul>\n      </section>"
        )

    page = f"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>BloodShell Changelog</title>
  <meta name="description" content="Release history and commit changelog for BloodShell (bs)." />
  <link rel="icon" href="logo.jpeg" type="image/jpeg" />
  <link rel="preconnect" href="https://fonts.googleapis.com" />
  <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin />
  <link href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&family=JetBrains+Mono:wght@400;500;600&display=swap" rel="stylesheet" />
  <style>
    :root {{
      --bg: #070709;
      --surface: #111114;
      --surface-2: #18181c;
      --border: #222228;
      --border-red: rgba(220, 38, 38, 0.4);
      --text: #f4f4f5;
      --muted: #a1a1aa;
      --subtle: #666670;
      --red-bright: #ef4444;
      --nav-h: 54px;
    }}
    * {{ box-sizing: border-box; margin: 0; padding: 0; }}
    body {{
      font-family: "Inter", system-ui, -apple-system, sans-serif;
      background: var(--bg);
      color: var(--text);
      line-height: 1.6;
      background-image: radial-gradient(50rem 28rem at 50% -6rem, rgba(220, 38, 38, 0.14), transparent 65%);
    }}
    a {{ color: var(--red-bright); text-decoration: none; }}
    a:hover {{ text-decoration: underline; }}
    code {{ font-family: "JetBrains Mono", ui-monospace, SFMono-Regular, monospace; }}

    .topbar {{
      position: sticky;
      top: 0;
      height: var(--nav-h);
      z-index: 40;
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 0 20px;
      background: rgba(7, 7, 9, 0.92);
      backdrop-filter: blur(12px);
      border-bottom: 1px solid var(--border);
    }}
    .brand {{
      display: flex;
      align-items: center;
      gap: 10px;
      font-weight: 700;
      font-size: 0.95rem;
      color: var(--text);
    }}
    .brand:hover {{ text-decoration: none; }}
    .brand img {{ width: 24px; height: 24px; border-radius: 5px; object-fit: cover; }}
    .topnav {{ display: flex; align-items: center; gap: 24px; height: 100%; }}
    .topnav a {{
      position: relative;
      display: inline-flex;
      align-items: center;
      height: 100%;
      font-family: "JetBrains Mono", monospace;
      font-size: 0.72rem;
      letter-spacing: 0.08em;
      text-transform: uppercase;
      color: var(--muted);
    }}
    .topnav a:hover {{ color: var(--text); text-decoration: none; }}
    .topnav a.active {{ color: var(--text); }}
    .topnav a.active::after {{
      content: "";
      position: absolute;
      left: 0; right: 0; bottom: -1px;
      height: 2px;
      background: var(--red-bright);
    }}
    .topbar-right {{
      font-family: "JetBrains Mono", monospace;
      font-size: 0.7rem;
      letter-spacing: 0.06em;
      text-transform: uppercase;
      color: var(--muted);
    }}
    .dot {{
      display: inline-block;
      width: 6px; height: 6px;
      border-radius: 50%;
      background: var(--red-bright);
      box-shadow: 0 0 8px var(--red-bright);
      margin-right: 6px;
    }}

    main {{
      max-width: 820px;
      margin: 0 auto;
      padding: 48px 24px 80px;
    }}
    .crumb {{
      font-family: "JetBrains Mono", monospace;
      font-size: 0.7rem;
      letter-spacing: 0.09em;
      text-transform: uppercase;
      color: var(--subtle);
      margin-bottom: 10px;
    }}
    h1 {{ font-size: clamp(1.9rem, 3.2vw, 2.4rem); letter-spacing: -0.03em; margin-bottom: 8px; }}
    .lead {{ color: var(--muted); font-size: 0.95rem; margin-bottom: 36px; }}

    .release {{
      background: var(--surface);
      border: 1px solid var(--border);
      border-radius: 10px;
      margin-bottom: 20px;
      overflow: hidden;
    }}
    .rel-head {{
      display: flex;
      align-items: center;
      gap: 12px;
      padding: 12px 16px;
      background: var(--surface-2);
      border-bottom: 1px solid var(--border);
      font-family: "JetBrains Mono", monospace;
      font-size: 0.78rem;
    }}
    .rel-tag {{
      color: #fca5a5;
      background: rgba(127, 29, 29, 0.35);
      border: 1px solid var(--border-red);
      border-radius: 5px;
      padding: 2px 8px;
      font-weight: 600;
    }}
    .rel-tag.unreleased {{
      color: var(--text);
      background: rgba(255, 255, 255, 0.06);
      border-color: var(--border);
    }}
    .rel-date {{ color: var(--muted); }}
    .rel-count {{ margin-left: auto; color: var(--subtle); font-size: 0.72rem; }}

    .cl-list {{ list-style: none; }}
    .cl-list li {{
      display: flex;
      align-items: baseline;
      justify-content: space-between;
      gap: 16px;
      padding: 10px 16px;
      border-bottom: 1px solid rgba(34, 34, 40, 0.7);
      font-size: 0.9rem;
    }}
    .cl-list li:last-child {{ border-bottom: none; }}
    .cl-msg {{ color: #e4e4e7; }}
    .cl-meta {{
      display: inline-flex;
      align-items: center;
      gap: 10px;
      flex-shrink: 0;
      font-family: "JetBrains Mono", monospace;
      font-size: 0.74rem;
    }}
    .cl-date {{ color: var(--subtle); }}
    .cl-sha {{
      color: var(--red-bright);
      background: rgba(220, 38, 38, 0.08);
      border: 1px solid rgba(220, 38, 38, 0.25);
      border-radius: 4px;
      padding: 1px 6px;
    }}
    .cl-sha:hover {{ background: rgba(220, 38, 38, 0.16); text-decoration: none; }}

    footer {{
      margin-top: 40px;
      padding-top: 18px;
      border-top: 1px solid var(--border);
      display: flex;
      justify-content: space-between;
      gap: 12px;
      font-family: "JetBrains Mono", monospace;
      font-size: 0.74rem;
      color: var(--subtle);
    }}
    @media (max-width: 680px) {{
      .topbar-right {{ display: none; }}
      .topnav {{ gap: 14px; }}
      .cl-list li {{ flex-direction: column; gap: 4px; }}
    }}
  </style>
</head>
<body>
  <header class="topbar">
    <a class="brand" href="./">
      <img src="logo.jpeg" alt="BloodShell logo" />
      <span>bloodshell</span>
    </a>
    <nav class="topnav">
      <a href="./">Overview</a>
      <a href="wiki.html">Wiki</a>
      <a href="changelog.html" class="active">Changelog</a>
      <a href="https://github.com/0x7C2f/bloodshell/releases" target="_blank" rel="noopener">Releases</a>
      <a href="https://github.com/0x7C2f/bloodshell" target="_blank" rel="noopener">GitHub</a>
    </nav>
    <div class="topbar-right"><span class="dot"></span>Blood Theme · v0.1.0</div>
  </header>
  <main>
    <div class="crumb">RELEASES / CHANGELOG</div>
    <h1>Changelog</h1>
    <p class="lead">Notable changes to BloodShell (<code>bs</code>).</p>
{chr(10).join(sections)}
    <footer>
      <span>BloodShell (<code>bs</code>)</span>
      <a href="https://github.com/0x7C2f/bloodshell/blob/main/CHANGELOG.md" target="_blank" rel="noopener">View CHANGELOG.md</a>
    </footer>
  </main>
</body>
</html>
"""
    (ROOT / "docs" / "changelog.html").write_text(page, encoding="utf-8")


def main():
    rows = git_commits()
    groups = group_commits(rows)
    write_markdown(groups)
    write_html(groups)
    print(f"Generated CHANGELOG.md and docs/changelog.html ({len(rows)} commits, {len(groups)} sections)")


if __name__ == "__main__":
    main()
