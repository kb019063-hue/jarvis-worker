# Finding 1487: the low-level door asked for nothing

Phase: [1487](../phases/1487-font-feature-settings-asks-the-font-for-its-caps.md).

## The finding

The same six OpenType features are named twice in CSS Fonts 4 — once as the
values of `font-variant-caps` (§6.2) and once as tags of
`font-feature-settings` (§6.5), the declaration a page writes when it wants one
feature and no others. This engine had a complete implementation behind one of
the two doors and a parser behind the other that dropped the request without a
word, and nothing in the tree said so: the function was called
`parse_font_feature_ligatures`, it had a table of four ligature tags, and a page
that wrote `"smcp" 1` got a declaration that parsed, sat in the computed style
as the string the author wrote, and changed nothing. The property had been
graded twice — Phase 1349 against HarfBuzz, Phase 1395 against Chromium — and
this lane had never been asked a question, so it was never caught.

That shape is worth naming: the defect was not a missing capability, it was a
capability with two names in the standard and one implementation, and the half
that existed made the other half look done. `font-feature-settings`' ligature
tags have worked since Phase 97, so the property was not a stub; only four of
its tags were.

## What it is not

- It is not a claim about the other tags `font-feature-settings` can carry.
  `kern`, `lnum`, `onum`, `zero`, `hist`, `fwid`, `hwid` and the rest are still
  tags this engine parses and does not implement — the declaration is not
  dropped, which is what the `"kern" 1` row in the phase's suite checks, and it
  changes nothing.
- It is not a claim that the low-level declaration writes the property.
  `getComputedStyle` still answers the word the author wrote for each, and
  `font-variant-caps` is not rewritten by a tag: the composition happens where
  the shaper is asked (`caps_flags()`), which is the one place both doors meet.
- It is not a claim about Chromium's every ordering. Two orderings are graded
  because both are visible in a width — a disabled tag beating the property, and
  the last of two declarations of the same tag winning — and both agree with
  Chromium 158 on the fixture. What a browser does with a tag that is a
  shorthand-expansion artefact is not asked here.
- It is not a claim about Canvas. §6.5 is a stylesheet property; there is no
  `fontFeatureSettings` attribute on `CanvasRenderingContext2D` to write it on.

## The number that made it visible

Phase 1349's fixture, 20px, `abf`: `font-feature-settings: "smcp" 1` measured
60px, which is Ahem's three one-em squares with nothing substituted, and
Chromium measured 36px — the three `smcp` glyphs at 600 units each. The 24px
between the two is the difference between a declaration that is obeyed and a
declaration that is parsed, and it took one line of a page to see it, which is
why the check that would have caught it should have been written the day the
property was.
