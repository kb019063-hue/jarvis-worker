// Phase 1569, finding 1569: a rule of the document written `host::part(name)` styles the element
// of the host's shadow tree whose `part` names `name` (CSS Shadow Parts §3). Until this phase the
// selector parsed and matched nothing, in the cascade `getComputedStyle` reads and in the one
// layout paints from. Every answer here is Chromium 158's, asked over page2.html, page6.html,
// page8.html and page9.html of the phase (.scratch-next/shadow/, not committed).
//
// The outer rule is in a different context from the shadow's own rules (CSS Scoping 1 §3.3): a
// normal declaration beats them whatever their specificity, an `!important` one loses to them.
// `:hover` after `::part()` is not in this phase (the state is the part's, not the host's), so the
// rule that has it is no part rule here, as the DOM parser has it. The painted check uses
// backgrounds on blocks of a fixed size, so it does not depend on the font
// the test binary has: a background is a rectangle of its colour, in the order of the tree.
TEST(part_styles_a_shadow_tree_from_the_outer_document) {
    using namespace litebird;
    {
        TestPage page;
        page.load(
            "<!doctype html><html><head><meta charset=\"utf-8\"></head><body>"
            "<div id=\"host\"></div><div id=\"host2\"></div><div id=\"host3\"></div>"
            "<script>"
            "var r1 = document.getElementById('host').attachShadow({mode:'open'});"
            "r1.innerHTML = '<style>span{color:red} span.x{color:purple} span.y{color:orange !important}</style>"
            "<span id=\"a\" part=\"p\">a</span><span id=\"b\" class=\"x\" part=\"p\">b</span>"
            "<span id=\"c\" class=\"y\" part=\"p\">c</span>';"
            "var r2 = document.getElementById('host2').attachShadow({mode:'open'});"
            "r2.innerHTML = '<span id=\"d\" part=\"q\">d</span><span id=\"e\" part=\"q\" class=\"x\">e</span>';"
            "var r3 = document.getElementById('host3').attachShadow({mode:'open'});"
            "r3.innerHTML = '<span id=\"f\" part=\"r\">f</span><span id=\"g\" part=\"z\">g</span>';"
            "</script>"
            "<style>"
            "#host::part(p){color:blue}\n"
            "#host2::part(q){color:green}\n"
            "#host3::part(r){color:navy !important}\n"
            "#host3::part(r){color:black}\n"
            "#host3::part(z) {color:teal}\n"
            "div::part(r){color:gray}\n"
            "</style></body></html>");
        JsInterpreter& js = page.js;
        const std::string colours = js.eval(R"JS(
            function col(host, id) {
                return getComputedStyle(document.getElementById(host).shadowRoot.querySelector('#' + id)).color;
            }
            var out = [];
            out.push('a ' + col('host', 'a'));
            out.push('b ' + col('host', 'b'));
            out.push('c ' + col('host', 'c'));
            out.push('d ' + col('host2', 'd'));
            out.push('e ' + col('host2', 'e'));
            out.push('f ' + col('host3', 'f'));
            out.push('g ' + col('host3', 'g'));
            out.join('\n');
        )JS").to_string();
        const std::string expected = R"TXT(a rgb(0, 0, 255)
b rgb(0, 0, 255)
c rgb(255, 165, 0)
d rgb(0, 128, 0)
e rgb(0, 128, 0)
f rgb(0, 0, 128)
g rgb(0, 128, 128))TXT";
        if (colours != expected) std::fprintf(stderr, "COLOURS:\n%s\n--- expected:\n%s\n", colours.c_str(), expected.c_str());
        assert(colours == expected);
    }
    {
        // The painted list. Every part is a block of 20 by 10 with a background, so each is one
        // rectangle, and the rectangles stand in the order of the tree. The page is the only one
        // loaded into this interpreter: a second `load` after the empty page leaves nothing painted.
        TestPage page(TestPage::WithUrl{});
        page.load(
            "<!doctype html><html><head><meta charset=\"utf-8\"></head><body>"
            "<div id=\"host\"></div><div id=\"host2\"></div><div id=\"host3\"></div>"
            "<script>"
            "var r1 = document.getElementById('host').attachShadow({mode:'open'});"
            "r1.innerHTML = '<style>span{display:block;width:20px;height:10px;background-color:red} "
            "span.x{background-color:purple} span.y{background-color:orange !important}</style>"
            "<span id=\"a\" part=\"p\">a</span><span id=\"b\" class=\"x\" part=\"p\">b</span>"
            "<span id=\"c\" class=\"y\" part=\"p\">c</span>';"
            "var r2 = document.getElementById('host2').attachShadow({mode:'open'});"
            "r2.innerHTML = '<span id=\"d\" part=\"q\">d</span><span id=\"e\" part=\"q\" class=\"x\">e</span>';"
            "var r3 = document.getElementById('host3').attachShadow({mode:'open'});"
            "r3.innerHTML = '<span id=\"f\" part=\"r\">f</span><span id=\"g\" part=\"z\">g</span>';"
            "</script>"
            "<style>"
            "#host::part(p){background-color:blue;display:block;width:20px;height:10px}\n"
            "#host2::part(q){background-color:green;display:block;width:20px;height:10px}\n"
            "#host3::part(r){background-color:navy !important;display:block;width:20px;height:10px}\n"
            "#host3::part(r){background-color:black;display:block;width:20px;height:10px}\n"
            "#host3::part(z) {background-color:teal;display:block;width:20px;height:10px}\n"
            "div::part(r){background-color:gray;display:block;width:20px;height:10px}\n"
            "</style></body></html>");
        auto doc = std::static_pointer_cast<Document>(page.document().shared_from_this());
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const DisplayList list = DisplayList::build(root);
        std::string painted;
        for (const auto& cmd : list.commands()) {
            if (const auto* rect = std::get_if<DrawRectCommand>(&cmd)) {
                char hex[16];
                std::snprintf(hex, sizeof hex, "#%02x%02x%02x", rect->color.r, rect->color.g, rect->color.b);
                painted += std::string(hex) + "\n";
            }
        }
        const std::string expected_paint = R"TXT(#0000ff
#0000ff
#ffa500
#008000
#008000
#000080
#008080
)TXT";
        if (painted != expected_paint) std::fprintf(stderr, "PAINT:\n%s\n--- expected:\n%s\n", painted.c_str(), expected_paint.c_str());
        assert(painted == expected_paint);
    }
    {
        // What does not match: a rule whose host is not the element's host, a combinator the host
        // must satisfy, a part the host does not have, and a one-colon `:part()`, which is not a
        // pseudo-element. A `:hover` after `::part()` styles nothing while nothing is hovered.
        TestPage page;
        page.load(
            "<!doctype html><html><head><meta charset=\"utf-8\"></head><body>"
            "<div id=\"wrap\"><div id=\"host\"></div></div><div id=\"host2\"></div><div id=\"host3\"></div>"
            "<script>"
            "var r = document.getElementById('host').attachShadow({mode:'open'});"
            "r.innerHTML = '<span id=\"a\" part=\"p q\">a</span><span id=\"b\" part=\"z\">b</span><span id=\"c\" part=\"p\">c</span>';"
            "var r2 = document.getElementById('host2').attachShadow({mode:'open'});"
            "r2.innerHTML = '<span id=\"d\" part=\"p\">d</span>';"
            "var r3 = document.getElementById('host3').attachShadow({mode:'open'});"
            "r3.innerHTML = '<span id=\"e\" part=\"p\">e</span>';"
            "</script>"
            "<style>"
            "#wrap #host::part(p){color:blue}\n"
            "#host2:part(p){color:green}\n"
            "#host3::part(p):hover{color:orange}\n"
            "div::part(q){background-color:yellow}\n"
            "#host::part(missing){color:red}\n"
            "</style></body></html>");
        JsInterpreter& js = page.js;
        const std::string answers = js.eval(R"JS(
            function col(host, id) {
                var el = document.getElementById(host).shadowRoot.querySelector('#' + id);
                return getComputedStyle(el).color + ' ' + getComputedStyle(el).backgroundColor;
            }
            var out = [];
            out.push('a ' + col('host', 'a'));
            out.push('b ' + col('host', 'b'));
            out.push('c ' + col('host', 'c'));
            out.push('d ' + col('host2', 'd'));
            out.push('e ' + col('host3', 'e'));
            out.join('\n');
        )JS").to_string();
        const std::string expected = R"TXT(a rgb(0, 0, 255) rgb(255, 255, 0)
b rgb(0, 0, 0) rgba(0, 0, 0, 0)
c rgb(0, 0, 255) rgba(0, 0, 0, 0)
d rgb(0, 0, 0) rgba(0, 0, 0, 0)
e rgb(0, 0, 0) rgba(0, 0, 0, 0))TXT";
        if (answers != expected) std::fprintf(stderr, "NEGATIVE:\n%s\n--- expected:\n%s\n", answers.c_str(), expected.c_str());
        assert(answers == expected);
    }
}
