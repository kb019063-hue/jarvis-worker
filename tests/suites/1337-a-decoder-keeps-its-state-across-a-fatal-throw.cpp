// Phase 1337, finding 1337: four decoder states the encoding suite's script
// tests read wrong. Every expectation below is the one the vendored WPT
// subtests ask for (tests/wpt/encoding/*.any.js, taken in Phase 1328), and each
// was measured through this engine before the phase: the first four read the
// old answer, and the two controls read the same answer before and after.
TEST(a_decoder_keeps_its_state_across_a_fatal_throw) {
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
        // §7.2 converts the buffer source before the options dictionary, and
        // the dictionary's `stream` is a getter a page can write. A getter that
        // detaches the view leaves the decode with no bytes — not with the ones
        // read before the getter ran, and not a TypeError.
        assert(ask("var a = new Uint8Array(4).fill(42);"
                   " var o = { get stream() { a.buffer.transfer(0); return false; } };"
                   " return cps(new TextDecoder().decode(a, o));") == "");
    }

    {
        // GBK's decoder is gb18030's with the four-byte form refused, so a lead
        // byte between two `{stream: true}` calls is held, not decoded as an
        // error on the spot.
        assert(ask("var d = new TextDecoder('gbk');"
                   " return cps(d.decode(Uint8Array.of(0x81), {stream: true})) + '|' +"
                   " cps(d.decode(Uint8Array.of(0x82)));") == "|U+4E97");
    }

    {
        // And `lead digit` is the four-byte form's first two bytes, which the
        // decoder holds for gbk as it does for gb18030; the trail it refuses is
        // restored and read again, so the digit survives.
        assert(ask("var u8 = Uint8Array.of(0xa0, 0x30, 0x2b);"
                   " var one = cps(new TextDecoder('gbk').decode(u8));"
                   " var d = new TextDecoder('gbk');"
                   " var split = cps(d.decode(u8.subarray(0, 2), {stream: true}) +"
                   "                 d.decode(u8.subarray(2), {stream: true}) + d.decode());"
                   " return one + '|' + split;") == "U+FFFD U+0030 U+002B|U+FFFD U+0030 U+002B");
    }

    {
        // A byte that ends an incomplete UTF-8 sequence is reprocessed in the
        // same call: 0x41 is not a continuation byte, so U+FFFD comes out now
        // and the 0x41 with it.
        assert(ask("var d = new TextDecoder();"
                   " var first = d.decode(Uint8Array.of(0xf0, 0x9f), {stream: true});"
                   " var second = d.decode(Uint8Array.of(0x41), {stream: true});"
                   " return cps(first) + '|' + cps(second) + '|' + cps(d.decode());") ==
               "|U+FFFD U+0041|");
    }

    {
        // ISO-2022-JP's mode is cleared by a fatal throw like every other piece
        // of decoder state: `ESC ( J` put it in Roman, 0xFF made it throw in
        // stream mode, and the next call starts in ASCII and reads 0x7E as
        // U+007E. This block was written the other way round in Phase 1337
        // (U+203E), on the vendored copy of 13 November 2026; the standard made
        // a throw reset the decoder on 18 November and upstream rewrote the
        // subtest on the 20th, so Phase 1357 re-vendored the file and turned
        // this round (finding 1357).
        assert(ask("var d = new TextDecoder('iso-2022-jp', {fatal: true});"
                   " var before = cps(d.decode(Uint8Array.of(0x7e)));"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x1b, 0x28, 0x4a, 0xff), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " var after = cps(d.decode(Uint8Array.of(0x7e)));"
                   " return before + '|' + threw + '|' + after;") == "U+007E|TypeError|U+007E");
        assert(ask("var d = new TextDecoder('iso-2022-jp', {fatal: true});"
                   " var before = cps(d.decode(Uint8Array.of(0x42)));"
                   " var threw = '';"
                   " try { d.decode(Uint8Array.of(0x1b, 0x28, 0x49, 0xff), {stream: true}); }"
                   " catch (e) { threw = e.name; }"
                   " var after = cps(d.decode(Uint8Array.of(0x42)));"
                   " return before + '|' + threw + '|' + after;") == "U+0042|TypeError|U+0042");
    }

    {
        // Controls, which read the same on `main` `1c5fed9`: a fresh decoder is
        // ASCII, and a mode set inside one decode does not leak into the next
        // one that starts after it.
        assert(ask("var d = new TextDecoder('iso-2022-jp');"
                   " return cps(d.decode(Uint8Array.of(0x1b, 0x28, 0x4a, 0x7e))) + '|' +"
                   " cps(d.decode(Uint8Array.of(0x7e)));") == "U+203E|U+007E");
        assert(ask("var u8 = Uint8Array.of(0xf0, 0x9f, 0x41);"
                   " return cps(new TextDecoder().decode(u8));") == "U+FFFD U+0041");
    }
}
