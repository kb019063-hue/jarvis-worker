# `all` resets nothing

~~**`all` resets nothing** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.~~ **Done in
Phase 1338**
([phase](../phases/1338-all-resets-through-a-var-as-through-a-keyword.md),
[finding](../findings/1338-an-all-that-carried-a-var-was-no-declaration.md)):
Phase 817's landing report began the mending and Phase 893 taught the cascade the keyword expansion,
in the cascade and in the read-back both, so the twenty keyword answers of the differential agree;
what the row still held was the value that carries a `var()` — the handler read a CSS-wide keyword
out of the text and dropped anything else, so `all: var(--kw)` was no declaration at all. The
declaration is valid at parse time now, the erasure happens where it was written in source order,
and the value each property takes is answered at the read, where the whole cascade is in place: a
substituted keyword answers as the keyword, a substituted value the property's grammar takes the
property has, and one it refuses — or a `var()` that cannot be substituted at all — is invalid at
computed-value time, which is `unset` (CSS Variables 1 §3.1). Fifteen answers pinned, every one
measured on Chromium 158.0.0 first; six probe pages, thirty-one computed answers, all agreeing.

CSS Cascade 5 §2: `all` sets every property it covers — everything but `direction` and
`unicode-bidi` — to the value the keyword names. In this engine it sets nothing that survives a
cascade: an element with `<style>#e { margin-top: 5px; color: #123456; display: flex }</style>` and
`style="all: initial"` still reads `margin-top: 5px`, `color: rgb(18, 52, 86)` and `display: flex`,
where both references read `0px`, `rgb(0, 0, 0)` and `inline`. `all: unset` and `all: inherit` are
the same: 20 answers of Phase 806's differential.

**Still open, other rows' own:** an inline `all: revert-layer` rolls to the user-agent layer here
where Chromium rolls to the author sheet's own declarations — row 73's disagreement about
`revert-layer` and the layers, unchanged; and the cascade that paints
(`src/css/StyleResolver.cpp`, whose Phase 893 keyword law stands) still answers a var-carried
`all` as if it were not there — the painted side of the same pages, and nothing of Phase 1338
touched it.

## Files

`src/css/StyleResolver.cpp` (the cascade), `src/js/DomStyleBindings.cpp`

## Described in

CSS Cascade 5 §2,
`docs/findings/806-what-three-implementations-answer.md` (cause 3)

## Note

The three keywords reach different rooms of the cascade — `inherit` and `unset` read the
parent, `initial` does not — so the expansion has to keep the keyword, and a fix that computes one
value for all three passes one of the nine answers.
