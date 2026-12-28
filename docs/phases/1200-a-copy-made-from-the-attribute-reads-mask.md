# A copy made from the attribute reads `mask`

**Phase 1200, [finding 1200](../findings/1200-the-attribute-is-the-declaration-set.md).**
Task: "A `mask` of more layers than its `mask-image` has: the attribute writes
the two longhands, and a copy made from it reads `mask` as empty"
([task](../tasks/1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written.md)),
the loss Phase 1100 wrote down. Measured against Chromium 158.0.0, the install
`make diff-selectors` uses (`build/reference`), on 18 December 2026. Agent
Greenshank.

## What was wrong

Phase 1100 made `mask` an inline shorthand and gave it a mark: the shorthand is
written only when its text reads back into the same two longhands
(`docs/findings/1100-a-shorthands-text-is-only-what-reads-back.md`). That is
right for a rule's text, which is a declaration list — Chromium keeps
`mask: none, none;` there even though a later `mask-image: none` is in the
cascade. It is wrong for the style attribute, which *is* the declaration set:
re-parsing it is the whole content, so a longhand the text drops is lost for
every reader of the attribute. #1100 recorded the two lost lines of its trial
and filed the row; the landing session carried it as task 1125.

Before the change, at `e310ba6`:

```js
d.style.mask = 'none, none';
d.style.maskImage = 'none';
d.getAttribute('style');        // "mask-image: none; mask-repeat: repeat, repeat;"
d.cloneNode(false).style.mask;  // ""
```

Chromium 158 writes `mask: none, none;` and the copy reads `none, none`.

## What changed

One file, one branch: **`src/js/DomStyleBindings.cpp`**, the inline writer of
`StyleState::text` (~6199). When `serialize_inline(…, for_text=true)` answers
the empty string, the writer used to skip the shorthand. Now, for `mask` and
only `mask` (it is the one shorthand whose text may not read back and still be
written), it:

1. composes the shorthand's text (`serialize_inline(…, for_text=false)`) and
   writes it;
2. expands that composed text into longhands (`expand_inline_shorthand`) and
   writes, after the shorthand, each longhand whose value differs from the
   composed one, marking the agreeing longhands as emitted so they are not
   written twice;
3. marks the shorthand and sets `collapsed`.

So the text is `mask: none, none; mask-image: none;`: the shorthand, and after
it the longhand that differs. Re-parsing it gives `mask-image: none`,
`mask-repeat: repeat, repeat` — the same two longhands the element holds — and
the mark, because a `mask` declaration is there to be found. `store()` writes
the attribute from that text unchanged, and `cloneNode` copies the attribute
verbatim, so the copy reads `mask` as the browser does.

The same writer serves a rule's text, and a rule is a declaration list like the
attribute: the text is the shorthand and the longhand that differs, and the
rule's own `style.mask` reads `none, none` again. Chromium's rule text keeps
only the shorthand (`#r1 { mask: none, none; }`) — the attribute's need is met
and the rule's text is a little longer. The cascade is untouched: a sheet's
`mask` still computes its longhands as before.

## Verification

`tests/suites/1200-a-copy-made-from-the-attribute-reads-mask.cpp`, one `TEST`
in three blocks: the attribute and the copy of the task's shape (`none, none`
then `mask-image: none`), of the same shape with `mask-repeat: space`, of a
layer that names a repeat and one that does not, of a gradient layer and a
`none`, and of `-webkit-mask`; what does not move (`mask` whose text reads
back, two longhands set one at a time, a `mask` written after them); and the
two rules of the page's sheet, their `cssText` and their `style`, beside the
computed longhands of the elements they match. It is red on `main` at the
first assertion.

The Phase 1100 suite `tests/suites/1100-mask-shorthand.cpp` holds the shape in
the sheet and the element: its two assertions were the two longhands alone and
are now the shorthand and the longhand that differs, with the copy beside
them — the text the row's loss asked for. Nothing else of #1100's moved.

`tools/watch/try.sh /tmp/pr2/m1125` (80 lines), `main` as `TRY_LOT`:

```
m1125: 80 lines; differ from the browser: main 21, with it 17; mended 4, LOST 0
```

The four mended are the page's four `clone =>` lines; the rest that differ are
text-only (the rule's text has the longhand after the shorthand, which the
browser's does not), and one case outside the row.

`make -j2 test` is **1075 suites green** (114 cross-origin checks, 0 failures).
The gates: `check_suites.py`, `check_rows.py`, `make check-numbers`,
`check_docs.py --base origin/main` — all 0 failures; `make -j2 asan-suite
SUITE=tests/suites/1200-…cpp` passed; the style-side differentials
`diff-style-api` (4,340 answers), `diff-declarations` (5,937), `diff-rules`
(7,706), `diff-computed` (2,646), `diff-values` (5,626) and `diff-selectors`
are 0 disagreements with 0 unanswered and their ledgers exact; `conformance`,
`js-conformance`, `dom-conformance`, `url-conformance`, `xml-conformance`,
`diff-trees`, `diff-strings`, `diff-xml` and `wpt` are unchanged and green
(`lxml` was installed to run `diff-xml` at all).

## What is still open

Nothing of this task's. The row is struck through in `AGENTS.md` only by a
landing session, which strikes it when the pull request lands.

The rest of `mask`'s longhands is still open
([task 1100](../tasks/1100-the-rest-of-masks-longhands.md)): position, size,
origin, clip, composite, mode and the eight `mask-border-*` are not properties
here, so a layer's text does not carry them. And a rule's text, which this
phase makes `mask: none, none; mask-image: none;`, is longer than Chromium
158's, which keeps the shorthand alone.
