# The 800×600 render PNG's stored-DEFLATE output is pinned

The `--render-png` contract already checked that an encoded image decodes to
its source pixels, but did not pin the cost of the stored-DEFLATE stream. The
new suite exercises `ImageDecoder::encode_png`, which `ImageDecoder::save_png`
uses for the CLI file path, with an 800×600 RGBA image. It checks the IHDR
dimensions, IDAT framing, zlib header, stored-block type, and the exact
encoded size.

Each scanline carries a filter byte plus 3,200 RGBA bytes, for 1,920,600 raw
bytes. Thirty stored blocks add 150 bytes, and the zlib header/checksum add
six, making IDAT 1,920,756 bytes. PNG framing adds 57 bytes; the whole file is
1,920,813 bytes. This records the current output size; it does not change the
encoder or claim a compression improvement.

## Verification

* `make -j2 suite SUITE=tests/suites/1308-render-png-stored-deflate-output.cpp`:
  1 focused suite passed.
* `make -j2 all && make -j2 test`: all 1,152 engine suites and 114
  cross-origin checks passed.
* `make reftests`: all 10 oracle controls passed; 502 pairs were graded,
  367 agreed and the 135 recorded differences matched the pinned ledger.
* `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`
  passed.

## What remains open

The stored-DEFLATE cost is measured and pinned, not reduced. The other open
items of the reftest-pair task remain unchanged.
