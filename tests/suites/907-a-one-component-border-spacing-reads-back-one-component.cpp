// Phase 907, finding 907: a border-spacing is read back with the components
// it was written with. Every reference value below was measured in jsdom
// 31.0.0 and Chromium 158.0; the two agree on each one. One component reads
// back one (`5px` is `5px`, not `5px 5px`), two read back two (`5px 3px`),
// and the two read back one when they resolve to the same pixels (`3px 3px`
// is `3px`, `1em 16px` is `16px`) or carry the same canonical text (`5.0px
// 5px` is `5px`, `0 0px` is `0px`). A zero length keeps its unit (`0` is
// `0px`, `0em 0px` reads `0em 0px`), a negative one refuses the whole
// declaration, and a `calc()` that resolves below zero computes `0px`.
//
// Not pinned here, and why: the declaration's echo of a `calc()` with more
// than one term keeps the written order where both references write a
// canonical form (`calc(10px + 2em)` reads `calc(2em + 10px)`,
// `calc(2em + 2em)` reads `calc(4em)`) — that is the row in
// docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md; and a
// `var()` or `env()` computes to the text that was written where both
// references fall back to the initial `0px` — the row "var() is answered as
// the text that was written". The computed value of every one of those is
// pinned here anyway.
//
// The pins run over four documents: one document that reads the computed
// style of thirty-five elements leaves a later transfer's ArrayBuffer whole
// (docs/tasks/840-a-transferred-arraybuffer-stays-whole-after-thirty-five-computed-reads.md);
// each here reads fewer.
TEST(a_one_component_border_spacing_reads_back_one_component) {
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

    // The component count: one in, one out; two in, two out.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>907</title></head><body>"
        "<div id=a style='border-spacing:5px'></div>"
        "<div id=b style='border-spacing:3px 3px'></div>"
        "<div id=c style='border-spacing:5px 3px'></div>"
        "<div id=d style='border-spacing:0'></div>"
        "<div id=e style='border-spacing:0 0'></div>"
        "<div id=f style='border-spacing:0px 0px'></div>"
        "<div id=g style='border-spacing:5px 0'></div>"
        "<div id=h style='border-spacing:0 3px'></div>"
        "<div id=i style='border-spacing:5em'></div>"
        "<div id=j style='border-spacing:5em 2em'></div>"
        "<div id=k style='border-spacing:5em 5em'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(cs(js, "a", "border-spacing") == "5px");
    assert(decl(js, "a", "border-spacing") == "5px");
    assert(cs(js, "b", "border-spacing") == "3px");
    assert(decl(js, "b", "border-spacing") == "3px");
    assert(cs(js, "c", "border-spacing") == "5px 3px");
    assert(decl(js, "c", "border-spacing") == "5px 3px");
    // A zero length reads back with its unit, one component or two written.
    assert(cs(js, "d", "border-spacing") == "0px");
    assert(decl(js, "d", "border-spacing") == "0px");
    assert(cs(js, "e", "border-spacing") == "0px");
    assert(decl(js, "e", "border-spacing") == "0px");
    assert(cs(js, "f", "border-spacing") == "0px");
    assert(decl(js, "f", "border-spacing") == "0px");
    assert(cs(js, "g", "border-spacing") == "5px 0px");
    assert(decl(js, "g", "border-spacing") == "5px 0px");
    assert(cs(js, "h", "border-spacing") == "0px 3px");
    assert(decl(js, "h", "border-spacing") == "0px 3px");
    // A unit keeps its text in the declaration and resolves in the read-back.
    assert(cs(js, "i", "border-spacing") == "80px");
    assert(decl(js, "i", "border-spacing") == "5em");
    assert(cs(js, "j", "border-spacing") == "80px 32px");
    assert(decl(js, "j", "border-spacing") == "5em 2em");
    assert(cs(js, "k", "border-spacing") == "80px");
    assert(decl(js, "k", "border-spacing") == "5em");
    }

    // What collapses the two into one: equal resolved pixels read one, and
    // equal canonical text declares one. A negative zero is zero.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>907</title></head><body>"
        "<div id=a style='border-spacing:1em 16px'></div>"
        "<div id=b style='border-spacing:16px 1em'></div>"
        "<div id=c style='border-spacing:5.0px 5px'></div>"
        "<div id=d style='border-spacing:0 0px'></div>"
        "<div id=e style='border-spacing:0em 0px'></div>"
        "<div id=f style='border-spacing:5px -0px'></div>"
        "<div id=g style='border-spacing:-0px -0px'></div>"
        "<div id=h style='border-spacing:-0em'></div>"
        "<div id=i style='border-spacing:5PX'></div>"
        "<div id=j style='border-spacing:  5px  '></div>"
        "<div id=k style='border-spacing:+5px'></div>"
        "</body></html>");
    js.notify_document_loaded();

    // The two compute the same pixels and read one; the two written texts
    // differ and the declaration keeps both.
    assert(cs(js, "a", "border-spacing") == "16px");
    assert(decl(js, "a", "border-spacing") == "1em 16px");
    assert(cs(js, "b", "border-spacing") == "16px");
    assert(decl(js, "b", "border-spacing") == "16px 1em");
    assert(cs(js, "c", "border-spacing") == "5px");
    assert(decl(js, "c", "border-spacing") == "5px");
    assert(cs(js, "d", "border-spacing") == "0px");
    assert(decl(js, "d", "border-spacing") == "0px");
    assert(cs(js, "e", "border-spacing") == "0px");
    assert(decl(js, "e", "border-spacing") == "0em 0px");
    assert(cs(js, "f", "border-spacing") == "5px 0px");
    assert(decl(js, "f", "border-spacing") == "5px 0px");
    assert(cs(js, "g", "border-spacing") == "0px");
    assert(decl(js, "g", "border-spacing") == "0px");
    assert(cs(js, "h", "border-spacing") == "0px");
    assert(decl(js, "h", "border-spacing") == "0em");
    assert(cs(js, "i", "border-spacing") == "5px");
    assert(decl(js, "i", "border-spacing") == "5px");
    assert(cs(js, "j", "border-spacing") == "5px");
    assert(decl(js, "j", "border-spacing") == "5px");
    assert(cs(js, "k", "border-spacing") == "5px");
    assert(decl(js, "k", "border-spacing") == "5px");
    }

    // The grammar: a negative length, a bare number, a percentage, a colour,
    // a keyword that is not one of the four, or three components refuses the
    // declaration whole, and the computed value is the initial `0px`.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>907</title></head><body>"
        "<div id=a style='border-spacing:-5px'></div>"
        "<div id=b style='border-spacing:-5px -5px'></div>"
        "<div id=c style='border-spacing:10'></div>"
        "<div id=d style='border-spacing:50%'></div>"
        "<div id=e style='border-spacing:red'></div>"
        "<div id=f style='border-spacing:5px 3px 2px'></div>"
        "<div id=g style='border-spacing:2em 2em 2em'></div>"
        "<div id=h style='border-spacing:5px 5px 5px 5px'></div>"
        "<div id=i style='border-spacing:5px, 3px'></div>"
        "<div id=j style='border-spacing:5px5px'></div>"
        "<div id=k style='border-spacing:5px 10'></div>"
        "<div id=l style='border-spacing:medium'></div>"
        "<div id=m style='border-spacing:calc(1px + 2%)'></div>"
        "<div id=n style='border-spacing:inherit'></div>"
        "<div id=o style='border-spacing:revert'></div>"
        "<div id=p style='border-spacing:initial'></div>"
        "<div id=q style='border-spacing:unset'></div>"
        "<div id=r></div>"
        "</body></html>");
    js.notify_document_loaded();

    for (const char* id : {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m"}) {
        assert(cs(js, id, "border-spacing") == "0px");
        assert(decl(js, id, "border-spacing") == "");
    }
    // The four wide keywords are stored as written and compute as the
    // initial here: nothing above declares one.
    for (const char* id : {"n", "o", "p", "q"}) {
        assert(cs(js, id, "border-spacing") == "0px");
    }
    assert(decl(js, "n", "border-spacing") == "inherit");
    assert(decl(js, "o", "border-spacing") == "revert");
    assert(decl(js, "p", "border-spacing") == "initial");
    assert(decl(js, "q", "border-spacing") == "unset");
    // Nothing was declared at all: the initial is one component of `0px`.
    assert(cs(js, "r", "border-spacing") == "0px");
    // The same value through the other two doors reads back the same.
    js.eval("var r = document.getElementById('r');"
            "r.style.setProperty('border-spacing', '5px 5px');");
    assert(decl(js, "r", "border-spacing") == "5px");
    js.eval("document.getElementById('r').style.borderSpacing = '7px 7px';");
    assert(decl(js, "r", "border-spacing") == "7px");
    js.eval("document.getElementById('r').style.cssText = 'border-spacing: 9px 8px';");
    assert(decl(js, "r", "border-spacing") == "9px 8px");
    assert(cs(js, "r", "border-spacing") == "9px 8px");
    }

    // A calculation: what it resolves to is pinned, both components clamped
    // at zero (a stored `calc(10px - 2em)` computes `0px` in both
    // references). The declaration's echo of a many-term `calc()` is the
    // other row's (see the header).
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>907</title></head><body>"
        "<div id=a style='border-spacing:calc(10px + 2em)'></div>"
        "<div id=b style='border-spacing:calc(2em + 10px)'></div>"
        "<div id=c style='border-spacing:calc(10px + 2em) calc(10px + 2em)'></div>"
        "<div id=d style='border-spacing:calc(10px + 2em) 42px'></div>"
        "<div id=e style='border-spacing:calc(10px + 2em) 3px'></div>"
        "<div id=f style='border-spacing:3px calc(10px + 2em)'></div>"
        "<div id=g style='border-spacing:calc(1px)'></div>"
        "<div id=h style='border-spacing:calc(1px) calc(1px)'></div>"
        "<div id=i style='border-spacing:CALC(1px)'></div>"
        "<div id=j style='border-spacing:calc( 1px )'></div>"
        "<div id=k style='border-spacing:calc(-5px)'></div>"
        "<div id=l style='border-spacing:calc(10px - 2em)'></div>"
        "<div id=m style='border-spacing:5px calc(10px - 2em)'></div>"
        "<div id=n style='border-spacing:calc(10px - 2em) calc(10px - 2em)'></div>"
        "<div id=o style='border-spacing:calc(2em - 10px) calc(10px - 2em)'></div>"
        "<div id=p style='border-spacing:calc(-5px) calc(1px)'></div>"
        "<div id=q style='border-spacing:calc(0px - 5px)'></div>"
        "<div id=r style='border-spacing:calc(2em*2)'></div>"
        "<div id=s style='border-spacing:var(--x)'></div>"
        "<div id=t style='border-spacing:env(safe-area-inset-top)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(cs(js, "a", "border-spacing") == "42px");
    assert(cs(js, "b", "border-spacing") == "42px");
    assert(decl(js, "b", "border-spacing") == "calc(2em + 10px)");
    assert(cs(js, "c", "border-spacing") == "42px");
    assert(cs(js, "d", "border-spacing") == "42px");
    assert(cs(js, "e", "border-spacing") == "42px 3px");
    assert(cs(js, "f", "border-spacing") == "3px 42px");
    // A one-term calculation is its own canonical form, and two of them
    // collapse as any two equal components do.
    assert(cs(js, "g", "border-spacing") == "1px");
    assert(decl(js, "g", "border-spacing") == "calc(1px)");
    assert(cs(js, "h", "border-spacing") == "1px");
    assert(decl(js, "h", "border-spacing") == "calc(1px)");
    assert(cs(js, "i", "border-spacing") == "1px");
    assert(decl(js, "i", "border-spacing") == "calc(1px)");
    assert(cs(js, "j", "border-spacing") == "1px");
    assert(decl(js, "j", "border-spacing") == "calc(1px)");
    // A negative term inside a `calc()` is stored and clamps at computed.
    assert(cs(js, "k", "border-spacing") == "0px");
    assert(decl(js, "k", "border-spacing") == "calc(-5px)");
    assert(cs(js, "l", "border-spacing") == "0px");
    assert(cs(js, "m", "border-spacing") == "5px 0px");
    assert(cs(js, "n", "border-spacing") == "0px");
    assert(cs(js, "o", "border-spacing") == "22px 0px");
    assert(cs(js, "p", "border-spacing") == "0px 1px");
    assert(decl(js, "p", "border-spacing") == "calc(-5px) calc(1px)");
    assert(cs(js, "q", "border-spacing") == "0px");
    assert(cs(js, "r", "border-spacing") == "64px");
    // A `var()` and an `env()` are stored as written — what they compute to
    // is the "var() is answered as the text that was written" row's.
    assert(decl(js, "s", "border-spacing") == "var(--x)");
    assert(decl(js, "t", "border-spacing") == "env(safe-area-inset-top)");
    }

    // The UA sheet's `table { border-spacing: 2px 2px }`, an initial value
    // of one `0px`, and inheritance: a cell takes its table's spacing.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>907</title></head><body>"
        "<div id=a></div>"
        "<table id=b><tr><td id=c></td></tr></table>"
        "<table id=d style='border-spacing:5px 3px'><tr><td id=e></td></tr></table>"
        "<table id=f style='border-spacing:5px'><tr><td><div id=g></div></td></tr></table>"
        "<table id=h style='border-spacing:5px'></table>"
        "</body></html>");
    js.notify_document_loaded();

    assert(cs(js, "a", "border-spacing") == "0px");
    assert(cs(js, "b", "border-spacing") == "2px");
    assert(cs(js, "c", "border-spacing") == "2px");
    assert(cs(js, "d", "border-spacing") == "5px 3px");
    assert(decl(js, "d", "border-spacing") == "5px 3px");
    assert(cs(js, "e", "border-spacing") == "5px 3px");
    assert(cs(js, "f", "border-spacing") == "5px");
    assert(cs(js, "g", "border-spacing") == "5px");
    assert(cs(js, "h", "border-spacing") == "5px");
    assert(decl(js, "h", "border-spacing") == "5px");
    }
}
