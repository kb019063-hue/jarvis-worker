# HTTPS proxy connections use verified TLS at both hops

Before Phase 679, `http_proxy_for` accepted only `http://` proxy URLs. A `https://` proxy value was rejected even though the loader already had working HTTP `CONNECT` tunnels and ordinary HTTPS certificate verification. Extending that route is not a single TLS handshake: the client must authenticate the proxy, issue `CONNECT` through the proxy's TLS stream, then authenticate the origin inside the tunnel without treating the proxy's certificate as the origin's.

`ResourceLoader` now accepts both `http://` and `https://` proxy URLs, using port 80 or 443 when the URL omits a port. An HTTPS proxy connection has its own verified TLS session, with the proxy host (DNS name or IP identity) checked against the configured trust roots. For an HTTP destination, the absolute-form request travels inside that TLS session. For an HTTPS destination, the HTTP `CONNECT` exchange travels inside it; after a successful tunnel, a separate origin TLS session verifies the origin's host identity and uses the same configured trust roots.

The inner TLS session uses OpenSSL memory BIOs. Its TLS records are drained into the outer proxy TLS session and bytes read from that session are fed into the inner one. This keeps the two certificate checks and encryption contexts separate while the tunnel shares one socket. The pooled connection retains both sessions and is treated conservatively when the underlying socket becomes readable. Existing plain-HTTP proxy and HTTPS-through-HTTP-proxy routes remain unchanged.

A standalone suite runs a local HTTPS proxy and HTTPS origin with distinct certificate identities, then checks both a nested HTTPS `CONNECT` and an HTTP absolute-form request through TLS to the proxy. `tools/security/verify_https.py` adds end-to-end nested-TLS coverage and two negative controls: a trusted proxy certificate with the wrong IP identity must fail before any `CONNECT` request, and a trusted-but-wrong origin certificate must fail inside a successful tunnel.

Verification:

- `make suite SUITE=tests/suites/679-https-proxy-tls.cpp`: 1/1 passed.
- `make security-https`: 36 HTTPS and proxy cases; 0 failures.

WebSocket proxy routing remains separate and still accepts only `http://` proxy URLs. Prompts and Basic-auth charset behavior are also outside this phase.
