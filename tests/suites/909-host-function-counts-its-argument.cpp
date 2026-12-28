// Phase 909, finding 909: `:host(arg)` has the specificity CSS Shadow 1 §3.1
// gives it, a pseudo-class plus the specificity of its argument.
//
// The layout resolver counted `:host(.a)` as one class, so in a shadow root
// `:host(.a){color:rgb(2,2,2)}` lost to `:host{color:rgb(1,1,1)}` when it was
// written after it, on an element whose class list held `a`. Chromium 158 and
// jsdom 31 paint rgb(2, 2, 2) in both orders (the task row, which measured it).
//
// The expected winners below are the standard's counts: `:host` is (0,1,0),
// `:host(.a)` is (0,2,0), `:host(#h)` is (1,1,0), `:host(.a.b)` is (0,3,0).
// Each row is asked in both orders, so a row decided by specificity has one
// answer and a row decided by order has two.
static void context_rows();

TEST(host_function_counts_its_argument) {
    struct Row {
        const char* name;
        const char* a;   // the rule painted rgb(1, 1, 1)
        const char* b;   // the rule painted rgb(2, 2, 2)
        int ab;          // the winner with a written first
        int ba;          // the winner with b written first
    };
    // The host is `<div id=h class="a b">` with an open shadow root.
    auto winner = [](const std::string& shadow_css) -> int {
        auto doc = HtmlParser::parse("<!doctype html><html><body><div id=h class=\"a b\"></div></body></html>");
        auto el = doc->get_element_by_id("h");
        assert(el);
        el->attach_shadow("open");
        el->shadow_root()->add_stylesheet(shadow_css);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        const ComputedStyle style = resolver.resolve_style(el, nullptr);
        if (style.color == Color(1, 1, 1)) return 1;
        if (style.color == Color(2, 2, 2)) return 2;
        return 0;
    };

    const std::vector<Row> rows = {
        // `:host` (0,1,0) against `:host(.a)` (0,2,0): the argument decides, whatever the order.
        {"host against host(.a)", ":host{color:rgb(1,1,1)}", ":host(.a){color:rgb(2,2,2)}", 2, 2},
        // `:host(#h)` (1,1,0) against `:host(.a.b)` (0,3,0): an id in the argument outranks two classes.
        {"host(#h) against host(.a.b)", ":host(#h){color:rgb(1,1,1)}", ":host(.a.b){color:rgb(2,2,2)}", 1, 1},
        // Two `:host(.a)` rules of equal specificity: the later one paints.
        {"equal host(.a) rules", ":host(.a){color:rgb(1,1,1)}", ":host(.a){color:rgb(2,2,2)}", 2, 1},
        // An argument the host does not match leaves `:host` in charge.
        {"host(.z) does not match", ":host{color:rgb(1,1,1)}", ":host(.z){color:rgb(2,2,2)}", 1, 1},
    };
    for (const Row& r : rows) {
        const std::string ab_css = std::string(r.a) + std::string(r.b);
        const std::string ba_css = std::string(r.b) + std::string(r.a);
        const int ab = winner(ab_css);
        const int ba = winner(ba_css);
        if (ab != r.ab || ba != r.ba) {
            std::fprintf(stderr, "%s: a first gives %d (want %d), b first gives %d (want %d)\n",
                         r.name, ab, r.ab, ba, r.ba);
        }
        assert(ab == r.ab);
        assert(ba == r.ba);
        context_rows();
}
}

// Context before specificity (CSS Scoping 1 §3.3). The host's own document is the
// outer tree, its shadow tree the inner. For a normal declaration the outer tree
// wins, whatever the specificity; for !important the inner tree wins. Chromium 158
// paints each row below; the rows are the Lander's probe (#909, 2026-12-08).
static void context_rows() {
    // The host is `<div id=h8 class="k">` in a document whose sheet is `doc_css`.
    auto painted = [](const std::string& doc_css, const std::string& shadow_css) -> int {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>" + doc_css +
            "</style></head><body><div id=h8 class=\"k\"></div></body></html>");
        auto el = doc->get_element_by_id("h8");
        assert(el);
        el->attach_shadow("open");
        el->shadow_root()->add_stylesheet(shadow_css);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        const ComputedStyle style = resolver.resolve_style(el, nullptr);
        return style.color.r;
    };

    // Normal, the document's id rule against the shadow's `:host(#h8.k)`: the document wins.
    assert(painted("#h8{color:rgb(9,0,0)}", ":host(#h8.k){color:rgb(1,0,0)}") == 9);
    // Normal, the document's class rule against a shadow `:host(.k)`: the document wins too.
    assert(painted(".k{color:rgb(9,0,0)}", ":host(.k){color:rgb(1,0,0)}") == 9);
    // !important, the shadow's `:host(.k)` against the document's normal id rule: the shadow wins.
    assert(painted("#h8{color:rgb(9,0,0)}", ":host(.k){color:rgb(1,0,0) !important}") == 1);
    // !important on both sides: the inner tree, the shadow's `:host`, wins.
    assert(painted("#h8{color:rgb(9,0,0) !important}", ":host{color:rgb(1,0,0) !important}") == 1);
}
