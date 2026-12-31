# XML serialization writes `xmlns=""` when it means something, since Phase 360

**XML serialization writes `xmlns=""` when it means something, since Phase 360** ([`docs/phases/360-xmlns-empty-is-a-declaration.md`](../phases/360-xmlns-empty-is-a-declaration.md), finding 360): `XmlDom.cpp`'s `write_element` suppressed an element's own default namespace declaration whenever the element was already in the default in force -- the standard's redundant-`xmlns` rule, right for every value except the empty one. `xmlns=""` is how an element *leaves* a namespace, so `<root xmlns="" xmlns:foo="urn:bar"/>` serialized as `<root xmlns:foo="urn:bar"/>`, a prefix bound with no statement of why. The declaration is now kept when the default in force is non-empty **and the declaration itself is the empty one**, or when the element declares a prefix of its own; it is still dropped when it says nothing.

**Two bugs were found by the fuzzer, not by the WPT number, and both are recorded because the first one passed the entire suite:** (1) the condition read the *element's* namespace instead of the *declaration's*, so a non-empty `xmlns="urn:a"` on an element in no namespace stopped being suppressed and the element read back as a member of `urn:a` -- `make diff-xml` reported **19 of 400 trees no longer round-tripping, against 0 on `main`**, while `make wpt` and `make test` were green; (2) the first repair dereferenced a null `local_default` and segfaulted the fuzzer (`exit status -11`), which the fuzzer printed as "0 trees" rather than as a crash. `tools/fuzz/xml_roundtrip.py`'s own docstring is the rule: `xmlns:p=""` is left out **on purpose** because "no text can carry it".

**The neighbouring assertion is a trap, and the reverted attempt is recorded:** making the *parser* accept `xmlns:p=""` as a prefix unbinding (legal in Namespaces in XML **1.1**) breaks the W3C corpus, whose `eduni/namespaces/1.0/023.xml` is that exact document commented "Illegal use of 1.1-style prefix unbinding in 1.0 document"; this engine reads **1.0**, where it is an error, and the suite now asserts the **refusal**. Oracle: `tests/suites/360-xmlns-empty-is-a-declaration.cpp` (six cases, both directions; **reverting the fix fails it**). WPT 9569 -> **9570/9824, 0 unlisted** (`serializer-redundant-xmlns` off `tests/wpt/expected-failures.txt`), `WPT_FLOOR` 9569 -> 9570, **`make diff-xml` 400/400 round-trip**, `make xml-conformance` **1718/1718 unchanged**, 421/421 suites.

**Still open:** `serializer-standard-moved` (2) -- the vendored test is behind the 2026-09-01 standard change (an attribute keeps its prefix when possible); the engine already writes the new-standard output and the monolithic suite pins it, the vendored file is byte-identical to upstream HEAD (2026-11-28) with no update merged upstream (web-platform-tests/wpt#64508 open; it covers one of the two subtests, not the ancestor one), so the lines stay in `tests/wpt/expected-failures.txt` until upstream lands the fix and the copy is re-vendored per `tests/wpt/README.md` — there is no attribute-prefix *selection* defect. `serializer-another-tree` (1) and `serializer-not-well-formed` (3) expect output that is not well-formed XML -- the standard's filed-and-open faults (issues 45 and 44), plus two `xml-serialization.xhtml` `PUBLIC`-literal quote cases -- which this engine refuses on purpose

## Files

`src/xml/XmlDom.cpp` (`write_element`, `ignore_default_declaration`), `tests/wpt/expected-failures.txt`, `Makefile` (`WPT_FLOOR`), `docs/metrics.json`

## Described in

`docs/phases/360-xmlns-empty-is-a-declaration.md`, `docs/findings/360-an-empty-namespace-was-tidied-away.md`

## Note

A serializer's scoreboard is the round trip, not the assertion count: this change raised WPT and broke the invariant in the same commit. Run `make diff-xml` on any serializer change before believing a number went up

Phase 1615 fixed the relative links in this file (pull request #1615).
