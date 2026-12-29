#!/usr/bin/env python3
"""Append new product commits to CHANGELOG.md and render paginated docs/changelog.html."""
import html
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHANGELOG_MD = ROOT / "CHANGELOG.md"
CHANGELOG_HTML = ROOT / "docs" / "changelog.html"

PRODUCT_FILES = {
    "main.blood",
    "config.blood",
    "theme.blood",
    "splash.blood",
    "package.blood",
    "package.lock",
    "install.sh",
}

SKIP_SUBJECT_RE = re.compile(
    r"(emdash|pre-commit|commit-msg|hook|changelog|wiki|sidebar|badge|banner|"
    r"pages|index\.html|aur|packaging|readme|license|security\.md|screenshot|link overview)",
    re.IGNORECASE,
)

SECTION_RE = re.compile(r"^##\s+([^\s(]+)(?:\s+\(([^)]+)\))?\s*$")
ITEM_RE = re.compile(
    r"^-\s+(.*?)\s+\(\[`([0-9a-f]{7,40})`\]\((https://github\.com/[^)]+)\)\)\s*$"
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


def load_existing_markdown():
    """Preserve every historical section and entry already in CHANGELOG.md."""
    if not CHANGELOG_MD.exists():
        return []
    groups = []
    cur = None
    for raw in CHANGELOG_MD.read_text(encoding="utf-8").splitlines():
        sm = SECTION_RE.match(raw)
        if sm:
            cur = {"version": sm.group(1), "date": sm.group(2) or "", "items": []}
            groups.append(cur)
            continue
        im = ITEM_RE.match(raw)
        if im and cur is not None:
            cur["items"].append(
                {
                    "subject": im.group(1),
                    "sha": im.group(2),
                    "date": cur["date"],
                }
            )
    return groups


def merge_groups(existing, git_rows):
    seen_shas = set()
    seen_subjects = set()
    for g in existing:
        for item in g["items"]:
            seen_shas.add(item["sha"])
            seen_subjects.add(item["subject"].strip().lower())

    new_items = []
    for row in git_rows:
        if row["sha"] in seen_shas or row["subject"].strip().lower() in seen_subjects:
            continue
        if row["tag"]:
            continue
        new_items.append({"subject": row["subject"], "sha": row["sha"], "date": row["date"]})
        seen_shas.add(row["sha"])
        seen_subjects.add(row["subject"].strip().lower())

    if new_items:
        target = None
        for g in existing:
            if g["version"] == "Unreleased":
                target = g
                break
        if target is None:
            target = {"version": "Unreleased", "date": new_items[0]["date"], "items": []}
            existing.insert(0, target)
        target["items"] = new_items + target["items"]
        target["date"] = new_items[0]["date"]
    return existing


def write_markdown(groups):
    lines = ["# Changelog", "", "Notable changes to BloodShell.", ""]
    for g in groups:
        heading = f"## {g['version']} ({g['date']})" if g["date"] else f"## {g['version']}"
        lines.append(heading)
        lines.append("")
        for item in g["items"]:
            url = f"https://github.com/0x7C2f/bloodshell/commit/{item['sha']}"
            lines.append(f"- {item['subject']} ([`{item['sha']}`]({url}))")
        lines.append("")
    CHANGELOG_MD.write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")


def write_html(groups):
    flat = []
    for g in groups:
        for item in g["items"]:
            flat.append(
                {
                    "version": g["version"],
                    "date": item.get("date") or g["date"],
                    "subject": item["subject"],
                    "sha": item["sha"],
                }
            )
    payload = json.dumps(flat, ensure_ascii=False).replace("</", "<\\/")

    page = f"""<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>BloodShell Changelog</title>
  <meta name="description" content="Release history and commit changelog for BloodShell." />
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
    .lead-row {{
      display: flex;
      flex-wrap: wrap;
      align-items: baseline;
      justify-content: space-between;
      gap: 12px;
      margin-bottom: 28px;
    }}
    .lead {{ color: var(--muted); font-size: 0.95rem; }}
    .range {{
      font-family: "JetBrains Mono", monospace;
      font-size: 0.74rem;
      color: var(--subtle);
    }}

    .release {{
      background: var(--surface);
      border: 1px solid var(--border);
      border-radius: 10px;
      margin-bottom: 18px;
      overflow: hidden;
    }}
    .rel-head {{
      display: flex;
      align-items: center;
      gap: 12px;
      padding: 11px 16px;
      background: var(--surface-2);
      border-bottom: 1px solid var(--border);
      font-family: "JetBrains Mono", monospace;
      font-size: 0.76rem;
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
      padding: 11px 16px;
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

    .pager {{
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
      margin-top: 24px;
      font-family: "JetBrains Mono", monospace;
      font-size: 0.76rem;
    }}
    .pg-btn {{
      background: var(--surface);
      border: 1px solid var(--border);
      color: var(--muted);
      border-radius: 6px;
      padding: 6px 12px;
      cursor: pointer;
      font-family: inherit;
      font-size: inherit;
      transition: border-color 0.12s ease, color 0.12s ease, background 0.12s ease;
    }}
    .pg-btn:hover:not(:disabled) {{
      color: var(--text);
      border-color: var(--border-red);
      background: var(--surface-2);
    }}
    .pg-btn.active {{
      color: #fff;
      background: rgba(220, 38, 38, 0.24);
      border-color: var(--red-bright);
    }}
    .pg-btn:disabled {{
      opacity: 0.35;
      cursor: not-allowed;
    }}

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
    <div class="lead-row">
      <p class="lead">Notable changes to BloodShell.</p>
      <span class="range" id="rangeLabel"></span>
    </div>
    <div id="entries"></div>
    <nav class="pager" id="pager" aria-label="Changelog pagination"></nav>
    <footer>
      <span>BloodShell</span>
      <a href="https://github.com/0x7C2f/bloodshell/blob/main/CHANGELOG.md" target="_blank" rel="noopener">View CHANGELOG.md</a>
    </footer>
  </main>

  <script>
    const ENTRIES = {payload};
    const PER_PAGE = 8;
    const esc = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");

    function getPage() {{
      const n = parseInt((location.hash || "").replace("#page=", ""), 10);
      const totalPages = Math.max(1, Math.ceil(ENTRIES.length / PER_PAGE));
      if (!Number.isFinite(n) || n < 1) return 1;
      return Math.min(n, totalPages);
    }}

    function render() {{
      const total = ENTRIES.length;
      const totalPages = Math.max(1, Math.ceil(total / PER_PAGE));
      const page = getPage();
      const start = (page - 1) * PER_PAGE;
      const slice = ENTRIES.slice(start, start + PER_PAGE);

      document.getElementById("rangeLabel").textContent =
        total ? `Showing ${{start + 1}}-${{start + slice.length}} of ${{total}}` : "No entries";

      const grouped = [];
      for (const e of slice) {{
        const last = grouped[grouped.length - 1];
        if (last && last.version === e.version) last.items.push(e);
        else grouped.push({{ version: e.version, date: e.date, items: [e] }});
      }}

      document.getElementById("entries").innerHTML = grouped.map(g => {{
        const cls = g.version === "Unreleased" ? "rel-tag unreleased" : "rel-tag";
        const rows = g.items.map(item =>
          `<li><span class="cl-msg">${{esc(item.subject)}}</span>` +
          `<span class="cl-meta"><span class="cl-date">${{esc(item.date)}}</span>` +
          `<a class="cl-sha" href="https://github.com/0x7C2f/bloodshell/commit/${{esc(item.sha)}}" target="_blank" rel="noopener">${{esc(item.sha)}}</a></span></li>`
        ).join("");
        return `<section class="release"><div class="rel-head"><span class="${{cls}}">${{esc(g.version)}}</span><span class="rel-date">${{esc(g.date)}}</span><span class="rel-count">${{g.items.length}} ${{g.items.length === 1 ? "change" : "changes"}}</span></div><ul class="cl-list">${{rows}}</ul></section>`;
      }}).join("");

      const pager = document.getElementById("pager");
      if (totalPages <= 1) {{
        pager.innerHTML = "";
        return;
      }}
      let btns = `<button class="pg-btn" ${{page <= 1 ? "disabled" : ""}} data-p="${{page - 1}}">Prev</button>`;
      for (let p = 1; p <= totalPages; p++) {{
        btns += `<button class="pg-btn ${{p === page ? "active" : ""}}" data-p="${{p}}">${{p}}</button>`;
      }}
      btns += `<button class="pg-btn" ${{page >= totalPages ? "disabled" : ""}} data-p="${{page + 1}}">Next</button>`;
      pager.innerHTML = btns;
      pager.querySelectorAll(".pg-btn").forEach(b => {{
        b.addEventListener("click", () => {{
          const target = parseInt(b.dataset.p, 10);
          if (target >= 1 && target <= totalPages) {{
            location.hash = `page=${{target}}`;
          }}
        }});
      }});
      window.scrollTo({{ top: 0, behavior: "instant" }});
    }}

    window.addEventListener("hashchange", render);
    render();
  </script>
</body>
</html>
"""
    CHANGELOG_HTML.write_text(page, encoding="utf-8")


def main():
    existing = load_existing_markdown()
    git_rows = git_commits()
    groups = merge_groups(existing, git_rows)
    write_markdown(groups)
    write_html(groups)
    total = sum(len(g["items"]) for g in groups)
    print(f"Updated CHANGELOG.md and docs/changelog.html ({total} entries across {len(groups)} sections)")


if __name__ == "__main__":
    main()
