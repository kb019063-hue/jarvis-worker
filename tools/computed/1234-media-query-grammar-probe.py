"""Measure the media-query grammar row 137 (task 915) holds, in three engines.

A media query that does not parse is `not all`: it matches nothing and it is
serialised `not all` (Media Queries 4 §3.1). One query per case, six doors
each: what `matchMedia` answers for `matches` and for `media`, whether the
sheet a `media` attribute carries applies (computed `color` of `#s`), whether
an `@media` rule with the same query applies (computed `color` of `#r`), and
the two serialisations (`MediaList.mediaText` of the sheet's list and of the
rule's list).

Run from the repository root:
`python3 tools/computed/1234-media-query-grammar-probe.py [--references]`
(needs build/litebird; `--references` adds build/jsdom 31.0.0 and
build/reference 158.0.0).
"""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

PAGE_URL = "http://example.test/dir/index.html"
BASE = '<base href="%s">' % PAGE_URL

# One query per case; it stands in a `media` attribute and in an `@media`
# prelude alike. None of them carries a quote, so the embedding is plain.
QUERIES = [
    # The row's table.
    "screen and",
    "and",
    "not not screen",
    "screen screen",
    "screen or print",
    "(min-width: 100xx)",
    "not",
    "only",
    "screen, , print",
    # Serialisation the row names.
    "SCREEN",
    "screen AND (min-width: 300px)",
    "all and (min-width: 100px)",
    "(aspect-ratio: 4/3)",
    "(aspect-ratio: 4 / 3)",
    "( min-width : 100px )",
    "not all",
    "all",
    "only screen",
    "not screen",
    "screen, print",
    "screen",
    "",
    # Controls and the range form.
    "(color)",
    "(monochrome)",
    "speech",
    "not speech",
    "print",
    "(width >= 768px)",
    "(800px <= width)",
    "(width = 800px)",
    "(width == 800px)",
    "(width =< 800px)",
    "(min-width >= 100px)",
    "screen and (color)",
    "screen and not (monochrome)",
    "(color) and (min-width: 100px)",
    "(min-width: 100px), screen and",
    "screen and, print",
    "(BOGUS-FEATURE: 3px)",
    "(MIN-WIDTH: 100XX)",
    "(min-width:100px)",
    "not (color)",
    "only all",
    "only (color)",
    "(resolution: 2dppx)",
    "screen and (min-width: 100px",
    "((color)",
    "all, screen",
    "SCREEN, PRINT",
    # The boundary of "as written": known feature with a good value is
    # canonical, unknown name or a value that does not fit is kept as the
    # source wrote it.
    "(width: 800PX)",
    "(COLOR: 8)",
    "(COLOR)",
    "(width>=768px)",
    "( MIN-WIDTH : 100xx )",
    "(BOGUS : 3px)",
    "(bogus)",
    "(monochrome) or (color)",
    "not (color) and (monochrome)",
    "(width >= 768px) and (color)",
    "screen and (color) or (monochrome)",
    "(aspect-ratio: 16/9)",
    "(min-width: 100px) and (MAX-WIDTH: 200px)",
    "screen and ((color)",
    # Who may follow a condition's leading `not`, and case in types.
    "not (color) or (color)",
    "not ((color) and (color))",
    "(color) and not (monochrome)",
    "SPEECH",
    "BoGuS",
    "print AND (COLOR)",
    "(min-width: calc(100px + 2em))",
    "(100px <= width <= 200px)",
    "(WIDTH >= 768PX)",
    "(orientation: LANDSCAPE)",
    "(prefers-color-scheme: DARK)",
    "not all and (color)",
    "only all and (color)",
    "(width: 800 px)",
    "(grid: 2)",
    "(monochrome) or (color) and (grid)",
    "(width: 800PX) and (COLOR)",
]

# Queries whose text ends inside a group: the matchMedia door answers them
# (the group closes where the text ends), but an `@media` prelude written
# that way breaks the sheet Chromium builds, so the two sheet doors are not
# asked here.
MM_ONLY = {"screen and (min-width: 100px", "((color)", "screen and ((color)"}

READS = ["mm.matches", "mm.media", "sheet.color", "rule.color", "sheet.media", "rule.media"]


def build(query):
    name = "q%02d" % QUERIES.index(query)
    mm_only = query in MM_ONLY
    attr = "" if query == "" else ' media="%s"' % query
    head = BASE
    reads = ["OUT('mm.matches | hits=' + mq.matches);",
             "OUT('mm.media | hits=' + JSON.stringify(mq.media));"]
    if not mm_only:
        head += '<style%s>#s{color:rgb(1,0,0)}</style>' % attr
        head += '<style>@media %s { #r{color:rgb(0,1,0)} }</style>' % query
        reads += ["OUT('sheet.color | hits=' + getComputedStyle(document.getElementById('s')).color);",
                  "OUT('rule.color | hits=' + getComputedStyle(document.getElementById('r')).color);",
                  "OUT('sheet.media | hits=' + JSON.stringify(document.styleSheets[0].media.mediaText));",
                  "OUT('rule.media | hits=' + JSON.stringify(document.styleSheets[1].cssRules[0].media.mediaText));"]
    html = ('<!doctype html><html><head>%s</head><body><div id="s">s</div>'
            '<div id="r">r</div></body></html>' % head)
    lines = ["function OUT(s) { console.log(s); }",
             "const mq = window.matchMedia(%s);" % js_str(query)] + reads + ["OUT('end | hits=reached');"]
    return {"name": name, "html": html, "code": "\n".join(lines)}


def js_str(text):
    return "'" + text.replace("\\", "\\\\").replace("'", "\\'") + "'"


def run_engine(binary, case, workdir, timeout):
    page = workdir / (case["name"] + ".html")
    script = workdir / (case["name"] + ".js")
    page.write_text(case["html"], encoding="utf-8")
    script.write_text(case["code"], encoding="utf-8")
    done = subprocess.run([binary, "--url=" + PAGE_URL, "--run-script", str(script), str(page)],
                          capture_output=True, timeout=timeout)
    text = done.stdout.decode("utf-8", "replace")
    if done.returncode != 0:
        return ["ENGINE EXIT %d: %s" % (done.returncode,
                done.stderr.decode("utf-8", "replace").strip()[-160:])]
    order, answers, canary = ref.parse_output(text)
    return ["%s=%s" % (k, v) for k, v in answers.items()]


def main():
    cases = [build(query) for query in QUERIES]
    engine = "build/litebird"
    jsdom = None
    chromium = None
    if "--references" in sys.argv:
        jsdom = ref.run_jsdom(cases, Path("build/jsdom"), 2, 40)
        chromium = ref.run_chromium(cases, "build/reference", 40)
    with tempfile.TemporaryDirectory() as tmp:
        for case in cases:
            query = QUERIES[int(case["name"][1:])]
            print("\n== %s  %r" % (case["name"], query))
            ours = run_engine(engine, case, Path(tmp), 40)
            for line in ours:
                print("  E", line)
            if jsdom is not None:
                entry = jsdom[case["name"]]
                if entry.error and not entry.answers:
                    print("  J ERROR:", entry.error[:120])
                for k, v in entry.answers.items():
                    print("  J %s=%s" % (k, v))
            if chromium is not None:
                entry = chromium[case["name"]]
                if entry.error and not entry.answers:
                    print("  C ERROR:", entry.error[:120])
                for k, v in entry.answers.items():
                    print("  C %s=%s" % (k, v))


if __name__ == "__main__":
    main()
