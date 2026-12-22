# Phase 1324 — HTTPS name constraints cover the subject DN and a critical extension

- **Finding:** [1324 — Name constraints skipped the subject DN and the critical form](../findings/1324-name-constraints-skipped-the-subject-dn-and-the-critical-form.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Harness:** `tools/security/verify_https.py`
- **Pull request:** `#1324`
- **Date:** 2026-12-21

## What changed

### 1. Five fixtures exercise `dirName` constraints and a critical `nameConstraints`

The HTTPS differential already covered DNS, `iPAddress`, RFC822 and URI name
constraints (Phases 1271, 1285 and 1301), but none constrained the *subject DN*
— a `dirName` subtree is no SAN at all — and every constraint it built was
non-critical. Five fixtures now cover both, each with its verdict held to the
reason Python's `ssl` gives for the same bytes:

| case | intermediate constraint | leaf subject DN / SAN | Python `ssl` and Litebird |
| :--- | :--- | :--- | :--- |
| subject DN inside a permitted `dirName` subtree | `permitted;dirName:permitted_dn` (`O = Example Test`) | `/O=Example Test/CN=localhost`, `DNS:localhost` | accepted control |
| subject DN outside the permitted subtree | same | `/O=Outside Test/CN=localhost` | code 47, `permitted subtree violation` |
| subject DN in an excluded subtree | `excluded;dirName:excluded_dn` (`O = Blocked Test`) | `/O=Blocked Test/CN=localhost` | code 48, `excluded subtree violation` |
| critical constraint admits | `critical,permitted;DNS:localhost` | `DNS:localhost` | accepted control |
| critical constraint excludes | `critical,excluded;DNS:localhost` | `DNS:localhost` | code 48, `excluded subtree violation` |

The leaf's `DNS:localhost` SAN keeps TLS identity matching separate from the
DN being constrained. The builder gains `subject=` (the default stays
`/CN=<fixture>`, byte-identical), `name_constraints_critical=` and
`dir_name_section=` — a `[section]` appended to the same extfile, named with
the colon form `dirName:SECTION` (measured against OpenSSL 3.0: the
`dirName=SECTION` form does not parse). One shared piece moves with them:
`openssl ca`'s `policy_any` now also copies an `organizationName` from the
CSR, listed *first*, because `ca` signs the DN in policy order, drops DN
fields the policy does not name, and a `dirName` subtree prefix-matches the
signed DN — an O-first subject is the DN these constraints are written
against. Every earlier CSR is CN-only, so no existing fixture's subject
changes. `confirm_verify_names` earns codes 47 and 48 from DN and critical
probes too, read back from `openssl verify` as before.

### 2. No engine change was needed

`src/net/ResourceLoader.cpp` is unchanged. Litebird already agrees with
Python's `ssl` for the new cases; this closes the coverage gap Phase 1301's
write-up named, not an observed TLS-verification defect. Python's client and
Litebird use the same OpenSSL library, so this is not an independent TLS
implementation test.

## How it is verified

- `make security-https` → **71 HTTPS cases; 0 failures** (66 before).
- The five new cases: the permitted-DN and critical-permitted controls are
  accepted and reach HTTP; the outside-DN case refuses with code 47; the
  excluded-DN and critical-excluded cases refuse with code 48. Python `ssl`
  and Litebird agree on all five, and every refusal occurs before HTTP.
- The harness caught this phase's own first fixtures: with `ca`'s policy
  dropping the O (subjects signed down to `CN=localhost`), the control
  refused with code 47 and the excluded case was accepted, and the run
  reported the fixture wrong rather than the engine — the reason-holding
  worked as designed, and the policy fix above is what the run proved.
- `python3 -m py_compile tools/security/verify_https.py` and `git diff --check`
  pass.

## What is still open

Of this shape, nothing further is named: each GeneralName form the harness
builds (DNS, iPAddress, RFC822, URI, dirName) now has its admit and refuse
fixtures. The broader task still has online OCSP/CRL retrieval, default-on
revocation, pinning, TLS 1.3 resumption, and an independent TLS
implementation open.
