# A legacy `GMT` offset takes more digits than the browser does

**The legacy date parser reads an unbounded run of digits for a `GMT`/`UTC`/`UT`
numeric offset**, so input the browser refuses becomes a date here. Measured
against Node v22.22.3, with `Wednesday, 09 August 1995 00:00:00` in front:

| offset | Node v22.22.3 | the engine |
| --- | --- | --- |
| `GMT+0100` | `807922800000` | the same |
| `GMT+9999` | `807564060000` | the same |
| `GMT+999` | `807888060000` | the same |
| `GMT+12345` | `NaN` | `807480900000` |
| `UTC+01000` | `NaN` | `807890400000` |
| `GMT+999999` | `NaN` | `807564060000` |
| `GMT+01:00:00` | `NaN` | `807566400000` |

V8's shape is `+HH`, `+H`, `+HHMM` or `+HH:MM` — up to four digits, at most one
colon — and anything longer is a parse failure for the whole string. The
engine's `parse_legacy` accumulates digits without a bound
(`src/js/BuiltinsDate.cpp`, the `'+'`/`'-'` branch after a `GMT`/`UTC`/`UT`
token) and then takes `value / 100` and `value % 100` as hours and minutes, so
a six-digit run is hours in the thousands.

Phase 584 bounded the minute, second and offset *accumulators* against integer
overflow, and this defect is next door to that one rather than in it: the
accumulator no longer overflows, and the value it holds is still more digits
than the grammar allows.

**Still open:** all of it — the bound is not written. One case is subtler than
the table: `GMT+0100:00` is a date in both (`807566400000`), so a rule of "at
most four digits" is not yet the rule V8 implements, and the fix has to be
measured case by case.

## Files

`src/js/BuiltinsDate.cpp` (`parse_legacy`'s numeric-offset branch)

## Described in

Phase 584's bound (`docs/tasks/legacy-date-time-fields-are-bounded-since-phase-584.md`),
which is about overflow and not about the grammar.

## Note

Found by Phase 1225 while asking the neighbouring rows their own questions: the
seven rows it struck answer what Node answers, and this one does not.
