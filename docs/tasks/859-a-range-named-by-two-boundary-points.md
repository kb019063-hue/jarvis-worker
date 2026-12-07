# A Range, named by two boundary points, by three implementations

**A Range's boundary points** since Phase 859 ([phase](docs/phases/859-a-range-named-by-two-boundary-points.md), [finding](docs/findings/859-which-node-a-range-s-boundary-may-be-in.md)): the four earlier differentials in this family ask CSSOM objects — a declaration's computed value (806), the `CSSStyleDeclaration` a script writes (814), a `style` attribute's text (847), a stylesheet's rule list (853). `Range` is the DOM object model no oracle here had asked: two boundary points on a tree and every operation defined on them — the setters and their normalisation, `collapsed`, `commonAncestorContainer`, `cloneContents`, `extractContents`, `deleteContents`, `insertNode`, `surroundContents` and its partial-containment refusal, the four `compareBoundaryPoints` modes, `comparePoint`, `isPointInRange`, `intersectsNode`, `createContextualFragment`, `cloneRange`, and the four errors a range throws.

A probe of 29 questions found the two references dying after the first question that throws, so the corpus opens with a `safe(function () { … })` per question: a throw is an answer (`!IndexSizeError`), never a dead case. After that change the references disagreed on **nothing** in 5,402 answers, and the first run found this engine differing on 763 of them — one cause asked six ways, an `Attr` refused as a boundary container.

## Files

`tools/computed/ranges.py`, `tools/computed/diff_ranges.py`, `tests/computed/ranges-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §5.2 (the `Range` interface), §5.2.2 (set the start or end), §5.2.6 (comparisons), §5.2.7 (`surroundContents`), `docs/phases/859-a-range-named-by-two-boundary-points.md`

## Note

`make diff-ranges` is the lane against its ledger; `python3 tools/computed/diff_ranges.py --verbose` prints every recorded answer with the tree and the question that produced it. The corpus is 200 cases at seed 1, and the ledger may only fall.
