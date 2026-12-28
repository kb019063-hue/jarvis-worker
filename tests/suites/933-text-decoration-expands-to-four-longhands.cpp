// Phase 933, finding 933: `text-decoration` sets four longhands, and the
// fourth is serialised with them — the full review of the row
// docs/tasks/814-text-decoration-misses-its-thickness.md, which Phase 838's
// phase doc left open for exactly this. Every reference value below was
// measured in jsdom 31.0.0 and Chromium 158.0; the two agree on each one.
// Phase 838's suite pins the computed side; this one pins the declaration
// and the `CSSStyleDeclaration` side the row names.
//
// The shorthand sets four longhands (the reset values are `auto`, `solid`
// and `currentcolor`) and serialises in line, thickness, style, colour
// order, omitting the initial components and writing `none` when none is
// left — so `underline` reads `underline`, with no thickness nobody set,
// while `2px dotted red underline` reads `underline 2px dotted red`. A
// written `none` takes the whole line slot (`none 2px` reads `2px`). The
// line words themselves are written in their canonical order, in the
// shorthand and the longhand both (`line-through underline` reads
// `underline line-through`; `blink line-through overline underline` reads
// `underline overline line-through blink`). `spelling-error` and
// `grammar-error` are alternatives to that list, each alone in the line
// slot: `text-decoration: spelling-error 2px red` is accepted, and
// `spelling-error grammar-error` or `spelling-error underline` is refused
// by both references. A value that misses the grammar is stored by nobody.
//
// Not pinned here, and why: the longhand read of a component the shorthand
// left at its initial value — Chromium answers `initial` where jsdom
// answers the initial value (`solid`, `currentcolor`, `auto`), so the two
// references disagree on the question and the engine follows jsdom; and
// the `cssText` left after `removeProperty` of one longhand of a set
// shorthand, where jsdom writes the untouched components as their initial
// values and Chromium writes `initial`.
//
// The pins run over three documents; each reads the computed style of far
// fewer than thirty-five elements.
TEST(text_decoration_expands_to_four_longhands) {
    using namespace litebird;

    auto cs = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };
    auto decl = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "document.getElementById('";
        script += id;
        script += "').style.getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };
    auto css_text = [](JsInterpreter& js, const char* id) {
        std::string script = "document.getElementById('";
        script += id;
        script += "').style.cssText";
        return js.eval(script).to_string();
    };
    auto length = [](JsInterpreter& js, const char* id) {
        std::string script = "String(document.getElementById('";
        script += id;
        script += "').style.length)";
        return js.eval(script).to_string();
    };
    auto run = [](JsInterpreter& js, const char* code) { js.eval(code); };

    // The shorthand's expansion and its serialisation.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><title>933</title></head><body>"
            "<div id=a style='text-decoration:underline'></div>"
            "<div id=b style='text-decoration:underline 2px solid red'></div>"
            "<div id=c style='text-decoration:2px underline'></div>"
            "<div id=d style='text-decoration:2px dotted red underline'></div>"
            "<div id=e style='text-decoration:overline underline line-through wavy'></div>"
            "<div id=f style='text-decoration:underline solid currentcolor auto'></div>"
            "<div id=g style='text-decoration:underline 2.0px'></div>"
            "<div id=h style='text-decoration:none 2px'></div>"
            "<div id=i style='text-decoration:red'></div>"
            "</body></html>");
        js.notify_document_loaded();

        // One written, one set: the serialisation writes no thickness
        // nobody set, and four longhands are set all the same.
        assert(css_text(js, "a") == "text-decoration: underline;");
        assert(decl(js, "a", "text-decoration") == "underline");
        assert(length(js, "a") == "4");
        assert(decl(js, "a", "text-decoration-line") == "underline");
        assert(cs(js, "a", "text-decoration") == "underline");

        // Line, thickness, style, colour — the initial `solid` is omitted.
        assert(css_text(js, "b") == "text-decoration: underline 2px red;");
        assert(decl(js, "b", "text-decoration") == "underline 2px red");
        assert(decl(js, "b", "text-decoration-thickness") == "2px");
        assert(decl(js, "b", "text-decoration-color") == "red");
        assert(cs(js, "b", "text-decoration") == "underline 2px rgb(255, 0, 0)");

        // The order is canonical, whatever order the parts were written in.
        assert(css_text(js, "c") == "text-decoration: underline 2px;");
        assert(css_text(js, "d") == "text-decoration: underline 2px dotted red;");

        // The line words too: `underline overline line-through`, with the
        // style after them.
        assert(css_text(js, "e") == "text-decoration: underline overline line-through wavy;");
        assert(decl(js, "e", "text-decoration-line") == "underline overline line-through");
        assert(cs(js, "e", "text-decoration") == "underline overline line-through wavy");

        // A component written as its initial value is still written, and
        // then omitted from the shorthand's text.
        assert(css_text(js, "f") == "text-decoration: underline;");
        assert(decl(js, "f", "text-decoration-thickness") == "auto");
        assert(decl(js, "f", "text-decoration-style") == "solid");
        assert(decl(js, "f", "text-decoration-color") == "currentcolor");

        // The thickness keeps its unit's canonical text.
        assert(css_text(js, "g") == "text-decoration: underline 2px;");
        assert(decl(js, "g", "text-decoration-thickness") == "2px");

        // `none` takes the line slot alone: `none 2px` is line `none` and
        // the thickness, and the line is the one initial part omitted.
        assert(css_text(js, "h") == "text-decoration: 2px;");
        assert(cs(js, "h", "text-decoration") == "2px");

        // A colour or a thickness alone is a whole shorthand of its own.
        assert(css_text(js, "i") == "text-decoration: red;");
        assert(cs(js, "i", "text-decoration") == "rgb(255, 0, 0)");
    }

    // Resets, write-through, and the values the grammar refuses.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><title>933</title></head><body>"
            "<div id=a></div><div id=b></div><div id=c></div><div id=d></div>"
            "<div id=e></div><div id=r></div><div id=v></div>"
            "</body></html>");
        js.notify_document_loaded();

        // A later shorthand resets every longhand it covers.
        run(js, "var s = document.getElementById('a').style; "
                "s.setProperty('text-decoration', 'underline 3px dotted red'); "
                "s.setProperty('text-decoration', 'none')");
        assert(css_text(js, "a") == "text-decoration: none;");
        assert(decl(js, "a", "text-decoration") == "none");
        assert(decl(js, "a", "text-decoration-line") == "none");
        assert(cs(js, "a", "text-decoration") == "none");

        // A longhand written after the shorthand is written through to the
        // shorthand's text, in its canonical place.
        run(js, "var s = document.getElementById('b').style; "
                "s.setProperty('text-decoration', 'underline 2px'); "
                "s.setProperty('text-decoration-color', 'red')");
        assert(css_text(js, "b") == "text-decoration: underline 2px red;");
        assert(decl(js, "b", "text-decoration") == "underline 2px red");
        run(js, "var s = document.getElementById('c').style; "
                "s.setProperty('text-decoration-color', 'red'); "
                "s.setProperty('text-decoration', 'underline')");
        assert(css_text(js, "c") == "text-decoration: underline;");
        run(js, "var s = document.getElementById('d').style; "
                "s.setProperty('text-decoration', 'underline 2px red dotted'); "
                "s.setProperty('text-decoration-thickness', '3px')");
        assert(css_text(js, "d") == "text-decoration: underline 3px dotted red;");
        assert(cs(js, "d", "text-decoration") == "underline 3px dotted rgb(255, 0, 0)");

        // `!important` is written in `cssText` and read without it.
        run(js, "var s = document.getElementById('e').style; "
                "s.setProperty('text-decoration', 'underline 3px', 'important')");
        assert(css_text(js, "e") == "text-decoration: underline 3px !important;");
        assert(decl(js, "e", "text-decoration") == "underline 3px");

        // The camelCase shorthand writes what it reads.
        run(js, "var s = document.getElementById('r').style; "
                "s.textDecoration = 'underline 2px'");
        assert(decl(js, "r", "text-decoration") == "underline 2px");

        // Two thicknesses, a word the grammar has not, `none` beside a
        // line, two colours, and one line twice: refused by both
        // references and by this engine, each leaving nothing behind.
        run(js, "var s = document.getElementById('v').style; "
                "s.setProperty('text-decoration', 'underline 2px 3px')");
        assert(css_text(js, "v").empty());
        assert(length(js, "v") == "0");
        run(js, "document.getElementById('v').style.setProperty('text-decoration', 'underline bogus')");
        assert(css_text(js, "v").empty());
        run(js, "document.getElementById('v').style.setProperty('text-decoration', 'underline none')");
        assert(css_text(js, "v").empty());
        run(js, "document.getElementById('v').style.setProperty('text-decoration', 'red blue')");
        assert(css_text(js, "v").empty());
        run(js, "document.getElementById('v').style.setProperty('text-decoration', 'underline underline')");
        assert(css_text(js, "v").empty());
    }

    // The four longhands themselves: the line slot's own grammar, and the
    // shorthand re-formed from the longhands when all four are present.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><title>933</title></head><body>"
            "<div id=a></div><div id=b></div><div id=c></div><div id=d></div>"
            "<div id=e></div><div id=f></div><div id=g></div><div id=h></div>"
            "<div id=v></div>"
            "</body></html>");
        js.notify_document_loaded();

        // Longhands alone stay longhands, and the shorthand property reads
        // empty where the computed one re-forms it from them.
        run(js, "var s = document.getElementById('a').style; "
                "s.setProperty('text-decoration-line', 'underline'); "
                "s.setProperty('text-decoration-thickness', '2px')");
        assert(css_text(js, "a") == "text-decoration-line: underline; text-decoration-thickness: 2px;");
        assert(decl(js, "a", "text-decoration").empty());
        assert(length(js, "a") == "2");
        assert(cs(js, "a", "text-decoration") == "underline 2px");

        // All four present: the shorthand is re-formed in its canonical
        // text, and `item()` still answers in the order they were written.
        run(js, "var s = document.getElementById('b').style; "
                "s.setProperty('text-decoration-thickness', '2px'); "
                "s.setProperty('text-decoration-color', 'red'); "
                "s.setProperty('text-decoration-line', 'underline'); "
                "s.setProperty('text-decoration-style', 'dotted')");
        assert(css_text(js, "b") == "text-decoration: underline 2px dotted red;");
        assert(decl(js, "b", "text-decoration") == "underline 2px dotted red");
        assert(js.eval("document.getElementById('b').style.item(0)").to_string() == "text-decoration-thickness");
        assert(js.eval("document.getElementById('b').style.item(3)").to_string() == "text-decoration-style");

        // The line longhand's words are written in canonical order too.
        run(js, "document.getElementById('c').style.setProperty('text-decoration-line', 'line-through underline')");
        assert(css_text(js, "c") == "text-decoration-line: underline line-through;");
        assert(decl(js, "c", "text-decoration-line") == "underline line-through");
        assert(cs(js, "c", "text-decoration-line") == "underline line-through");
        run(js, "document.getElementById('d').style.setProperty('text-decoration-line', "
                "'blink line-through overline underline')");
        assert(decl(js, "d", "text-decoration-line") == "underline overline line-through blink");
        assert(cs(js, "d", "text-decoration") == "underline overline line-through blink");

        // The error keywords take the line slot alone.
        run(js, "document.getElementById('e').style.setProperty('text-decoration-line', 'spelling-error')");
        assert(decl(js, "e", "text-decoration-line") == "spelling-error");
        assert(cs(js, "e", "text-decoration") == "spelling-error");
        run(js, "document.getElementById('f').style.setProperty('text-decoration', 'grammar-error')");
        assert(css_text(js, "f") == "text-decoration: grammar-error;");
        assert(decl(js, "f", "text-decoration-line") == "grammar-error");
        assert(length(js, "f") == "4");
        assert(cs(js, "f", "text-decoration") == "grammar-error");
        run(js, "document.getElementById('g').style.setProperty('text-decoration', 'spelling-error 2px red')");
        assert(css_text(js, "g") == "text-decoration: spelling-error 2px red;");
        assert(decl(js, "g", "text-decoration-line") == "spelling-error");
        assert(decl(js, "g", "text-decoration-thickness") == "2px");
        assert(decl(js, "g", "text-decoration-color") == "red");
        assert(cs(js, "g", "text-decoration") == "spelling-error 2px rgb(255, 0, 0)");
        run(js, "document.getElementById('h').style.setProperty('text-decoration', '2px spelling-error')");
        assert(css_text(js, "h") == "text-decoration: spelling-error 2px;");

        // An error keyword beside any other line word is refused, in the
        // longhand and the shorthand both.
        run(js, "document.getElementById('v').style.setProperty('text-decoration-line', 'spelling-error grammar-error')");
        assert(css_text(js, "v").empty());
        run(js, "document.getElementById('v').style.setProperty('text-decoration-line', 'spelling-error underline')");
        assert(css_text(js, "v").empty());
        run(js, "document.getElementById('v').style.setProperty('text-decoration', 'underline spelling-error')");
        assert(css_text(js, "v").empty());
    }
}
