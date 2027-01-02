# The delimiters of a keyframe frame, and the nest of a block a rule wrote

Phase 1752 ended with twenty graded reads where jsdom 31.0.0 and Chromium 158.0.8127.0 agree and this
engine differs, and named eight of them as declarations written inside a `@keyframes` block. This
row is those eight, asked properly. Asked properly means more than the eight: the frame's declarations
are read by a scanner of their own, and that scanner had been rebuilding the text before handing it
to the parser. Measured with an instrument built for the family — 22 values that hold a delimiter at
18 doors, the keyframe object model's and the write doors beside them — the same two references that
agreed on eight agree on **102 of 396 reads** at main's head `2ad04f9`, and on **none** after this row.

The numbers were taken twice, and the second time is the one above. #1752's own history is the reason:
its findings were measured on `6ac3139`, and by the time main had reached `9552f6f50` main had closed
fifty-two of those reads on its own. So the instrument was widened to its final 18 doors and 22 shapes
and run a second time against `2ad04f9` built in a separate tree — `scratch/kf1793-base-final.txt`
holds that record, 102 agreement gaps and 75 splits. An earlier cut of the same instrument, two shapes
shorter, had said 92 and 71; the shapes it gained are `url(a(b)` and `url(a{b)`, whose four reads each
are the frame-count half of the second bug below.

## The rule, which is the scanner's

`@keyframes k { 0% { --x: {a; top: 7px}; color: red } 50% { top: 3px } }`. CSS Syntax 3 §4.3.1 makes
a `{`, a `(` and a `[` tokens that whoever reads the value owns; §5.4.2 counts the nest while a
declaration list is consumed, so the `;` inside that brace pair is inside a value and ends nothing;
§4.3.4 keeps the same characters as text inside a string; §4.3.3 makes a comment no delimiter at all
except inside an unquoted `url(`, where it is the token's own text; §4.3.8 makes `a\28 b` hold one
character where the backslash stands. What the frame's declarations then *are* — whether
`url(a(b` is a value at all — is the question Phase 1752 landed: §4.3.6 calls it a bad url token,
§4.3.7 runs its remnants to the next `)`, which is reconsumed, and §5.4.1 refuses the declaration.

## What the scanner did

`parse_keyframe_blocks` walks a frame's block to find its `}`, pushing and popping `{`, `(` and `[` —
and it wrote every other character into `body` while dropping those three. `parse_declarations` then
read `--x: urlab) color: red` where the sheet said `--x: url(a b); color: red`, and
`--x: a; top: 7px; color: red` where the sheet said `--x: {a; top: 7px}; color: red`. The measured
consequences, all of them reads where both references agree:

| shape | this engine on `2ad04f9` | jsdom 31.0.0 and Chromium 158 |
| --- | --- | --- |
| `--x: url(a(b` | `get` = `urlab`, `len` 2, `ftext` `0% { --x: urlab; color: red; }` | refused: `get` ``, `len` 0, frame `0% { }` |
| `--x: {a; top: 7px}` | `get` = `a`, three declarations | `get` = `{a; top: 7px}`, two |
| `--x: [a; b]` | `get` = `a`, `text` `--x: a; color: red;` | `get` = `[a; b]` |
| `--x: url(a\28 b)` | refused, `len` 1 | kept: `url(a\28 b)` |
| `--x: url(a/*q*/b)` | refused, `len` 1 | kept: `url(a/*q*/b)` |
| `--x: url("a(b")` | kept, but `frames` 1 and no `50%` rule | kept, `frames` 2, `next` = `3px` |
| `--x: url(a(b)` | `frames` 1 and no `50%` rule | `frames` 2 |
| `--x: url(a{b)` | refused, `frames` 1 | kept as the url `a{b)`, `frames` 2 |

