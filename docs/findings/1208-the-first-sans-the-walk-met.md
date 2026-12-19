# 1208. `sans-serif` was whichever `sans` family the directory walk met first

Font discovery in `src/render/FontRenderer.cpp`, mended by
[phase 1208](../phases/1208-the-faces-a-host-holds-are-in-one-order.md).

## What was wrong

The walk that finds a host's `.ttf` faces returns the moment it holds as many
paths as its limit, and sorts them under that early return. A host with fewer
faces than the limit gets a sorted list; a host with more gets the first
`limit` paths in `readdir` order — a different set on every machine, even
between two machines with the same font packages.

`sans-serif` is not fontconfig here: it is the first family registered whose
name contains `sans` and not `mono`. So the walk's order decided the generic's
meaning. A CI runner that reached `liberation/` before `dejavu/` laid a 16px
line out at 20px where the suite that pins DejaVu Sans's metrics expects 19, and
the landing session read that as a failing pull request when the pull request
was right and the host was not (board #219, 18 December, 20:07:33Z).

The same walk also walked nested roots, so a face under
`/usr/share/fonts/truetype/` arrived twice — once for the inner root and once
for `/usr/share/fonts`. The old early return usually stopped before the second
copy, but not always; on this machine the fallback list held eight entries for
four faces, half the `kMaxFallbackFaces` budget spent on duplicates.

## What it means

**A directory listing is not an order.** `readdir` promises no order, and two
machines with the same files can hand them over differently. Anything that
draws a conclusion from "the first one" — a generic family, a default, a
representative sample — has to fix the order first, and fix it *before* it cuts
the list down, because the cut decides the set.

**A limit and a sort have to be written in the order they are meant.** The
function's own comment said "in a stable order"; the code said `return out;`
above the `std::sort`. The comment was the specification and the code was the
bug, which is the cheapest kind to find and the easiest to miss.

**A judgement is not a defect until it has a way to be made twice.** Choosing
DejaVu Sans for `sans-serif` because it is the first `sans` family in a stable
order is a defensible heuristic for a renderer with no fontconfig. Choosing it
because of a directory listing is a coin flip, and that coin has already cost
the landing session a lot's whole run.

## What was measured, and how

`make test` → **all 1087 suites pass** (1086 before this phase's, plus the
cross-origin suite's 114 checks); the new suite pins the sort-before-cut
semantics, the duplicate collapse, and the live fallback list;
`check_docs.py`, `check_numbers.py`, `check_suites.py` all clean. No engine
layout or rendering code changed.

**Honest limit of the evidence:** this machine holds eight faces under one root
overlap, so the flake itself cannot be reproduced here — the demonstration is
the order the function now returns for a list handed over backwards, and the
de-duplication of a list this machine can show. The runners that had the
problem hold the fonts the argument is about.
