# Finding 1096 — The CRL check was the leaf's, and a revoked issuer never met it

- **Phase:** [1096 — A revoked intermediate refuses the chain](../phases/1096-a-revoked-intermediate-refuses-the-chain.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-13

## Root cause

Phase 867's revocation check set exactly one OpenSSL verification flag:
`X509_V_FLAG_CRL_CHECK`, which consults one CRL — the leaf's issuer's. Every
certificate above the leaf was invisible to it. An intermediate revoked in its
issuer's CRL kept signing leaves and serving TLS for as long as its own leaves
were clean, because the only revocation question ever asked was "is this leaf
in its issuer's CRL" — and the answer stayed no. A chain in which *every*
level carries a CRL is exactly what `X509_V_FLAG_CRL_CHECK_ALL` asks for, and
the engine had it one flag away.

The flag's rule had to be probed before it was trusted, and OpenSSL's answer
is stricter than "check what you find": every certificate below the anchor is
checked against a CRL **from its issuer**, and a certificate whose issuer's
CRL is not usable in the store is *refused* — X509 code 3, "unable to get
certificate CRL", reported at the depth that needed it — not silently
skipped. Probed on a root → intermediate → leaf hierarchy, with and without
`-partial_chain`: a missing root CRL refuses at the intermediate's depth, a
missing intermediate CRL refuses at the leaf's depth, a CRL placed under the
wrong issuer's name refuses exactly like a missing one, and the anchor is
exempt from its own CRL — which is why Phase 867's root-issued fixtures (the
issuer's CRL in the bundle, the chain's other end the root itself) answer as
they did under the widened flag. A leaf whose issuer has issued no CRL at all
refuses the same way, which is why the revoked-intermediate fixture must
carry its own leaf-level CRL for the check to reach the intermediate at all.

## The fix

One widening, under the same opt-in: `LITEBIRD_SSL_CRL_CHECK=1` now sets
`X509_V_FLAG_CRL_CHECK_ALL` beside the leaf's flag
(`src/net/ResourceLoader.cpp`), and the comment on the gate says the rule the
probes found. `tools/security/verify_https.py` builds the hierarchy, the four
trust bundles (both CRLs; the root's missing; the intermediate's missing; the
int-b pair), and grades five cases where Python's ssl with
`VERIFY_CRL_CHECK_CHAIN` is the reference the engine is held to — the same
code, the same name, byte for byte (`unable to get certificate CRL`'s wording
is confirmed live by `confirm_verify_names`, which now runs a
`-crl_check_all` fixture). `tests/suites/1096-https-full-chain-crl.cpp` holds
the same verdicts in process, the pattern of 867 with a chain served, and
Phase 867's own suite answers unchanged.

## Bite proof

On the pre-phase engine the suite's revoked-intermediate probe loads: the
leaf's own CRL is present and clean, the leaf-only flag asks nothing about
the issuer above it, and the page through a revoked intermediate is served.
The suite fails first at that probe's acceptance assertion.
