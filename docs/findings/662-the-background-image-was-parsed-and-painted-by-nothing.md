# Finding 662 — The background image was parsed and painted by nothing

**Severity:** every `background-image: url(...)` on the web was white. The
parser accepted the declaration — `has_background_image` set, the gradient
field cleared, gradients unaffected — and the background paint site asked
only `if (s.background_gradient)`, so the accepted value reached the pixels
through no path at all. A silently-swallowed declaration is worse than an
unparsed one: the page's author asked for paint, the engine recorded that it
had a background image, and `getComputedStyle` reported the URL — three
answers saying yes where the canvas said white.

**Found by reading row 45's open item against the paint site.** The row said
"non-gradient `background-image` (`url()`, `background-size`/`position`/
`repeat`)" and the code said: `url(` matched a branch that set two booleans
and kept no URL; `background-size`, `background-position` and
`background-repeat` matched no branch at all. The gap decomposed into the
same three pieces the GIF-animation phase (653) taught the shape of — the
data must reach a slot that survives relayout, the paint must ask for it, and
the result must be measurable to the byte.

**Where the bytes live is the whole design.** The first instinct — a field on
`LayoutBox` — is the mistake Phase 653 already paid for: boxes are rebuilt on
every relayout, so a box-carried image is re-decoded per rebuild, and the
400-byte `LayoutBox` guard refuses the member anyway (it refused 16 bytes for
Phase 653's animation; a `shared_ptr` is 16 more). The image is the
*element's*, in `Rare`, loaded once per URL through the document's image
cache — the same cache `<img>` shares — so two elements of one background
hold one decode and a rebuild re-finds it. The data-URI branch originally
skipped the cache ("its own bytes"); the sharing suite caught that
contradiction the day it was written — two divs of one URI, `!=` pointers —
and the data URI became its own immutable cache key, which is what it is.

**The shorthand was already lying.** `background: #fff url(x) no-repeat`
painted the image and tiled it: the shorthand expander extracted color and
image into the longhands and *dropped* the repeat keyword on the floor, so
the one token that said "don't tile" was silently discarded — the same
silence the url() declaration itself suffered, one layer down. The expander
now emits what it recognizes instead of swallowing it. What caught the shape
of the bug was a probe: `background: url(...) #00f` painted a tiled image and
no color, because the expander had *already* split the value — a token loop
written at the property-dispatch layer was dead code reached by nothing, and
the instrumentation proved it (`[bg-shorthand]` never printed once).

**A pixel assertion must follow the painter's own arithmetic.** The suite's
`cover` case was first written with the wrong nearest-source mapping (green
at x=3 where the mapping puts the source's right column at x=4), and the
gradient regression was first written against a two-stop ramp whose stops
interpolate over the px centres — no exactly-pure row exists to assert. The
solid-gradient form the gradient suite uses is the honest one. Both failures
were the suite's, not the engine's, and both were fixed by writing the
assertion from the documented arithmetic instead of from the wish.

Verified with the red check (paint emission stashed: first pixel assertion
fails) and **689/689** engine suites, **1,153/1,158** js-conformance,
**678/678** dom-conformance, **9,570/9,824** WPT, **15,408/15,686** test262 —
none moved.
