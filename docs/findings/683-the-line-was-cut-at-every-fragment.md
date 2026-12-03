# Finding 683 — a line's underline stopped at every fragment

Status: **resolved** for adjacent fragments and spaces. Phase 683,
`docs/phases/683-line-decoration-is-one-run.md`.

## The finding

Each fragment of a line was decorated on its own. `<span style="text-decoration:underline">AB</span><span style="text-decoration:underline">CD</span>`
painted two underlines, and the space between two words of one decorated span
was not decorated at all, so the line broke there. A dashed or wavy pattern
restarted in every fragment.

## Why nothing noticed

The Phase 611 and 663 suites measured a single fragment. A single fragment is
one rectangle whichever way the painter splits the line, so none of them could
see a second.

## The rule it breaks

CSS Text Decoration 4 §2: an underline is "drawn across all text (including
white space ...) except spacing ... at the beginning and end of a line". The
line of a decorating box is one line, not one line per fragment.

## The fix

The painter's inline loop keeps a `LineDecorationRun` (Phase 683, section 2).
Consecutive fragments whose decoration and colour agree, on the same line and
contiguous, become one rectangle from the first content to the last. Spaces
join a run only between content, so leading and trailing spacing is not
decorated. A run is cut where the decoration or colour changes, where a
fragment carries none, at an atomic inline, and at an invisible fragment.

## Follow-up

- **Block-to-inline propagation** was the other open piece of the row when
  Phase 683 landed. Phase 681 resolves propagation through in-flow descendants
  and its `none`, distinct-decoration, and boundary cases. Block-origin lines
  that reach otherwise undecorated descendants are still emitted per text
  fragment rather than folded into `LineDecorationRun`.
- **A whitespace-only text node between two inline elements of a block is
  dropped.** `LayoutTree.cpp`, in the text-node path, returns without a box when
  the text is all whitespace and its parent is not inline. A block's own
  children are such a parent, so `<p><b>Hello</b> <i>world</i></p>` lays out
  with no space: `world` starts at the end of `Hello`. `--dump-paint` shows it
  (`"Hello"` at x=8, `"world"` at x=128.312, the width of `"Hello"` exactly).
  This is outside the decoration row and is not fixed in passing. It needs its
  own task: the space is kept when it sits between inline siblings, and the
  rule for block-level siblings stays as it is.
