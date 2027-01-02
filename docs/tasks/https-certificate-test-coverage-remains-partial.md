# HTTPS certificate test coverage remains partial.

**HTTPS certificate test coverage remains partial.** Phase 148 (`docs/findings/153-every-certificate-refusal-said-the-same-thing.md`) fixed the part of this that hid the rest: the engine discarded `SSL_get_verify_result`, so every refusal read `TLS handshake or certificate verification failed` and a fixture that failed for the wrong reason passed as any other rejection. Both harnesses now hold each fixture to the reason it was built with, and the loader and the `wss://` path print `certificate verification failed (code N, name)`. Each net was run against the unfixed engine before the fix went in, and both went red (14 of 20 HTTPS cases, 3 of 32 WebSocket checks). Phase 89 fixed IP-literal identity checks and Phase 100 (`docs/phases/100-https-certificate-chains-dates-and-ipv6.md`) grew the fixtures to twenty, cross-checked against Python ssl: a chain through an intermediate (trusted, intermediate missing, intermediate `CA:FALSE`), dates (expired leaf, not-yet-valid leaf, expired intermediate), IPv6 literals in compressed and expanded form with the wrong address family written both ways, and SNI (a name for a DNS host, none at a literal URL — the fixture asserts what the engine sent). No engine change was needed: those checks are OpenSSL's and Phase 89's parameters were already right. Pull request #858 adds `pathLenConstraint` coverage: an intermediate with `pathlen:0` can issue a leaf directly, but not a subordinate CA. Python `ssl` and Litebird accept the direct-leaf control and reject the complete subordinate-CA chain before any HTTP request, with X.509 code 25 (`path length constraint exceeded`); `openssl verify` supplies the error name. `make security-https` runs 38 cases with 0 failures. This adds path-building coverage only. Phase 867 (`docs/phases/867-https-local-crl-revocation-checking.md`, `docs/findings/867-https-revoked-leaves-need-an-explicit-crl-check.md`) adds an explicit local leaf-CRL check: Python `ssl` and Litebird reject a revoked leaf with X.509 code 23 before HTTP and accept an unrevoked sibling from the same CA, with a CA-plus-CRL bundle and `LITEBIRD_SSL_CRL_CHECK=1`. `make security-https` now runs 40 cases with 0 failures.

**Full-chain CRL checking is measured since Phase 1096** ([phase](../phases/1096-a-revoked-intermediate-refuses-the-chain.md), [finding](../findings/1096-the-crl-check-was-the-leaf-s-only.md)): the Phase 867 leaf-CRL check is widened with `X509_V_FLAG_CRL_CHECK_ALL` under the same opt-in, so every certificate **below** the anchor is checked against a CRL from its issuer and one whose issuer's CRL is not usable in the store is refused (X509 code 3, `unable to get certificate CRL`, at the depth that needed it — probed, not assumed), while the anchor is taken as given: the flag's walk reaches into the last certificate of the built chain, where `check_crl` cannot check a non-self-issued anchor's CRL at all ("If not self-issued, can't check signature" — code 3, 8 and 35 whatever the store held, the landing session's 95-chain matrix), so the verify callback waives the CRL family at that depth, which is RFC 5280 §6.1's rule and Chromium's verifier's. A revoked intermediate now refuses before HTTP even with clean leaves of its own, and a CA file that lists an intermediate beside its root still works. The harness builds the hierarchy and four bundles and holds five cases to Python ssl's `VERIFY_CRL_CHECK_CHAIN` verdicts, `confirm_verify_names` confirms the code-3 wording live, and the in-process suite serves leaf and issuer together over loopback; `make security-https` runs **45** cases with 0 failures (40 before). An expired-CRL fixture is not here: `openssl ca -gencrl` cannot put a nextUpdate in the past, and no new Python dependency is taken for it — **Phase 1614 answers that**: the claim was true of the options in use and false of the tool, and OpenSSL 3.0's `-crl_lastupdate` and `-crl_nextupdate` write a CRL's own dates and sign them into it (a CRL whose dates were patched afterwards would fail the signature check instead, which is a different fault). Online OCSP/CRL retrieval, default-on revocation, pinning, TLS 1.3 resumption, and an independent TLS implementation remain open.

**Purpose, name constraints and signature integrity are measured since Phase
1271** ([phase](../phases/1271-key-usage-purpose-and-name-constraints-are-held-to-python.md),
[finding](../findings/1271-the-harness-never-asked-who-may-sign-or-serve.md)):
the fixture builder takes four lines away when a fixture needs them gone
(`key_usage`, `eku`, `name_constraints`, `extra_line`; the defaults are
byte-identical to before), and nine cases join the run — an intermediate
without `keyCertSign` (79), a leaf and an intermediate whose `extendedKeyUsage`
is `clientAuth` (26), a name outside a permitted subtree (47) and inside an
excluded one (48), the name a constraint admits (control, accepted), a
signature flipped one DER octet from the end (7), and a critical extension no
client must understand (34) — each held to the reason Python's ssl gives for
the same bytes, each name earned live by `confirm_verify_names` (26 only under
`-purpose sslserver`). `main` already refuses all of them with Python's exact
code: no engine change was needed, which is the honest result — the finding is
the blind spot, not a bug behind it. The in-process suite holds the purpose
pair (refused with `code 26` and no HTTP byte; the `serverAuth` sibling
accepted). `make security-https` runs **54** cases with 0 failures (45 before).

