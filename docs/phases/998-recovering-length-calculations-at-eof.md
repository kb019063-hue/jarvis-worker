# Recovering length calculations at EOF

**Phase 998** fixes the `width: calc(1px` disagreement recorded in Phase 973.
CSS Syntax 3's [consume a function](https://www.w3.org/TR/css-syntax-3/#consume-a-function)
and [consume a simple block](https://www.w3.org/TR/css-syntax-3/#consume-a-simple-block)
return their contents on EOF as well as on the matching close token. Declaration
validity is still checked afterward: `calc(1px +` is invalid, not `calc(1px)`.
The old task's claim that this recovery departs from the standard was wrong.

This implementation deliberately covers only `calc()` values on width, height,
their min/max longhands, and the four margin longhands. It recovers nested
parentheses at EOF only when the existing typed parser and folded serializer
can validate a length-percentage and serialize it. Other properties, unclosed
`min()` or `var()`, escapes, strings, internal comments, and calculations the
folded serializer cannot handle remain outside this slice. This is not a
complete CSS tokenizer. In particular, closed malformed functions already
accepted by the existing fallback are not repaired here.

To avoid accepting new invalid values, source text for an open calc is retained
before decoding escapes or discarding comments: `calc(1px + \\28 2px` does
not acquire a real parenthesis and `calc(1/**/px` does not acquire a dimension.
An `!important` still inside a function at EOF is not declaration priority.
Comments at the end of input are consumed at EOF, without joining tokens.
A colon inside a comment before the declaration separator is skipped when
locating the source value; otherwise it could bypass these token safeguards.

## Measurement

`tools/computed/calc_eof_probe.py` tests 26 separate inputs, including both
`setProperty` and `cssText`, in jsdom 31, Chromium 158, and Litebird. The
references agree except for unclosed `var()`; unsupported number-valued
`opacity`, `min()`, and `var()` and the pre-existing extra-closing-parenthesis
acceptance remain differences. Recovered width cases and the malformed-input
controls match both references. The suite
`tests/suites/998-unclosed-calc-at-eof.cpp` additionally covers the property
setter, priority, existing-value preservation, and margin.

`make diff-values` passes on the combined tree: 200 cases, 5,626 graded answers
and zero disagreements. Main had 200 lines after Phase 996 fixed the 402
`border-radius` disagreements; this phase removes all 200 remaining
`unclosed-value` lines. Before Phase 996, the same fix took 602 to 402. Five
added controls cover sums, nesting, an invalid write, a bang inside an unclosed
function and a comment before the declaration separator. The focused suite
passes, including the escape-handling and radius changes from main.

The combined-tree local checks passed: 947 engine suites and 114 cross-origin
checks; HTML conformance 1,973/1,973, JS 1,154/1,158, DOM 678/678, URL
1,188/1,188, XML 1,718/1,718, and WPT 9,570/9,824 with the 254 remaining
failures listed. All four 1,500-case tree differentials passed; computed,
declaration and style-API differentials matched their ledgers. Suite and
document shape checks passed. Focused `make -j2 asan-suite
SUITE=tests/suites/998-unclosed-calc-at-eof.cpp` and serial `make fuzz`
passed; the latter included 2,400 media cases. `make diff-xml` with `lxml`
had zero differences and 3,000/3,000 round trips. `make diff-values-mutation`
perturbed all 200 cases and caught every change; `make metrics` passed.

Finding: `docs/findings/998-eof-recovery-must-keep-token-boundaries.md`.
Task: `docs/tasks/973-an-unclosed-calc-is-dropped.md`.
