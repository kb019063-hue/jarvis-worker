# Finding 1358 — A non-UTF-8 charset refused challenges both references answer

**Severity:** wrong failure: a load that authenticates in Chromium and in
libcurl failed at the 401 here.

Any Digest challenge whose `charset` parameter named something other than
UTF-8 was refused before a credential was tried — and filtered out of the
challenges offered to the auth prompt — on the strength of RFC 7616 §3.3's
"the only allowed value is UTF-8". Measured for Phase 1358, neither
reference implementation refuses it: Chromium's handler drops the
parameter as unrecognised and digests UTF-8 octets always (its A1 and its
`username` field are both built from `UTF16ToUTF8`), and libcurl 7.88.1
against a loopback server answered absent, UTF-8, ISO-8859-1, Shift_JIS
and lower-case spellings identically, in UTF-8 down to the username field
octets — for a credential (`üser` / `päss€`) whose encodings differ enough
to tell UTF-8 from Latin-1 and CP1252 apart.

Phase 1358 removes both refusals; the credential is digested in NFC UTF-8
whatever the parameter names, exactly as measured. Evidence: the new
loopback suite fails at the ISO-8859-1 spelling before the change and
passes after (five spellings stored, one by prompt, each accepted only if
the response recomputes over the UTF-8 credential and the username field
carries the UTF-8 octets), `make test` 1196/1196, every corpus at its
documented total, and `security-https` 71/71.

Recorded, not followed: a server that verifies Latin-1 or Shift_JIS
octets in A1 is refused by all three clients measured. Nothing here
changes `Basic`, which remains unnormalized as RFC 7617 allows.
