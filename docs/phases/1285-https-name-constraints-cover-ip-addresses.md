# Phase 1285 — HTTPS name constraints cover IP addresses

- **Finding:** [1285 — Name-constraint coverage had no IP addresses](../findings/1285-name-constraint-coverage-had-no-ip-addresses.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Harness:** `tools/security/verify_https.py`
- **Pull request:** `#1285`
- **Date:** 2026-12-11

## What changed

### 1. The harness now builds iPAddress subtree fixtures

The earlier name-constraint cases used DNS SANs only. This phase adds six
IPv4 and IPv6 certificate chains with an IP address in the leaf's
`subjectAltName` and a matching IP-literal URL:

| address family | intermediate constraint | Python `ssl` and Litebird |
| --- | --- | --- |
| IPv4 | `permitted;IP:127.0.0.0/255.255.255.0` | `127.0.0.1` accepted inside the permitted subnet |
| IPv4 | `permitted;IP:192.0.2.0/255.255.255.0` | `127.0.0.1` refused, code 47, `permitted subtree violation` |
| IPv4 | `excluded;IP:127.0.0.0/255.0.0.0` | `127.0.0.1` refused, code 48, `excluded subtree violation` |
| IPv6 | `permitted;IP:0:0:0:0:0:0:0:1/ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff` | `::1` accepted inside the permitted `/128` |
| IPv6 | `permitted;IP:2001:db8:0:0:0:0:0:0/ffff:ffff:ffff:ffff::` | `::1` refused, code 47, `permitted subtree violation` |
| IPv6 | `excluded;IP:0:0:0:0:0:0:0:1/ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff` | `::1` refused, code 48, `excluded subtree violation` |

The matching IPv4 and IPv6 controls ensure the fixtures do not merely create
a constraint that rejects everything. The other four ensure permitted and
excluded subtrees are checked for both address widths. Each leaf carries an
IP SAN, and the clients connect to the corresponding literal address; none of
the cases relies on a DNS name that looks like an address.

### 2. The two errors are earned from the same fixtures

`confirm_verify_names` also builds IP-subtree chains and reads the code names
from `openssl verify`. Its probe certificates include a matching DNS SAN so
that the hostname check is independent of the IP subtree being exercised. The
main HTTPS cases use Python `ssl` as the reference for the same bytes, require
the exact expected reason and X.509 code on refusals, and require no HTTP
request to reach the server. The admitted control has to load and return the
fixture body.

### 3. No engine change was needed

`ResourceLoader.cpp` is unchanged. The engine already agrees with Python's
`ssl` for the new fixtures; the change closes a harness blind spot so a future
regression in iPAddress name-constraint handling is detected.

## How it is verified

- `make security-https` → **60 HTTPS cases; 0 failures** (54 before).
- The six new cases: the permitted IPv4 and IPv6 controls are accepted; an IP
  outside each permitted subnet is refused with code 47 before HTTP; an IP
  inside each excluded subnet is refused with code 48 before HTTP. Python
  `ssl` and Litebird agree on all six decisions.
- `python3 -m py_compile tools/security/verify_https.py` and `git diff --check`
  pass.

## What is still open

Name constraints on RFC822 names, URIs and the subject DN, and a critical
`nameConstraints` extension remain untested. The task's broader open items
also remain: online OCSP/CRL retrieval, default-on revocation, pinning, TLS 1.3
resumption and an independent TLS implementation.
