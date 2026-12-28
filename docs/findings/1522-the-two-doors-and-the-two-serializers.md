# Finding 1522 — the two doors and the two serializers

## What was asked

The row's border-image half: a `border-image` shorthand on a style attribute
read back `""` declared, computed `url("...") 30 round` (no `/ 1 / 0`), and
nothing at all from longhands alone. The premise: one composer beside
`serialize_inline`, the declared table's border-image branch, which answered
`none` for the all-defaults case and `""` for everything else.

## What the oracle found instead

**The value never reached the declared block at all.** The inline expander's
border-image branch refused everything but `none`, so the declaration was not
merely un-serializable — it was absent: `cssText` dropped it, the longhands
answered `""`, and the computed value read the raw text only because the
cascade's own door (`StyleResolver::expand_shorthand`) had no border-image
branch either and `apply_longhand` kept the shorthand's text whole under its
own name. The first cut composed from `serialize_inline` and changed nothing,
because there was nothing to compose from. Two doors needed the grammar: the
cascade's `expand_shorthand` (so the five longhands exist at all) and the
style attribute's table path (so the declaration survives the write).

**The two serializers are not one rule.** Chromium's declared read collapses
to the source alone when slice, width, outset and repeat are all default
(`url(img.png)` reads back `url("img.png")` — the matrix's c12, which the
task's own `url(img.png) 30` case already contradicted a naive
always-full rule), and opens the slash group otherwise, writing the default
width and outset once it is open (`30% / 1 / 0 stretch` — c3). The computed
value is always the full form (`url("img.png") 100% / 1 / 0 stretch` for the
same bare source — c12 computed). One function each, `border_image_declared`
and `border_image_computed`.

**The computed read answers even when the cascade is silent.** A plain
element, and `border-image: initial` (the keyword stays whole, the cascade
has no longhands), must still compute `none` — Chromium's answer for both.
The computed branch reads the five longhands and takes each one's initial
where the cascade names nothing, then composes. `border-image: inherit` with
a parent value composes `none` here where Chromium takes the parent's — the
one piece the phase leaves, recorded in its Still open.

## What the oracle excluded

The url() difference is the harness's, not the engine's: at a `file://` page
Chromium keeps a computed `url()` relative and the engine resolves it, so the
comparison pins the computed `url()` answers at the page's own address
(`TestPage` sets `https://example.test/dir/index.html`), where both resolve
against the document's base (Phase 963), and pins the declared answers —
which both keep as written — for the `url()` cases. A measurement trap from
the last two phases, held onto this time: the first probe page mixed floats
and longhand-only cases until the floats' overhang reached into the later
cases' boxes in both engines; every page this phase measured isolates its
cases.

The parser's own traps, found by the engine disagreeing with itself mid-work
and fixed before anything was pinned: a dimension with a unit (`5px`) is not
a bare number (`30`) nor a percentage (`30%`), and all three are slice and
width values; the repeat words after a one-slash width group (`url(x) 30 /
5px round`) belong to the tail, and the tail after a second slash starts
past that slash; width and outset have defaults (`1` and `0`) to fill even
when the value never spoke of them.
