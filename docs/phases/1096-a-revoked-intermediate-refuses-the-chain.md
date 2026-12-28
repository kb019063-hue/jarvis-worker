# Phase 1096 — A revoked intermediate refuses the chain

- **Finding:** [1096 — The CRL check was the leaf's, and a revoked issuer never met it](../findings/1096-the-crl-check-was-the-leaf-s-only.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Suite:** `tests/suites/1096-https-full-chain-crl.cpp`
- **Pull request:** `#1096`
- **Date:** 2026-12-13

## What changed

### 1. The flag is the full chain's, and the anchor is taken as given (`src/net/ResourceLoader.cpp`)

The opt-in CRL check (`LITEBIRD_SSL_CRL_CHECK=1`, the gate Phase 867 built)
now sets `X509_V_FLAG_CRL_CHECK_ALL` beside `X509_V_FLAG_CRL_CHECK`, so every
certificate **below** the anchor is checked against a CRL from its issuer,
and one whose issuer's CRL is not usable in the store is refused: OpenSSL's
code 3, `unable to get certificate CRL`, at the depth that needed it. The
rule the refusal follows was probed, not assumed: missing CRL, wrong-issuer
CRL and expired-CRL placement all land on code 3 or 23 at the probed depths.

But the flag's walk does not stop below the anchor. Its `check_revocation`
walks into the last certificate of the built chain — with partial chains
allowed, that is the anchor, the first certificate the store trusts — and
`check_crl` there takes the certificate *itself* as the issuer of its CRL
(the source's own comment: "If not self-issued, can't check signature"), so a
chain that ends at a trusted certificate which is not self-issued refused
whatever that dead end produced — code 3, code 8, code 35, **no store content
helping** (the landing session's 95-chain matrix: all 33 anchor-intermediate
chains refused, 14 of them clean below the anchor, a CA file that lists an
intermediate beside its root refusing the chain through it). The anchor is an
input of the validation, not a part of it — RFC 5280 §6.1 validates only the
certificates below the anchor, and Chromium's verifier (`revocation_checker.cc`,
read in its source, not measured) says the same. The flag cannot say that, so
the verify callback (`crl_anchor_preverify`) says it: it waives exactly the
CRL family `check_crl` can raise (3, 5, 8, 11, 12, 13, 23, 33, 35, 60, 89) at
the depth of the chain's last certificate when that certificate is not
self-issued. A self-signed root needs no waiver — its CRL is the one the
level below it demands anyway, which is why Phase 867's root-issued leaf
fixtures answer as they did (its suite passes unchanged, and so do its two
rows of the harness). Identity and dates at the anchor are not CRL errors and
keep their say.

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
leaves, a revocation in each issuer's database, three CRLs, and a loopback
TLS server that hands over leaf and issuer together
(`SSL_CTX_use_certificate_chain_file`). Thirteen loads. The seven
root-anchored ones, which Python's ssl with `VERIFY_CRL_CHECK_CHAIN` answers
the same way: the clean chain accepted; the revoked leaf refused (23); the
revoked intermediate refused (23) — its leaf's CRL present and clean is what
lets the check climb to the issuer; the root's CRL missing refused (3); the
intermediate's CRL missing refused (3); and Phase 867's root-issued pair —
the revoked leaf refused (23), the sibling accepted — holding the old shape
under the widened flag. Then the anchor rows the 95-chain matrix asked for,
which Python cannot answer (it is the same library with the same flags; they
follow from the rule as written): an intermediate as the anchor with the CRLs
below it accepted; the root beside it in the store accepted; a CRL below the
anchor missing refused (3); a certificate below it revoked refused (23); and
the leaf itself as the anchor accepted, with its issuer's CRL and without
any — the last mending a refusal `main` has carried since Phase 867. Each
refusal asserts the code the engine printed and that the server never saw a
request.

### 4. What is still open

Online OCSP/CRL retrieval, default-on revocation, pinning, TLS 1.3
resumption and an independent TLS implementation remain open on the row. An
expired-CRL fixture is not here: `openssl ca -gencrl` cannot put a
nextUpdate in the past, and a new Python dependency is not this phase's —
the code exists (`CRL has expired`, 12) and is named in `CODE_FOR_REASON`
for the harness's live wording table.
