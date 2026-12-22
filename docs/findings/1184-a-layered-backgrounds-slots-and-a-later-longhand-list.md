# Finding 1184 — A layered background's slots were cycled, and a later longhand list was refused

**Status: fixed.** A layered `background`'s store now keeps one slot per layer
for its image and its position, the declared reads shape those lists the way
Chromium 158's do, the computed read aligns every list to the image slots
(layer 1 is slot 1, holes compute initial, short lists cycle), a cut keeps the
slots, and a one-layer `background` followed by a longhand list composes
`background: left top, right bottom red;` in cssText and reads it back
(CSS Backgrounds 3 §2.10.1, §2.10.3; CSSOM).

**Severity:** Every layered `background` whose layers did not all name a
position computed that position on the wrong layer or the wrong axis
(`none, none right bottom` computed `100% 100%`; `center right` computed
`50% 100%`), cut shapes answered the cut value instead of the first layer's
slot, and the declared longhands answered tuples of computed initials
(`auto, auto`, `repeat, repeat`, `transparent`) with a trailing-`, ` artifact
where the browser answers `initial, initial` and a compact list. A one-layer
`background` followed by `background-position: left top, right bottom` —
the browser's `background: left top, right bottom red;` — spelled six
longhands out and read `background` back empty.

**Found by:** Row 172
([task](../tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md)),
"A loss of #1000's own, written down": Grebe's pull request landed at
`253661e` in the watch of 16 December 2026 (#1155) and the loss was written
down rather than held. Measured in this phase with
`tools/computed/1184-layered-background-position-probe.py` against Chromium
158.0.0 and jsdom 31.0.0.

**What changed:** `background_layer` stores holes instead of seeded defaults
and reorders keyword pairs horizontal-first; `expand_inline_shorthand` joins
one slot per layer for all seven lists; `normalize_value` gives a
longhand-alone position the two-word store form; `background_list_read_text`
is the declared-read shaper behind the style object's reads and the cssText
writer (position holes compact, other holes read `initial`, a one-layer
shorthand's unnamed position reads `initial`); the computed matcher fires on
the store's shape, takes the layer count from the image slots (read out of a
whole `background` entry in a cascade block too), cycles short lists and
fills holes with initial values; the composer writes one layer per slot of
the widest list, dropping silent layers; the style attribute carries the
longhands verbatim so the computed read re-parses the store's own shape. The
phase write-up is
[`docs/phases/1184-layered-background-slots-and-lists.md`](../phases/1184-layered-background-slots-and-lists.md).

**Measured:** The probe's 46-case battery — attribute, `setProperty` and rule
doors, declared, computed and cssText reads — is 0 differences against
Chromium 158.0.0 (the base measured 90 mismatches on the first 35-case
battery; jsdom 31 agrees with Chromium on 368 of the rows it answers). All
1,066 engine test suites pass (Phase 1000's five background suites unchanged
among them), the JS floor holds at 1154/1158, DOM 678/678, URL 1188/1188, XML
1718/1718, WPT 9570/9824 with 0 unlisted failures.
