# Finding 992 — The sanitisers were written and never asked

Phase 37 (`f5ed2391`, "HTML5 date/time inputs") wrote the value sanitisation
of a `date`, `time`, `datetime-local`, `month`, `week` and `color` input into
`src/dom/FormState.cpp` (`sanitize()`, applied by `set_value`, by
`input_value` on read, and by `attribute_changed` when the `type` attribute
moves under a control). Every lane since asked a form's machine — its lists,
its validity flags, its dirty values, `FormData` — and the one that asked a
type switch (`type-switch`, Phase 945) asked a `text` going to a `checkbox`
and back. **No lane ever asked the sanitisers' strings**, so six types of
`input` carried code that no measurement had graded. The forms lane's own
task row said so ("Still open: … the date/time/color sanitisers …").

## What asking them found

Eleven questions (`tools/computed/forms_corpus.py`, the block at the end of
`READS`; `tests/suites/992-date-time-and-color-value-sanitisers.cpp`), each on
a detached control no other question can see, and the exotic edges as
questions of their own. At seed 1 over 200 cases the questions were asked 652
times. **530 answers were graded — jsdom 31.0.0 and Chromium 158 agreeing —
and the engine gave both references' answer on every one.** Nothing was wrong;
what had been missing was the asking.

What the graded answers hold (each line is what the engine and both references
answer):

- a `date` keeps a valid date string and refuses `2026-02-30`, `2026-2-8`,
  a date with a time, and `2026-02-29` of a common year, with the empty
  string for each refused one;
- the `value` **attribute** is sanitised on read while `defaultValue` and
  `getAttribute('value')` answer the attribute as written — `value="2026-02-30"`
  reads back `[] [2026-02-30] [2026-02-30]`, and an attribute set to
  `2026-03-99` later reads back `[] [2026-03-99]`;
- a `time` takes `12:34`, `12:34:56` and a fractional second
  (`12:34:56.789`, `12:34:56.7`) and refuses `25:00`, `12:60`, `12:3`,
  `24:00:00` and `23:59:60`;
- a `datetime-local` writes the space of `2026-01-01 12:00` back as a `T`,
  and refuses `2026-01-01T12` and `2026-13-01T12:00`;
- a `month` refuses `2026-13`, `2026-7` and `2026`; a `week` refuses
  `2026-W00` and `2026-W1` and keeps `2026-W01`, `2026-W52` and `2026-W53`
  (2026 has 53 ISO weeks);
- switching the `type` under a live control runs the new type's sanitiser on
  what the control holds: `x` becomes empty when the control becomes a `date`,
  `2026-01-01` survives a switch to `text`, and becomes `#000000` when the
  control becomes a `color`.

## The two references split on color

The two `color` questions were asked 122 times and excluded **every** time,
because the two references answer differently and this lane grades only where
they agree:

| the probe | jsdom 31.0.0 | Chromium 158 |
| :--- | :--- | :--- |
| `red` | `#000000` | `#ff0000` |
| `#abc` | `#000000` | `#aabbcc` |
| ` #aabbcc` (a leading space) | `#000000` | `#aabbcc` |
| `#AABBCC` | `#aabbcc` | `#aabbcc` |
| `''`, `rgb(0,0,0)`, `#abcdef0`, `#12345g` | `#000000` | `#000000` |

jsdom 31.0.0 takes a **simple color** — `#RRGGBB`, lowercased — and refuses
everything else to `#000000`, which is what `sanitize()` does and what HTML's
"color" state said for years. Chromium 158 **parses a CSS color** and
canonicalises it to `#rrggbb`, expanding a three-digit form and trimming
whitespace. Both cannot be the answer of one engine. This lane's rule settles
nothing here, so the engine keeps jsdom's answer, the suite pins it as it
stands, and the row's item is closed as *measured* rather than *right*. A
phase that changes the rule changes the two `color` blocks of
`tests/suites/992-date-time-and-color-value-sanitisers.cpp` on purpose, with
a third oracle (the standard's current text read against both, or a Gecko
run) beside it.

**Still open** (of row 16): `input[type=file]`, `datalist`, the `formdata`
event, `validationMessage` text (a browser owns its wording), and the color
rule itself, which needs an oracle the two references cannot be.
