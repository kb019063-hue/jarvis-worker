# Finding 574 — Date end-of-day discarded the fraction before validation

**Severity:** incorrect handling of recognized date-time strings.

`Date.parse('2024-02-29T24:00:00.0001Z')` returned midnight on March 1;
the parser truncated the fractional second to zero milliseconds before
checking whether the end-of-day representation had zero subordinate
components. Separately, it rejected `24:01` by returning `false`, which let
the permissive legacy parser try the string again.

The parser now remembers whether any fractional digit is nonzero and returns
a recognized NaN for an otherwise recognized hour-24 date-time with a nonzero
minute, second or fraction. It preserves ordinary-hour millisecond truncation
and valid all-zero end-of-day forms. More-than-three-digit fractions are an
existing implementation extension, not ECMAScript's specified format.

`python3 tools/conformance/verify_date_end_of_day.py` compares independent
arithmetic and Node: **1,188/1,728** checks before, **1,728/1,728** after.
The standalone suite also tests local-time controls. Pinned test262 Date is
**598/610 unchanged**, with no gains or losses. Other invalid ISO components
and fallback cases are outside this finding.
