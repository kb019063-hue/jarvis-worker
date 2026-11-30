# HTTPS certificate test coverage remains partial.

**HTTPS certificate test coverage remains partial.** Phase 148 (`docs/findings/153-every-certificate-refusal-said-the-same-thing.md`) fixed the part of this that hid the rest: the engine discarded `SSL_get_verify_result`, so every refusal read `TLS handshake or certificate verification failed` and a fixture that failed for the wrong reason passed as any other rejection. Both harnesses now hold each fixture to the reason it was built with, and the loader and the `wss://` path print `certificate verification failed (code N, name)`. Each net was run against the unfixed engine before the fix went in, and both went red (14 of 20 HTTPS cases, 3 of 32 WebSocket checks). Phase 89 fixed IP-literal identity checks and Phase 100 (`docs/phases/100-https-certificate-chains-dates-and-ipv6.md`) grew the fixtures to twenty, cross-checked against Python ssl: a chain through an intermediate (trusted, intermediate missing, intermediate `CA:FALSE`), dates (expired leaf, not-yet-valid leaf, expired intermediate), IPv6 literals in compressed and expanded form with the wrong address family written both ways, and SNI (a name for a DNS host, none at a literal URL — the fixture asserts what the engine sent). No engine change was needed: those checks are OpenSSL's and Phase 89's parameters were already right. What remains open is revocation (OCSP/CRL), pinning, TLS 1.3 resumption, and the fact that the oracle is the same OpenSSL library, not an independent TLS stack

## Files

`tools/security/verify_https.py`

## Described in

`docs/phases/89-https-certificate-identity.md`, `docs/findings/95-https-ip-identity.md`, `docs/phases/100-https-certificate-chains-dates-and-ipv6.md`, `docs/findings/106-the-tls-fixtures-never-chained.md`, `docs/findings/153-every-certificate-refusal-said-the-same-thing.md`

## Note

Python ssl is an independent client using the same OpenSSL library, not an independent TLS implementation. Phase 258 enables partial-chain trust for HTTPS: a trusted intermediate or leaf can anchor a chain, but identity and dates still apply (27 HTTPS cases, 6 Node comparisons; [phase](docs/phases/258-an-https-trust-anchor-need-not-be-a-root.md), [finding](docs/findings/262-a-trusted-intermediate-was-not-a-trust-anchor.md)). Phase 263 gives WSS the same partial-chain policy, including HTTP CONNECT, with 11 new cases (61 WSS checks total; [phase](docs/phases/263-a-wss-trust-anchor-need-not-be-a-root.md), [finding](docs/findings/267-a-wss-chain-could-not-stop-at-a-trusted-intermediate.md)); Python and Node are separate clients but both use OpenSSL
