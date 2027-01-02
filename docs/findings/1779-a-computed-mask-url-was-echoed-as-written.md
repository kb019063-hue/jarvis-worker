# Finding 1779 — a computed `mask-image` url was echoed as written

**Status: fixed** (Phase 1779).

**Severity:** a script that takes a mask's address out of a computed style
gets a relative one. `getComputedStyle(el).maskImage` answered `url("m.png")`
on a page at `http://example.test/dir/`, where the same page's computed
`background-image`, `list-style-image` and `border-image-source` answered the
absolute address (the rule Phase 963 measured in Chromium 158 and jsdom 31).
The `mask` shorthand, composed from its computed longhands, carried the
relative address as well.

**Cause.** Phase 963's absolutization is a name table, `takes_url_value()` in
`src/js/DomStyleBindings.cpp`, consulted by `computed_longhand` after the
value is resolved. The table named the seven properties that phase measured
and stopped there; `mask` and `mask-image` are the same resource-reference
class and were simply never added. The `-webkit-mask-image` alias resolves to
the canonical computed read, so it echoed the relative address too.

**Fix.** The two names join the table. Nothing else changes: the rewrite is
`absolute_url_tokens()`'s, which leaves a fragment-only or empty reference as
written, resolves a `data:` address to itself, and encodes a space in the
address; the declared (specified) value keeps the author's text, as it does
for every property in the table. Phase 963's residuals were re-measured
while claiming the task: the multi-layer `background` shorthand composes
with absolute urls already (Phase 1000) and `border-image` reads back in
full (Phase 1522); suite 1779 pins one case of each as that record.

**Still open beside it:** `mask-border-source` computes to the empty string
— the mask-border properties have no computed read to absolutize yet. That
is a missing property read, recorded in
`docs/tasks/947-a-computed-url-is-not-made-absolute.md`, not fixed here.
