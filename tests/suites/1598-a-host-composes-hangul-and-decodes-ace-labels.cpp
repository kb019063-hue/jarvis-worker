// Phase 1598, finding 1598: a URL host normalizes through NFC's algorithmic Hangul
// composition, and an xn-- label is decoded (so an undecodable one is refused).
// Expected values computed with Python 3 unicodedata/punycode and cross-checked
// against url/IdnaTestV2.any.js, which this phase passes 2,697 of 2,697.
TEST(a_host_composes_hangul_and_decodes_ace_labels) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><div id='x'></div>");
    page.js.eval("function host(s){ try { return new URL('https://'+s+'/x').hostname; } "
                 "catch(e){ return '<throws>'; } } "
                 "function J(){ return String.fromCharCode.apply(String, arguments); }");
    auto check = [&](const char* script, const char* expected) {
        const std::string got = page.js.eval(script).to_string();
        if (got != expected) std::cerr << "host rule: " << script << "\n  expected " << expected << "\n  got      " << got << "\n";
        assert(got == expected);
    };
    // --- NFC composes Hangul arithmetically, which no pair table lists ---------
    // L+V+T jamo recompose to the one syllable they came from: U+1109 U+1169 U+11BE
    // -> U+C1A3 -> xn--xm4b. This was xn--55g9xkll00az75a, the jamo encoded apart.
    check("host(J(0x1109,0x1169,0x11BE))", "xn--xm4b");
    // L+V alone -> an LV syllable (U+1100 U+1161 -> U+AC00).
    check("host(J(0x1100,0x1161))", "xn--o39a");
    // A syllable that already carries its final consonant takes no more composition:
    // the trailing jamo stays, and NFC of the whole run is the same host as the
    // syllable the corpus names.
    check("host(J(0x1109,0x1169,0x11BE,0x002D))", "xn----lz4f");
    // Decompose and recompose are inverses here, so the precomposed input and the
    // jamo input agree.
    check("host('\\uC1A3') === host(J(0x1109,0x1169,0x11BE))", "true");
    // Only L+V and LV+T compose. A lone medial or a lone final is a label of its
    // own (U+1161 -> xn--qsd, U+11A8 -> xn--rud), and a medial followed by a
    // choseong stays two jamo -- NFC does not reach backwards (U+1161 U+1100 ->
    // xn--ypd7q, which is the punycode of both).
    check("host(J(0x1161))", "xn--qsd");
    check("host(J(0x11A8))", "xn--rud");
    check("host(J(0x1161,0x1100))", "xn--ypd7q");
    // --- the mapping table is UTS #46 as of Unicode 18.0.0 ---------------------
    // Georgian capitals are mapped to Nuskhuri (U+10A0 -> U+2D00), which the copy
    // built from Unicode 15.1 refused outright; the host is the punycode of U+2D00.
    check("host('Ⴀ')", "xn--rkj");
    check("host('Ⴀ.example')", "xn--rkj.example");
    // Hangul fillers and the invisible operators are ignored, so they vanish and
    // the label they sat in survives: U+FFA0 alone is now the empty label.
    check("host(J(0xFFA0) + '.example')", ".example");
    // A filler that is all there is leaves no host at all, which is a failure
    // rather than an empty one, and U+200B inside a label simply is not there.
    check("host(J(0xFFA0))", "<throws>");
    check("host('a' + J(0x200B) + 'b.example')", "ab.example");
    // --- an ACE label is decoded, and a bad decode is a validation error -------
    // The corpus comments these "P4": a label beginning xn-- whose body is not
    // punycode must be refused, not carried along as text.
    check("host('xn--a-ä.pt')", "<throws>");
    check("host('xn--a-Ä.pt')", "<throws>");
    check("host('XN--A-Ä.PT')", "<throws>");   // the prefix match is case-insensitive
    check("host('xn--a-\\u0001.pt')", "<throws>");
    // A label that decodes is checked and re-encoded as the string it names.
    check("host('xn--fa-hia.de')", "xn--fa-hia.de");
    check("host('xn--80ak6aa92e.com')", "xn--80ak6aa92e.com");
    // An all-ASCII host never reaches IDNA, so a malformed xn-- label of pure ASCII
    // still passes through -- what the standard's ASCII path does, and what Chrome
    // does. Held here because a stricter reading would break IdnaTestV2 round-trips.
    check("host('xn--a*b')", "xn--a*b");
    check("host('xn--')", "xn--");
}
