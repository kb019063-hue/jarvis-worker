# Private elements were installed on closed objects

**Adding a private field, method, or accessor to a non-extensible
object succeeded.** `JsValue::define_private` and
`define_private_accessor` (the single choke point behind every
instance element install) checked only for a duplicate name. A base
class that `Object.preventExtensions(this)` in its constructor left
its subclass's `#field`, `#method`, and private accessor perfectly
installable; a field initializer that sealed `this` branded it
afterwards; a static initializer that sealed the class kept its
statics. Two graded test262 files measure exactly this —
`language/statements/class/elements/private-class-field-on-nonextensible-objects.js`
and
`language/statements/class/subclass/private-class-field-on-nonextensible-return-override.js`
— quoting PrivateFieldAdd step 2, "If O.[[Extensible]] is false,
throw", and both failed with "no exception thrown" (graded set at
the pinned commit `2e58f87d8350` stood at 15,669 of 15,686, 17
failures).

Phase 651 measured the reference browsers doing the same silent
install, documented the deviation, and deferred the pin ("ahead of
the reference browser … not this phase's to change"); suites 651
and 1512 pinned Node's answers. Node v22.22.3 still installs today
and fails the same two files.

Fixed in Phase 1679 by adding the extensible check to both define
functions — after the duplicate-name check, and only for a fresh
declaration, so a private accessor's second half (a reinstall) is
never re-checked — reversing Phase 651's measurement the way Phase
1660 reversed Phase 1077's. Suites 651 and 1512 flip their
closed-object expectations; suite 1679 pins the new answers. The
graded set now stands at 15,671 of 15,686 (finding 1679).
[phase](../phases/1679-private-elements-refuse-non-extensible-objects.md),
[finding](../findings/1679-a-measured-deviation-is-a-debt-the-pin-names.md).

## Files

- `src/js/JsValue.cpp`
- `tests/suites/1679-private-elements-refuse-non-extensible-objects.cpp`
- `tests/suites/651-class-fields-on-closed-objects.cpp`
- `tests/suites/1512-public-class-fields-are-defined.cpp`
