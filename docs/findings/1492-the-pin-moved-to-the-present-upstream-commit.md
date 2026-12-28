# What the copy of 27 December asks that the copy of 14 November did not

Fifteen subtests fail on the newer files that had no row before, and six rows named
subtests the newer file no longer contains. Each is listed in
`tests/wpt/expected-failures.txt` with the word below, measured on this sandbox:
`main` at `1d004a81a` merged with this branch, built with `make -j2` on two cores; the
re-vendored run is 19,612 / 20,800 subtests in 507 files, 1,188 listed and 0 not listed,
and `origin/main` alone on the same binary gives 19,030 / 20,137 with 1,107 listed.

## The eight `flex-invalid.html` cases: two defects, not one

Upstream ported the CSS parsing tests into WPT and asked, of the `flex` shorthand,
that eight values set nothing. Litebird accepted all eight, in two distinguishable
ways.

**`flex-negative-number-accepted`** — a negative `<number>` is not allowed for
`flex-grow` or `flex-shrink`, and the parser takes it:

| Value | The test expects | Litebird serialized |
| :--- | :--- | :--- |
| `-2` | `""` | `-2 1 0%` |
| `1 -1` | `""` | `1 -1 0%` |
| `-1 5` | `""` | `-1 5 0%` |
| `-1 -1` | `""` | `-1 -1 0%` |
| `1 -2 3px` | `""` | `1 -2 3px` |

**`flex-component-after-length-accepted`** — in the `flex` shorthand a `<length>` or
`auto` ends the component list, so a number after it makes the value invalid. The
parser instead reorders what it read:

| Value | The test expects | Litebird serialized |
| :--- | :--- | :--- |
| `1 3px 2` | `""` | `1 2 3px` |
| `1 auto 1` | `""` | `1 1 auto` |
| `0 0px 0` | `""` | `0 0 0px` |

The second word is the more interesting of the two: `1 2 3px` for input `1 3px 2`
means the parser collected `3px` and then `2` and emitted them in canonical order
rather than rejecting the sequence. Order was checked, grammar was not. Both defects
are in the `flex` shorthand's parsing, which is why they arrived together.

## The six grid rows: renamed, not fixed

`grid-content-sized-columns-resolution.html`'s subtest names contain the expected
computed value, so the 7 December change — *"Allow content-alignment values that keep
the tracks at the start"* — reworded six of them. Six rows became stale (`listed and
not run (no such subtest)`), and the six new names fail. They keep the word the file
already used, `grid-resolved-tracks`: the engine reports the specified track function
where the test asks for the resolved size.

| Element | The test now expects | Litebird |
| :--- | :--- | :--- |
| `gridMinContentAndMaxContentFixed` | `60px 30px` | `min-content minmax(max-content, 30px)` |
| `gridMaxContentFixedAndAuto` | `15px 75px` | `minmax(max-content, 15px) auto` |
| `gridFixedMinContentAndMaxContentUnsorted` | `30px 50px` | `minmax(10px, min-content) max-content` |
| `gridFixedMinContentAndMaxContentUnsortedConstrained` | `30px 50px` | `minmax(10px, min-content) max-content` |
| `gridAutoMaxContentUnsorted` | `40px 50px` | `auto max-content` |
| `gridAutoMaxContentUnsortedConstrained` | `40px 50px` | `auto max-content` |

That is the same bucket the 177 rows already named, 183 rows with these six added
(`grid-resolved-tracks` is the suite's largest word) and no new kind of failure: `getComputedStyle` answers with the specified track list because
the resolved sizes are not kept, which is what the 177 rows already said.

## The one `normalize()` case that survived its support file

`Node-normalize.html` was rewritten on 12 December to test normalize()'s *observable*
effects through mutation records. It names `<script src="mutationobservers.js">`, a
file this directory had never needed; vendored, two of its three new subtests pass.
The one that does not is listed `normalize-descendants-after-siblings`:

> normalize() merges text inside an element before merging its following text siblings

The test builds an element whose own children include a text node followed by more text
nodes, calls `normalize()`, and expects the **descendants to be merged first** — the
algorithm's depth-first step — before the siblings at this level are joined. Litebird's
`normalize()` merges the sibling run at the current level and then recurses, so the
records show the outer merge happening before the inner one, and the expected text node
`ab` reads differently. This is an ordering defect in one function, not a gap in a
feature: `Node-normalize.html`'s other two cases, which do not depend on the order,
pass.

## What the run did *not* find

No vendored file vanished, so nothing was pruned for absence. No listed subtest began
passing — the re-vendor's fifteen additions are all genuine failures, not a list that
had drifted. And `Document-importNode.html`, which gained the *accept DocumentType
nodes* cases, `Document-createProcessingInstruction.js` with its XML `Name` and `Char`
production cases, `encode-utf8.any.js` with the one-code-unit `TextEncoderStream`
rules and `general.any.js` with the `SafeResolve` change all pass at their new sizes:
four of the ten moved files asked for nothing the engine could not already do.
