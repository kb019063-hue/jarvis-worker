// Phase 799, finding 799: a rule that styles generated content takes the
// specificity of its `:is()`, `:not()` and `:has()` arguments, and `:host()`
// is a pseudo-class plus its argument.
//
// The oracle is Chromium 158.0.8127.0 and jsdom 31.0.0, which agree on every
// row: two rules, one painting rgb(1, 1, 1) and the other rgb(2, 2, 2), and
// the winner read from `getComputedStyle(el, "::before")` (jsdom answers for
// `::before` and `::after`, Chromium for `::backdrop` too). Each row is asked
// in both orders, so a row that is decided by specificity has one answer and
// a row that is decided by order has two. The expected winner is 0 when
// neither rule applies.
TEST(generated_content_rules_take_the_specificity_of_their_arguments) {
    struct Row {
        const char* name;
        const char* a;      // the rule painted rgb(1, 1, 1)
        const char* b;      // the rule painted rgb(2, 2, 2)
        int ab;             // the winner with a written first
        int ba;             // the winner with b written first
        int which{1};       // 1 `::before`, 2 `::after`, 3 `::backdrop`
        const char* tag{"p"};
        bool sibling{false};  // a second element `#y` after `#x`
        const char* id{"x"};  // the element whose box is asked for
        bool host{false};     // the element has a shadow root
        bool own{false};      // the element's own rules, not a pseudo-element's
    };
    // `<div id=p><div id=q><p id=x class="a b">t<span>s</span></p></div></div>`
    // and, with `sibling`, `<p id=y class="a b">u<span>s</span></p>` after it.
    auto winner = [](const Row& r, bool b_first) -> int {
        const std::string box = r.own ? "" : "content:\"x\";";
        const std::string rule_a = std::string(r.a) + "{" + box + "color:rgb(1,1,1)}";
        const std::string rule_b = std::string(r.b) + "{" + box + "color:rgb(2,2,2)}";
        const std::string x = std::string("<") + r.tag + " id=x class=\"a b\">t<span>s</span></" + r.tag + ">";
        const std::string y = r.sibling ? std::string("<") + r.tag + " id=y class=\"a b\">u<span>s</span></" + r.tag + ">" : "";
        const std::string html = "<!doctype html><html><head><style>" + (b_first ? rule_b + rule_a : rule_a + rule_b) +
                                 "</style></head><body><div id=p><div id=q>" + x + y + "</div></div></body></html>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto el = doc->get_element_by_id(r.id);
        if (!el) return -1;
        if (r.host) el->attach_shadow("open");
        if (r.which == 3) {
            el->set_attribute("open", "");
            doc->set_modal_dialog(el);
            el->set_modal_dialog(true);
        }
        const ComputedStyle base = resolver.resolve_style(el, nullptr);
        const ComputedStyle style = r.own ? base
                               : r.which == 3 ? resolver.resolve_backdrop(el)
                                              : resolver.resolve_pseudo_element(el, r.which, base);
        if (style.color == Color(1, 1, 1)) return 1;
        if (style.color == Color(2, 2, 2)) return 2;
        return 0;
    };

    const std::vector<Row> rows = {
        // Part 1: the three cases of the task row. The parser's static count gives `:is()` one class
        // and does not look at its argument, so `:is(dialog)::before` beat `dialog::before` whichever was
        // written first, and `:is(#x)::before` lost to `#x::before`. Selectors 4 §17 replaces the
        // pseudo-class with its argument: (0,0,2) against (0,0,2), (1,0,1) against (1,0,1), (0,2,1)
        // against (0,2,1), and the order settles each. This engine's count holds `::before` as a class,
        // as Phase 776 recorded, so each total here is one class more than the standard's; every rule of
        // this cascade has one, and the order is the same.
        {.name = "s01", .a = "dialog::before", .b = ":is(dialog)::before", .ab = 2, .ba = 1, .which = 1, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {"s02", "#x::before", ":is(#x)::before", 2, 1},
        {"s03", ".a.b::before", ":is(.a.b)::before", 2, 1},

        // Part 2: the other functional pseudo-classes, and an argument list. `:not()` and `:has()` take
        // their most specific argument and `:where()` nothing. `:is(.zz, p)::before` is (0,1,1) on a `p`:
        // the most specific argument, *matched or not*, where Phase 776's lambda took the one that matches.
        // Rows whose second rule cannot match say 1 in both orders.
        {"s04", "div::before", ":not(dialog)::before", 2, 2},
        {"s05", "#x::before", ":where(#x)::before", 1, 1},
        {"s06", "div::before", ":has(span)::before", 2, 2},
        {"s07", "#x::before", ":not(#q)::before", 2, 1},
        {"s08", "#x::before", ":is(#x, .zz)::before", 2, 1},
        {"s09", ".a::before", ":is(.a, #x)::before", 2, 2},
        {"s10", "p::before", ":is(.zz, p)::before", 2, 2},
        {"s11", "p::before", ":is(.zz, #q)::before", 1, 1},
        {"s12", "p::before", ":is(.zz #q)::before", 1, 1},
        {"s13", "p::before", ":not(div, span)::before", 2, 1},
        {"s14", "#x::before", ":not(:is(#q))::before", 2, 1},
        {"s15", "#x::before", ":is(:not(#q))::before", 2, 1},
        {"s16", "p::before", ":has(> span)::before", 2, 1},
        {"s17", "p::before", ":has(> span, > b)::before", 2, 1},
        {"s18", "*::before", ":is(*)::before", 2, 1},
        {"s19", "::before", ":is(#x)::before", 2, 2},
        {"s20", "#x::before", ":not(#x)::before", 1, 1},
        {"s21", "#x::before", ":is(#x):is(.a)::before", 2, 2},
        {"s22", "#x.a.b::before", ":is(#x, .a.b)::before", 1, 1},
        {"s23", "p::before", ":not(.a, .b)::before", 1, 1},
        {"s24", ".a::before", ":not(.zz)::before", 2, 1},
        {"s25", "p::before", ":not(:is(.zz))::before", 2, 2},
        {"s26", "p::before", ":is(p):where(#x)::before", 2, 1},
        {"s27", "#x::before", ":is(#x, p)::before", 2, 1},

        // Part 3: `::after`, which shares the cascade.
        {.name = "a01", .a = "dialog::after", .b = ":is(dialog)::after", .ab = 2, .ba = 1, .which = 2, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a02", .a = "#x::after", .b = ":is(#x)::after", .ab = 2, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a03", .a = ".a.b::after", .b = ":is(.a.b)::after", .ab = 2, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a04", .a = "p::after", .b = ":not(dialog)::after", .ab = 2, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a05", .a = "#x::after", .b = ":where(#x)::after", .ab = 1, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a06", .a = "#x::after", .b = ":not(#q)::after", .ab = 2, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a07", .a = "#x::after", .b = ":has(span)::after", .ab = 1, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a08", .a = "#p #x::after", .b = ":is(#p) #x::after", .ab = 2, .ba = 1, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "a09", .a = "#p p #x::after", .b = ":is(#p) #x::after", .ab = 2, .ba = 2, .which = 2, .tag = "p", .sibling = false, .id = "x", .host = false, .own = false},

        // Part 4: an argument that is itself a complex selector.
        {"m01", "#p #x::before", ":is(#p #x)::before", 2, 1},
        {"m02", "#x::before", ":is(#p #x)::before", 2, 2},
        {"m03", "#x::before", ":not(#p #q)::before", 2, 2},
        {"m04", "#x::before", ":is(#p > #q > #x)::before", 2, 2},
        {"m05", "#p #x::before", ":not(#p #q) #x::before", 2, 2},

        // Part 5: a part that is not the subject. Its argument is asked of the list, never of the
        // originating element: `p #x::before` is (1,0,2) and `:is(#p, div) #x::before` is (2,0,1),
        // whichever ancestor the matcher walks to. Two rows are 0 in both orders: no `p` ancestor
        // exists, so neither rule applies.
        {"n01", "#p #x::before", ":is(#p) #x::before", 2, 1},
        {"n02", "#p #x::before", "#p :is(#x)::before", 2, 1},
        {"n03", "#p p #x::before", ":is(#p) #x::before", 2, 2},
        {"n04", "#p p #x::before", ":is(.zz, #p) #x::before", 2, 2},
        {"n05", "p #x::before", ":not(#q) #x::before", 2, 2},
        {"n06", "p #x::before", ":has(p) #x::before", 2, 2},
        {.name = "n07", .a = "p + p::before", .b = ":is(#x) + p::before", .ab = 2, .ba = 2, .which = 1, .tag = "p", .sibling = true, .id = "y", .host = false, .own = false},
        {"n08", "div#q > #x::before", ":is(div#q) > #x::before", 2, 1},
        {"n09", "#q > #x::before", ":is(div#q) > #x::before", 2, 2},
        {"n10", "p #x::before", ":is(#p, div) #x::before", 2, 2},
        {"n11", "p #x::before", "body:not(#q, #p) #x::before", 2, 2},
        {"n12", "p #x::before", "div:has(p) #x::before", 2, 2},
        {"n13", "#p > #q p::before", ":is(#p) > #q p::before", 2, 1},
        {"n17", "p #x::before", ":is(#q) p #x::before", 0, 0},
        {"n18", "#p p #x::before", "div :is(#p) #x::before", 0, 0},
        {"n19", "#p #q #x::before", ":is(#p) #q #x::before", 2, 1},
        {"n20", "p #x::before", ":is(div#p) #x::before", 2, 2},
        {"n21", "#p #x::before", "p :is(#x)::before", 1, 1},
        {"n22", "div #x::before", "div :is(#x, .zz)::before", 2, 1},
        {.name = "n23", .a = "p + p::before", .b = ":is(#x, #p) + p::before", .ab = 2, .ba = 2, .which = 1, .tag = "p", .sibling = true, .id = "y", .host = false, .own = false},
        {"n24", "#p #q #x::before", "#p :is(#q) #x::before", 2, 1},
        {"n25", "#p #q #x::before", "#p #q :is(#x)::before", 2, 1},
        {"n26", "#p p #x::before", ":is(#p) :is(#q) #x::before", 2, 2},

        // Part 6: `::backdrop`, which has had this lambda since Phase 776. Its suite has no case that
        // tells the argument that matches from the most specific argument; these do.
        {.name = "b01", .a = "div::backdrop", .b = ":is(dialog)::backdrop", .ab = 2, .ba = 2, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "b02", .a = "#x::backdrop", .b = ":is(#x)::backdrop", .ab = 2, .ba = 1, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "b03", .a = "#p #x::backdrop", .b = ":is(div#p) #x::backdrop", .ab = 2, .ba = 2, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "b04", .a = "div#p #x::backdrop", .b = ":is(div#p) #x::backdrop", .ab = 2, .ba = 1, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "b05", .a = "#x::backdrop", .b = ":not(#q)::backdrop", .ab = 2, .ba = 1, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},
        {.name = "b06", .a = "#p p #x::backdrop", .b = ":is(#p) #x::backdrop", .ab = 2, .ba = 2, .which = 3, .tag = "dialog", .sibling = false, .id = "x", .host = false, .own = false},

        // Part 7: `:host` and `:host()` in a document stylesheet. CSS Scoping 1 §3: `:host` matches the
        // host of a shadow tree from that tree's own stylesheet, and in a document stylesheet it matches
        // nothing (Chromium 158, 3 December 2026: the `::before` of every row below is not generated, in
        // either order). So neither rule styles the box, and the winner is none in both orders. The
        // specificity of `:host()` (CSS Shadow 1 §3.1) is checked by the shadow-sheet suites, not here.
        {.name = "h01", .a = ":host::before", .b = ":host(.a)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h02", .a = ":host(.a)::before", .b = ":host(#x)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h03", .a = ":host::before", .b = ":host(#x)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h04", .a = ":host(.a)::before", .b = ":host(.a.b)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h05", .a = ":host::before", .b = ":host(.a.b)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h09", .a = ":host(.a)::before", .b = ":host(.zz)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},
        {.name = "h11", .a = ":host::before", .b = ":host(.a):host(.b)::before", .ab = 0, .ba = 0, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = true, .own = false},

        // Part 8: the element's own rules, which answered this way before this phase.
        {.name = "o01", .a = "p", .b = ":is(.zz, p)", .ab = 2, .ba = 2, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o02", .a = "#x", .b = ":is(#x)", .ab = 2, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o03", .a = ".a.b", .b = ":is(.a.b)", .ab = 2, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o04", .a = "#p p #x", .b = ":is(#p) #x", .ab = 2, .ba = 2, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o05", .a = "p #x", .b = ":is(#p, div) #x", .ab = 2, .ba = 2, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o06", .a = "p", .b = ":not(dialog)", .ab = 2, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o07", .a = "#x", .b = ":where(#x)", .ab = 1, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o08", .a = "#x", .b = ":is(:is(.zz, #x))", .ab = 2, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},
        {.name = "o09", .a = "#p #q #x", .b = ":is(#p) #q #x", .ab = 2, .ba = 1, .which = 1, .tag = "p", .sibling = false, .id = "x", .host = false, .own = true},

    };
    for (const auto& r : rows) {
        for (int order = 0; order < 2; ++order) {
            const int got = winner(r, order == 1);
            const int want = order == 0 ? r.ab : r.ba;
            if (got != want) {
                std::printf("      [799] %s %s: got %d, the references say %d\n", r.name, order == 0 ? "a b" : "b a", got, want);
            }
            assert(got == want);
        }
    }

    // Two rules of the same specificity: `:is(#x)::before` and `#x::before`
    // are both (1,0,1), so the later one paints, and the box keeps the content
    // of the only rule that set one. A rule that does not name the
    // pseudo-element does not style it.
    auto doc = HtmlParser::parse(
        "<!doctype html><html><head><style>"
        ":is(#x)::before{content:\"one\";color:rgb(1,1,1)}"
        "#x::before{color:rgb(2,2,2)}"
        "#x::after{content:\"two\";color:rgb(3,3,3)}"
        ":is(#x){color:rgb(4,4,4)}"
        "</style></head><body><div id=p><div id=q><p id=x class=\"a b\">t</p></div></div></body></html>");
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
    auto x = doc->get_element_by_id("x");
    assert(x);
    const ComputedStyle base = resolver.resolve_style(x, nullptr);
    const ComputedStyle before = resolver.resolve_pseudo_element(x, 1, base);
    const ComputedStyle after = resolver.resolve_pseudo_element(x, 2, base);
    assert(before.content == "one");
    assert(before.color == Color(2, 2, 2));
    assert(after.content == "two");
    assert(after.color == Color(3, 3, 3));
    // The element's own rule is the element's: neither box inherits it.
    assert(base.color == Color(4, 4, 4));

    std::printf("      [799] %zu pairs of rules, in both orders, agree with Chromium 158 and jsdom 31\n", rows.size());
}
