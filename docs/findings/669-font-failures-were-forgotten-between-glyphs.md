# Finding 669: font failures were forgotten between glyphs

`FontRenderer::load_family_entry` remembered only successful parses in its
eight-entry loaded-face cache. Empty fetch responses and rejected font bytes
returned `nullptr` without recording a completed failed attempt. The next
character, layout measurement or painting pass tried every source again.
A failed face at the front of a named-family list could cause work
proportional to characters × sources, although the fallback pixels were
already right.

Worse, reaching the eight-loaded-face cap cleared the positive cache
**before** attempting the next load. An unusable ninth face could therefore
throw away eight useful faces without adding one. Repeated failures and
positive cache churn amplified each other.

**Phase 669** records all-source failure on that registered webfont entry.
It is neither a URL-global negative cache nor a glyph-coverage result. One
source's failure still tries the next source, and one failed composite
member still permits earlier matching members and later named families.
Only a successful parse can trigger the existing positive-cache eviction.
A fresh registration, including one of the same family without a clear,
starts without the failure marker; `clear_webfonts` removes it with its
entry. In the real CLI's no-store HTTP test, each failed source is requested
**11 times → once** for `XYX`, with the independently known fallback pixels
unchanged; all three loading cases pass. The failure-heavy identical-pixel
cost case improves **523.683 → 42.452ms** against a saved base, with an
identical-base copy control. Focused plain and canonical ASan/UBSan suites
pass **221 checks**. See [phase](../phases/669-failed-webfonts-are-not-retried.md)
for exact commands, full gates, costs and limits.

**Still open:** asynchronous loading, script-visible FontFace/FontFaceSet
status and explicit retry/invalidation APIs; repeated successful fetches
after positive-cache eviction; local installed-file failures; bounded
family/list-resolution storage; grapheme/variation fallback and broader
cache lifecycle. The positive-cache batch eviction policy is not replaced.
The registry is still the existing synchronous process-wide singleton,
not a thread-safe loader. No network requests or HTTP policy are changed.
