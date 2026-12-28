# Finding 817 — `all` was parsed, reflected, and applied to nothing

**Severity:** correctness, silent, and wide. `all` covers every property but
`direction` and `unicode-bidi`, so a page that used it — the usual reason is
resetting an embedded widget's inherited styles — got *none* of it. Twenty of
Phase 806's 193 computed-style ledger lines were this one cause.

**Found by:** Phase 806's computed-style differential
(`docs/findings/806-what-three-implementations-answer.md`, cause 3), which
built the page that reads each declaration back three ways and recorded that
this engine alone disagreed with jsdom 31 and Chromium 158 on all of them.

## Why it survived

- **The declaration was valid and it round-tripped.** `parse_declaration`
  accepted it, `is_css_property("all")` was true, and `element.style` listed
  it. Nothing errored and nothing looked missing, because the one thing that
  would show it — a *property* reading back differently — was never compared
  against a second implementation until the differential existed.
- **It is the one property that is not a shorthand and not a longhand.** Every
  other multi-property declaration in this engine travels through the
  shorthand tables, which fan one declaration out into the longhands *they*
  name. `all` fans out into every longhand there is, including properties no
  shorthand names, so there was no existing seam to put it in and no table
  that would have reminded anyone.
- **Two cascades.** The engine resolves style twice over: `StyleResolver`
  produces `ComputedStyle` and places boxes, and `getComputedStyle` builds its
  own block of declarations and resolves property names against that. A fix in
  either one alone leaves the two disagreeing about the same element, and the
  read-back one is the one no layout test can see.

## Lesson

**"Semantically handled" is not "handled".** `all` was in the known-property
list, the parser's keyword table, and the inline style's serialization, so
every check that asks "is this property supported?" answered yes. None of them
asked whether applying it changed anything. The differential that reads values
back is the only instrument that can tell those two apart.

And when a property is applied at cascade time, the order is the whole
specification: `all` wipes what came before it and loses to what follows. That
cannot be recovered by comparing entries afterwards — it has to be applied
where the declarations are still in the order they were written.

## The same fault one level down

Applying the keyword property by property is not enough when the
*implementation* splits a property's resolution into a phase of its own.
`color`, `color-scheme` and `font-size` are settled before `resolve_style`'s
source-order loop, and the loop skips them; an `all` inside the loop therefore
reset them with nothing to put back a declaration written after it. Both
resolvers answered the winners and only one of them drew them, which is the
row's own shape — two implementations disagreeing about one element — a level
down. Anything else that resets a property from inside that loop has the same
fault: the `font` shorthand did, for `font-size`, and had it on `main`.

And `revert` is not `initial`. It rolls back to an earlier *origin*, and the
only earlier origin here is the user-agent sheet, which is where a `div` gets
`display: block` from. Answering it with the initial value is invisible in a
table of lengths and destroys every block in a `all: revert` subtree.
