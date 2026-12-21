# Finding 1324 — Name constraints skipped the subject DN and the critical form

- **Phase:** [1324 — HTTPS name constraints cover the subject DN and a critical extension](../phases/1324-https-name-constraints-cover-the-subject-dn.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-21

## Root cause

The HTTPS certificate harness held name constraints to fixtures for every
SAN form it built — DNS (Phase 1271), iPAddress with its mask representation
(Phase 1285), RFC822 and URI (Phase 1301) — but a `dirName` subtree, which
constrains the subject DN itself rather than any SAN, had no fixture, and no
fixture marked its `nameConstraints` critical. The builder could not have
expressed either: a leaf's subject was fixed at `CN=<fixture>`, the extension
line was always written non-critical, and `openssl ca`'s policy copied only
the CN out of a CSR, signing a would-be `/O=…/CN=…` subject down to CN alone.
A change that stopped checking DN constraints, or mishandled a critical
`nameConstraints`, could therefore leave the 66-case run green.

This was a measurement gap, not an observed implementation defect. OpenSSL
already admits and refuses the DN and critical fixtures below correctly, and
Litebird agrees with Python's `ssl` for the same certificate bytes. No engine
change was needed.

## The fix

`tools/security/verify_https.py` adds five local HTTPS fixtures: a permitted
`dirName` subtree admitting `/O=Example Test/CN=localhost`, the same subtree
refusing an outside DN with code 47, an excluded `dirName` subtree refusing
a blocked DN with code 48, and a critical `nameConstraints` admitting the
served DNS name and excluding it (48). Every leaf also carries a
`DNS:localhost` SAN, so the DN constraint is measured independently of the
URL host. The builder takes `subject=`, `name_constraints_critical=` and
`dir_name_section=` (the colon form `dirName:SECTION`, measured against
OpenSSL 3.0), and `ca`'s policy copies an optional `organizationName`,
listed first so the signed DN is O-first — a `dirName` subtree
prefix-matches the signed DN, and a CN-first subject matches nothing.
`confirm_verify_names` adds matching DN and critical probes, asking
`openssl verify` for the code names. For every main case, Python's `ssl`
supplies the expected decision for the same certificate bytes; Litebird must
accept and deliver the marker for the controls, or refuse with the expected
code before any HTTP request. The engine is unchanged.

## Bite proof

Before this phase, `make security-https` ran **66 cases**, none constraining
a subject DN or marking a `nameConstraints` critical. It now runs **71
cases; 0 failures**. Both controls load. The outside-DN case refuses with
code 47, and the excluded-DN and critical-excluded cases with code 48.
Python's `ssl` and Litebird agree on all five, and neither client sends HTTP
for a refused certificate.

The run also proved it can see these fixtures at all: its first form of them
was misbuilt — `ca`'s policy dropped the O, so subjects were signed down to
`CN=localhost` — and the harness reported exactly that (the control refused
with code 47; the excluded case accepted and named `FIXTURE IS WRONG`),
which is what sent the policy fix into this phase rather than a quieter
green.
