// Phase 1357, finding 1357: the Encoding Standard made a `decode()` that
// throws reset the decoder on 18 November 2026, and web-platform-tests rewrote
// the two encoding subtests that had been written against the old rule on the
// 20th. This repository had vendored those files at 13 November, so it was
// holding the engine to a rule the standard had already dropped: Phase 1337
// *added* state across a fatal throw, and the EUC-JP restored byte was listed
// as a defect to fix. Neither is what the current tests ask for, and every
// expectation below is the one the re-vendored files ask for (finding 1357).
// The two ISO-2022-JP blocks read the old answer on `main` `1c0aa93`; the rest
// are controls, which read the same answer before and after.
TEST(a_throw_resets_the_decoder) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () {"
                            " function cps(s) { return Array.from(s).map(function (c) {"
                            " return 'U+' + c.codePointAt(0).toString(16).toUpperCase()"
                            ".padStart(4, '0'); }).join(' '); }" +
                            body + " })()").to_string();
    };

    {
        // The EUC-JP JIS0212 path restores the ASCII byte that ended a bad
        // sequence before it returns the error, and the *call* that threw does
        // not hand it on: the next `decode()` is a new decoder, so it reads
        // 0xA1 0xA1 as one ideographic space and the restored 0x20 is gone.
        // This is the row `euc-jp-restore` used to list, and Phase 1357 mended
        // it by taking the newer test rather than by keeping the byte.
        assert(ask("var d = new TextDecoder('euc-jp', {fatal: true});"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x8f, 0xa2, 0x20), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " return threw + '|' + cps(d.decode(Uint8Array.of(0xa1, 0xa1)));") ==
               "TypeError|U+3000");
    }

    {
        // ISO-2022-JP's escape-chosen mode is part of what a throw resets. The
        // escape and the byte that errors are in one `{stream: true}` chunk,
        // which is the subtest's own shape: `ESC ( J` puts the decoder in
        // Roman and 0xFF throws from it, and the next call is a new decoder in
        // ASCII, so 0x7E is a tilde and not U+203E.
        assert(ask("var d = new TextDecoder('iso-2022-jp', {fatal: true});"
                   " var before = cps(d.decode(Uint8Array.of(0x7e)));"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x1b, 0x28, 0x4a, 0xff), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " return before + '|' + threw + '|' + cps(d.decode(Uint8Array.of(0x7e)));") ==
               "U+007E|TypeError|U+007E");
    }

    {
        // The same for the katakana mode: `ESC ( I` and 0xFF in one chunk, and
        // the 0x42 the next call reads is the ASCII letter B, where katakana
        // would have made it U+FF82.
        assert(ask("var d = new TextDecoder('iso-2022-jp', {fatal: true});"
                   " var before = cps(d.decode(Uint8Array.of(0x42)));"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x1b, 0x28, 0x49, 0xff), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " return before + '|' + threw + '|' + cps(d.decode(Uint8Array.of(0x42)));") ==
               "U+0042|TypeError|U+0042");
    }

    {
        // A UTF-8 BOM seen before the throw is seen again after it: the first
        // call sniffs it and produces nothing, the throw resets it, and the
        // next call's BOM is stripped rather than decoded as U+FEFF.
        assert(ask("var d = new TextDecoder('utf-8', {fatal: true});"
                   " var seen = cps(d.decode(Uint8Array.of(0xef, 0xbb, 0xbf), {stream: true}));"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0xff), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " return seen + '|' + threw + '|' + cps(d.decode(Uint8Array.of(0xef, 0xbb, 0xbf, 0x41)));") ==
               "|TypeError|U+0041");
    }

    {
        // Controls. A restored byte is still reprocessed inside the call that
        // restored it — EUC-JP's bad third byte comes out as U+FFFD, a space,
        // then the ideographic space — so the phase removed a carry between
        // calls and not the restore itself.
        assert(ask("return cps(new TextDecoder('euc-jp').decode("
                   "Uint8Array.of(0x8f, 0xa2, 0x20, 0xa1, 0xa1)));") ==
               "U+FFFD U+0020 U+3000");
        // And Big5's: the trail byte that a lead cannot use is read again as
        // ASCII, in the same call.
        assert(ask("return cps(new TextDecoder('big5').decode(Uint8Array.of(0x87, 0x3a)));") ==
               "U+FFFD U+003A");
        // A one-shot decode after a fatal one is a new decoder all the way
        // down, so it reads the first byte as ASCII rather than as the trail
        // of the previous call's lead.
        assert(ask("var d = new TextDecoder('big5', {fatal: true});"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x87, 0x3a)); } catch (e) { threw = e.name; }"
                   " return threw + '|' + cps(d.decode(Uint8Array.of(0x40)));") ==
               "TypeError|U+0040");
    }
}
