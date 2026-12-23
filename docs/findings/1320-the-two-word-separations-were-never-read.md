# Finding 1320: the two word separations were computed, inherited and never read

`letter-spacing` and `word-spacing` were properties of this engine in every
sense but the one that matters: `src/css/CssParser.cpp` lists them,
`src/css/StyleResolver.cpp` inherits them, `src/js/DomStyleBindings.cpp` gives
both a `ValueKind::Length` rule with `normal` as its keyword, and so
`getComputedStyle` answered `"normal"`, `"10px"`, `"-2px"`, `"10%"` and
`"50%"` exactly as Chromium 158 does — and three differential lanes
(`diff-computed`, `diff-style-api`, `diff-declarations`) agreed about every one
of them. `ComputedStyle` had no field for either, and no code in `src/layout/`
or `src/render/` asked for one.

So a page could say `letter-spacing: 10px` and get text that was neither
spaced nor measured: `abc` was 35.947265625px wide with the declaration and
35.947265625px wide without it, where Chromium 158 lays it out at
65.953125px. `word-spacing: 20px` on `a b c` was 48.662109375px both ways;
Chromium 88.671875px.

**The shape of the defect is the interesting part.** Every instrument this
project owns asks the *declaration*: the computed-style lanes read back what a
property was declared as, the declaration lane reads back the longhands, and
the style-API lane reads the object model. A property that computes correctly
and reaches nothing is invisible to all three — the same class of gap finding
1218 named for a cascade layer, and the reason a phase like this one needs an
oracle that measures a *page* rather than an answer about a value. Chromium 158
through `tools/watch/chrome.sh`, reading `getBoundingClientRect().width`, is
that oracle here.

The rule it read (CSS Text 3 §3.1, as a browser actually applies it): the
letter spacing goes after **every** typographic character unit, the last one
included — `abc` at 10px is 30px wider — and a space takes the word spacing on
top of it, so `a b c` at `letter-spacing: 3px; word-spacing: 20px` is
5 × 3 + 2 × 20 = 55px wider. A percentage is a share of the element's own font
size, resolved at computed-value time, while the answered value stays the share
as written. Canvas 2D's `ctx.letterSpacing` keeps its own, different rule —
the spacing *between* characters — and the phase that fixed the CSS path left
it alone.

The engine now carries both in `ComputedStyle`, applies them in one function
shared by `measure_text` and `draw_text`, and passes them at every measurement
site, intrinsic sizes included: an inline-block whose line was spaced but whose
box was not is what a negative spacing looked like while only half the call
sites were converted.
