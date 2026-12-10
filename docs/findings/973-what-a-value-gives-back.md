# Finding 973 — what a value gives back

Status: **open — one cause, 200 answers, and the ledger may only fall.** The
lane is Phase 973's (`docs/phases/973-one-declaration-every-door.md`): 200 pages,
**4,626 answers graded, 0 excluded, 200 disagreements, 0 unanswered, 0 refusals**.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer. This engine agreed
with neither on 1,081 of them when the lane wrote this, and every disagreement fell
in three causes; **two of the three have since been closed** — Phase 983 took the
`columns` shorthand (479 answers) and Phase 996 took the elliptical `border-radius`
(402) — leaving one cause and 200 answers on the ledger.

## Cause 1 — CLOSED by Phase 983 — a `columns` shorthand is kept as text, and its longhands stay empty (479)

`columns` is `column-width || column-count` in the grammar. Both references
**reorder** it to `width count` and set the two longhands from it:

| written | references | this engine |
| :--- | :--- | :--- |
| `columns: 2 100px` | `columns` `100px 2`, `column-count` `2`, `column-width` `100px` | `columns` `2 100px`, both longhands `''` |
| `columns: 100px 2` | `100px 2`, `2`, `100px` | `100px 2` (text right), both longhands `''` |
| `columns: 2` | `2`, `column-count` `2` | `2`, `column-count` `''` |
| `columns: auto 100px` | `100px`, `column-width` `100px` | `auto 100px`, `column-width` `''` |
| `columns: 2 3` — two counts, which is not a `columns` | dropped, `''` | kept, `2 3` |

The shorthand is stored opaquely: the text survives, nothing is expanded, and the
validation that a `columns` may not hold two counts never runs. A page that sets
`columns` and reads `column-width` — which is what a responsive grid does — gets
nothing here. The same shows in an inserted rule: `x { columns: 2 100px }` serialises
as `2 100px` where both references produce `x { columns: 100px 2; }`.

Closed by **Phase 983** (`docs/phases/983-a-columns-shorthand-is-parsed-into-its-two-longhands.md`):
the shorthand is parsed into its two longhands, refused when it holds two counts,
serialised width first, and assembled only when it was written. `make diff-values`
falls by exactly these 479.

## Cause 2 — CLOSED by Phase 996 — a two-axis `border-radius` is dropped (402)

`border-radius: 50% / 25%` gives each corner *two* radii — the horizontal ones before
the slash and the vertical ones after. Both references keep it and hand it back
unchanged through every door. This engine drops the declaration entirely:

| door | references | this engine |
| :--- | :--- | :--- |
| `setProperty('border-radius', '50% / 25%')` | `50% / 25%` | `''` |
| `cssText = 'border-radius: 50% / 25%'` | `border-radius: 50% / 25%;` | `''` |
| `setAttribute('style', …)` | the attribute survives, the style reads it | attribute survives, the style is `''` |
| `insertRule('x { border-radius: 50% / 25% }')` | `x { border-radius: 50% / 25%; }` | `x { }` — the declaration is deleted from the rule |
| `getComputedStyle` | `50% / 25%` | `0px` |
| `border-top-left-radius: 50% 25%` (the longhand) | `50% 25%` | `''` |

`ARCHITECTURE.md` lists this under **Known gaps** — "two-axis elliptical
`border-radius` (`50% / 25%`) remains deferred" — so the lane did not discover it; it
**measured** it, through five doors and the computed style, and put a number on it:
402 graded answers, 45 of them from `getComputedStyle` alone. The single-axis forms
(`50%`, `10px`) are correct, which is why this hid: the common case works.

Row: **an elliptical `border-radius` is dropped, and a rule loses the declaration**
(`docs/tasks/973-an-elliptical-border-radius-is-dropped.md`).

Closed by **Phase 996**
(`docs/phases/996-a-two-axis-border-radius-is-kept.md`): a corner's grammar is
`<length-percentage>{1,2}`, the shorthand is parsed into the two lists across its
slash and serialised back as `h-list / v-list` with the repeated forms collapsed, and
both computed values keep the two axes. At that phase `make diff-values` fell by 402
and the ledger held 200.

## Cause 3 — an unclosed `calc(` was kept by the references and dropped here (200) — fixed in Phase 998

`width: calc(1px` — no closing parenthesis. Both references keep it as
`calc(1px)`; Phase 973's engine dropped it. The original conclusion that the
specification favored rejection was incorrect: CSS Syntax 3 consumes a
function at EOF and then checks its contents against the property grammar.
Phase 998 fixes the measured case within a documented bounded slice.

Row: **an unclosed `calc(` is dropped, and both references keep it**
(`docs/tasks/973-an-unclosed-calc-is-dropped.md`); see
`docs/findings/998-eof-recovery-must-keep-token-boundaries.md`.

## What agrees, and stays as the floor

Everything else the lane asks agrees, and the floor is worth naming because it is the
common case: `flex: 1` reads back `1 1 0%` with `flex-grow` `1` and `flex-basis` `0%`;
`font: italic bold 12px/1.5 serif` round-trips through `cssText` as a fixed point and
sets all five longhands; `grid-area` splits into four; `overflow` into two;
`list-style` reorders to `inside square`; `text-decoration` into three; `margin`
into four; colours normalise from `RED`, `#FF0000` and `hsl(0, 100%, 50%)` to
`rgb(255, 0, 0)`; `0` becomes `0px`; `+1px` becomes `1px`; `.5px` becomes `0.5px`;
`calc(100% - 2px)` and `var(--w)` survive; `!important` is reported by
`getPropertyPriority` and serialised into `cssText`; the property name is
case-insensitive and the value's unit case is normalised; an unknown property, a bad
priority and a removed property are all no-ops; and a `style` attribute the engine
cannot parse is kept as it was written while its `style` reads empty.

## Rows

The `columns` shorthand was closed by Phase 983, the elliptical `border-radius`
by Phase 996, and the measured unclosed `calc(` case by Phase 998.