**The `iPAddress` name-constraint form is measured since Phase 1285**
([phase](../phases/1285-https-name-constraints-cover-ip-addresses.md),
[finding](../findings/1285-name-constraint-coverage-had-no-ip-addresses.md)):
Six IPv4 and IPv6 SAN fixtures now exercise both address widths and both
sides of the mask-based rule. For IPv4, `127.0.0.1` is admitted by
`127.0.0.0/255.255.255.0`, rejected outside permitted
`192.0.2.0/255.255.255.0` (code 47), and rejected inside excluded
`127.0.0.0/255.0.0.0` (code 48). For IPv6, `::1` is admitted by its exact
`/128` mask, rejected outside permitted `2001:db8::/64` (code 47), and
rejected inside an excluded `::1/128` (code 48). All are built as `IP:`
subjectAltName entries and visited through IP-literal URLs, not DNS names that
merely look numeric. Python `ssl` and Litebird agree on acceptance or the exact
refusal; each accepted control reaches HTTP, and each rejected case is refused
before a request. `make security-https` runs **60** cases with 0 failures (54
before).

**RFC822 and URI name constraints are measured since Phase 1301**
([phase](../phases/1301-https-name-constraints-cover-rfc822-and-uri.md),
[finding](../findings/1301-name-constraints-skipped-rfc822-and-uri.md)):
six more fixtures exercise the `rfc822Name` and
`uniformResourceIdentifier` SAN forms independently of the `localhost` DNS
identity. A permitted `.example.test` subtree admits a mailbox at
`api.example.test` and a URI whose host is `api.example.test`; the same
subtree refuses an outside mailbox or URI with code 47. Excluded exact-host
constraints refuse a mailbox and URI at `blocked.test` with code 48. The
`confirm_verify_names` probes read both error names from these SAN forms too.
Python `ssl` and Litebird agree on all six verdicts, with each accepted
control reaching HTTP and each refusal arriving before a request.
`make security-https` runs **66** cases with 0 failures (60 before).

**The subject DN and a critical `nameConstraints` are measured since Phase 1324**
([phase](../phases/1324-https-name-constraints-cover-the-subject-dn.md),
[finding](../findings/1324-name-constraints-skipped-the-subject-dn-and-the-critical-form.md)):
five more fixtures. A `dirName` permitted subtree (`O = Example Test`) admits a
leaf whose subject DN sits inside it, refuses `/O=Outside Test/CN=localhost`
with code 47, and an excluded subtree refuses `/O=Blocked Test/CN=localhost`
with code 48; a critical `nameConstraints` admits the served DNS name under a
permitted subtree and refuses it under an excluded one (48). The builder takes
a `subject=` (the default stays CN=<fixture>), `name_constraints_critical=`
and a `dir_name_section=`, and `openssl ca`'s policy now also copies an
optional `organizationName`, listed first so the signed DN is O-first, which a
`dirName` subtree prefix-matches. The `confirm_verify_names` probes earn 47/48
from the DN and critical forms too. Python `ssl` and Litebird agree on all five
verdicts. `make security-https` runs **71** cases with 0 failures (66 before).

**A CRL's own dates are measured since Phase 1614** ([phase](../phases/1614-a-crls-own-dates-are-exercised.md), [finding](../findings/1614-the-crls-validity-window-was-never-exercised.md)): a CRL is a signed statement with a window of its own, and every CRL in this harness was made good for the next two days — `-crldays` can only say "this many days from now", so an expired CRL and a CRL that is not yet valid were not fixtures that could be built at all. OpenSSL 3.0's `ca` takes `-crl_lastupdate` and `-crl_nextupdate`, and the dates are signed into the CRL as it is written, so `dated_crl()` builds two: one whose window closed two days ago and one whose window opens in two days. Python `ssl` and Litebird refuse both, with code 12 `CRL has expired` and code 11 `CRL is not yet valid`, before any HTTP byte; the control, the CRL this harness has always made, still loads. `confirm_verify_names` reads the two names back over the table from `openssl verify`, so they are the tool's wording and not anyone's memory of it, and the in-process suite `tests/suites/1614-https-crl-dates.cpp` holds the same three answers and was made to fail (with the expected code changed to 13 it stops at the assertion). `make security-https` runs **73** cases with 0 failures (71 before). **No engine change was needed**: the engine already refused both as OpenSSL does, and the finding is the blind spot, not a bug behind it.

