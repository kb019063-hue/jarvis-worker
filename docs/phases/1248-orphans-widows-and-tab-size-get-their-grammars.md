# Phase 1248: `orphans`, `widows` and `tab-size` get their grammars

Row `docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md`, [finding 1248](../findings/1248-three-properties-had-an-initial-value-and-no-grammar.md).

## What was wrong

The grammar table in `src/js/DomStyleBindings.cpp` decides what a declaration's
value may be. A property it does not name falls through to
`canonicalize_css_value`, which keeps whatever it is given — so a property with
no entry accepts anything. `orphans`, `widows` and `tab-size` were three of
them, each with an initial value and no grammar:

```
orphans: red       ""  computed 2      where this engine read "red"
orphans: calc(2 + 1)  "calc(3)"  computed 3   where this engine read "calc(2 + 1)"
tab-size: normal   ""  computed 8      where this engine read "normal"
```

## The measurements

Five pages, read whole in Chromium 158 through `tools/watch/chrome.sh` before
any code was written and again after; every line is a pair, the declared text
and the computed value.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `ow` | the floor of one, a calculation's fold, `widows`, `tab-size`'s fold | 12 | 9 | 0 |
| `ow2` | what is no count and no tab size, a signed integer, `2em` | 15 | 13 | 0 |
| `ow3` | a calculation below the floor, `inherit`, a length's resolve | 12 | 8 | 0 |
| `ow4` | half-up rounding, two components, `!important` | 9 | 9 | 0 |
| `ow5` | the integer token (`2.0`, `1e3`, `03`) over all three integer properties | 8 | 7 | 0 |
| | | **56** | **46** | **0** |

The ten that already agreed are the values that were plain integers or plain
lengths all along (`orphans: 3`, `orphans: 1`, `orphans: inherit`, `tab-size: 0`,
`tab-size: 2em`, `z-index: 03`, and `zoom`, which is not this row's).

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`property_rules()`** names `orphans` and `widows` as `ValueKind::Integer`
   and `tab-size` as a new `ValueKind::TabSize`.
2. **`ValueKind::Integer`'s plain branch** takes an integer *token* — a sign and
   digits, with no `.` and no exponent — and refuses a value below one for the
   two line counts. The token rule is the browser's for every integer property,
   so `z-index: 2.0`, `order: 1e3` and `column-count: 2.0` are refused now too,
   where this engine read them as integers.
3. **`ValueKind::TabSize`** is `<number> | <length>`, neither negative: a bare
   number keeps its own text (`0` is `0`, not `0px`), a length is canonicalised
   and resolves as every length does, a `calc()` is folded as a number or kept
   as a length, and a calculation that mixes the two is refused.
4. **`computed_longhand`** floors a line count at one and a tab size at zero,
   keeping the declared `calc()` and answering what it makes — the rule Phase
   1237 gave `z-index` and `column-count`, extended to these.

## What is left

- `zoom` is a `<number>` or a `<percentage>` with no grammar entry either, so
  `zoom: calc(1 + 0.5)` still reads back as written where Chromium folds it to
  `calc(1.5)`. A row of its own, with `zoom: 50%`, `zoom: -1` and `zoom: red`
  to measure first.

## Checks

- `make -j2 test` — **1106/1106** suites pass, the new one included
  (`tests/suites/1248-orphans-and-widows-are-integers-with-a-floor.cpp`, eight
  blocks over the 56 readings).
- `make -j2 diff-computed`, `diff-style-api`, `diff-declarations` — 0
  disagreements each, ledgers empty.
- `make -j2 dom-conformance` — 678/678, unchanged.
