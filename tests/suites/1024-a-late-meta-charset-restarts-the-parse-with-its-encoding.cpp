// Phase 1024, finding 1024: a `<meta charset>` the 1024-byte encoding prescan
// window never reaches still changes the document's encoding (HTML §13.2.6.5,
// the change-the-encoding rule of the tree-construction phase): the parse asks
// for the change, the raw bytes are re-decoded with the asked encoding, and
// the parse is restarted with the new text — once, and only while no script
// element has been reached, since a fresh parse cannot keep what a script has
// already executed and written. A transport label keeps its authority over a
// late meta (the restart's own determination consults it first), and of two
// late metas the first one that names another encoding wins.
TEST(a_late_meta_charset_restarts_the_parse_with_its_encoding) {
    using namespace litebird;

    // A comment filler that keeps `<head>` in head: once in the page, so a
    // meta after it starts past byte 1024, where the prescan has stopped.
    const std::string filler = "<!-- " + std::string(600, 'x') + " -->\n";
    // 0xE4 0xE9 0xF9 are äéù in windows-1252 and three broken UTF-8 sequences.
    const std::string body_bytes = "<p>\xe4\xe9\xf9</p>";

    std::string failures;
    const auto eval = [](JsInterpreter& js, const std::string& expr) {
        return js.eval(expr).to_string();
    };
    const auto check = [&failures](const std::string& label, const std::string& got, const std::string& want) {
        if (got != want) failures += label + ": " + got + " != " + want + "; ";
    };

    // ---- the finding: without the raw bytes there is no restart ----
    // The meta sits past the prescan window, so the load decodes the bytes as
    // UTF-8: the document keeps the transport encoding and the text it builds
    // is three replacement characters.
    std::string raw = "<!doctype html><html><head><title>t</title>" + filler + filler +
                      "<meta charset=\"windows-1252\"></head><body>" + body_bytes + "</body></html>";
    {
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"));
        check("no restart keeps UTF-8", eval(page.js, "document.characterSet"), "UTF-8");
        check("no restart loses the text", eval(page.js, "document.querySelector('p').textContent.length"), "3");
    }

    // ---- the fix: with the raw bytes the parse is restarted ----
    {
        TestPage page;
        page.load(HtmlParser::decode_bytes(raw, "", "UTF-8"), raw);
        check("restart changes the encoding", eval(page.js, "document.characterSet"), "windows-1252");
        check("restarted text", eval(page.js, "document.querySelector('p').textContent"),
              "\xc3\xa4\xc3\xa9\xc3\xb9");
        // The re-parse's tree is the page: it built the title and the meta.
        check("restart rebuilt the page", eval(page.js, "document.title"), "t");
        check("one meta element", eval(page.js, "document.querySelectorAll('meta').length"), "1");
    }

    // ---- a late meta in the body asks for the change too ----
    // This is the standard's rule (§13.2.6.5 asks at the insertion of a meta
    // wherever the tree builder makes one), and the suite pins it. The
    // browser, probed, does not take a meta in the body past the first
    // thousand bytes — that divergence is put to the person to rule on, and
    // if the ruling is the browser's, this block changes with it.
    {
        const std::string in_body = "<!doctype html><html><head><title>t</title></head><body>" + filler + filler +
                                    "<meta charset=\"windows-1252\">" + body_bytes + "</body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(in_body, "", "UTF-8"), in_body);
        check("body meta restarts", eval(page.js, "document.characterSet"), "windows-1252");
        check("body meta text", eval(page.js, "document.querySelector('p').textContent"),
              "\xc3\xa4\xc3\xa9\xc3\xb9");
    }

    // ---- a transport label keeps its authority over a late meta ----
    // The header says windows-1252; the late meta says koi8-r, where 0xE4 is
    // Cyrillic Д. The header settles the confidence (§13.2.3.1), and a
    // certain encoding is the document's own: the late meta cannot change it.
    {
        const std::string with_header = "<!doctype html><html><head><title>t</title>" + filler + filler +
                                        "<meta charset=\"koi8-r\"></head><body><p>\xe4</p></body></html>";
        TestPage page;
        std::string resolved;
        bool certain = false;
        const std::string decoded = HtmlParser::decode_bytes(with_header, "windows-1252", "UTF-8", &resolved, &certain);
        page.document().set_character_set(resolved);
        page.document().set_encoding_confidence_certain(certain);
        page.js.load_page(decoded, true, nullptr, &with_header, "windows-1252");
        page.js.notify_document_loaded();
        check("header keeps authority", eval(page.js, "document.characterSet"), "windows-1252");
        check("header's text", eval(page.js, "document.querySelector('p').textContent"), "\xc3\xa4");
    }

    // ---- an encoding the prescan found keeps its authority too ----
    // The early meta sits inside the 1024-byte prescan window, so the load
    // decodes the bytes with windows-1252 already: the confidence is certain
    // before the parse begins, and the late meta cannot change it — the
    // first parse's tree stands.
    {
        const std::string early_and_late = "<!doctype html><html><head><meta charset=\"windows-1252\"><title>t</title>" +
                                           filler + filler +
                                           "<meta charset=\"koi8-r\"></head><body><p>\xe4</p></body></html>";
        TestPage page;
        std::string resolved;
        bool certain = false;
        const std::string decoded = HtmlParser::decode_bytes(early_and_late, "", "UTF-8", &resolved, &certain);
        page.document().set_character_set(resolved);
        page.document().set_encoding_confidence_certain(certain);
        page.js.load_page(decoded, true, nullptr, &early_and_late);
        page.js.notify_document_loaded();
        check("prescan keeps authority", eval(page.js, "document.characterSet"), "windows-1252");
        check("prescan's text", eval(page.js, "document.querySelector('p').textContent"), "\xc3\xa4");
    }

    // ---- of two late metas, the first that names another encoding wins ----
    {
        const std::string two = "<!doctype html><html><head><title>t</title>" + filler +
                                "<meta charset=\"windows-1252\">" + filler +
                                "<meta charset=\"koi8-r\"></head><body><p>\xe4</p></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(two, "", "UTF-8"), two);
        check("first late meta wins", eval(page.js, "document.characterSet"), "windows-1252");
        check("first late meta's text", eval(page.js, "document.querySelector('p').textContent"), "\xc3\xa4");
    }

    // ---- the last of a repeated name is the one the change reads ----
    // The token keeps what was written, and the browser reads the change on
    // the second `charset` of `<meta charset="koi8-r" charset="windows-1252">`;
    // the element itself keeps the first, as the spec's attribute rule has it.
    {
        const std::string dup = "<!doctype html><html><head><title>t</title>" + filler + filler +
                                "<meta charset=\"koi8-r\" charset=\"windows-1252\"></head><body><p>\xe4\xe9\xf9</p></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(dup, "", "UTF-8"), dup);
        check("the second charset changes the encoding", eval(page.js, "document.characterSet"), "windows-1252");
        check("the element keeps the first charset",
              eval(page.js, "document.querySelector('meta').getAttribute('charset')"), "koi8-r");
        check("second charset's text", eval(page.js, "document.querySelector('p').textContent"),
              "\xc3\xa4\xc3\xa9\xc3\xb9");
    }

    // ---- a link's query is written in the document's encoding ----
    // §"resolve a URL" hands the document's encoding to the URL parser, and
    // the query state's "percent-encode after encoding" turns the query's
    // characters into bytes in it: in a windows-1252 document an early meta
    // makes `?q=äéù` read as `?q=%E4%E9%F9`, where UTF-8 wrote `%C3%A4…`.
    {
        const std::string early = "<!doctype html><html><head><meta charset=\"windows-1252\"><title>t</title>" +
                                  filler + "</head><body><a id=a href=\"?q=\xe4\xe9\xf9\">l</a></body></html>";
        TestPage page;
        std::string resolved;
        bool certain = false;
        const std::string decoded = HtmlParser::decode_bytes(early, "windows-1252", "UTF-8", &resolved, &certain);
        page.document().set_character_set(resolved);
        page.document().set_encoding_confidence_certain(certain);
        page.js.load_page(decoded);
        page.js.notify_document_loaded();
        check("an early meta's document encodes the query in 1252",
              eval(page.js, "document.getElementById('a').search"), "?q=%E4%E9%F9");
    }
    {
        // The late meta's document: the restart made it windows-1252, and the
        // link was written in UTF-8 bytes, so the attribute reads as the
        // mojibake string a 1252 decoder makes of UTF-8 bytes — and the query
        // re-encodes exactly those characters back to windows-1252 bytes,
        // which is the browser's answer byte for byte.
        const std::string late = "<!doctype html><html><head><title>t</title>" + filler + filler +
                                 "<meta charset=\"windows-1252\"></head><body><a id=a href=\"?q=\xc3\xa4\xc3\xa9\xc3\xb9\">l</a></body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(late, "", "UTF-8"), late);
        check("a restarted document keeps its encoding",
              eval(page.js, "document.characterSet"), "windows-1252");
        check("the restarted document encodes the query in 1252",
              eval(page.js, "document.getElementById('a').search"), "?q=%C3%A4%C3%A9%C3%B9");
    }

    // ---- the encodings the standard treats apart, asked as the trial asks ----
    // Chromium 158's answers, held to byte for byte. A document whose
    // encoding is UTF-16BE or UTF-16LE encodes its query in UTF-8 (the
    // Encoding Standard's output-encoding rule: UTF-16 and `replacement`
    // have no encoders); a character an encoding cannot carry is written as
    // `&#N;` in the query, N the decimal code point; `new URL` takes no
    // encoding override and is UTF-8 everywhere.
    {
        TestPage page;
        page.document().set_character_set("UTF-16BE");
        page.load("<!doctype html><html><head><title>t</title></head><body>"
                  "<a id=a href=\"?q=\xc3\xa4\xc3\xa9\xc3\xb9\">l</a>"
                  "<form id=f action=\"?q=\xc3\xa4\xc3\xa9\xc3\xb9\"></form></body></html>");
        check("a UTF-16BE document encodes the query in UTF-8",
              eval(page.js, "document.getElementById('a').search"), "?q=%C3%A4%C3%A9%C3%B9");
        check("a UTF-16BE document's form encodes in UTF-8",
              eval(page.js, "document.getElementById('f').action"),
              page.document().url() + "?q=%C3%A4%C3%A9%C3%B9");
    }
    {
        TestPage page;
        page.document().set_character_set("UTF-16LE");
        page.load("<!doctype html><html><head><title>t</title></head><body>"
                  "<a id=a href=\"?q=\xc3\xa4\xc3\xa9\xc3\xb9\">l</a></body></html>");
        check("a UTF-16LE document encodes the query in UTF-8",
              eval(page.js, "document.getElementById('a').search"), "?q=%C3%A4%C3%A9%C3%B9");
    }
    {
        TestPage page;
        page.document().set_character_set("windows-1252");
        page.load("<!doctype html><html><head><title>t</title></head><body><a id=a href=\"?q=x\">l</a></body></html>");
        page.js.eval("document.getElementById('a').href = '?q=\\u2603'");
        check("a character windows-1252 cannot carry is &#N; in the query",
              eval(page.js, "document.getElementById('a').search"), "?q=%26%239731%3B");
        page.js.eval("document.getElementById('a').href = '?q=\\u00e9'");
        check("one it can carry is one byte", eval(page.js, "document.getElementById('a').search"), "?q=%E9");
    }
    {
        TestPage page;
        page.document().set_character_set("x-user-defined");
        page.load("<!doctype html><html><head><title>t</title></head><body><a id=a href=\"?q=x\">l</a></body></html>");
        page.js.eval("document.getElementById('a').href = '?q=\\u00e9'");
        check("x-user-defined cannot carry é either",
              eval(page.js, "document.getElementById('a').search"), "?q=%26%23233%3B");
    }
    {
        TestPage page;
        page.document().set_character_set("GBK");
        page.load("<!doctype html><html><head><title>t</title></head><body><a id=a href=\"?q=x\">l</a></body></html>");
        page.js.eval("document.getElementById('a').href = '?q=\\u00e9'");
        check("GBK carries é in two bytes", eval(page.js, "document.getElementById('a').search"), "?q=%A8%A6");
    }
    {
        TestPage page;
        page.document().set_character_set("ISO-2022-JP");
        page.load("<!doctype html><html><head><title>t</title></head><body><a id=a href=\"?q=x\">l</a></body></html>");
        page.js.eval("document.getElementById('a').href = '?q=\\u00e9'");
        check("ISO-2022-JP cannot carry é", eval(page.js, "document.getElementById('a').search"),
              "?q=%26%23233%3B");
    }
    {
        // `new URL` takes no encoding override: whatever the document's
        // encoding, the constructor is UTF-8 — the browser's answer in every
        // one of the seven.
        TestPage page;
        page.document().set_character_set("windows-1252");
        page.load("<!doctype html><html><head><title>t</title></head><body></body></html>");
        check("new URL is UTF-8 in a 1252 document",
              eval(page.js, "new URL('?q=\\u00e9', document.baseURI).search"), "?q=%C3%A9");
    }
    {
        // `replacement` cannot be asked in a page (its decoder replaces the
        // page's every byte, so no script runs), but the rule is the same:
        // its output encoding is UTF-8, and the query layer asks for it.
        TestPage page;
        page.document().set_character_set("replacement");
        page.load("<!doctype html><html><head><title>t</title></head><body>"
                  "<a id=a href=\"?q=\xc3\xa4\">l</a></body></html>");
        check("a replacement document encodes the query in UTF-8",
              eval(page.js, "document.getElementById('a').search"), "?q=%C3%A4");
    }

    // ---- a script that has been reached refuses the change ----
    // The meta asks, but a script element follows it in the parse: a fresh
    // parse cannot keep what the script has executed and written, so there is
    // no restart — the script ran once, the transport encoding stands, and
    // the page keeps the text the first parse built.
    {
        const std::string with_script = "<!doctype html><html><head>" + filler + filler +
                                        "<meta charset=\"windows-1252\">" +
                                        "<script>window.__runs = (window.__runs || 0) + 1;</script></head>" +
                                        "<body>" + body_bytes + "</body></html>";
        TestPage page;
        page.load(HtmlParser::decode_bytes(with_script, "", "UTF-8"), with_script);
        check("a reached script refuses the change", eval(page.js, "document.characterSet"), "UTF-8");
        check("the script ran once", eval(page.js, "window.__runs"), "1");
        check("no restart keeps the broken text",
              eval(page.js, "document.querySelector('p').textContent.length"), "3");
    }

    assert(failures.empty());
}
