# Big5's single bytes are errors, and the sweep that said otherwise was wrong since Phase 245

**Done in Phase 245** ([phase](../phases/245-the-sweep-read-three-decoders-as-one.md), [finding 249](../findings/249-big5-0x80-is-an-error-and-the-sweep-was-wrong.md)): Big5 0x80 is an error; the sweep mistook adjacent Shift_JIS/gb18030 behavior. The engine was right; this closure strikes the stale `AGENTS.md` row.

**Still open:** none.

## Files

`AGENTS.md`, `tests/suites/245-big5-single-bytes.cpp`

## Described in

Phase 245/finding 249; Phases 283/375 (findings 288/375).

## Note

Phase 245 records 384 passing suites. No engine/test change here.