The scanner now keeps what it counts. It is the same code as the style rule's body reader: a quote
opens a string copied verbatim with its escapes, a comment inside an unquoted `url(` is copied whole,
a backslash takes its next character with it, an opener is pushed **and** written, and a block that
never closes takes the rest of the sheet as its source (`if (!closed) body = css.substr(body_start,
at - body_start);`), which is #1007's answer at the rule door and now the frame's too. The
bad-url half of it is #1721's, arrived at from the other side: a `(` inside an unquoted `url(` opens
no frame, makes the token bad, and the `)` that ends the remnant closes the frame the url stood in —
that is the pair of rows that had `frames` 1 where the references have 2.

## The second reader

Four reads survive the scanner fix, and they are not the sheet's reading at all but the writing:
`block:write`, `block:rewrote`, `bracket:write`, `bracket:rewrote`. `StyleState::store` serialises a
rule after a page has changed its `CSSStyleDeclaration` and then parses that text back — with
`parse_declarations`, the door a *sheet* uses, where a `;` ends a declaration — so a value written as
`{a; top: 7px}` came back `{a` and the rule wrote itself out as `#w3 { --k: 1px; --x: {a; }`. It reads
back through `parse_inline_declaration_list` now, the door the attribute, a `cssText` write and
`setProperty` use, which is the door the write came in at. §5.4.2 is the same for both, and so is the
answer: `{a; top: 7px}` kept, whole, at the frame and at the rule.

## Gates, on this head

- `make -j2 all`, then the row's suite: `a_keyframes_frame_keeps_the_delimiters_it_was_written_with`
  **PASSED**. Two blocks, every expectation read off the engines rather than written first: thirteen
  shapes at the frame's doors as one text (the swallowed frames `0% { }` and the kept ones side by
  side), and the five write doors — `@media`, `setProperty` on a frame, `setProperty` on a style rule,
  `appendRule`, and a frame whose block never closed. jsdom 31.0.0, Chromium 158.0.8127.0 and this
  engine print the same bytes for all of it, which is what makes the file worth reading as an answer.
- `make -j2 test`, the whole tree, on this head: **1,023 suites green, 0 failures**, and then `make`
  aborted at `tests/suites/906-getcomputedstyle-with-many-container-rules.cpp:433` — "32 calls with 2
  rules took 417.444 ms of 200 allowed (scale 1, control 3.33 ms)", and again on a second run of the
  same head with the sandbox to itself, at 230.819 ms. That budget is the fleet's known wall-clock
  flake and not this row's: #1752's phase doc lists main missing it at 204.392, 210.392, 225.876 and
  202.781 ms on trees with no keyframe row in them. CI missed it on this branch too, at 200.475 ms
  on `51005e9` — half a millisecond over, and on the head before it, `34a700a`, the same lane
  **passed**; the ten other lanes were green on both, and the row's suite passed in each run. Nothing here reaches a container query: `906` is a budget on the clock, and this file
  names it because a landing session should not have to work out which it is. Nothing this row writes reaches a container query: the suite before
  it and the suite after it passed, and the row's own reads are in the style lane, which is green.
  CI's `Build & unit tests` is the lane that decides it.
- `make diff-vars` **2,981** graded answers / 0 disagreements / ledger 0 lines; `make diff-style-api`
  **4,403** / 0 / 74 excluded / ledger 0; `make diff-declarations` **6,017** / 0 / 108 excluded /
  ledger 0; `make diff-computed` **2,646** / 0 / 36 excluded / ledger 0; `make diff-rules` **7,706** /
  0 / 0 excluded / ledger 0; `make diff-selectors` 794 pairs, 0 disagreeing about which rule won. All
  six measured after the last source change. **No corpus case and no ledger line was written**: the
  corpora already held the references' answers for these shapes, which is the check that this row
  follows an agreement instead of inventing one.
- `python3 tools/computed/1752-bad-url-token-probe.py` is unchanged at **2 of 346** with its 23 splits
  — the same two numbers from main's binary — and
  `python3 tools/computed/1752-bad-url-token-wide-doors-probe.py` at **12 of 350** with its 57,
  both measured on this head: the row mends eight of that instrument's keyframe doors' twenty reads and
  opens nothing anywhere else. The wide instrument was run a second time against main's `2ad04f9` built
  in a separate tree, which is where "20 → 12, and the eight are `:keyframe` doors" comes from rather
  than from #1752's own note about its head.
