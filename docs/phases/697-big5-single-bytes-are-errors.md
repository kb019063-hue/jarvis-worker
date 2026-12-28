# Phase 697 — Big5's single bytes are errors (row 8 closed)

**Finding:** [`docs/findings/697-big5-single-byte-row-was-stale.md`](../findings/697-big5-single-byte-row-was-stale.md)

Row 8 of "Open tasks" (text in [`docs/tasks/big5s-single-bytes-are-errors-and-the-sweep-that-said.md`](../tasks/big5s-single-bytes-are-errors-and-the-sweep-that-said.md))
had one open clause: the table row asking for Big5 0x80 to be U+0080 should
be struck. The engine answers U+FFFD for 0x80 (and for 0xFF), as the standard
does, so that clause is recorded as closed.

## What changed

Only the row's text. No source or suite changed.

## Checks

```
engine, --dump-dom on new TextDecoder('big5'):  0x80 fffd, 0xFF fffd, 0x81 fffd, 0xA4 fffd
Node v22.22.3 (ICU):                            0x80 U+0080, 0xFF U+F8F8 (the known deviation, finding 288)
tests/suites/245-big5-single-bytes.cpp          pins 0x80 and 0xFF to U+FFFD and the eight WPT cases
python3 tools/ci/check_docs.py, check_numbers.py, check_rows.py    0 failures, ok
```
