# Phase 867 — HTTPS: local CRL revocation checking

## 1. What was wrong

The HTTPS verifier checked trust, chain shape, validity dates and DNS/IP identity, but it did not exercise certificate revocation. OpenSSL does not consult a CRL merely because one is present in the verification store: the client must enable `X509_V_FLAG_CRL_CHECK`. With a revoked leaf and its issuer's CRL available, Litebird previously completed the handshake and sent the HTTP request.

## 2. What changed

`ResourceLoader` now has a local, explicit CRL-check opt-in for its HTTPS test path. When `LITEBIRD_SSL_CRL_CHECK=1`, it adds `X509_V_FLAG_CRL_CHECK` to the verification parameters. The configured trust bundle can contain both the CA certificate and its CRL. The ordinary default remains unchanged: system trust stores generally do not ship usable CRLs, and this phase does not add online OCSP or CRL retrieval.

`tools/security/verify_https.py` now issues two sibling server certificates from a temporary CA, revokes one, generates a short-lived CRL, and puts the root and CRL in one verification bundle. Python `ssl` and Litebird both accept the unrevoked control and reject the revoked leaf with X.509 code 23 before any HTTP request reaches the fixture server. `openssl verify` supplies the error name. The C++ suite exercises the same opt-in through `ResourceLoader` and checks the unrevoked control.

## 3. How it is verified

- `make security-https` → **40 HTTPS and proxy cases; 0 failures** (38 existing cases plus the CRL control and revoked-leaf case).
- `make suite SUITE=tests/suites/867-https-crl-revocation.cpp` → **1 suite passed**.
- `make -j2 all && make -j2 test` → **849 engine suites passed**, plus **114 cross-origin Window/Location and MessageChannel checks**.
- `python3 -m py_compile tools/security/verify_https.py`, `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check` pass.

## 4. What is still open

This is local CRL checking for the leaf when explicitly enabled; it does not enable revocation by default, fetch CRLs, check OCSP responses, or verify every certificate in a chain with `CRL_CHECK_ALL`. Certificate pinning and TLS 1.3 resumption remain untested. Python `ssl` and Litebird use the same OpenSSL library, so this is not an independent TLS implementation. WebSocket TLS has its own verifier and is not covered by this HTTPS change.
