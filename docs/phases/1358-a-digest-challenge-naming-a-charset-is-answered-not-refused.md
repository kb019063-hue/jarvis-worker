# Phase 1358 — A Digest challenge naming a charset is answered, not refused

Finding 1358. The HTTP authentication row's last Digest clause read:
"Digest challenges with charsets other than UTF-8 remain out of scope."
Measured, the scope was a refusal: any `charset` parameter whose value was
not "UTF-8" made the loader give up on the challenge — on the
stored-credential path and again where challenges are offered to the auth
prompt — while the reference implementations answer those challenges, in
UTF-8. **This phase removes the refusal** and answers as they do; the
digest composition itself (NFC, UTF-8, Phase 184) does not move.

## What was wrong

Two checks, both the same idea: RFC 7616 §3.3 allows only "UTF-8" as the
charset value, so anything else was treated as a server this client cannot
talk to. In `auth_digest_value` the challenge was refused before a
credential was tried; in `auth_digest_challenge_promptable` it was
filtered out of the list offered to the prompt callback, so an embedder
was never asked either. Against a server still sending a legacy label
(`charset=ISO-8859-1`, `charset=Shift_JIS`), the load failed at the 401
where both references authenticate.

The new suite captured the before-behaviour exactly: with a stored
credential it passes the absent, `UTF-8` and `utf-8` spellings, then fails
at `ISO-8859-1` with the 401 unanswered, before the fix touches anything.

## The measurement

- Chromium's digest handler (`net/http/http_auth_handler_digest.cc`,
  read for this phase): `charset` matches no known property and is
  skipped as unrecognised — there is no refusal path for it — and both
  A1 and the `username` field are built from `UTF16ToUTF8` unconditionally.
  Whatever the parameter names, Chromium digests and sends UTF-8.
- libcurl 7.88.1, measured live against a loopback server greeting an
  MD5 `qop=auth` challenge with no charset, `charset=UTF-8` bare and
  quoted, `charset=ISO-8859-1`, `charset=Shift_JIS` and
  `charset=utf-8`, for the credential `üser` / `päss€`: every variant
  answered with the same UTF-8 username field octets and a response that
  recomputes over the UTF-8 credential (and over neither Latin-1 nor
  CP1252 encodings of it). The probe is not kept as a tool; the suite
  carries the same shape inside the repository.
- RFC 7616 §3.3 names "UTF-8" the only allowed charset value and states
  no client rule for other values; the two implementations above are the
  behaviour. A server that truly verifies Latin-1 octets is refused by
  all three, this client included — recorded under Still open rather
  than guessed at here.

## What changed

- `src/net/ResourceLoader.cpp`: both charset refusals are gone — in
  `auth_digest_value` and in `auth_digest_challenge_promptable` — and the
  comment at the first site records the measurement. Nothing else in the
  digest path moved: NFC normalisation, the algorithms, `-sess`,
  `auth-int`, `userhash`, stale handling and the proxy space are as
  Phase 184 and its successors left them. The exported response builders
  are untouched, so the published-vector suites recompute identically.
- `tests/suites/1358-a-digest-challenge-naming-a-charset-is-answered.cpp`:
  a loopback origin (`401` Digest challenge, then `200` only for an
  `Authorization` it can recompute). The credential's characters differ
  between UTF-8 and Latin-1 octets, so the accepted spelling is
  observable: five charset spellings on the stored-credential path —
  absent, `UTF-8`, `utf-8`, `ISO-8859-1`, `Shift_JIS` — each requiring a
  `200`, the UTF-8 username field octets, and a response that recomputes
  over the UTF-8 credential; plus one prompt-callback case under
  `charset=ISO-8859-1` proving the challenge is offered to the callback.
  Before the fix the suite fails at the fourth spelling; after, it
  passes alone.

## Verification

- `make -j2 suite SUITE=tests/suites/1358-a-digest-challenge-naming-a-charset-is-answered.cpp`:
  fails before the change (assertion at the `ISO-8859-1` case: the 401
  comes back unanswered), passes after, and alone in the sanitizer build
  by `make asan-suite SUITE=tests/suites/1358-a-digest-challenge-naming-a-charset-is-answered.cpp`
  (run serially here: two sanitizer compiles side by side OOM-kill this
  sandbox, as earlier phases found).
- `make -j1 fuzz`: every part clean (parser, media 2,400 cases, colour, brotli,
  network 57 curated + 150 mutations, 0 findings).
- `make -j2 test`: **1196/1196** engine suites and **114/114** cross-origin
  checks passed.
- `make -j2 conformance`: **1973/1973**. `make -j2 js-conformance`:
  **1201/1203**, everyday probes **90/90**. `make -j2 dom-conformance`:
  **678/678**, everyday **68/68**. `make -j2 url-conformance`: **1188/1188**.
  `make -j2 xml-conformance`: **1718/1718**. `make -j2 wpt`:
  **10128/10384**, 256 listed, **0 unlisted**. `make -j2 diff-trees`: 6,000
  random pages and fragments, 0 differ. `make -j2 diff-xml`: 4,000
  documents, **0 differ**; round trip **3000/3000**. `make -j2 security-https`:
  **71/71** cases, 0 failures.

## Still open

- A server that verifies a non-UTF-8 encoding of the credential (Latin-1
  or Shift_JIS octets in A1): refused by Chromium and libcurl as measured,
  and by this client, which answers UTF-8 whatever the parameter names.
  If a reference implementation ever honours the parameter, this is the
  clause to reopen.
- `Basic` remains unnormalized, as the row already recorded: RFC 7617
  does not require normalization, and this phase does not touch it.
