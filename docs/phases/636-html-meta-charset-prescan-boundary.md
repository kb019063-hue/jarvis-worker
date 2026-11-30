# Phase 636: HTML meta charset prescan boundary

## What was wrong

The HTML encoding prescan is correctly limited to the first 1,024 bytes, but its attribute reader treated end-of-buffer as successful completion when a quoted or unquoted value reached that boundary. A declaration such as 1,000 spaces followed by `<meta charset="shift_jis` with the closing quote immediately beyond byte 1,024 was therefore accepted as `Shift_JIS`, even though that value is incomplete within the prescan window. An incomplete declaration at the boundary must not select the document encoding.

## What changed

`prescan_get_attribute` now fails to produce an attribute when the window ends before the value delimiter is seen. The first-1,024-byte limit is preserved; a complete attribute value inside the window can still be used even if the start tag's closing `>` occurs later.

The standalone regression `html_meta_charset_prescan_ignores_attributes_cut_off_at_1024_bytes` checks both quoted and unquoted values cut off by the limit, a completed quoted value within the limit, and `decode_bytes` falling back to UTF-8 for a truncated declaration.

## Verification

- `make suite SUITE=tests/suites/636-html-meta-charset-prescan.cpp` — 1 focused suite passed.
- `make test` — all 656 engine suites passed; cross-origin suite: 114 checks, 0 failures.
- `make dom-conformance` — 678/678; `make wpt` — 9,570/9,824 (254 pre-existing listed failures, 0 unlisted).
- `make -j2 asan-suite SUITE=tests/suites/636-html-meta-charset-prescan.cpp` — the focused suite passed under ASan/UBSan.
- jsdom's HTML encoding sniffer reports `windows-1252` for both truncated-at-1,024-byte fixtures. The C++ regression verifies that the prescanner returns no label and that `decode_bytes` uses its explicitly supplied `UTF-8` fallback.

## What remains open

The document loader buffers complete response bodies; incremental HTML parsing and rescanning across streamed response chunks remain unsupported. `TextEncoder` has no stateful stream option, and `TextDecoderStream`/`TextEncoderStream` remain out of scope until the engine has the Streams interfaces they depend on.
