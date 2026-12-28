#!/usr/bin/env python3
"""Generate include/litebird/js/ZoneNameTables.hpp.

Date.prototype.toString prints the time zone's name in its parentheses, and
browsers print the long name ICU derives from CLDR ("Eastern Standard Time",
"Central European Summer Time"); the C library only holds the abbreviation
("EST", "CEST", "LMT"). This tool asks Chromium — the oracle, through
tools/watch/chrome.sh — what it prints, one run per zone with TZ set, and
writes the answer as (start, name) segments keyed by zone id.

The name is sampled at the first of every month from 1800 through 2066 and
each change is bisected to the second it happens: Chromium projects a zone's
seasonal rule across its whole history (Paris is "Central European Summer
Time" in 1800, New York "Eastern Daylight Time"), so a zone's name flips
yearly in years with no transition at all, and transitions alone would miss
half of them. The engine keeps using the C library for offsets (they were
measured equal to Chromium's on every sampled instant, sub-minute LMT
included) and looks the name up in this table instead of printing tm_zone.

    python3 tools/gen_zone_names.py                     # every zone
    python3 tools/gen_zone_names.py --zones UTC Europe/Paris
    python3 tools/gen_zone_names.py --out PATH --log PATH
"""

import argparse
import os
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
ZONEINFO = Path("/usr/share/zoneinfo")
OUT_DEFAULT = REPO / "include" / "litebird" / "js" / "ZoneNameTables.hpp"
SKIP_DIRS = {"posix", "right"}
SKIP_FILES = {
    "tzdata.zi", "zone.tab", "zone1970.tab", "iso3166.tab", "leapseconds",
    "leap-seconds.list", "SECURITY", "localtime",
}
def zone_files(only):
    if only:
        return [ZONEINFO / z for z in only]
    out = []
    for root, dirs, files in os.walk(ZONEINFO, followlinks=False):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        rel_root = Path(root).relative_to(ZONEINFO)
        for name in sorted(files):
            if name in SKIP_FILES:
                continue
            out.append(ZONEINFO / rel_root / name)
    return out


def ask_chromium(zone: str, page: Path, work: Path):
    """One chrome.sh run: the name at the first of every month from 1800 to
    2067, each change bisected to the second it happens. Chromium projects
    the zone's seasonal rule across its whole history (Paris is "Central
    European Summer Time" in 1800), so month starts are what catch the flips
    that no TZif transition marks."""
    js = work / "probe.js"
    js.write_text(
        "function OUT(s) { console.log(s); }\n"
        "function nm(ms) {\n"
        "  try { var s = new Date(ms).toString(); var p = s.indexOf('(');\n"
        "    return p >= 0 ? s.slice(p + 1, s.length - 1) : '?';\n"
        "  } catch (e) { return '?'; }\n"
        "}\n"
        "var segs = [];\n"
        "var prevT = Date.UTC(1800, 0, 1), prevN = nm(prevT);\n"
        "if (prevN !== '?') segs.push(prevT + '|' + prevN);\n"
        "for (var y = 1800; y <= 2066; y++) {\n"
        "  for (var m = 0; m < 12; m++) {\n"
        "    var t = Date.UTC(y, m, 1);\n"
        "    if (t > Date.now() + 31536000000) { y = 2067; break; }\n"
        "    var n = nm(t);\n"
        "    if (n === '?' || n === prevN) continue;\n"
        "    var lo = prevT, hi = t;\n"
        "    while (hi - lo > 1000) {\n"
        "      var mid = lo + Math.floor((hi - lo) / 2);\n"
        "      if (nm(mid) === prevN) lo = mid; else hi = mid;\n"
        "    }\n"
        "    segs.push(hi + '|' + n);\n"
        "    prevT = hi; prevN = n;\n"
        "  }\n"
        "}\n"
        "segs.forEach(function (x) { OUT('SEG|' + x); });\n"
    )
    env = dict(os.environ, TZ=zone, WATCH_SANDBOX=str(REPO), WATCH_STATE="/tmp/w1377")
    proc = subprocess.run(
        ["bash", str(REPO / "tools" / "watch" / "chrome.sh"), str(page), str(js)],
        cwd=REPO, env=env, capture_output=True, text=True, timeout=180,
    )
    global CHROMIUM_VERSION
    for src_text in (proc.stdout, proc.stderr):
        if "build/reference:" in src_text:
            CHROMIUM_VERSION = src_text.split("build/reference:")[1].split()[0]
            break
    segs = []
    for line in proc.stdout.splitlines():
        if line.startswith("SEG|"):
            start_s, _, name = line[4:].partition("|")
            if name and name != "?":
                segs.append((int(start_s), name))
    if not segs:
        sys.stderr.write("  %s: no segments: %s\n"
                         % (zone, ((proc.stderr or proc.stdout) or "")[:160]))
    return segs


CHROMIUM_VERSION = "unknown"


def sanitize(zone: str) -> str:
    # '+' and '-' both collapse to '_' would collide (Etc/GMT+6 vs Etc/GMT-6),
    # so they keep distinct spellings inside the generated symbol.
    return "".join(c if c.isalnum() else ({"+": "p", "-": "m"}.get(c, "_"))
                   for c in zone)


