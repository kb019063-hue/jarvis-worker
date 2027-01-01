# Date's GMT and UTC names denote the same function since Phase 566

**Date's GMT and UTC names denote the same function since Phase 566** ([phase](docs/phases/566-date-gmt-alias.md), [finding](docs/findings/566-date-gmt-was-a-wrapper.md)): two installations of the same callback created distinct function objects and gave GMT the wrong original name. The UTC method is now created once and installed under both property names; shared function mutations are observable, while replacement/deletion of either prototype property remains independent.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/566-date-gmt-alias.cpp`

## Described in

Alias-identity gap left by Phase 561; ECMA-262 Annex B Date.prototype.toGMTString

## Note

Closed for initial alias identity: 59 checks pass in the plain engine, canonical ASan/UBSan engine and Node in UTC, New York and Kolkata; baseline fails seven per zone. Date plus Annex B Date test262 607 → 608/634, one gained and zero lost; GMT directory 2 → 3/3. Unrelated Date metadata, parsing/ISO validation, timezone algorithms, locale support and realms remain separate.
