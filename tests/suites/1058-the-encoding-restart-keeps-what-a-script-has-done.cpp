// Phase 1058, finding 1058: the change-the-encoding restart keeps what a
// script has done (HTML §13.2.6.5's partial restart, the browser's). Phase
// 1024 refused the change once a script element had been reached, because
// the restart then was a fresh parse and a fresh parse cannot keep what a
// script executed and wrote. The restart is in place now: the parse
// continues on the raw bytes re-decoded from the meta on, so the script runs
// once, its element and its document.write output stand, and everything
// after the meta — scripts included — is parsed from the re-decoded text.
TEST(the_encoding_restart_keeps_what_a_script_has_done) {
    using namespace litebird;

    // A comment filler that keeps `<head>` in head: twice, so a meta after it
    // starts past byte 1024, where the prescan has stopped.
    const std::string filler = "<!-- " + std::string(600, 'x') + " -->\n";
    const std::string late_meta = "<meta charset=\"windows-1252\">";
    // 0xE4 0xE9 0xF9 are äéù in windows-1252 and three broken UTF-8 sequences.
    const std::string body_bytes = "\xe4\xe9\xf9";

    std::string failures;
    const auto eval = [](JsInterpreter& js, const std::string& expr) {
        return js.eval(expr).to_string();
    };
    const auto check = [&failures](const std::string& label, const std::string& got, const std::string& want) {
        if (got != want) failures += label + ": " + got + " != " + want + "; ";
    };

    // ---- a script before the asking meta ----
    // The script runs in the first parse, before the meta is even seen; the
    // restart continues after the meta, so nothing replays it. Its element
    // keeps the attribute it set, its document.write output stands, and the
    // tail — this script included — re-decodes.
    {
        const std::string raw = "<!doctype html><html><head><title>t</title>" + filler + filler +
                                "<script>window.__runs = (window.__runs || 0) + 1;"
                                "document.documentElement.setAttribute('data-script', 'ran');"
                                "document.write('<b id=w>W</b>');</script>" + late_meta +
                                "</head><body><p id=p>" + body_bytes + "</p>"
                                "<script>document.getElementById('p').setAttribute('data-cs', document.characterSet);"
                                "</script></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the document's encoding changed", eval(page.js, "document.characterSet"), "windows-1252");
        check("the pre-meta script ran once", eval(page.js, "window.__runs"), "1");
        check("the pre-meta script's element stands",
              eval(page.js, "document.documentElement.getAttribute('data-script')"), "ran");
        check("the write's output stands", eval(page.js, "document.getElementById('w') !== null"), "true");
        check("the written element's text", eval(page.js, "document.getElementById('w').textContent"), "W");
        check("the tail re-decoded", eval(page.js, "document.getElementById('p').textContent"),
              "\xc3\xa4\xc3\xa9\xc3\xb9");
        check("the after-meta script saw the new encoding",
              eval(page.js, "document.getElementById('p').getAttribute('data-cs')"), "windows-1252");
    }

    // ---- a script after the asking meta ----
    // The script's own bytes are re-decoded: its source is read in the new
    // encoding, so a string literal spelled in windows-1252 bytes reaches the
    // script as äéù, and the script runs exactly once.
    {
        const std::string raw = "<!doctype html><html><head><title>t</title>" + filler + filler + late_meta +
                                "<script>window.__runs = (window.__runs || 0) + 1;"
                                "window.__lit = '\xe4\xe9\xf9';"
                                "document.documentElement.setAttribute('data-script', 'ran');</script>"
                                "</head><body></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the after-meta script's encoding", eval(page.js, "document.characterSet"), "windows-1252");
        check("the after-meta script ran once", eval(page.js, "window.__runs"), "1");
        check("its source re-decoded", eval(page.js, "window.__lit"), "\xc3\xa4\xc3\xa9\xc3\xb9");
        check("it ran", eval(page.js, "document.documentElement.getAttribute('data-script')"), "ran");
    }

    // ---- what stands before the asking meta re-decodes when nothing ran ----
    // The browser reads the page again from its first byte in the asked
    // encoding when no script has executed: the bytes read so far are not
    // the same in both encodings, and nothing has run whose effects a
    // rebuild would lose. The title before the meta re-decodes with the
    // rest, and so does the paragraph before it.
    {
        const std::string raw = "<!doctype html><html><head><title>T" + body_bytes + "</title>" + filler + filler +
                                late_meta + "</head><body><p id=b>b" + body_bytes + "</p></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the document's encoding changed", eval(page.js, "document.characterSet"), "windows-1252");
        check("the title re-decoded", eval(page.js, "document.title"), "T\xc3\xa4\xc3\xa9\xc3\xb9");
        check("the paragraph before the meta re-decoded", eval(page.js, "document.getElementById('b').textContent"),
              "b\xc3\xa4\xc3\xa9\xc3\xb9");
    }

    // ---- the parse after a rewind is a whole parse ----
    // The re-parsed page walks the same rules as a fresh parse: the stack's
    // indexes of scope boundaries and special elements belong to the parse
    // that is, not to the one that was dropped — the adoption agency asks
    // them, and stale ones had it chase elements that were no longer open.
    // A page whose asking meta sits inside nested elements, with a link
    // after them, builds the shape the browser builds.
    {
        const std::string raw = "<!doctype html><html><head><title>t</title>" + filler + filler + late_meta +
                                "</head><body><p id=b>b" + body_bytes + "</p>"
                                "<div><div><span><meta charset=\"windows-1252\"></span></div></div>"
                                "<p id=p>p" + body_bytes + "</p><a id=a name=n href=\"?q=" + body_bytes +
                                "\">l</a><form></form><img></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the encoding changed", eval(page.js, "document.characterSet"), "windows-1252");
        check("the meta sits in its span in its divs",
              eval(page.js, "!!document.querySelector('div div span meta')"), "true");
        check("one span, one link", eval(page.js,
              "document.querySelectorAll('span').length + ' ' + document.querySelectorAll('a').length"), "1 1");
        check("two paragraphs, one form, one image", eval(page.js,
              "document.querySelectorAll('p').length + ' ' + document.querySelectorAll('form').length + ' ' + "
              "document.querySelectorAll('img').length"), "2 1 1");
        check("the link's query re-decoded", eval(page.js, "document.querySelector('a').getAttribute('href')"),
              "?q=\xc3\xa4\xc3\xa9\xc3\xb9");
    }

    // ---- what the script wrote before the meta is not parsed again ----
    // The written markup is part of the first parse's tree and the restart
    // continues after the meta, so the write's elements are there once — and
    // the re-decoded remainder contributes the elements after the meta only.
    {
        const std::string raw = "<!doctype html><html><head>" + filler + filler +
                                "<script>document.write('<i id=i1>a</i>');</script>" + late_meta +
                                "</head><body><i id=i2>b</i></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("one written element", eval(page.js, "document.querySelectorAll('i#i1').length"), "1");
        check("the body's element follows the write's",
              eval(page.js,
                   "Array.prototype.indexOf.call(document.querySelectorAll('i'), document.getElementById('i1'))"),
              "0");
        check("the body re-parsed once", eval(page.js, "document.querySelectorAll('i#i2').length"), "1");
    }

    // ---- once a script has run, the change is taken only where the bytes
    // ---- read so far mean the same in both encodings ----
    // The standard's on-the-fly change is safe only there; where the bytes
    // differ, a parse in which a script has executed has no road that both
    // keeps the script and reads the page again, so the change is refused —
    // the standard's "set the confidence to certain and ignore the new
    // encoding", which is what the browser answers. The title before the
    // meta does not read the same, so a body meta after a script is refused.
    {
        const std::string raw = "<!doctype html><html><head><title>T" + body_bytes + "</title>"
                                "<script>window.__runs = (window.__runs || 0) + 1;</script>" + filler + filler +
                                "</head><body><p id=p>" + body_bytes + "</p>"
                                "<meta charset=\"windows-1252\"></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the scripted body meta is refused", eval(page.js, "document.characterSet"), "UTF-8");
        check("the script ran once", eval(page.js, "window.__runs"), "1");
        check("the refused page keeps its text length",
              eval(page.js, "document.getElementById('p').textContent.length"), "3");
    }

    // ---- a meta a script writes counts as script activity ----
    // The writing script would run a second time if the page were read
    // again, so the written meta asks under the same condition as a meta
    // met after a script — and where the bytes read up to it differ, it is
    // refused.
    {
        const std::string raw = "<!doctype html><html><head><title>T" + body_bytes + "</title>"
                                "<script>document.write('<meta charset=\"windows-1252\">');</script>" + filler +
                                filler + "</head><body><p id=p>" + body_bytes + "</p></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("the written meta is refused", eval(page.js, "document.characterSet"), "UTF-8");
        check("the refused page's text length", eval(page.js, "document.getElementById('p').textContent.length"),
              "3");
    }

    // ---- without the bytes there is still no restart ----
    // A load that cannot re-decode — no raw bytes with the text — keeps the
    // transport encoding, as Phase 1024 left it.
    {
        const std::string raw = "<!doctype html><html><head><title>t</title>" + filler + filler + late_meta +
                                "</head><body><p>" + body_bytes + "</p></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"));
        check("no bytes, no restart", eval(page.js, "document.characterSet"), "UTF-8");
        check("no bytes, no restart's text", eval(page.js, "document.querySelector('p').textContent.length"), "3");
    }

    assert(failures.empty());
}
