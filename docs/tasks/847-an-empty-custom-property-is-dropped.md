# An empty custom property is dropped

**An empty custom property is dropped** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

`style="--x: "` is `--x: ;` — a custom property whose value is the empty token sequence — to
both references, and nothing here. CSS Variables 1 §2 allows any token sequence as a custom
property's value, including none; the only thing it must not contain is a bad string or a bad URL.
Twenty answers of Phase 847's differential, and the same declaration written through `setProperty`
would ask the same question of Phase 814's lane.

**Still open:** The custom-property branch of the declaration parser: an empty value is a value, and it has
to survive to the serialisation as `--x: ;` with the space. Whether `el.style.getPropertyValue('--x')`
then reads `''` (an empty value) or something else is the second half, and the references agree on
it, so the lane can measure it once the first half is fixed.

## Files

`src/css/CssParser.cpp` (custom property values), `src/js/DomStyleBindings.cpp`

## Described in

CSS Variables 1 §2 (custom properties), CSSOM §6.2 (serialisation),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 7)

## Note

`--x:7px;--y:8px` (no spaces) and `--X: 7px` (an upper-case name, which is a different
property) both agree today and must keep agreeing.
