# Finding 561: Date display methods used ISO years or unpadded negative years

## What was wrong

`toUTCString` and `toGMTString` called the ISO year formatter, so negative
year -1 was written `-000001` and year 10000 was written `+010000`.
`toDateString` and `toString` instead used ordinary number text outside
0–9999, making year -1 just `-1`.

ECMA-262 DateString and Date.prototype.toUTCString require the absolute
year padded to at least four digits, preceded by a minus only when
negative. Thus the display spellings are `-0001` and `10000`. ISO's
`-000001` and `+010000` remain correct for `toISOString`.

## What changed

A dedicated display-year formatter now serves the UTC display and local
date-part paths in `src/js/BuiltinsDate.cpp`. The existing ISO formatter
and `toISOString` are unchanged. No parser, calendar, timezone or receiver
semantics are changed.

## Verification

See [Phase 561](../phases/561-date-display-years.md) for executable commands
and the pinned standard/test262 references. The standalone suite contains
236 checks, all passing in the fixed plain engine, canonical ASan/UBSan
engine and Node v22.22.3 in UTC, America/New_York and Asia/Kolkata. On the saved base engine the same
probe fails 57, 59 and 55 checks respectively. Date test262 improves from
595 to 598 of 610, gaining the three negative-year display tests and losing
none. Plain engine suites pass 595/595 and cross-origin checks 114/114.
Sanitizer and fuzz completion evidence is recorded in the phase write-up.

## What is still open

This finding is closed for display-year spelling only. Legacy display
string parsing, other ISO validation, timezone algorithms, locale
support, realms and Date method metadata/alias identity remain separate.
A focused Date score does not claim full Date or ECMAScript conformance.
