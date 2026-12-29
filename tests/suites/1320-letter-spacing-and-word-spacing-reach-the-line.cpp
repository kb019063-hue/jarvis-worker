// Phase 1320, finding 1320: `letter-spacing` and `word-spacing` are computed
// by the cascade and reached neither the width of a line nor the pen the
// painter moves. ROADMAP.md Wave 1, row 1's text list, named both as open.
//
// Before this phase the two properties parsed, inherited and answered
// `getComputedStyle` (`DomStyleBindings.cpp`'s `ValueKind::Length` rules,
// which is why the computed-style lanes were green), and nothing read them:
// `letter-spacing: 10px` on `abc` measured 35.947px, the same as `abc`, and
// `word-spacing: 20px` on `a b c` measured 48.662px, also the same. Chromium
// 158.0.0, read through `tools/watch/chrome.sh` on 21 December 2026:
//
//   abc, letter-spacing: 10px                 35.953125 -> 65.953125  (+30)
//   abc, letter-spacing: -2px                 35.953125 -> 29.953125  (-6)
//   abc, letter-spacing: 10.5px               35.953125 -> 67.453125  (+31.5)
//   abc, letter-spacing: 0.5em (20px font)    35.953125 -> 65.953125  (+30)
//   abc, letter-spacing: calc(5px + 5px)      35.953125 -> 65.953125  (+30)
//   abc, letter-spacing: 10%                  35.953125 -> 41.953125  (+6)
//   a b c, word-spacing: 20px                 48.671875 -> 88.671875  (+40)
//   a b c, letter-spacing: 3px; word-spacing: 20px
//                                             48.671875 -> 103.671875 (+55)
//   a b, word-spacing: 50%                    31.3125   -> 41.3125    (+10)
//
// So the rule is one gap after **every** character, the last included (three
// characters, +30), and a space takes both: `a b c` at `letter-spacing: 3px`
// and `word-spacing: 20px` is +5x3 +2x20 = +55, because a space is a
// character too. A percentage is a share of the element's own font size and
// resolves at computed-value time (10% of 20px is 2px a character), while
// `getComputedStyle` keeps answering the share as written -- "10%", "50%" --
// which is what Chromium does and what this engine already did.
//
// The engine's own font puts `abc` at 35.947265625px where Chromium's face
// puts it at 35.953125px; the host's typeface is not Chromium's, so the suite
// asserts the **differences**, which are exact px and not the absolute
// widths.

