# A value the property's grammar does not take is stored

**A value the property's grammar does not take is stored** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse. Nothing is
fixed yet.

CSSOM §6.6.1: a declaration whose value does not parse for its property is not added
to the declaration block. This engine stores three of them. `setProperty('width', 'content')`
leaves `width: content;` (`content` is `flex-basis`'s keyword, not `width`'s);
`setProperty('flex', 'display')` leaves `flex: 1 1 display;`; and
`setProperty('text-decoration-line', 'underline dotted red')` — a shorthand's whole value given
to one of its longhands — is stored whole. Both references refuse all three: the value reads `''`
and `length` is 0. Phase 814's differential found 41 answers of this shape, which is 15
operations counted three ways (the value, the `cssText` and the count).

**Still open:** The refusal, in `normalize_value()` (`src/js/DomStyleBindings.cpp:1102`), where a value is
checked against the table `property_rules()` builds: an identifier it does not recognise is
currently stored as written. The three faces want one decision — refuse what the property's
grammar does not take — and then a check that the *shorthands* expand through the same refusal, so
`flex: 1 1 display` fails for the same reason `width: content` does.

## Files

`src/js/DomStyleBindings.cpp` (`normalize_value()`, `property_rules()`, the shorthand
expansion tables), a suite of the phase's number

## Described in

CSSOM §6.6.1, CSS Values 4 §3 (the grammar), CSS Flexible Box 1 §7.1 (`content` is
`flex-basis`'s), `docs/findings/814-what-a-style-declaration-does.md` (cause 1)

## Note

`python3 tools/computed/diff_style_api.py --count 200 --verbose | grep width` shows the
`width` face; the ledger lines name the case and the operation, so a fix can be measured by how
many of them go stale at once.
