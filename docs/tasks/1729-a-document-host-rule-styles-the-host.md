# A `:host` rule in the document's own stylesheet styles the host element

A `:host` rule is meant for a shadow tree's own stylesheet: it styles the host
of that tree (CSS Scoping 1 §3). A `:host` written in the document's stylesheet
matches nothing in Chromium 158. Here the layout cascade matches it on every
element that has a shadow root, so the host is painted with the colour of a rule
the browser never applies, and its `::before` is generated from one. This is one
defect of the three that row 118 holds.

Measured on 3 December 2026 with a document `<style>:host{color:rgb(9,9,9)}</style>`
and `<p id=o1>host one</p>` with an open shadow root holding a `<slot>`:

| the answer | Chromium 158 | the engine on `main` at `02d7671` |
| :--- | :--- | :--- |
| the host's painted text colour | `rgb(0, 0, 0)` | `#090909` |
| `getComputedStyle(host).color` | `rgb(0, 0, 0)` | `rgb(0, 0, 0)` |
| the document's `:host::before` | not generated | painted |

The paint and the computed style disagreed in the engine. The computed style was
right; the layout cascade was the one that was wrong. The shadow tree's own `:host`
rules were right in both orders (measured the same day: `rgb(2, 2, 2)` in both).

## What is open

- The layout cascade's light-DOM candidate loop matched a `:host` selector from a
  document stylesheet. It must not: a selector with a top-level `:host` pseudo-class
  in a document sheet matches nothing. The same skip applies to the pseudo-element
  path (`cascade_pseudo_element`), for the same reason.
- `:not(:host)` and `:is(:host)` are still tested as Chromium tests them: `div:not(:host)`
  still matches a plain `div`.
- Not part of this task: a shadow tree's own `:host::before`. Chromium generates it
  (`content` `"S"`); the engine does not, because the host has no shadow-scope ancestor
  and the pseudo-element path never reaches the tree's sheets for it. A separate row.
- Not part of this task: `getComputedStyle` of the host reading the shadow tree's own
  rules (the rest of row 118), and the `:host()` specificity, which measures right now.

## Files

`src/css/StyleResolver.cpp` (the light-DOM candidate loop of `resolve_style`, and the
`take` of `cascade_pseudo_element`), `tests/suites/1729-a-document-host-rule-styles-the-host.cpp`, `tests/suites/799-generated-content-rules-take-the-specificity-of-their-arguments.cpp`
(part 7, whose rows expected the defect),
`docs/phases/1729-a-document-host-rule-styles-the-host.md`,
`docs/findings/1729-a-document-host-rule-styles-the-host.md`.

## Described in

CSS Scoping 1 §3 (`:host` matches a shadow tree's stylesheet); CSS Shadow 1 §3.1;
`docs/tasks/799-a-shadow-trees-host-rules-do-not-reach-the-host-elements-own-style.md`,
the file of row 118.

## Note

The computed-style path (`compute_block` in `src/js/DomStyleBindings.cpp`) already
answers the browser's colour here, so only the layout cascade changes. Verify the paint
with `--dump-paint`, not with `getComputedStyle`, which would pass without the fix.
