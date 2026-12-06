# Finding 867 — HTTPS did not check a supplied CRL

## What was wrong

`ResourceLoader::configure_tls_session` loaded the configured trust store and enabled peer verification, but only set `X509_V_FLAG_PARTIAL_CHAIN`. A CRL alongside the root certificate was therefore loaded but not consulted. Before this change, Python `ssl` with `VERIFY_CRL_CHECK_LEAF` rejected a revoked leaf as `certificate revoked` (X.509 code 23), while Litebird accepted it and sent HTTP to the fixture server.

## What changed

The HTTPS test path can explicitly enable leaf CRL checking with `LITEBIRD_SSL_CRL_CHECK=1`. The CRL is supplied with the configured CA bundle; no public revocation service is contacted. The regression fixtures use two leaves signed by the same local CA: the revoked one must fail with code 23 before HTTP, and its unrevoked sibling must still load the fixture response.

## Verification

- `make security-https`: **40 cases, 0 failures**; Python and Litebird agree on both CRL cases.
- `make suite SUITE=tests/suites/867-https-crl-revocation.cpp`: **1/1 passed**; `ResourceLoader` rejects before an HTTP request and accepts the unrevoked control.
- Before the engine change, the new revoked-leaf fixture failed its intended assertion because Litebird loaded the certificate.

## What is still open

CRL checking remains opt-in and local. Default-on revocation, OCSP, online CRL retrieval, full-chain CRL checking, pinning, TLS 1.3 resumption, an independent TLS implementation, and WebSocket revocation coverage are not addressed here.
