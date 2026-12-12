# The block size no reader had

**Finding 951.** A container query that asked about the block axis was answered
`unknown` by both of this engine's readers, whatever the container was. Phase 876
had made that the deliberate answer — a condition with a feature the engine
cannot evaluate selects no query container, which CSS Conditional 5 §5.4 requires
— but it was not the right answer for a `size` container, where the block axis is
precisely what a `size` container is for.

```css
/* a 500px-tall, size-typed container holds this element */
@container (min-height: 100px) { #a { color: rgb(1,2,3) } }
/* before: nothing applies. After: rgb(1, 2, 3).          */
```

**Three separate reasons, and fixing one is not enough.** The eligibility test in
both readers admitted `InlineSize || Size` containers and then refused the feature
anyway. The resolver had no block size at all: `fast_width_px` existed for the
inline axis, nothing for the block one, and `query_container_inline_size` carried
one float. And the condition helpers already took a `block_known`/`block_size`
pair — they were written by Phase 876 — but no caller ever passed anything but
their defaults, so the parameter was dead in both readers.

**An indefinite axis is not zero.** The tempting fix is to read a missing
`height` as `0`, and it is wrong in a way tests catch only if they look: a `size`
container that declares a width and no height has no definite block size, and
§6.1 makes a feature against it unknown rather than false. The suite here asks
`min-height: 1px` on exactly such a container, so a fix that substituted zero
would fail it.

**A nearer container of the wrong axis must not block the search.** An
`inline-size` container between the element and the `size` container that has the
block size is not a valid query container for a block feature, so the search goes
past it. Every other reader in this area had assumed the nearest container of the
name decides, full stop; the axis now decides which containers are candidates
before proximity is consulted.

**Measured.** The task file's repro reads `rgb(0, 0, 0)` before and
`rgb(1, 2, 3)` after, through `getComputedStyle`; an `inline-size` container of the
same size still declines the block axis. The reftest ledger was measured both
ways rather than presumed: **357 agree, 145 disagree of 502 pairs** on the tree
the work was done on, identical on the build before and after the change, and
**359 / 143** once Phase 942's two pairs landed, with the ledger matching exactly
in both runs. That matters because a change to which container answers a rule can
repaint any page that holds one. Suite 951 fails 12 of 22
cases on the old build and passes all 22 after; `make -j2 test` 901/901.

**The rule it leaves.** *A feature's axis decides which containers may answer it,
before proximity does — and a size that nothing declares is unknown, not zero.*
