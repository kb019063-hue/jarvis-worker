# `tools/reference/` — the reference-engine layout diff

`make render-conformance` grades the engine against assertions written in this
repository. `make diff-render` compares two builds of this engine. Neither can
see a box that is wrong in the page and in the expectation in the same way, and
that is most of what a young engine gets wrong: nobody wrote the case, so
nobody compares against it.

This directory holds the third witness, the one `ROADMAP.md` Wave 7 row 38
lists as missing: **the same page laid out by Chromium and by Litebird, with
every named element's content box compared number for number**.

| file | what it is |
| :--- | :--- |
| `diff_reference.py` | the harness: reads the engine's `--dump-layout`, reads the reference's measurement, compares, enforces `tests/reference/ledger.json` |
| `reference_boxes.cjs` | the reference side: one Chromium page-pass per page, content-box rects, measured twice so a transform cannot be mistaken for layout |
| `README.md` | this file |

```
make reference-diff          # grade; CI runs this
make reference-diff-write    # rewrite the ledger from what the run measured
python3 tools/reference/diff_reference.py --self-test   # the six controls only
```

## What it needs

Node.js and npm, and the network the first time. `@sparticuz/chromium` 158 and
`puppeteer-core` 26 are installed into `build/reference` by the harness (the
same package `tools/real_pages/reference.cjs` measures with), because the
`node_modules` of an oracle belong under `build/` and not in the tree (#621
committed 1,480 files of a root install on 30 November).

That Chromium build links three libraries a plain container does not have —
`libnspr4`, `libnss3`, `libnssutil3` — and the package ships them, in
`bin/al2023.tar.br`, for the serverless images it was built for. `reference_root`
unpacks that bundle into `build/reference/lib` and points `LD_LIBRARY_PATH` at
it, so the oracle needs no system package and a sandbox measures the same build
CI does. **The version is pinned in `diff_reference.py` for that reason**: the
ledger records the version and a text-measurement probe beside every number, so
a page that starts disagreeing because the reference moved says so, and nobody
spends an afternoon chasing a font.

## What it cannot see

Read `tests/reference/README.md` for the corpus rules; the limits that belong to
the comparison itself:

- **Only elements with an `id` are graded.** A page's unnamed elements are
  measured by nobody, and a box the engine never made looks like an element that
  was not asked about — so the run calls the first case `missing` and refuses to
  count a page the reference could not lay out at 800×600.
- **Layout, not paint.** This compares four numbers per element. It says nothing
  about colour, glyph shape, anti-aliasing or clipping; `make render-conformance`
  owns those, and its expectations remain this oracle's elders: a page agrees
  here and can still be painted wrongly.
- **One engine, not the standard.** Chromium agrees with the engine on 106 of
  129 boxes and *both* can be wrong; the two cases where they agree today that
  the standard disagrees with are exactly what a differential cannot find. When
  the reference disagrees in a way the standard does not require (its legacy
  `td { padding: 1px }` is one), the corpus pins the property away — see the
  note in `tests/reference/pages.json` — rather than excuse it.
- **The first box per `id`.** An element split into several boxes (a fragment
  of an inline that breaks across lines) is compared on its first box only,
  because that is what a flat dump can attribute. A page whose point is
  fragmentation is not for this corpus.
- **A recorded debt, not a fixed count.** `tests/reference/ledger.json` may only
  fall, and a page that quietly becomes right prints `FIXED` and fails the build.
