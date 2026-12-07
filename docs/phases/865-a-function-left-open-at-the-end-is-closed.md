# Phase 865 — a function left open at the end is closed

## What was wrong

`style='color: rgb(1,2,3'` read back as no declaration at all: `cssText` `""`,
`length` `0`, `getPropertyValue('color')` `""`, computed `rgb(0, 0, 0)`. jsdom
31.0.0's cssstyle and Chromium 158.0.0 both answer `color: rgb(1, 2, 3);`,
`1`, `rgb(1, 2, 3)`, `rgb(1, 2, 3)` — CSS Syntax 3 §4.3.9 consumes a function
to the end of the input and keeps what it holds, and `1, 2, 3` is a valid
`rgb()`. It was 44 answers of Phase 847's declaration differential, cause 4,
on 10 of the corpus's 200 cases.

The refusal lived in `parse_func_call` (`src/common/Color.cpp`), the function
consumer every color value goes through:

```cpp
if (text.size() < 3 || text.back() != ')') return false;
```

A function whose text does not end in `)` was refused before its arguments
were looked at. The task row named `src/css/CssParser.cpp` as the file, but
`CssParser::parse_declaration` has no caller on the style-attribute path at
all — the attribute is split in `DomStyleBindings.cpp` and its values reach
`CssColor::parse` directly — and the two paths meet at `parse_func_call`
downstream of both. The fix went where the refusal was.

## What was done

`parse_func_call` now accepts a function whose `(` is never closed, taking
everything after the `(` as the argument list, exactly as if the missing `)`
were written. Nothing is appended to the text: the view simply runs to the
end. Everything the old check refused for a reason still is — a `)` that
closes before the end with junk after it, an extra `)` before the close, a
name with no `(` — and a function that closes normally parses as before.

The serialisation the task's note asked about already existed: `rgb(1,2,3`
parses to the same `CssColor` as `rgb(1, 2, 3)`, and the canonical writer
prints `color: rgb(1, 2, 3);` with the spaces the references write.

## What was measured

Ten style attributes, all three implementations, through the declaration
differential's own runners (`run_engine`, `run_jsdom`, `run_chromium`):

| `style` | three-way answer |
| :--- | :--- |
| `color: rgb(1,2,3` | `color: rgb(1, 2, 3);` / `1` / `rgb(1, 2, 3)` — all three, after the fix |
| `color: hsl(0, 100%, 50%` | `color: rgb(255, 0, 0);` — all three, after the fix |
| `color: min(1, 2)` | dropped (`length` 0, computed `rgb(0, 0, 0)`) — all three |
| `color: var(` | dropped — all three |
| `color: clamp(` | dropped — all three |
| `color: color-mix(in srgb, red, blue` | computed `color(srgb 0.5 0 0.5)` all three; `cssText` still differs (the references keep the written function, this engine serialises the resolved one) — not in the corpus, not pinned |
| `width: min(`, `width: calc(` | dropped — all three (computed `width` is excluded from the lane: jsdom says `auto`, Blink the used width) |
| `background: url(` | `background: url("");` / `url("")` — all three (shorthand `length` is excluded: 11 against 9) |

The row's probe duty: **`var(`, `min(` and `clamp(` with a missing argument
are refused, not closed into a value** — "closed at EOF" and "closed with the
wrong arguments" were different answers, and all three implementations give
the first for these three.

## Verification

- `tests/suites/865-a-function-left-open-at-the-end-of-a-declaration-list-is-closed.cpp`:
  the fix's four answers for `rgb` and `hsl`, the three refused functions, the
  agreed `width: min(` / `width: calc(` drops and `background: url(` — every
  expected value read from both references through the lane's runners.
- `./build/test_suite`: **849/849** suites.
- `make diff-declarations`: **498 → 454 disagreements**, the 44 stale lines
  deleted from `declaration-ledger.txt`, no new disagreement, ledger exact.
- `check_suites`, `check_docs`, `check-numbers`, `security-worker`,
  `dom-conformance`: green.

## What is left, and what it is not

This closes one of Phase 847's eight causes. The other causes on the same
ledger are other rows: the unterminated string (`content: "unclosed`, cause
2), `calc()` term order (cause 8), escapes, prefixes, shorthands,
`!important`, empty custom properties. `color: color-mix(` kept as written
serialises as the resolved `color()` here — a disagreement no corpus text
asks about, noted so the next reader does not rediscover it.