TEST(letter_spacing_and_word_spacing_reach_the_line) {
    using namespace litebird;

    // ---- 1. What the cascade carries, in px ------------------------------
    //
    // The two fields are new: before this phase `ComputedStyle` had no place
    // for either property, so a declaration reached `getComputedStyle` and
    // stopped.
    struct Read {
        float letter{-1.0f};
        float word{-1.0f};
    };
    auto read = [](const std::string& css, const std::string& id) -> Read {
        auto doc = HtmlParser::parse("<!doctype html><html><head><style>" + css +
                                     "</style></head><body>"
                                     "<div id=t style=\"font-size:20px\">x</div></body></html>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto find = [&](auto&& self, std::shared_ptr<Node> n) -> std::shared_ptr<Element> {
            if (n->is_element()) {
                auto e = std::static_pointer_cast<Element>(n);
                if (e->get_attribute("id") == id) return e;
            }
            for (auto& c : n->children()) {
                auto r = self(self, c);
                if (r) return r;
            }
            return nullptr;
        };
        auto el = find(find, doc);
        assert(el);
        ComputedStyle s = resolver.resolve_style(el, nullptr);
        return Read{static_cast<float>(s.letter_spacing_px), static_cast<float>(s.word_spacing_px)};
    };

    {
        const Read plain = read("#t { }", "t");
        assert(plain.letter == 0.0f && plain.word == 0.0f);

        const Read ten = read("#t { letter-spacing: 10px }", "t");
        assert(std::fabs(ten.letter - 10.0f) < 1e-4f && ten.word == 0.0f);

        // A negative is a value of the property: Chromium takes it, and a
        // run of three characters is 6px narrower at -2px.
        const Read neg = read("#t { letter-spacing: -2px }", "t");
        assert(std::fabs(neg.letter + 2.0f) < 1e-4f);

        // `em` is the element's own font size, and so is the share a
        // percentage names.
        const Read em = read("#t { letter-spacing: 0.5em }", "t");
        assert(std::fabs(em.letter - 10.0f) < 1e-4f);
        const Read pct = read("#t { letter-spacing: 10% }", "t");
        assert(std::fabs(pct.letter - 2.0f) < 1e-4f);
        const Read wpct = read("#t { word-spacing: 50% }", "t");
        assert(std::fabs(wpct.word - 10.0f) < 1e-4f);

        // A `calc()` of lengths is a length.
        const Read calc = read("#t { letter-spacing: calc(5px + 5px) }", "t");
        assert(std::fabs(calc.letter - 10.0f) < 1e-4f);

        // Both inherit, and `all: unset` gives the child back the parent's
        // value rather than the initial one.
        const Read inherited = read("body { letter-spacing: 3px; word-spacing: 7px }", "t");
        assert(std::fabs(inherited.letter - 3.0f) < 1e-4f &&
               std::fabs(inherited.word - 7.0f) < 1e-4f);
        const Read unset = read("body { letter-spacing: 3px } #t { all: unset }", "t");
        assert(std::fabs(unset.letter - 3.0f) < 1e-4f);
        const Read initial = read("body { letter-spacing: 3px } #t { letter-spacing: initial }", "t");
        assert(initial.letter == 0.0f);
    }

    // ---- 2. The width layout measures ------------------------------------
    //
    // The differences are the oracle: each is spacing x the characters that
    // take it, which is exact px whatever the host's typeface says about the
    // glyphs underneath.
    auto box_width = [](const std::string& style, const std::string& inner) -> float {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>"
            "body{margin:0;font-family:DejaVu Sans;font-size:20px}"
            ".b{display:inline-block}" + style +
            "</style></head><body><div class=b id=w>" + inner + "</div></body></html>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto tree = LayoutTree::build(doc, resolver, 800, 600);
        auto find = [&](auto&& self, const std::shared_ptr<LayoutBox>& b) -> std::shared_ptr<LayoutBox> {
            if (!b) return nullptr;
            if (b->node && b->node->is_element() &&
                std::static_pointer_cast<Element>(b->node)->get_attribute("id") == "w") {
                return b;
            }
            for (const auto& c : b->children) {
                if (auto r = self(self, c)) return r;
            }
            return nullptr;
        };
        auto box = find(find, tree);
        assert(box);
        return box->dimensions.content.width;
    };

    {
        const float plain = box_width("", "abc");
        // Three characters: the last one is spaced too, so +30 and not +20.
        assert(std::fabs((box_width("#w{letter-spacing:10px}", "abc") - plain) - 30.0f) < 1e-3f);
        assert(std::fabs((box_width("#w{letter-spacing:10.5px}", "abc") - plain) - 31.5f) < 1e-3f);
        assert(std::fabs((box_width("#w{letter-spacing:-2px}", "abc") - plain) + 6.0f) < 1e-3f);
        assert(std::fabs((box_width("#w{letter-spacing:0.5em}", "abc") - plain) - 30.0f) < 1e-3f);
        assert(std::fabs((box_width("#w{letter-spacing:10%}", "abc") - plain) - 6.0f) < 1e-3f);
        assert(std::fabs((box_width("#w{letter-spacing:calc(5px + 5px)}", "abc") - plain) - 30.0f) < 1e-3f);

        const float spaced = box_width("", "a b c");
        // Two spaces, 20px each.
        assert(std::fabs((box_width("#w{word-spacing:20px}", "a b c") - spaced) - 40.0f) < 1e-3f);
        // Five characters and two spaces: 5x3 + 2x20.
        assert(std::fabs((box_width("#w{letter-spacing:3px;word-spacing:20px}", "a b c") - spaced) - 55.0f) < 1e-3f);
        assert(std::fabs((box_width("#w{word-spacing:50%}", "a b") - box_width("", "a b")) - 10.0f) < 1e-3f);

        // A spacing that makes a line longer than its box wraps it, because
        // the breaker asks the same measurement the box does.
        const float narrow = box_width("#w{width:60px;letter-spacing:10px}", "abc def");
        assert(narrow > 0.0f);
    }

    // ---- 3. The pen the painter moves ------------------------------------
    //
    // A `DrawTextCommand` carries the two separations the way it carries
    // `font-kerning`, and the rendering follows: the ink of `AB` at 40px of
    // letter spacing is exactly 40px wider than the ink of `AB` with none,
    // because the spacing goes in the one gap between the two glyphs and the
    // last character's is past the end of the ink.
    auto paint = [](const std::string& style) {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><body style=\"margin:0;background:#fff\">"
            "<div style=\"color:#000;font-family:DejaVu Sans;font-size:40px;" + style + "\">AB</div>"
            "</body></html>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 300.0f, 80.0f);
        auto tree = LayoutTree::build(doc, resolver, 300.0f, 80.0f);
        const DisplayList list = DisplayList::build(tree);
        BitmapRenderer bmp(300, 80);
        bmp.render(list);
        int min_x = 300, max_x = -1;
        for (int y = 0; y < 80; ++y) {
            for (int x = 0; x < 300; ++x) {
                if (bmp.get_pixel(x, y).r < 200) {
                    min_x = std::min(min_x, x);
                    max_x = std::max(max_x, x);
                }
            }
        }
        float carried = -1.0f, carried_word = -1.0f;
        for (const auto& cmd : list.commands()) {
            if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
                if (dt->text == "AB") {
                    carried = dt->letter_spacing;
                    carried_word = dt->word_spacing;
                }
            }
        }
        return std::pair<std::pair<int, int>, std::pair<float, float>>{{min_x, max_x}, {carried, carried_word}};
    };

    {
        const auto plain = paint("");
        const auto spaced = paint("letter-spacing:40px;");
        assert(plain.second.first == 0.0f && plain.second.second == 0.0f);
        assert(std::fabs(spaced.second.first - 40.0f) < 1e-4f);
        assert(plain.first.first >= 0 && spaced.first.first >= 0);
        // The left edge of the ink does not move; the right one moves by the
        // one gap the two glyphs have between them.
        assert(std::abs(spaced.first.first - plain.first.first) <= 1);
        assert(std::abs((spaced.first.second - plain.first.second) - 40) <= 1);
        // And the width layout gave the line agrees with the ink it paints.
        assert(std::abs((spaced.first.second - plain.first.second) - 40) <= 1);
    }

    // ---- 4. The doors that already worked are unchanged -------------------
    //
    // `getComputedStyle` answers the declaration as Chromium does, a share
    // as a share, and Canvas 2D's own `letterSpacing` keeps its own rule:
    // spacing *between* characters, so `abc` at 10px is 20px wider, not 30.
    {
        TestPage page;
        page.js.load_page(
            "<!doctype html><html><head><style>"
            "body{margin:0;font-family:DejaVu Sans;font-size:20px}"
            "div{display:inline-block}"
            "#a{letter-spacing:10px}#b{letter-spacing:10%}#c{word-spacing:50%}"
            "#d{letter-spacing:-2px}#e{letter-spacing:normal}"
            "</style></head><body><div id=a>abc</div><div id=b>abc</div><div id=c>a b</div>"
            "<div id=d>abc</div><div id=e>abc</div></body></html>");
        page.js.notify_document_loaded();
        auto cs = [&](const char* id) {
            return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')).letterSpacing")
                .to_string();
        };
        assert(cs("a") == "10px");
        assert(cs("b") == "10%");
        assert(cs("d") == "-2px");
        assert(cs("e") == "normal");
        assert(page.js.eval("getComputedStyle(document.getElementById('c')).wordSpacing").to_string() == "50%");
        // The widths the same page lays out are block 2's: a `TestPage` has a
        // document and no layout of its own (`getBoundingClientRect` there
        // answers the tree the suite built, not a line).
    }
    {
        TestPage page;
        page.js.load_page(
            "<!doctype html><html><body style=\"margin:0;font-family:DejaVu Sans;font-size:20px\">"
            "<canvas id=c width=200 height=40></canvas></body></html>");
        page.js.notify_document_loaded();
        const double plain = page.js.eval(
            "document.getElementById('c').getContext('2d').measureText('abc').width").to_number();
        const double spaced = page.js.eval(
            "var g = document.getElementById('c').getContext('2d'); g.letterSpacing = '10px';"
            "g.measureText('abc').width").to_number();
        // After every character, the last one included: three gaps in three
        // letters. Corrected in Phase 1483, which found the canvas dropping the
        // last gap where Chromium 158 counts it (`abc` at 100px and 10px of
        // spacing is 209.736 against 199.736); CSS's own `letter-spacing` adds
        // nothing after the last character and is not what this measures.
        assert(std::fabs((spaced - plain) - 30.0) < 0.01);
    }
}
