# Phase 1271 — Key usage, purpose and name constraints are held to Python's verdict

- **Finding:** [1271 — The harness never asked who may sign or serve](../findings/1271-the-harness-never-asked-who-may-sign-or-serve.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Suite:** `tests/suites/1271-https-purpose-checks.cpp`
- **Pull request:** `#1271`
- **Date:** 2026-12-20

## What changed

### 1. The fixture builder can take a line away (`tools/security/verify_https.py`)

`extensions()` and `issued()` gain four optional overrides — `key_usage`,
`eku`, `name_constraints`, `extra_line` — and the defaults are byte-identical
to what every fixture had before: a CA is `keyCertSign,cRLSign`, a leaf is
`digitalSignature` plus `serverAuth`, nobody carries a name constraint. The
overloads exist so a fixture can *remove* one of those lines — an intermediate
that cannot sign, a certificate that will not serve TLS, a CA that admits only
other names — without the harness guessing what the engine will make of it:
Python's `ssl` answers for every fixture built here, as it did for the forty-five
before.

### 2. Nine cases: purpose, name constraints, a flipped signature, an unhandled critical extension (`tools/security/verify_https.py`)

The `cases` list grows from 45 to 54, each held to the reason Python's ssl
gives for the same bytes — the harness's own rule, and the reason the run
cannot print PASS on a refusal wearing the wrong fixture's clothes:

| the fixture | refused as | code |
| :--- | :--- | :--- |
| an intermediate whose key usage has no `keyCertSign` | `invalid CA certificate` | 79 |
| a leaf whose key usage is `cRLSign` only | `unsuitable certificate purpose` | 26 |
| a leaf whose `extendedKeyUsage` is `clientAuth` | `unsuitable certificate purpose` | 26 |
| an intermediate whose `extendedKeyUsage` is `clientAuth` | `unsuitable certificate purpose` | 26 |
| a name outside the CA's permitted subtree | `permitted subtree violation` | 47 |
| a name inside the CA's excluded subtree | `excluded subtree violation` | 48 |
| a name the constraint admits (the control) | accepted | — |
| a signature that is not the issuer's | `certificate signature failure` | 7 |
| an extension no client must understand (critical) | `unhandled critical extension` | 34 |

The control is the point of one of them: a constraint that refuses everything
would refuse every fixture and look like coverage. `confirm_verify_names`
builds all five new names live from `openssl verify` — 26 only appears under
`-purpose sslserver`, which is the purpose both clients in this harness verify
with — so the table the run reads is corrected by the tool that decides, never
written from memory. `CODE_FOR_REASON` carries the five codes, each read off
the same fixture with `openssl verify` and with Python's ssl before it was
written down: two tools agreeing is what makes it a table rather than a guess.

The tampered fixture has its own builder, `tamper_signature()`: the PEM is
decoded to bytes, one octet ten from the end of the DER is flipped, and the
file is re-encoded. Flipping a character of the base64 text instead — the
first attempt — changes how many bytes the last group decodes to, and both
tools answer `Could not read certificate file`: a fixture that is not a
certificate proves nothing about signatures.

### 3. No engine change was needed (`src/net/ResourceLoader.cpp`, unchanged)

Every one of the nine comes back from `main` with Python's exact code — 79,
26, 26, 26, 47, 48, 7, 34 — and the control loads. The engine's verify
callback waives only the CRL family at the anchor's depth (Phase 1096) and
returns 0 for every other error, and the purpose check runs in the same
OpenSSL client context both sides share. `make security-https` runs **54**
cases with 0 failures (45 before).

### 4. The in-process suite (`tests/suites/1271-https-purpose-checks.cpp`)

The 867 pattern, one pair of leaves: root, two leaves whose extension blocks
differ in one line (`clientAuth` against `serverAuth`), a loopback TLS server,
and `ResourceLoader::load_http` in-process. The clientAuth leaf is refused
with `certificate verification failed (code 26` and **no HTTP byte reaches
the server**; the serverAuth sibling loads, 200, `ok`. Same bytes, same
issuer, same names — only the purpose differs, so the refusal can only be the
purpose.

### 5. What is still open

On the row: online OCSP/CRL retrieval, default-on revocation, pinning, TLS
1.3 resumption and an independent TLS implementation. Of this phase's own
shape: name constraints on the other name forms (an `iPAddress` subtree, an
RFC822 address, a URI) and on the subject DN are not fixtures here — the two
that are, permitted-DNS and excluded-DNS, exercise the same
`nc_match` walk they all take; and no fixture asks what happens when a
`nameConstraints` extension is itself critical, which the standard permits.
