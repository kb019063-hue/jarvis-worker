# `getComputedStyle` answers a pseudo-element's own style, and the matcher knows the names

The row (`docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`)
measured on 8 December 2026: `getComputedStyle(el, "::first-line")` and every
other named pseudo-element answered the element's own style, a name that is
not a pseudo-element's answered the element's own style where the references
answer an empty declaration, and the script matcher neither threw for
`p:first-line span` nor took `p::highlight(x)` for a selector. Probes of the
row's ground on the main this pull request branched from held most of its
state — Phase 1265's empty `::part(`/`::slotted(` declarations, Phase 776's
`:is(::backdrop)` shapes, `:not(::first-line)` refused — and what this phase
mends is written below.

## One set, one carry

The pseudo-element names are one set (CSS Pseudo-Elements 4, the
view-transition family, `::target-text`, `::column`, `::details-content`,
`::grammar-error`, `::spelling-error`): `Selector::Parser::parse_pseudo`
(`src/dom/Selector.cpp`) knows them all and **carries the name** — `out.
pseudo_element` on the compound — for each of them, as it did for
`::before`, `::after` and `::backdrop` alone before. The carry is what turns
five behaviours on at once:

1. A pseudo-element is the subject of its selector and nothing follows it:
   `p::first-line span` and `::first-line:hover` are no selectors (Chromium
   158 drops both rules; `::first-line:hover` is the one place jsdom keeps
   what Chromium drops, and the answer held is Chromium's). The single
   colon spells four pseudo-elements and nothing else: `:before`, `:after`,
   `:first-line`, `:first-letter` — `:marker` and `:placeholder` are empty
   declarations in both references.
2. A pseudo-element matches no element: `document.querySelectorAll("::marker")`
   answers nothing for every name the set knows, and `::foo` throws
   SyntaxError as it did.
3. `matching_specificity_for_pseudo` can find the rules that name the
   pseudo-element, which is what makes a computed cascade of its own
   possible.
4. `:is()` and `:where()` forgive a pseudo-element into nothing (Phase 776)
   for every name in the set; `:not()` and `:has()` refuse the argument.
5. `::highlight(<ident>)` names one highlight: the identifier rides in the
   carried name, `::highlight(x)` and `::highlight(y)` are two
   pseudo-elements and answer their own rules, `::highlight(1)` is no
   selector, and `::highlight` with no argument is no selector either. The
   argument is folded to lower case on both sides (the case-sensitivity of
   a highlight name is not measured; see below).

The cascade side (`src/js/DomStyleBindings.cpp`) answers for the carried
name: `compute_block` walks the sheets with
`matching_specificity_for_pseudo`, and the named pseudo-element inherits
from its originating element exactly as a generated box does — a new
`origin_inherited` flag beside `generated` and `orphan`, consumed by the
four inheritance sites (`font-size`, `font-weight`, the `currentcolor` of a
pseudo's own `color`, and the inherited walk that starts at the originating
element). `::backdrop` alone inherits from nothing, as Phase 776 left it.

## The user-agent box, and the hosts the rules belong to

Each named pseudo-element answers a user-agent box of its own, measured
beside Chromium 158: `::marker` and `::file-selector-button` are
inline-blocks, `::cue` and `::view-transition` blocks, the rest inline.
Where the two references disagree the answer held is Chromium's (`::marker`'s
display; `::cue`'s whole answer — jsdom answers an empty declaration;
`::scroll-marker` Chromium answers with an empty declaration and jsdom with
the element's own, and the empty one is held).

Three of them belong to element kinds: `::placeholder` on the
placeholder-capable controls (`input` of a text-entry type, `textarea`),
`::details-content` on a `details`, and `::file-selector-button` on an
`input[type=file]`. On a host they do not belong to, the author rules that
name them are no declarations (`#p::placeholder` styles no `<p>`) and the
pseudo answers the user-agent style: `inline`, and the element's inheritance
behind it. On the hosts they belong to the rules cascade and the box is the
applied one (`input::placeholder` is `block`, `details::details-content`
`block`, `input[type=file]::file-selector-button` inline-block).

The second argument of `getComputedStyle` (`src/js/DomWindowBindings.cpp`)
maps the names, the four legacy single-colon spellings included; a
colon-prefixed word that names nothing is an empty declaration, and a word
with no colon in front of it is no pseudo-element spelling at all —
`getComputedStyle(dialog, "backdrop")` answers the dialog's own style, as
Phase 776's suite pinned.

## Where it is checked

- `tests/suites/1763-a-pseudo-elements-computed-style-is-its-own.cpp` — the
  named set through the second argument (colour, `content`, `display`),
  the host-bound three on and off their hosts, the highlight names and
  their refusals, the legacy single-colon four and the empty declarations,
  the script matcher's throws and zero answers, and the sheet's 22 kept
  selectors of 25 — every string read beside Chromium 158.0.8127.0 through
  `tools/watch/chrome.sh` and beside jsdom 31.0.0 through the DOM corpus's
  runner, on the probe pages this phase measured.
- The whole engine suite (with this suite in it), the conformance families,
  `wpt`, `diff-trees`, `diff-xml` and `fuzz` ran green on this tree; the
  numbers are on the pull request.

## Still open

- `::backdrop` on an element that is not in the top layer: this phase's
  probe read `display: block; position: absolute` from Chromium 158.0.8127.0
  for a `<p>` and a closed dialog alike, where Phase 776's suite pins
  `inline` and `static` for the same shapes and passes. The two readings of
  the one pinned browser disagree; the ground is Phase 776's, the answer
  held here is the suite's, and nothing about `::backdrop` changed.
- A highlight name's case-sensitivity (`::highlight(X)` against a rule for
  `::highlight(x)`) is folded to lower case on both sides here and was not
  measured against the references; `::highlight(*)` is accepted by
  Chromium's matcher and held so, and the argument's fuller grammar (an
  escaped or non-ASCII name) is unmeasured.
- The escaped, commented or single-word spellings of the second argument
  (`"\\:\\:before "`, `"::before\t"`) are outside the row's measured table,
  as the row records.
