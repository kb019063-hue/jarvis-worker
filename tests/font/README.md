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
