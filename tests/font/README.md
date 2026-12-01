# Phase 652 — independent WOFF 1 fixtures

`652-ahem.woff` is fontTools 4.69.1's WOFF 1 packaging of the existing
`tests/wpt/fonts/Ahem.ttf` (11 tables), with compressed XML metadata and an
opaque private block. `652-ahem-decoded.ttf` is its independent fontTools
reconstruction (byte-identical to that original TTF). `652-ahem-raw.woff`
stores the same tables uncompressed. Both are read back by fontTools with
checksum verification during generation. `652-woff-oracle.json` records
versions, sizes and SHA-256 hashes. No engine code generates the expectations.

Regenerate from the repository root:

```sh
python3 -m pip install --target build/652-python-deps fonttools==4.69.1
PYTHONPATH=build/652-python-deps python3 tests/font/652-make-woff-fixtures.py
```

The original Ahem name table states:

> The Ahem font belongs to the public domain. In jurisdictions that do not
> recognize public domain ownership of these files, the following Creative
> Commons Zero declaration applies:
> http://labs.creativecommons.org/licenses/zero-waive/1.0/us/legalcode

Ahem's `X` advance is exactly one em. Tests compare full reconstructed bytes,
metrics and glyph coverage, then font selection/layout through CSS data URLs.
The malformed-container assertions follow WOFF 1.0, pinned W3C source commit
`c509acda9b5e4b976b1f07d268c47b67e1430047` (`woff1/spec/Overview.html`).
WOFF2 and CFF outlines are not added by Phase 652.

## Independent W3C corpus and real CLI rendering

```sh
c++ -std=c++20 -O2 -Iinclude tests/font/652-woff-probe.cpp \
    src/render/WoffDecoder.cpp src/net/Deflate.cpp -o build/652-woff-probe
python3 tests/font/652-check-w3c-woff.py --decoder build/652-woff-probe
python3 tests/font/652-check-woff-render.py --binary build/litebird
# Run alone, with the saved base binary and a copy-of-base timing control:
python3 tests/font/652-measure-font-cost.py --before build/litebird-before-652
```

The W3C checker downloads the pinned `w3c/woff` source archive into ignored
`build/`, derives acceptance/refusal from the upstream UA test pages' P/F
glyphs, and checks **291/291** decisions. It checks container decoding even
for CFF fixtures, **not** CFF outlines or optional metadata display. Upstream
fonts/pages are not republished in this repository.

The real CLI rendering check reads PNGs independently and compares compressed
and raw CSS WOFF sources with the fontTools SFNT. Four 20px Ahem X must span
80 pixels and fill 1,600 black pixels; full RGBA parity is required. The saved
base must fail that check. The cost script alternates base, an identical copy
of base, and current binary, with one warmup then eleven repetitions per
workload, retaining logs/artifacts only in `build/`. It compiles the tiny
`652-measure-process.c` helper for a native monotonic clock and per-engine
`wait4` peak RSS; this avoids inheriting Python's PNG-buffer memory as an RSS
floor and does not require GNU time. These are not external browser
screenshot comparisons.
