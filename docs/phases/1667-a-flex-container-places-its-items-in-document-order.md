# Phase 1667 — a flex container places its items in `order`

`layout_flex` took a flex container's children in document order, so an item's `order`
was parsed and computed (Phase 1546 reads it for the baseline) and never moved the item.
CSS Flexbox 1 §5.4 places the items in `order`-modified document order, and `row-reverse`
reverses that list.

## Change

`src/layout/LayoutBox.cpp`, in `layout_flex`: the in-flow children are sorted by
`style->flex_order` with a stable sort, once, where the in-flow list is built. Items with
equal `order` keep document order. Nothing else in the algorithm changes: sizing, line
breaking, justification and the cross axis read the list as they did.

## Measurement

Chromium 158.0.8127.0 against the engine on `main` at `786f5e2`, a 300px row `display:flex`
of `div`s, `height:10px`, `16px/20px serif` body:

| the items, in order | Chromium 158 `x` | the engine on `main` | this phase |
| :--- | :--- | :--- | :--- |
| `order:2` 50px, then `order:1` 30px | 30, 0 | 0, 50 | 30, 0 |
| `order:1` 50px, `order:1` 30px, a plain 20px | 20, 70, 0 | 0, 50, 80 | 20, 70, 0 |
| `row-reverse`: `order:-1` 50px, plain 30px, `order:1` 20px | 250, 220, 200 | 250, 220, 200 | 250, 220, 200 |

The `row-reverse` case already agreed, and still does.

## Suite

`tests/suites/1667-a-flex-container-places-its-items-in-document-order.cpp`: one `TEST`,
three cases, the rows above.

## Not in this phase

- Paint and hit-testing follow the children list, which is still document order. That is
  the paint order of the same items, and is a separate question.
- `align-self: baseline` and `align-items: baseline` (placement on the item baseline).
- Items whose `order` is a `calc()`: `flex_order` is an integer parsed by `stoi`, the same
  gap as row 961 of the table.

## Verification

Run on this checkout after the change:

- `make -j2 all`, then the suite `make suite SUITE=tests/suites/1667-a-flex-container-places-its-items-in-document-order.cpp`: PASSED.
- `make -j2 test`: every suite passes (1263 `PASSED` lines, exit 0).
- `make -j2 reference-diff`: 36 pages measured, 321 boxes graded, 0 boxes disagree.
- `make -j2 reftests`: 502 pairs from 808 pages, 373 agree, 129 disagree, 0 ungraded; the ledger holds exactly those 129, nothing marked FIXED.
- `make -j2 render-conformance`: canvas toDataURL 45016/45016 checks agree; exit 0.
- `make -j2 diff-trees`: 1500 random pages in each of three modes, 0 trees differ.
- `python3 tools/ci/check_docs.py --base origin/main` and `python3 tools/ci/check_suites.py`: both exit 0.

Not run here: the AddressSanitizer suite. A cold sanitizer build has run out of memory in
this sandbox before. CI's sanitizer jobs are where it runs, after a push.
