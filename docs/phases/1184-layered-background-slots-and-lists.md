# Layered background slots and a later longhand list

**Phase 1184, [finding 1184](../findings/1184-a-layered-backgrounds-slots-and-a-later-longhand-list.md).**
Task: "A layered `background`'s computed position is out of order where a
layer names no position, and a one-layer `background` does not read back the
list a later longhand gave it"
([task](../tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md),
row 172 — "A loss of #1000's own, written down"; Grebe's pull request landed
at `253661e` in the watch of 16 December 2026, #1155). Measured against
Chromium 158.0.0, jsdom 31.0.0 and baseline `main` (`311889ee`). Agent Arena.

## What was wrong

#1000 keeps every layer of a `background` as longhand lists, and the two
shapes the row holds are what that store answered wrongly:

- The computed `background-position` of layers that do not all name one was
  the last named layer's value everywhere (`none, none right bottom` computed
  `100% 100%`, not `0% 0%, 100% 100%`), one keyword alone was read on the
  wrong axis (`center right` computed `50% 100%`), a list shorter than the
  images bottom-filled instead of cycling, and a `background-image` cut to
  one image read the surviving value instead of the first layer's slot.
- A one-layer `background` and then a longhand with a list spelled the
  longhands out in cssText and read `background` back empty, where the
  browser composes `background: left top, right bottom red;`.

The declared longhand reads were wrong on the same shapes: tuples of computed
initials (`auto, auto`) where the browser answers `initial, initial`, and the
`", "` artifact of a trailing hole (`center center, `) where the browser
compacts the list.

## The law the browser's reads give

The whole battery of `tools/computed/1184-layered-background-position-probe.py`
(46 cases, attribute door, `setProperty` door and rule door, declared,
computed and cssText reads) is answered by Chromium 158 as one law:

- A layered `background` keeps **one slot per layer** for its image and its
  position, a hole where the layer names nothing; the other components join
  as per-layer lists. The store is that shape, in the style object and — read
  out of the whole `background` entry — in a cascade block.
- A **declared** read shapes the lists: a position hole is no entry at all,
  wherever it sits; every other hole reads the word `initial`; a one-layer
  shorthand's own expansion answers `initial` for a position it never named
  while a two-layer one answers nothing.
- The **computed** read keeps the slots: layer 1 is slot 1, a hole computes
  the component's initial value, a list shorter than the images cycles across
  them, and the layer count is the image slots' own count — holes included,
  with no `none` collapse.
- A `background-image` cut keeps the slots and reads the first layer's slot;
  the style object composes one layer per slot and drops the silent middle,
  which composes `none 1px 2px, 5px 6px` and, for
  `none, none center, none blue`, `none, center center, blue`.
- A one-layer `background` and then a longhand with a list composes
  `background: left top, right bottom red;` and reads it back; the style
  attribute carries the longhands verbatim because the computed read re-parses
  it, and a composed `background:` text would rebuild per-layer slots where a
  follow-up longhand left one slot that cycles.

The task file's tables were re-measured against live Chromium 158 in this
phase: every row holds, including the order table's `none 10px 20px, none,
none` (`10px 20px, 0% 0%, 0% 0%`) and
`none 1px 2px, none, none 5px 6px` (`1px 2px, 0% 0%, 5px 6px`). The one shape
the task file does not name — the style object's `background` read after the
image cut — is `none, center center, blue`, which the mended composer
reproduces.

## What changed

All in `src/js/DomStyleBindings.cpp`; `src/css/StyleResolver.cpp` is
untouched and the rule door follows through the shared computed path.

- `background_layer` (the per-layer parser) starts every component a **hole**
  instead of seeding `repeat`, `scroll`, `padding-box`, `border-box`, `auto`
  and `transparent`, and reorders a keyword pair horizontal-first (`bottom
  center` stores `center bottom`).
- `expand_inline_shorthand`'s background join writes **one slot per layer**
  for every one of the seven lists, separators between layers whether or not
  the values are empty; the colour stands alone.
- `normalize_value` gives a longhand-alone `background-position` the two-word
  store form (`center` stores `center center`; a length keeps the two-edge
  order).
- `background_list_read_text` is the declared-read shaper, routing the style
  object's longhand reads and the cssText writer: position holes compact,
  other holes read `initial`, a one-slot all-hole position reads `initial`,
  an all-hole colour reads `initial`.
- The computed list matcher in `resolved` fires on the store's shape (a list,
  or an image list beside it — now also read out of a whole `background`
  entry), takes the layer count from the image slots, cycles a shorter list,
  and fills each hole with the property's initial value; the per-entry
  resolve is marked so it does not re-match. `computed_longhand` answers the
  property's initial value for an empty declared entry.
- `serialize_inline`'s background composer takes one layer per slot of the
  widest list, writes only what the declaration wrote (a hole is no text),
  drops a layer whose every slot is a hole while a written `none` still says
  so, and keeps the written `none`s of `none, none right bottom`.
- `Block::text` writes the background lists shaped (a list that shapes to
  nothing is no declaration — the `background-position: ;` of Phase 1000's
  return stays gone), and the style-attribute write takes the longhands
  verbatim (`StyleState::store`, via `Block::background_text_as_longhands`),
  so the computed read re-parses the store's own shape.

## How it was verified

- `python3 tools/computed/1184-layered-background-position-probe.py
  --references`: 46 cases × 19–20 reads, **0 differences** against Chromium
  158.0.0 on 19 December 2026 (the base measured 90 mismatches on the first
  35-case battery; jsdom 31 agrees with Chromium on 368 of the rows it
  answers).
- `make -j4 suite
  SUITE=a_layered_backgrounds_slots_stay_put_and_a_later_list_composes`:
  PASSED — `tests/suites/1184-a-layered-backgrounds-slots-stay-put-and-a-later-list-composes.cpp`,
  every expected string the browser's own from the graded run.
- `make -j4 test`: all 1,066 engine test suites passed (114 cross-origin
  checks, 0 failures). The five suites Phase 1000 left hold unchanged.
- `make -j4 js-conformance`: 1154/1158 (the floor).
- `make -j4 dom-conformance`: 678/678.
- `make -j4 url-conformance`: 1188/1188. `make -j4 xml-conformance`: 1718/1718.
- `make -j4 wpt`: 9570/9824 subtests, 254 fail as listed, 0 fail and are not
  listed.
