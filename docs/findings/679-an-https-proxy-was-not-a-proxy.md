# An `https://` proxy was refused before it could protect the proxy hop

`HTTP_PROXY`, `HTTPS_PROXY` and `ALL_PROXY` routing supported only `http://` proxy URLs. The parser refused an `https://` value as invalid, so a caller could not ask the resource loader to authenticate its connection to a TLS-protected proxy. Extending HTTPS destination support required more than changing that scheme check: CONNECT was written to and read from the raw socket, and the origin TLS handshake also assumed it owned that socket directly.

Phase 679 makes the proxy TLS session explicit and verified against the proxy's own host identity. HTTP requests to an HTTPS proxy use absolute-form inside that session. For HTTPS destinations, CONNECT is exchanged through the proxy TLS session, then an independent origin TLS session is layered over the CONNECT tunnel with memory BIOs. The proxy and origin each undergo their own certificate-chain, validity and identity checks. An invalid proxy certificate fails before CONNECT; a wrong origin certificate fails inside the tunnel.

The standalone local TLS test covers both layers with distinct proxy and origin names, plus HTTP absolute-form through TLS to the proxy. The security oracle runs the binary against a nested local TLS proxy/origin and checks that a trusted certificate with the wrong proxy IP identity yields OpenSSL's IP-address-mismatch result before the proxy receives an HTTP request. `make suite SUITE=tests/suites/679-https-proxy-tls.cpp` passes 1/1; `make security-https` reports 35 cases and 0 failures.

WebSocket has a separate proxy route and still refuses `https://` proxy URLs; it is not claimed as fixed by this finding.
