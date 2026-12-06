# A value the property's grammar does not take is stored

**A value the property's grammar does not take is stored** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this was one of the four causes it found behind the 69 answers both references refuse. Phase 837
closed its 41 answers across 15 operations; the other three causes remain in their own task files.

CSSOM §6.6.1: a declaration whose value does not parse for its property is not added
to the declaration block. This engine stores three of them. `setProperty('width', 'content')`
leaves `width: content;` (`content` is `flex-basis`'s keyword, not `width`'s);
`setProperty('flex', 'display')` leaves `flex: 1 1 display;`; and
`setProperty('text-decoration-line', 'underline dotted red')` — a shorthand's whole value given
to one of its longhands — is stored whole. Both references refuse all three: the value reads `''`
and `length` is 0. Phase 814's differential found 41 answers of this shape, which is 15
operations counted three ways (the value, the `cssText` and the count).

**Done in Phase 837** ([phase](../phases/837-a-value-the-property-grammar-does-not-take-is-refused.md),
[finding](../findings/837-an-invalid-value-was-stored-under-the-wrong-css-property.md)): width and
height have their intrinsic-size keywords, offsets and margins accept only `auto` or a
length-percentage, `content` is limited to `flex-basis`, and `text-decoration-line` checks its
line-keyword grammar.
A `flex` shorthand candidate is validated as `flex-basis` before expansion. The focused suite and
Phase 814 differential close the 41-answer cause; the other three Phase 814 causes remain in their
own task files.

## Files

`src/js/DomStyleBindings.cpp` (`normalize_value()`, `property_rules()`, flex shorthand
expansion), `tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp`,
`tests/computed/style-ledger.txt`

## Described in

CSSOM §6.6.1, CSS Values 4 §3 (the grammar), CSS Flexible Box 1 §7.1 (`content` is
`flex-basis`'s), `docs/findings/814-what-a-style-declaration-does.md` (cause 1)

## Note

`make diff-style-api` is the pinned regression gate: it now reports 28 disagreements instead of
69, with this task's 41 width, flex-shorthand and text-decoration-line answers resolved. The
focused suite checks refusal and preservation of valid declarations.
