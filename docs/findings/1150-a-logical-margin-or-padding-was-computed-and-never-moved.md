# Finding 1150: a logical margin or padding was computed and never moved

The control page `lg` of note 7751186837 in #1130, 16 December 2026,
`main` at `e259f78a`, against Chromium 158: `padding-inline-start: 5px`
read back `padding-left: 5px` — Phase 809 had done that much — and the
text sat at `x = 0`, where the zero padding put it, instead of `x = 5`.
27 of the page's 44 lines answered nothing; on the `ls` page of the same
note a list the page took the indent off with `padding-inline-start: 0`
kept the sheet's 40px.

**The wall was the missing branch.** `apply_longhand` handled
`margin-top`, `margin-right`, `margin-bottom`, `margin-left` and the
four `padding-*` and fell through every `margin-block-start` — which
sat on the known-property list, so the declaration was kept, validated,
*and dropped*, answered only by the declaration map `getComputedStyle`
reads. Layout reads the `margin`/`padding` fields of `ComputedStyle`,
and those fields were never written. The same wall Finding 917 named
for the logical insets, one branch to the left.

**The two spellings were not one value.** `margin-top: 5px;
margin-block-start: 3px` computed `margin-top: 3px` and the reverse
order computed `5px` (Chromium 158; the probe is `ord.html`/`ord2.js` of
this phase's trial). CSS Logical 1 §4 makes the logical property and its
physical counterpart aliases of one value, and the later declaration
wins — which is what the cascade does the moment both spellings write
the same fields in order. The read path had the rule since Phase 809
(`margin_padding_partner`, whichever declaration applied last); the
write path applied neither spelling to the other.

**A CSS-wide keyword rolled the logical name back as a property of its
own.** `margin-block-start: revert` asked for `margin-block-start` in
the user-agent sheet's map — which spells `margin-top` — found nothing,
took `initial`, and wrote its 0 over the side: an `all: revert` lost a
list's margins and its indent here where both references keep them
(the trial note 7762769115 in #1150, 38 lines of its own against 175
mended). `revert`, `revert-layer` and the keyword a shorthand carries
(`margin-block: revert` over an author rule) answer for the side the
name spells, asked of the physical longhand's entry — and in the read
path too, where `kind == 3` rolled the raw name back and the inherit
walk asked ancestors for one spelling only.

**The side a logical name writes is a function of the box.**
`direction: rtl; margin-inline: 3px 7px` computes `margin-right: 3px;
margin-left: 7px`: `margin-inline-start` is the left side in
`horizontal-tb` and `direction: ltr`, the right side in `rtl`, and
neither side in a vertical mode. The write path had the table already —
`inset_physical_side`, from Finding 917's fix — for the insets alone.

**What the fix does not touch.** Three `blockquote` lines of the 27
wait on the layout sheet's own gaps: the sheet gives `blockquote` no
margin where the computed style's twin sheet gives it `1em 40px`, so
`margin-inline: 0` has no sides to beat and the box's 16px top and
bottom never stand (task 873's row "Layout has a user-agent sheet of
its own"; the engine lays a physical `margin: 16px 40px` out as the
browser does). The `h1` line `the text in it: 0 -9` waits on how an
inline span's rect is measured: the browser reports the font's box,
which overflows a 20px line by 9px at 32px, and the engine reports the
line's (seen at this pull request; the asked value — the `h1`'s top —
answers 0 here). Layout still lays every writing mode horizontal (the
row is open): the computed fields map a `vertical-rl` box's logical
margins to the right sides and its text does not turn.

Verified: `make suite SUITE=tests/suites/1150-the-layout-applies-no-logical-margin-or-padding.cpp`
→ `1 suite(s) passed`; with the mapping in `apply_longhand` mutated out
the same run fails (`status 1`); `make -j2 test` → all 1032 suites pass;
the order probe `ord.html` and the control page `lg` answer Chromium 158
line for line on every line the row asks (23 of the 27 the note lists,
the 4 above waiting on their own rows).