def emit(header: Path, table, provenance: str):
    """Packed segments: (year, name-id, second-of-year) — 111k+ boundaries do
    not fit as full int64 timestamps without dwarfing the repo's own
    generated tables."""
    names = {}
    for _, segs in table:
        for _, name in segs:
            names.setdefault(name, len(names))
    seen = set()
    for zone, _ in table:
        sym = sanitize(zone)
        if sym in seen:
            sys.exit("sanitize collision on %s" % zone)
        seen.add(sym)
    lines = [
        "// Generated by tools/gen_zone_names.py — do not edit.",
        "//",
        "// The long time-zone name Date.prototype.toString prints in its",
        "// parentheses, per zone id and instant. Chromium 158 answers the",
        "// name — including its habit of projecting a zone's seasonal rule",
        "// across all history (Paris is \"Central European Summer Time\" in",
        "// 1800) — and the sampling here records every flip it makes. The C",
        "// library's abbreviation stays the fallback for a zone this table",
        "// does not know (a POSIX TZ string, a zone added after generation).",
        "//",
        "// %s" % provenance,
        "//",
        "// Regenerate with:  python3 tools/gen_zone_names.py",
        "",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace litebird {",
        "namespace zone_names {",
        "",
        "// One name segment: from (year, second-of-year UTC) until the next.",
        "struct Seg {",
        "    std::uint16_t year;   // 1800..2067",
        "    std::uint16_t name;   // index into kNames",
        "    std::uint32_t sec;    // seconds into that year, UTC",
        "};",
        "",
        "struct Zone {",
        "    const char* id;       // as TZ or /etc/localtime names it",
        "    const Seg* segs;      // ascending (year, sec); segs[0] starts 1800",
        "    std::uint32_t count;",
        "};",
        "",
        "const char* const kNames[] = {",
    ]
    by_id = [None] * len(names)
    for name, idx in names.items():
        by_id[idx] = name
    for name in by_id:
        lines.append('    "%s",' % name.replace('"', '\\"'))
    lines.append("};")
    lines.append("")
    for zone, segs in table:
        arr = "kSegs_" + sanitize(zone)
        lines.append("const Seg %s[] = {" % arr)
        row = []
        for start_ms, name in segs:
            dt = datetime.fromtimestamp(start_ms / 1000, timezone.utc)
            sec = int((dt - datetime(dt.year, 1, 1,
                                    tzinfo=timezone.utc)).total_seconds())
            row.append("{%d,%d,%d}" % (dt.year, names[name], sec))
        for i in range(0, len(row), 8):
            lines.append("    " + ",".join(row[i:i + 8]) + ",")
        lines.append("};")
        lines.append("")
    lines.append("const Zone kZones[] = {")
    for zone, segs in table:
        lines.append('    {"%s", kSegs_%s, %d},' % (zone, sanitize(zone), len(segs)))
    lines.append("};")
    lines += ["", "}  // namespace zone_names", "}  // namespace litebird", ""]
    header.parent.mkdir(parents=True, exist_ok=True)
    header.write_text("\n".join(lines))
    entries = sum(len(s) for _, s in table)
    try:
        shown = header.relative_to(REPO)
    except ValueError:
        shown = header
    print("wrote %s: %d zones, %d segments, %d bytes"
          % (shown, len(table), entries, header.stat().st_size))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, default=OUT_DEFAULT)
    ap.add_argument("--log", type=Path, default=None,
                    help="where every zone's raw SEG lines are kept")
    ap.add_argument("--zones", nargs="*", default=None,
                    help="only these zone ids (testing)")
    args = ap.parse_args(argv)

    if not ZONEINFO.is_dir():
        sys.exit("no %s" % ZONEINFO)
    files = zone_files(args.zones)
    work = Path("/tmp/gen_zone_names")
    work.mkdir(exist_ok=True)
    page = work / "page.html"
    page.write_text("<!DOCTYPE html><html><body></body></html>\n")

    tzdata = (ZONEINFO / "tzdata.zi").read_text().splitlines()[0] if (ZONEINFO / "tzdata.zi").exists() else "tzdata unknown"
    log = args.log.open("w") if args.log else None
    table = []
    skipped = 0
    for i, path in enumerate(files):
        zone = str(path.relative_to(ZONEINFO))
        segs = ask_chromium(zone, page, work)
        if not segs:
            skipped += 1
            continue
        segs.sort()
        if log:
            for start_ms, name in segs:
                log.write("%s\t%d\t%s\n" % (zone, start_ms, name))
        table.append((zone, segs))
        if (i + 1) % 100 == 0:
            print("  %d/%d zones" % (i + 1, len(files)), flush=True)
    if log:
        log.close()

    table.sort(key=lambda z: z[0])
    version = CHROMIUM_VERSION
    provenance = ("%s; zone data from %s; names from Chromium %s via tools/watch/chrome.sh"
                  % (datetime.now(timezone.utc).strftime("%Y-%m-%d"),
                     tzdata.strip("# ").strip(), version))
    emit(args.out, table, provenance)
    print("skipped %d non-zone or unanswerable files" % skipped)
    return 0


if __name__ == "__main__":
    sys.exit(main())
