# Finding 1462 — a keyword constraint reads the content, not the width the box already has

## What was asked

The task row's family
(`docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`) left
the sizing keywords unimplemented: `min-content` and `max-content` did not
parse at all. The premise was that the machinery `width: fit-content` already
has — `min_content_width` and `max_content_width` — only needed the keyword
recorded and the measured-width path widened.

## What the oracle found instead

Three things the premise hid, each measured against Chromium 158.0.8127.0 on
27 December 2026.

**A definite width is read back as the size.** `min_content_width` and
`max_content_width` answer a box with a definite `width` that width (plus its
edges), not what its content needs — that is right for intrinsic sizing, and
wrong for a constraint. The first cut capped a definite width through them and
changed nothing: `width: 800px; max-width: min-content` stayed 802 wide where
Chromium answers 50.17, because the cap measured 800 and capped 800 with it.
The constraint branches measure with `min_content_width`'s `ignore_width`
flag, and `max_content_width` grew the same parameter.

**The keyword is in content-box terms whatever `box-sizing` says.** A length
constraint under `border-box` subtracts the box's own padding and border; the
keyword does not. `max-width: min-content` on an 800px block with a 1px border
is 50.17 in Chromium — the 48.17 word plus the two borders, the content capped
at the word. The same block under `border-box` with 10px of padding is 58.91:
the keyword's 28.91 word plus 30 of edges. So the keyword's clamp is the
content measure taken raw, and `box-sizing` is not consulted.

**The keyword beats the containers that assign sizes.** A grid item is
stretched over its area (`justify-self: stretch`, the default) and a flex item
takes its base size from its content's max-content width; both assignments
ignored what the item's own `width` said, so a grid item with
`width: max-content` filled 800 where Chromium keeps it 127.23 (CSS Grid 1
§6.6: a `width` beats `stretch`), and a flex item with `width: min-content`
was one line of 127.23 where Chromium takes the keyword as the flex base size
(CSS Flexbox 1 §4.1) and answers 50.17 by 59 — three lines. The stretch and
the base size both ask the style first now.

## What the oracle confirmed

A run with no opportunity at its spaces — `white-space: nowrap` and `pre` —
has a min-content width of its whole line, 125.23 for "one two three" in 16px
monospace, where the word-splitting summary answered the widest word (48.17):
the task's "nowrap/pre whitespace need work" was this face, and the wrapping
values (`pre-wrap`, `pre-line`, `break-spaces`) keep the word, as the
`white-space` table of CSS Text 3 §3 has it. A keyword `height` lays a plain
block out exactly as `auto` does (100px wide, 57px tall for six words, both
properties, both engines), so the height side only needed the parse and the
computed style's used size.

One disagreement stands, on a composed page and not on any case of the suite:
with an overflowing `width: max-content` float on the page above it, Chromium
gives a following `width: min-content; box-sizing: border-box; padding: 10px`
block 69px of height where the engine gives 58 — each engine's own answer
against its own isolated measurement of the same box (58 in both). The
overflow interaction belongs to the float's row, not to the keywords.
