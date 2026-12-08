# Phase 937 — the deprecated system colours, one answer in both paths

**Finding:** [`docs/findings/937-one-table-read-by-neither-path.md`](../findings/937-one-table-read-by-neither-path.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the first of "139 pairs are named and unread" — the `deprecated-sameas-*` family

## What landed

| file | |
| :--- | :--- |
| `src/common/Color.cpp` | `system_color_value`: CSS Color 4 §6.2's system colours, resolved where the named colours are; `looks_like_color` asks it as well, since that is what the `background` shorthand splits on |
| `tests/suites/937-the-system-colours-are-a-colour.md` | one suite: every name §6.2 lists is a colour, a deprecated one equals its replacement, an unknown name is still not a colour, and `@supports (color: X)` agrees with what is painted |
| `tests/wpt-reftests/ledger.txt` | the 21 fixed pairs deleted (166 lines → 145) |

## What changed

CSS Color 4 §6.2 names the system colours and says what each is. The engine had
none of them, and — worse than having none — **its two paths disagreed about the
same nine characters**. `CssParser::supports_declaration` answers a declaration
like `color: ActiveBorder` by looking the property up in a list of property
names and asking `css_keyword_value_is_valid`, which has no keywords for
`color`, so it returns true. `StyleResolver` then asks `Color::looks_like_color`,
which knew the 148 named colours and nothing else, so the declaration was
dropped and the box painted whatever was underneath.

`deprecated-sameas-001` is that disagreement written out. Its `.test` box is
`background-color: red` with the system colour applied only inside
`@supports (color: ActiveBorder)`, and its `.ref` box is `ButtonBorder`. The
reference page is one colour. The engine painted the test's box **red** — the
`@supports` block was entered, the declaration inside it was thrown away — and
its reference box **white**, because `ButtonBorder` was thrown away too.

Twenty-three pairs, one table. The values are §6.2's, and the deprecated names
are each the colour its replacement is, which is what those pairs assert:

| deprecated | is | | deprecated | is |
| :--- | :--- | :--- | :--- | :--- |
| `ActiveBorder` | `ButtonBorder` | | `InfoText` | `CanvasText` |
| `ActiveCaption` | `Canvas` | | `Menu` | `Canvas` |
| `AppWorkspace` | `Canvas` | | `MenuText` | `CanvasText` |
| `Background` | `Canvas` | | `Scrollbar` | `Canvas` |
| `ButtonHighlight` | `ButtonFace` | | `ThreeDDarkShadow` | `ButtonBorder` |
| `ButtonShadow` | `ButtonFace` | | `ThreeDFace` | `ButtonFace` |
| `CaptionText` | `CanvasText` | | `ThreeDHighlight` | `ButtonBorder` |
| `InactiveBorder` | `ButtonBorder` | | `ThreeDLightShadow` | `ButtonBorder` |
| `InactiveCaption` | `Canvas` | | `ThreeDShadow` | `ButtonBorder` |
| `InactiveCaptionText` | `GrayText` | | `Window` | `Canvas` |
| `InfoBackground` | `Canvas` | | `WindowFrame` | `ButtonBorder` |
| | | | `WindowText` | `CanvasText` |

The engine has one colour scheme, so the five names the specification gives a
dark form as well — `Canvas`, `CanvasText`, `ButtonFace`, `ButtonBorder`,
`GrayText` — take their light value here, and the rest follow from them.

**`ButtonShadow` is not `ButtonBorder`.** The first table this phase wrote had
it there, by the look of the name, and `deprecated-sameas-006` failed with a
delta of 122/255 on every row below the first box: the pair asks
`ButtonShadow` to equal `ButtonFace`, because §6.2 makes it the darker part of
the face, and the darker part of a face that is its own backdrop is the face.
That pair was not in the ledger when this phase began — the run had it failing
both ways round, and the ledger only records the pairs that fail.

## How it was verified

`make reftests` is the oracle of this task, and it needs no network and no
reference engine — both pages of a pair are painted by this binary:

```
$ make reftests
  502 pairs from 808 pages rendered once each: 357 agree, 145 disagree, 0 could not be graded
  ledger: 145 pair(s) recorded, and exactly those this run
```

`336 agree, 166 disagree` before the change. **Twenty-one pairs fixed, none
broken**, and `--set css-color` now reports no `deprecated-sameas` failure at
all: the twenty-one deleted from the ledger plus the two the run had agreed on
both ways round before (`-006` and one other) are the whole family of
twenty-three.

- `./build/test_suite`: **895/895**, including `tests/suites/937-the-system-colours-are-a-colour.cpp`.
- `make diff-computed`: **13** disagreements, ledger exact, byte-identical to
  `main`'s — the system colours are not among the computed-style corpus's
  questions, and this phase moves none of its answers.
- `python3 tools/ci/check_docs.py`, `make check-numbers`: 0.
- `make asan-suite SUITE=tests/suites/937-the-system-colours-are-a-colour.cpp`:
  passed.

## What is left of the row

The row's other families are untouched: the `background-size-*` family
(thirteen pairs), `background-repeat-space-*` (eight), the `box-shadow-*` ones,
the PNG `iCCP` profiles (four) and the rest of the "139 pairs are named and
unread". The row is not closed by this phase and its title is not struck.