**A CRL's malformed `nextUpdate` is measured since Phase 1689**
([phase](../phases/1689-a-crls-malformed-next-update-is-exercised.md),
[finding](../findings/1689-the-crls-third-date-had-no-fixture.md)): the third
date is no longer uncovered. The earlier claim that "a CRL with a broken
field cannot be signed with one" was true of `openssl ca -gencrl`, which
validates `-crl_nextupdate` before signing, and false of DER: the second
`UTCTime` in `tbsCertList` can be given a 13-byte invalid date such as month
`39`, and `tbsCertList` signed afresh with the issuer's key, so the signature
is intact and only the time field is bad. Python's `ssl` and `openssl verify`
both refuse it with code **16**, `format error in CRL's nextUpdate field`
(the engine's comment had said 13, an older OpenSSL numbering where 13 was
the next-update-field code; on OpenSSL 3.0 13 is a certificate's
`notBefore` field). `crl_anchor_preverify` now names and handles 16, the
harness holds both clients to the code and wording the tool earned live, and
`tests/suites/1689-https-crl-malformed-next-update.cpp` pins the engine's
`code 16` with a clean-CRL control. `make security-https` runs 74 cases with
0 failures.

Still open of this shape: nothing further is named — each GeneralName form the
harness builds (DNS, iPAddress, RFC822, URI, dirName) now has its admit and
refuse fixtures, and all three CRL dates are exercised. Online OCSP/CRL
retrieval, default-on revocation, pinning, TLS 1.3 resumption and an
independent TLS implementation also remain open.

## Files

`src/net/ResourceLoader.cpp`, `tools/security/verify_https.py`, `tests/suites/867-https-crl-revocation.cpp`, `tests/suites/1271-https-purpose-checks.cpp`, `tests/suites/1614-https-crl-dates.cpp`, `tests/suites/1689-https-crl-malformed-next-update.cpp`

## Described in

`docs/phases/89-https-certificate-identity.md`, `docs/findings/95-https-ip-identity.md`, `docs/phases/100-https-certificate-chains-dates-and-ipv6.md`, `docs/findings/106-the-tls-fixtures-never-chained.md`, `docs/findings/153-every-certificate-refusal-said-the-same-thing.md`, `docs/phases/867-https-local-crl-revocation-checking.md`, `docs/findings/867-https-revoked-leaves-need-an-explicit-crl-check.md`, [`docs/phases/1096-a-revoked-intermediate-refuses-the-chain.md`](../phases/1096-a-revoked-intermediate-refuses-the-chain.md), [`docs/findings/1096-the-crl-check-was-the-leaf-s-only.md`](../findings/1096-the-crl-check-was-the-leaf-s-only.md), [`docs/phases/1271-key-usage-purpose-and-name-constraints-are-held-to-python.md`](../phases/1271-key-usage-purpose-and-name-constraints-are-held-to-python.md), [`docs/findings/1271-the-harness-never-asked-who-may-sign-or-serve.md`](../findings/1271-the-harness-never-asked-who-may-sign-or-serve.md), [`docs/phases/1285-https-name-constraints-cover-ip-addresses.md`](../phases/1285-https-name-constraints-cover-ip-addresses.md), [`docs/findings/1285-name-constraint-coverage-had-no-ip-addresses.md`](../findings/1285-name-constraint-coverage-had-no-ip-addresses.md), [`docs/phases/1301-https-name-constraints-cover-rfc822-and-uri.md`](../phases/1301-https-name-constraints-cover-rfc822-and-uri.md), [`docs/findings/1301-name-constraints-skipped-rfc822-and-uri.md`](../findings/1301-name-constraints-skipped-rfc822-and-uri.md), [`docs/phases/1324-https-name-constraints-cover-the-subject-dn.md`](../phases/1324-https-name-constraints-cover-the-subject-dn.md), [`docs/findings/1324-name-constraints-skipped-the-subject-dn-and-the-critical-form.md`](../findings/1324-name-constraints-skipped-the-subject-dn-and-the-critical-form.md), [`docs/phases/1614-a-crls-own-dates-are-exercised.md`](../phases/1614-a-crls-own-dates-are-exercised.md), [`docs/findings/1614-the-crls-validity-window-was-never-exercised.md`](../findings/1614-the-crls-validity-window-was-never-exercised.md), [`docs/phases/1689-a-crls-malformed-next-update-is-exercised.md`](../phases/1689-a-crls-malformed-next-update-is-exercised.md), [`docs/findings/1689-the-crls-third-date-had-no-fixture.md`](../findings/1689-the-crls-third-date-had-no-fixture.md)

## Note

Python ssl is an independent client using the same OpenSSL library, not an independent TLS implementation. Phase 258 enables partial-chain trust for HTTPS: a trusted intermediate or leaf can anchor a chain, but identity and dates still apply (27 HTTPS cases, 6 Node comparisons; [phase](../phases/258-an-https-trust-anchor-need-not-be-a-root.md), [finding](../findings/262-a-trusted-intermediate-was-not-a-trust-anchor.md)). Phase 263 gives WSS the same partial-chain policy, including HTTP CONNECT, with 11 new cases (61 WSS checks total; [phase](../phases/263-a-wss-trust-anchor-need-not-be-a-root.md), [finding](../findings/267-a-wss-chain-could-not-stop-at-a-trusted-intermediate.md)); Python and Node are separate clients but both use OpenSSL
