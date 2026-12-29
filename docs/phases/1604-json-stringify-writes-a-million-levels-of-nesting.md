# Phase 1604: `JSON.stringify` writes a million levels of nesting

Roadmap Wave 3 row 23 (*Fetch/XHR/WebSocket policy*) — the line
[phase 1573](1573-json-parses-a-million-levels-of-nesting.md) recorded as still
open: `JSON.stringify` is bounded the same way the readers were.
[Finding 1604](../findings/1604-the-writer-walked-the-native-stack.md).

## What was wrong

The writer in `src/js/BuiltinsJson.cpp` recursed through `write_value`, one
C++ frame per container. A value nests as deeply as it is made, and Chromium
158.0.8127.0 writes a million levels of plain nesting (`[`×1,000,000 → 2,000,000
characters). This engine refused 100,000 levels with a `RangeError`, and the
earlier readers' depth had been the same limit.

## The mend

The plain walk — no replacer, no allow list, no gap — now keeps the containers
under construction in a `Frame` vector and runs one loop (`write_container`).
Each slot is decided by `prepare()`, which applies `toJSON`, the replacer,
`[[IsRawJSON]]` and the wrapper unwrapping, and returns one of three things:
text already written, a container still to open, or nothing (an array writes
`null`, an object leaves the member out).

A member's text is written into a buffer of its own before its key is emitted,
so a member with no JSON form leaves nothing behind. The first cut wrote the
member straight into the output, which put a key with no value in front of
it — `{"0":1,"1":2,"2":}` — and the `arguments` line of the suite caught it.

The indented and replacer walks stay recursive (`write_value`). Chromium refuses
a million levels in those forms too (`RangeError`), so the same refusal is kept
and no rewrite is needed there.

## Measured

Against Chromium 158.0.8127.0 on 10 December 2026, the thirteen lines of the
suite are the browser's, one per call (the engine agrees on all thirteen):

| call | engine before | engine now | Chromium 158 |
|---|---|---|---|
| `stringify(parse('['×10,000 + ']'×10,000))` | ok, 20,000 | ok, 20,000 | ok, 20,000 |
| the same at 100,000 | `RangeError` | ok, 200,000 | ok, 200,000 |
| the same at 1,000,000 | `RangeError` | ok, 2,000,000 | ok, 2,000,000 |
| `{"a":` ×100,000 / ×300,000 | `RangeError` | ok, 600,001 / 1,800,001 | same |
| `stringify(…, null, 2)` at 1,000,000 | `RangeError` | `RangeError` | `RangeError` |
| replacer at 1,000,000 | `RangeError` | `RangeError` | `RangeError` |
| a cycle | `TypeError` | `TypeError` | `TypeError` |
| `toJSON` on a member | ok | ok | ok |
| `arguments` object (`{"0":1,"1":2,"2":3}`) | ok | ok | ok |
| holes and `undefined` in an array | ok | ok | ok |
| a key with `é` and a `"` in it | ok | ok | ok |

The suite (`tests/suites/1604-…cpp`, one `TEST`) fails against the base build
on lines 2, 3, 5 and 6 — the four depth lines — and passes with the mend.

Margin, not asserted: at an indent of 10,000 this engine writes the document
and Chromium refuses (`RangeError`). The indented walk's native-stack ceiling is
in the engine's favour there, and the suite does not pin it.

## Not done

Nothing else in the writer is changed: `toJSON`, the replacer, the allow list,
indentation, `JSON.rawJSON` and the cycle check keep their behaviour. The
indented and replacer walks still recurse, so a million-level document with
an indent is refused where Chromium also refuses it, but a 10,000-level one
with an indent is written here and refused there. Lowering that ceiling to
match would be a separate phase.
