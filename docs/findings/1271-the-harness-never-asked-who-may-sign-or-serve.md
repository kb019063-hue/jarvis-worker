# Finding 1271 — The harness never asked who may sign or serve

- **Phase:** [1271 — Key usage, purpose and name constraints are held to Python's verdict](../phases/1271-key-usage-purpose-and-name-constraints-are-held-to-python.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-20

## Root cause

The differential asked every question the fixtures were built to ask —
identity (SAN against the URL), dates, path length, trust anchors, CRLs —
and never one about the extensions that decide *what a certificate may do*.
`extensions()` wrote the same four lines for every certificate it ever made:
`basicConstraints`, a `keyUsage` of `keyCertSign,cRLSign` for a CA and
`digitalSignature` for a leaf, `extendedKeyUsage = serverAuth`, a SAN when
asked. Nothing else. So five families of checks the standard requires —
RFC 5280 §4.2.1.3's key usage, §4.2.1.12's extended key usage, §4.2.1.10's
name constraints, §4.2's refusal of an unhandled critical extension, and the
signature check that the signature is the issuer's — were held to no oracle
at all: a change that dropped any of them from the verify path would still
print `PASS` on all forty-five cases, because no fixture could notice.

The blind spot has teeth, and the probe that built this phase measured them
rather than arguing: `openssl verify` run as it runs by default — no
`-purpose` — **accepts** the leaf whose `extendedKeyUsage` is `clientAuth`
(rc=0), while the same command under `-purpose sslserver`, Python's ssl, and
the engine all refuse it with code 26. A client that forgets to set the
purpose loads a certificate that must not serve TLS, and the harness of
Phase 100/867/1096 would have called that PASS. The name-constraint pair is
the same shape: the checks are on by default today, but the engine reaches
them through its own verify callback (Phase 1096's waiver), and a callback
that widens its `default: return 0` would turn 47 and 48 into accepts with
nothing on the row to say so.

Two build hazards fell out on the way and are recorded because the fixtures
themselves can lie. The first tamper attempt flipped a character of the
PEM's base64 text; the last group then decoded to a different number of
bytes, both tools answered `Could not read certificate file`, and the
fixture was a file that was not a certificate — a refusal for the wrong
reason wearing the right fixture's clothes, which is the exact failure the
harness's `FIXTURE IS WRONG` guard exists to catch, here arriving one step
earlier as a parse error. The second: `confirm_verify_names` earns a code's
wording by *building a certificate that produces it*, so the five new codes
(7, 26, 34, 47, 48) had no name in the table until their fixtures existed;
had a fixture failed to produce its error line, the run would have read
`CODE_26` where a name was expected and failed loudly — the table's
refusal to hold a guessed name is what makes its names evidence.

## The fix

Coverage, not code: `tools/security/verify_https.py` grows four optional
overrides on the fixture builder (`key_usage`, `eku`, `name_constraints`,
`extra_line`; defaults byte-identical), `tamper_signature()` decodes the
PEM, flips one DER octet inside the signature value and re-encodes so the
file parses and only the signature differs, `confirm_verify_names` builds
all five new names live from `openssl verify` (26 under `-purpose
sslserver`), and `CODE_FOR_REASON` carries the five codes each read off the
same fixture with both tools before being written. Nine cases join the
list: the intermediate that cannot sign (79), the leaf and the intermediate
that will not serve TLS (26 each), the name outside a permitted subtree
(47), the name inside an excluded one (48), the name the constraint admits
(control, accepted), the flipped signature (7), the critical extension no
client must understand (34) — every one refused by `main` already, with
Python's exact code, which is the honest result: the finding is the blind
spot, not a bug behind it. `src/net/ResourceLoader.cpp` is unchanged;
`tests/suites/1271-https-purpose-checks.cpp` holds the purpose pair
in-process (refused 26 with no HTTP byte, control accepted). The run prints
`54 HTTPS cases; 0 failure(s)` (45 before).

## Bite proof

The phase's probe, before a line of the harness was written: `openssl
verify` on the `clientAuth` leaf without `-purpose` returns **rc=0, OK**,
and with `-purpose sslserver` returns `error 26 at 0 depth lookup:
unsuitable certificate purpose`; Python's ssl, through the same socket,
answers `code=26`. One fixture, two clients, and the default one loads what
it must not — which is the case the coverage now holds every run. The
tamper half: the base64-text flip produced `Could not read certificate
file` from `openssl verify` *and* from Python's ssl (the probe's `H`
fixture, both tools failing to parse), and the DER-level flip of the same
certificate produced `certificate signature failure`, code 7, from both —
the fixture failing for the reason it was built for, which is the difference
between a test and a file.
