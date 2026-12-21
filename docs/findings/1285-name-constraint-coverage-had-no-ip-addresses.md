# Finding 1285 — Name-constraint coverage had no IP addresses

- **Phase:** [1285 — HTTPS name constraints cover IP addresses](../phases/1285-https-name-constraints-cover-ip-addresses.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-11

## Root cause

The HTTPS certificate harness held trust, path building, validity, identity,
revocation and certificate purpose to fixtures. Phase 1271 added name
constraints, but all three of its constraint cases used DNS SANs: a DNS name
outside a permitted subtree, one inside an excluded subtree, and a positive
DNS control. That never exercised the distinct `iPAddress` form of
NameConstraints, whose subtree is encoded as a network address and mask and is
matched against an IP-address SAN. The count and pass rate therefore gave no
evidence about how an IP subtree behaves, even though IP identity checks were
already covered on the HTTPS side.

This was a coverage gap, not an observed implementation defect. Litebird's
OpenSSL verification already handles the IP constraints below; the harness
simply had no certificate that could expose a regression in that check.

## The fix

`tools/security/verify_https.py` adds six intermediate/leaf fixtures for the
IPv4 and IPv6 `iPAddress` forms. For IPv4, a `127.0.0.1` IP SAN inside the
permitted `127.0.0.0/255.255.255.0` subnet is the accepted control. The same
IP SAN outside `192.0.2.0/255.255.255.0` is refused with X.509 code 47,
`permitted subtree violation`; inside excluded `127.0.0.0/255.0.0.0` it is
refused with code 48, `excluded subtree violation`. IPv6 repeats the three
checks with `::1`: permitted by an exact `/128`, outside permitted
`2001:db8::/64` (code 47), and inside excluded `::1/128` (code 48). Each
client connects to an IP literal, so the check does not depend on DNS
matching. Every rejection is required to happen before the TLS server
receives an HTTP request.

`confirm_verify_names` reads the two error names live from `openssl verify`,
and the main differential holds each verdict to Python's `ssl` for the same
certificate bytes. No engine code changed: all six new cases already agree
between the engine and the oracle. The result is the missing regression
coverage, not a claim of an engine behavior change.

## Bite proof

Before this phase, `make security-https` reported 54 cases, none with an
`iPAddress` name constraint. It now reports **60 HTTPS cases; 0 failures**.
The IPv4 and IPv6 permitted-subnet controls load; the outside-permitted and
inside-excluded cases fail with the intended codes 47 and 48 in both Python
`ssl` and Litebird, with no HTTP request sent for any refusal.
