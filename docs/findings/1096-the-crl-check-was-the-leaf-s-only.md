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
is stricter than "check what you find": every certificate of the built chain
is checked against a CRL **from its issuer**, and a certificate whose issuer's
CRL is not usable in the store is *refused* — X509 code 3, "unable to get
certificate CRL", reported at the depth that needed it — not silently
skipped. Probed on a root → intermediate → leaf hierarchy, with and without
`-partial_chain`: a missing root CRL refuses at the intermediate's depth, a
missing intermediate CRL refuses at the leaf's depth, a CRL placed under the
wrong issuer's name refuses exactly like a missing one. A leaf whose issuer
has issued no CRL at all refuses the same way, which is why the
revoked-intermediate fixture must carry its own leaf-level CRL for the check
to reach the intermediate at all.

The anchor is a different matter, and the finding's first draft had it wrong
twice over. With the flag on, OpenSSL's `check_revocation` walks the built
chain to its **last** certificate — and with partial chains allowed, that is
the anchor, the first certificate the store trusts — where `check_crl` takes
the certificate **itself** as the issuer of its CRL (the source's own comment:
"If not self-issued, can't check signature"). So a chain that ends at a
trusted certificate which is not self-issued refused whatever that dead end
produced: code 3 with no CRL in the store, code 8 with one it cannot
attribute, code 35 reading the certificate's own key usage for the CRL's
signature — and **no store content helped**: the landing session's 95-chain
matrix (seven chains of two and three certificates, every subset of CRLs in
the store, the anchor at every level) showed the head refusing all 33
anchor-intermediate chains, 14 of them with nothing revoked below the anchor
and every CRL below it present. A CA file that lists an intermediate beside
its root refused the chain through that intermediate. The draft's "demands
its issuer's CRL" was wrong the same way: the third store row held that CRL
*and the key that signed it*, and still refused. Python's `ssl` is the same
library with the same flags and cannot settle it.

Two sources that are not OpenSSL answer: RFC 5280 §6.1 validates only the
certificates **below** the trust anchor — the anchor is an input, its
revocation is not checked — and Chromium's verifier (read in
`net/cert/internal/revocation_checker.cc`, not measured; the reference browser
reads no CRL file) says the same: "Trust anchors bypass OCSP/CRL revocation
checks." By both, the 14 were valid chains refused — a loss by the rule of
8 December, in part a fault of `main` since Phase 867 seen through the wider
door: `main` already refused a leaf that is itself the anchor when its
issuer's CRL was missing.

## The fix

Two pieces under the same opt-in (`src/net/ResourceLoader.cpp`). The widening
itself: `LITEBIRD_SSL_CRL_CHECK=1` sets `X509_V_FLAG_CRL_CHECK_ALL` beside
the leaf's flag, and every certificate **below** the anchor answers to its
issuer's CRL — a missing one refuses code 3, a revoked one code 23, an
expired one code 12, at the depth that needed it. And the anchor rule the
flag cannot express: the verify callback (`crl_anchor_preverify`) waives
exactly the CRL family `check_crl` can raise — 3, 5, 8, 11, 12, 13, 23, 33,
35, 60, 89 — at the depth of the chain's last certificate when that
certificate is not self-issued, since it is there only because the store
trusts it. A self-signed root needs no waiver — its CRL is the one the level
below it demands anyway, which is why Phase 867's root-issued fixtures answer
as they did. Identity and dates at the anchor are not CRL errors and keep
their say. `tools/security/verify_https.py` builds the hierarchy, the four
trust bundles, and grades five root-anchored cases where Python's ssl with
`VERIFY_CRL_CHECK_CHAIN` is the reference the engine is held to — the same
code, the same name, byte for byte (`unable to get certificate CRL`'s wording
is confirmed live by `confirm_verify_names`, which now runs a
`-crl_check_all` fixture). `tests/suites/1096-https-full-chain-crl.cpp` holds
thirteen loads: the seven root-anchored ones Python answers the same way, and
the anchor rows the matrix asked for — an intermediate as the anchor with the
CRLs below it (accepted), with one missing (code 3), with a certificate below
it revoked (code 23), the root beside the intermediate in the store
(accepted), and the leaf itself as the anchor with and without a CRL
(accepted) — the last mending a refusal `main` has carried since Phase 867.

## Bite proof

On the pre-phase engine the suite's revoked-intermediate probe loads: the
leaf's own CRL is present and clean, the leaf-only flag asks nothing about
the issuer above it, and the page through a revoked intermediate is served.
The suite fails first at that probe's acceptance assertion. On the first
in-place build, the anchor rows failed the other way: a clean chain that ends
at a trusted intermediate refused with code 3 (and, in the store that held
the issuer's CRL and its key, code 8), and the leaf-as-anchor row with a CRL
refused code 35 — the probe that showed the family is wider than the four
codes the first draft waived, and that the waiver has to live in the verify
callback, because no flag and no store content can say what the rule says.