- The sanitizer lane for this suite alone, as AGENTS.md ("What done means") lets a sandbox ask it.
  `make -j1 asan-build` finished here — 145 objects under `-fsanitize=address,undefined`,
  `build-asan/litebird`, rc 0 — but `make -j1 asan-suite` did not: the one translation unit that is
  the 1,143 files of `tests/suites/` was still compiling after 46 minutes and was terminated (the
  Makefile's own warning at `SUITES_BINARY_WANTS` says that compiler once held 2.8 GB of 3.9). So the
  suite was compiled and run the way Phase 1752 had to: `tests/test_suite.cpp`'s prelude with
  `suite_files.inc` reduced to this row's file alone, `asan-suite`'s exact flags
  (`-O1 -g -fno-var-tracking -fsanitize=address,undefined -fno-omit-frame-pointer`, then
  `TEST_OPT='-O0 -g0'`), 54 seconds, linked against the finished `build-asan/` objects (144, `main.o`
  left out), and **`a_keyframes_frame_keeps_the_delimiters_it_was_written_with` PASSED alone in its own
  process with no sanitizer report** (`ASAN_OPTIONS=detect_leaks=0`, `tools/ci/one_suite.py`). What
  that does not cover is the other suites' lines under sanitizers, which is CI's `Sanitizers: unit
  suites` — skipped on a pull request and run on the lot, and the lane that took #1656 out of main.
- `python3 tools/ci/check_docs.py`, `check_numbers.py`, `check_rows.py`, `check_suites.py` and
  `check_pr.py claim 1793` and `make check-srcs` (145 sources built, 0 problems) on this head: the claim is free — no earlier open pull request holds the
  numbers, and the seven that also change `src/js/DomStyleBindings.cpp` (#1559, #1754, #1760, #1779,
  #1784, #1789, #1790) hold other tasks, none of them this one.

## The trial page

`tools/computed/1793-keyframe-frame-delimiters-page.py` writes the same 22 shapes at the same 18
doors — it imports `VALUES` and `DOORS` from the instrument, so the page cannot drift from the
measurement — as one page whose lines are `kf<shape>: <shape>: <door> => value`, and `--cases ': '`
makes each shape one case. The first version of it passed the trial while saying nothing: the door
bodies went into the page as JSON strings, so `safe(...)` threw on every one of the 396 reads and both
voices printed the same exception. A trial that is green because both sides failed is the worst kind
of green, and the fix is to write the doors as the JS source they are.

On this head against main's `2ad04f9`, Chromium 158.0.8127.0 the voice: **396 lines, differ from the
browser main 139, with it 20; mended 119, LOST 0**, and of the 22 cases main agrees with the browser
on 6 and this head on **16, LOST 0**. The twenty lines left are the write doors of the
EOF family named below, and not one is a sheet's reading of a frame. The two pages already in the tree were run again and lost nothing:
`tests/computed/1555-var-token` 296 lines, main 5, with it 5, mended 0, LOST 0; `tests/computed/1752-bad-url-token`
346 lines, main 5, with it 5, mended 0, LOST 0.

## What this row did not close

Seventy-five graded reads have the two references disagreeing with each other, before this row and
after it, the same seventy-five by door and by shape. Forty-four are the `@keyframes` rule's own
`cssText` — Chromium indents each frame and writes `@keyframes k { \n  0% { … }`, jsdom writes
`@keyframes k {\n0% { … }` — and this engine follows Chromium. The rest are #997's EOF recovery seen
from a write door: `setProperty('--x', 'var(--y')` reads back `var(--y)` in jsdom and `var(--y` in
Chromium, and this engine stores nothing at all, so its answer is neither of theirs. That is the family
#1752's finding counted as five reads of an attribute and this one counts as twenty-six of a frame's,
a rule's and an attribute's; the `CSS.supports()` family of those same twenty is **#1784**'s. The
sheet's own reading of a frame (`get`, `len`, `text`, `frames`, `next`, `media`, `after`) is closed:
every one of those doors is now an agreement, at all 22 shapes.
