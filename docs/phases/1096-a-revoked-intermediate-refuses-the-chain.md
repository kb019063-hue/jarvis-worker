# Phase 1096 — A revoked intermediate refuses the chain

- **Finding:** [1096 — The CRL check was the leaf's, and a revoked issuer never met it](../findings/1096-the-crl-check-was-the-leaf-s-only.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Suite:** `tests/suites/1096-https-full-chain-crl.cpp`
- **Pull request:** `#1096`
- **Date:** 2026-12-13

## What changed

### 1. The flag is the full chain's (`src/net/ResourceLoader.cpp`)

The opt-in CRL check (`LITEBIRD_SSL_CRL_CHECK=1`, the gate Phase 867 built)
now sets `X509_V_FLAG_CRL_CHECK_ALL` beside `X509_V_FLAG_CRL_CHECK`, so every
certificate below the anchor is checked against a CRL from its issuer and a
certificate whose issuer's CRL is not usable in the store is refused —
OpenSSL's code 3, `unable to get certificate CRL`, at the depth that needed
it. The anchor is exempt from its own CRL, so Phase 867's root-issued leaf
fixtures answer as they did; its suite passes unchanged, and so do its two
rows of the harness. The rule the refusal follows was probed, not assumed:
missing CRL, wrong-issuer CRL and expired-CRL placement all land on code 3
or 23 at the probed depths, with and without partial-chain anchoring.

### 2. The harness holds the engine to Python's full-chain answers (`tools/security/verify_https.py`)

The fixture builder grows the hierarchy — two intermediates under the root, a
leaf under each, the leaf under the revoked intermediate clean in its own
issuer's CRL so the check reaches the intermediate at all — and four trust
bundles: both CRLs, the root's missing, the intermediate's missing, and the
int-b pair. `reason()` gained `crl_all`, which sets Python's
`VERIFY_CRL_CHECK_CHAIN`, and five cases now run where the engine's verdict
and code must equal Python's: the unrevoked chain passes; the revoked leaf is
refused (23); the revoked intermediate is refused (23); the root's CRL
missing refuses at the intermediate (3); the intermediate's CRL missing
refuses at the leaf (3). `confirm_verify_names` runs a `-crl_check_all`
fixture so the code-3 wording is OpenSSL's, read live, and `CODE_FOR_REASON`
carries the mapped codes. `make security-https` runs **45** cases with 0
failures (40 before).

### 3. The in-process suite (`tests/suites/1096-https-full-chain-crl.cpp`)

The pattern of 867 with a chain served: a root, two intermediates, three
leaves, a revocation in each issuer's database, three CRLs, four bundles, and
a loopback TLS server that hands over leaf and issuer together
(`SSL_CTX_use_certificate_chain_file`). Seven loads: the clean chain accepted;
the revoked leaf refused (23); the revoked intermediate refused (23) — its
leaf's CRL present and clean is what lets the check climb to the issuer; the
root's CRL missing refused (3); the intermediate's CRL missing refused (3);
and Phase 867's root-issued pair — the revoked leaf refused (23), the sibling
accepted — holding the old shape under the widened flag. Each refusal
asserts the code the engine printed and that the server never saw a request.

### 4. What is still open

Online OCSP/CRL retrieval, default-on revocation, pinning, TLS 1.3
resumption and an independent TLS implementation remain open on the row. An
expired-CRL fixture is not here: `openssl ca -gencrl` cannot put a
nextUpdate in the past, and a new Python dependency is not this phase's —
the code exists (`CRL has expired`, 12) and is named in `CODE_FOR_REASON`
for the harness's live wording table.
