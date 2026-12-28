# Finding 1478 — Validity was judged in double, and the literals were refused

**Severity:** conformance with a user-visible edge: a number control could
report `valid` where Chromium reports `stepMismatch`, `rangeUnderflow` or
`rangeOverflow`, so a form this engine submits is a form the browser
blocks — and the value it submits from was sometimes empty where
Chromium kept the literal.

Phase 1436 gave the validation sentence Chromium's words and computed the
stepped neighbours in Decimal, but recorded that the flags themselves —
381 of its 5,442 measured controls — still differed. Both causes sat in
`src/dom/FormState.cpp`'s `validity()` and `parse_number`:

1. The range and step flags were computed in `double`. At the edges the
   double has already rounded: `1e-324` against step `1e-323` is a
   quotient of 0.1 in Decimal and 0 in double, so no mismatch was raised.
2. The number grammar required fraction digits after a point, refusing
   `39.e0`, `1.e-5` and `4.E+198`, which Chromium 158 accepts (measured
   in Phase 1436). The value sanitised to empty and every flag fell
   silent, bounds written in that shape included.

Phase 1478 accepts the point-with-no-fraction grammar and judges
`number` and `range` controls in the Decimal arithmetic the sentence
already used, from the same `number_step_range` builder, so flags and
wording agree. Evidence: the new suite is red on the before-binary at
exactly the named cases and green here; `make diff-forms` still grades
4,830 answers with 0 disagreements; `make test` 1,272 suites + 114
cross-origin checks. The date/time family keeps its double path, its
values being day and millisecond counts a double holds exactly.
