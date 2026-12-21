# Finding 1301 — Name constraints skipped RFC822 and URI SANs

- **Phase:** [1301 — HTTPS name constraints cover RFC822 and URI SANs](../phases/1301-https-name-constraints-cover-rfc822-and-uri.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-11

## Root cause

The HTTPS certificate harness already held DNS name constraints to positive
and negative fixtures, and Phase 1285 added the distinct mask-based
`iPAddress` form. It still had no leaf `rfc822Name` or
`uniformResourceIdentifier` SAN under a constrained intermediate. A change
that stopped checking either of those GeneralName forms could therefore leave
the 60-case run green.

This was a measurement gap, not an observed implementation defect. OpenSSL
already rejects the invalid RFC822 and URI fixtures below, and Litebird agrees
with Python's `ssl` for the same certificate bytes. No engine change was
needed.

## The fix

`tools/security/verify_https.py` adds six local HTTPS fixtures: for each of
RFC822 and URI names, a permitted-subtree control, an outside-permitted case,
and an excluded-subtree case. The permitted `.example.test` constraint
admits `ops@api.example.test` and a URI hosted at `api.example.test`; the
outside names fail with X.509 code 47 (`permitted subtree violation`). The
exact `blocked.test` exclusions reject the corresponding mailbox and URI
with code 48 (`excluded subtree violation`). Every leaf also carries a
`DNS:localhost` SAN for the HTTPS identity check, so the name constraint is
measured independently of the URL host.

`confirm_verify_names` adds matching RFC822 and URI probes, asking
`openssl verify` for the code names rather than guessing them. For every main
case, Python's `ssl` supplies the expected decision for the same certificate
bytes; Litebird must accept and deliver the marker for controls, or refuse
with the expected code before any HTTP request. The engine is unchanged.

## Bite proof

Before this phase, `make security-https` ran **60 cases**, none using an
RFC822 or URI SAN with a name constraint. It now runs **66 cases; 0 failures**.
Both permitted-subtree controls load. The two names outside permitted
subtrees refuse with code 47, and the two names inside excluded subtrees
refuse with code 48. Python's `ssl` and Litebird agree on all six, and neither
client sends HTTP for a refused certificate.
