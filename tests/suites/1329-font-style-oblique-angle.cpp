// Phase 1329, finding 1329: `font-style: oblique <angle>` names its own slant.
// Before this phase the property was three keywords and nothing else: the CSS
// grammar took `oblique` and dropped everything after it, so `oblique 10deg`
// was no value at all and the declaration never reached either cascade; the
// cascade kept a `FontStyle` with no angle in it; and `FontRenderer` leaned
// every synthesised oblique by a constant 0.25 px of run per px of height,
// which is tan(14deg) and the angle a bare `oblique` should have.
//
// The oracle is Chromium 158.0.0, read through `tools/watch/chrome.sh` on the
// pages this suite pins (`tests/computed/1329-oblique-angle.html`), and what
// it answers is two rules, neither of them quite the standard's:
//
// - the [-90deg, 90deg] range CSS Fonts 4 §2.3 gives the angle is checked on
//   the number as it was written, whatever its unit: `oblique 95grad` is
//   refused (though 85.5deg) and `oblique 0.26turn` is taken (though 93.6deg);
// - the computed value is the angle in degrees, clamped to the range and then
//   truncated toward zero to a quarter of a degree -- `oblique 0.6rad` is
//   `oblique 34.25deg`, `oblique 0.26turn` is `oblique 90deg`, and
//   `oblique 0.1deg` is `normal`, because the grid reaches zero.
//
// The specified value keeps the unit as written and the number as CSSOM writes
// it (`.5turn` reads `0.5turn`), and is `normal` for a zero angle.

TEST(font_style_oblique_angle_names_its_own_slant) {
    using namespace litebird;

    // The reader behind `getComputedStyle`, and the one layout and paint use:
    // both are asked the same pages, because a page whose text leans one way
    // and whose computed style says another is the fault this phase is about.
    auto js_value = [](const std::string& html, const std::string& id) -> std::string {
        TestPage page;
        page.js.load_page(html);
        page.js.notify_document_loaded();
        return page.js.eval("getComputedStyle(document.getElementById('" + id + "')).fontStyle").to_string();
    };
    auto js_inline = [](const std::string& html, const std::string& id) -> std::string {
        TestPage page;
        page.js.load_page(html);
        page.js.notify_document_loaded();
        return page.js.eval("document.getElementById('" + id + "').style.fontStyle").to_string();
    };
    auto cascade = [](const std::string& html, const std::string& id) -> ComputedStyle {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        std::function<std::shared_ptr<Element>(std::shared_ptr<Node>)> find =
            [&](std::shared_ptr<Node> n) -> std::shared_ptr<Element> {
            if (n->is_element()) {
                auto e = std::static_pointer_cast<Element>(n);
                if (e->get_attribute("id") == id) return e;
            }
            for (auto& c : n->children()) {
                if (auto r = find(c)) return r;
            }
            return nullptr;
        };
        auto el = find(doc);
        assert(el);
        return resolver.resolve_style(el, nullptr);
    };
    // The angle the cascade kept, and the skew the painter leans by.
    auto angle_of = [&](const std::string& rule, const std::string& id) -> double {
        const std::string html = "<style>#" + id + "{" + rule + "}</style><div id=" + id + ">x</div>";
        return cascade(html, id).font_style_oblique_deg;
    };
    auto stated_of = [&](const std::string& rule, const std::string& id) -> bool {
        const std::string html = "<style>#" + id + "{" + rule + "}</style><div id=" + id + ">x</div>";
        return cascade(html, id).font_style_oblique_stated;
    };

    // The two keywords and the bare `oblique`, in both readers.
    {
        const std::string html =
            "<style>#a{font-style:oblique}#b{font-style:italic}#c{font-style:normal}"
            "#d{font-style:oblique 10deg}</style>"
            "<div id=a>a</div><div id=b>b</div><div id=c>c</div><div id=d>d</div>";
        assert(js_value(html, "a") == "oblique");
        assert(js_value(html, "b") == "italic");
        assert(js_value(html, "c") == "normal");
        assert(js_value(html, "d") == "oblique 10deg");
        assert(cascade(html, "a").font_style == FontStyle::Oblique);
        assert(!cascade(html, "a").font_style_oblique_stated);
        assert(cascade(html, "d").font_style == FontStyle::Oblique);
        assert(cascade(html, "d").font_style_oblique_stated);
        assert(angle_of("font-style:oblique 10deg", "d") == 10.0);
    }

    // The computed value: the quarter-degree grid, truncated toward zero, in
    // degrees whatever unit was written, and `normal` when the grid reaches
    // zero. Each answer is Chromium 158's, read on the same page.
    {
        struct Case { const char* rule; const char* computed; };
        const Case cases[] = {
            {"font-style:oblique 0deg", "normal"},
            {"font-style:oblique 0.1deg", "normal"},
            {"font-style:oblique 0.24deg", "normal"},
            {"font-style:oblique 0.25deg", "oblique 0.25deg"},
            {"font-style:oblique 0.3deg", "oblique 0.25deg"},
            {"font-style:oblique 0.6deg", "oblique 0.5deg"},
            {"font-style:oblique 33.3deg", "oblique 33.25deg"},
            {"font-style:oblique 33.1deg", "oblique 33deg"},
            {"font-style:oblique -12.34deg", "oblique -12.25deg"},
            {"font-style:oblique -0.3deg", "oblique -0.25deg"},
            {"font-style:oblique -0.1deg", "normal"},
            {"font-style:oblique 90deg", "oblique 90deg"},
            {"font-style:oblique -90deg", "oblique -90deg"},
            {"font-style:oblique 0.5rad", "oblique 28.5deg"},
            {"font-style:oblique -0.25rad", "oblique -14.25deg"},
            {"font-style:oblique 1rad", "oblique 57.25deg"},
            {"font-style:oblique 0.6rad", "oblique 34.25deg"},
            {"font-style:oblique 50grad", "oblique 45deg"},
            {"font-style:oblique 89.9grad", "oblique 80.75deg"},
            {"font-style:oblique 0.2turn", "oblique 72deg"},
            {"font-style:oblique 0.25turn", "oblique 90deg"},
            // 93.6deg, taken because the written number is 0.26, and clamped.
            {"font-style:oblique 0.26turn", "oblique 90deg"},
            // 180deg, 396deg and 360deg, taken for the same reason and clamped.
            {"font-style:oblique 3.14159265rad", "oblique 90deg"},
            {"font-style:oblique 1.1turn", "oblique 90deg"},
            {"font-style:oblique 1turn", "oblique 90deg"},
        };
        for (const Case& c : cases) {
            const std::string html = std::string("<style>#t{") + c.rule + "}</style><div id=t>x</div>";
            const std::string got = js_value(html, "t");
            if (got != c.computed) {
                std::fprintf(stderr, "computed of `%s`: %s, wanted %s\n", c.rule, got.c_str(), c.computed);
            }
            assert(got == c.computed);
        }
    }

    // What the property holds in the cascade is what the reader reads back: the
    // clamped angle, in degrees, and no angle at all where the grid is zero.
    {
        // The cascade keeps the computed angle, not the written one: 28.65deg is
        // `oblique 28.5deg` once the quarter-degree grid has truncated it, and
        // the paint leans by `tan` of what the reader is told.
        assert(angle_of("font-style:oblique 0.5rad", "t") == 28.5);
        assert(angle_of("font-style:oblique 33.3deg", "t") == 33.25);
        assert(angle_of("font-style:oblique 0.26turn", "t") == 90.0);
        assert(angle_of("font-style:oblique -0.25rad", "t") == -14.25);
        const ComputedStyle zero = cascade("<style>#t{font-style:oblique 0.1deg}</style><div id=t>x</div>", "t");
        assert(zero.font_style == FontStyle::Normal);
        assert(zero.oblique_skew() == 0.0f);
    }

    // What is not an angle: a bare number (even zero), a length, a second
    // angle, a unit that is not an angle's, and a written number outside
    // [-90, 90] whatever its unit. Both readers refuse each, and the cascade
    // that reads the stylesheet is not told of it either.
    {
        const char* const refused[] = {
            "oblique 0", "oblique 10", "oblique 10px", "oblique 10deg 20deg",
            "oblique 91deg", "oblique -91deg", "oblique 95grad", "oblique 90.5grad",
            "oblique 100grad", "oblique 10%", "oblique horn",
        };
        for (const char* rule : refused) {
            const std::string decl = std::string("font-style:") + rule;
            const std::string html = "<style>#t{" + decl + "}</style><div id=t>x</div>";
            assert(js_value(html, "t") == "normal");
            assert(cascade(html, "t").font_style == FontStyle::Normal);
        }
        // A page's own inline style refuses them too, and keeps the last good
        // value rather than the refused one (Chromium 158's answer to both).
        TestPage page;
        page.js.load_page("<div id=t>x</div>");
        page.js.notify_document_loaded();
        assert(page.js.eval("const t=document.getElementById('t');"
                            "t.style.fontStyle='oblique 10deg';"
                            "t.style.fontStyle='oblique 95grad';"
                            "t.style.fontStyle").to_string() == "oblique 10deg");
    }

    // The specified value: the unit as it was written, the number as CSSOM
    // writes it, and `normal` for an angle of zero -- where the computed value
    // is `normal` too, but for a different reason (the grid).
    {
        struct Case { const char* set; const char* specified; const char* computed; };
        const Case cases[] = {
            {"oblique 10deg", "oblique 10deg", "oblique 10deg"},
            {"oblique 10.0deg", "oblique 10deg", "oblique 10deg"},
            {"oblique +10deg", "oblique 10deg", "oblique 10deg"},
            {"oblique 1e1deg", "oblique 10deg", "oblique 10deg"},
            {"oblique 45DEG", "oblique 45deg", "oblique 45deg"},
            {"oblique .5turn", "oblique 0.5turn", "oblique 90deg"},
            {"oblique 5e-1turn", "oblique 0.5turn", "oblique 90deg"},
            {"oblique 0deg", "normal", "normal"},
            {"oblique -0deg", "normal", "normal"},
            {"oblique 0grad", "normal", "normal"},
            {"oblique 0.0001turn", "oblique 0.0001turn", "normal"},
            {"oblique 1rad", "oblique 1rad", "oblique 57.25deg"},
            {"oblique", "oblique", "oblique"},
            {"italic", "italic", "italic"},
        };
        for (const Case& c : cases) {
            TestPage page;
            page.js.load_page("<div id=t>x</div>");
            page.js.notify_document_loaded();
            const std::string specified = page.js.eval(
                "const t=document.getElementById('t');"
                "t.style.fontStyle='" + std::string(c.set) + "';"
                "t.style.fontStyle").to_string();
            const std::string computed = page.js.eval(
                "getComputedStyle(document.getElementById('t')).fontStyle").to_string();
            if (specified != c.specified || computed != c.computed) {
                std::fprintf(stderr, "`%s`: %s / %s, wanted %s / %s\n", c.set,
                             specified.c_str(), computed.c_str(), c.specified, c.computed);
            }
            assert(specified == c.specified);
            assert(computed == c.computed);
        }
    }

    // The angle inherits with the property: a `<span>` in an `oblique 30deg`
    // box leans by 30deg, and one that says `normal`, `unset` or `initial`
    // leans by nothing. `inherit` takes the angle back.
    {
        const std::string html =
            "<style>#p{font-style:oblique 30deg}</style><div id=p>"
            "<span id=child>a</span>"
            "<span id=childnormal style=\"font-style:normal\">a</span>"
            "<span id=childinherit style=\"font-style:inherit\">a</span>"
            "<span id=childunset style=\"font-style:unset\">a</span>"
            "<span id=childinitial style=\"font-style:initial\">a</span></div>";
        assert(js_value(html, "child") == "oblique 30deg");
        assert(js_value(html, "childnormal") == "normal");
        assert(js_value(html, "childinherit") == "oblique 30deg");
        assert(js_value(html, "childunset") == "oblique 30deg");
        assert(js_value(html, "childinitial") == "normal");
        const ComputedStyle child = cascade(html, "child");
        assert(child.font_style == FontStyle::Oblique);
        assert(child.font_style_oblique_stated);
        assert(child.font_style_oblique_deg == 30.0f);
        // ... and the text style a line is laid out with carries it, or the box
        // that holds the text leans one way and the computed style another.
        assert(child.oblique_skew() == std::tan(30.0f * 3.14159265358979323846f / 180.0f));
    }

    // `font` takes the angle in a token of its own and expands to the same
    // longhand -- and a later `font` with no slant in it resets the longhand to
    // `normal`, angle and all.
    {
        assert(js_value("<style>#t{font: oblique 10deg 20px serif}</style><div id=t>x</div>", "t") ==
               "oblique 10deg");
        assert(js_value("<style>#t{font: oblique 20px serif}</style><div id=t>x</div>", "t") == "oblique");
        assert(js_value("<style>#t{font-style:oblique 45deg;font:20px serif}</style><div id=t>x</div>", "t") ==
               "normal");
        const ComputedStyle reset =
            cascade("<style>#t{font-style:oblique 45deg;font:20px serif}</style><div id=t>x</div>", "t");
        assert(reset.font_style == FontStyle::Normal);
        assert(reset.oblique_skew() == 0.0f);
        assert(angle_of("font: oblique 10deg 20px serif", "t") == 10.0);
    }

    // The paint leans by the angle. Two questions, asked separately, because
    // the first is the fault this phase began with and the second is the
    // machine's: what skew the painter is *handed* (exact, and the same on
    // every host), and whether the ink on the bitmap then follows it (rounded
    // to whole pixels, and therefore compared with a tolerance rather than
    // with a ratio a different font would move).
    {
        struct Ink { int top; int bottom; int top_left; int bottom_left; };
        struct Painted { Ink ink; float skew; };
        auto paint = [](const std::string& rule) -> Painted {
            auto d = HtmlParser::parse(
                "<!doctype html><html><body style=\"margin:0;background:#fff\">"
                "<div style=\"color:#000;font-family:sans-serif;font-size:200px;line-height:1;"
                + rule + "\">H</div></body></html>");
            // Room for the ink whichever face the host draws it with: a
            // 200px glyph whose ink is clipped by the viewport would lose the
            // rows the lean is measured on.
            StyleResolver sr = DocumentStyles::build_resolver(*d, nullptr, 600.0f, 400.0f);
            auto r = LayoutTree::build(d, sr, 600.0f, 400.0f);
            const DisplayList dl = DisplayList::build(r);
            // The skew the command carries is the style's, before any face is
            // chosen: it does not depend on what the host has installed.
            float skew = -1.0f;
            for (const auto& cmd : dl.commands()) {
                if (const auto* text = std::get_if<DrawTextCommand>(&cmd)) { skew = text->font_oblique_skew; break; }
            }
            BitmapRenderer bmp(600, 400);
            bmp.render(dl);
            Ink ink{-1, -1, -1, -1};
            for (int y = 0; y < 400; ++y) {
                int first = -1;
                for (int x = 0; x < 600; ++x) {
                    if (bmp.get_pixel(x, y).r < 200) { first = x; break; }
                }
                if (first < 0) continue;
                if (ink.top < 0) { ink.top = y; ink.top_left = first; }
                ink.bottom = y;
                ink.bottom_left = first;
            }
            return Painted{ink, skew};
        };
        constexpr float kPi = 3.14159265358979323846f;
        const float tan10 = std::tan(10.0f * kPi / 180.0f);
        const Painted upright = paint("font-style:normal;");
        const Painted plain = paint("font-style:oblique;");
        const Painted ten = paint("font-style:oblique 10deg;");
        const Painted forty_five = paint("font-style:oblique 45deg;");
        const Painted italic = paint("font-style:italic;");

        // What the painter is handed: nothing for an upright, the constant the
        // engine always sheared by for a bare keyword, tan(angle) for a stated
        // one. A paint that read the keyword and not the angle fails here on
        // every machine, which is the regression this block exists for.
        assert(upright.skew == 0.0f);
        assert(plain.skew == 0.25f);
        assert(italic.skew == 0.25f);
        assert(std::fabs(ten.skew - tan10) < 1e-6f);
        assert(std::fabs(forty_five.skew - 1.0f) < 1e-6f);

        // ... and the ink follows it. The absolute lean (`skew * rows`) is a
        // property of the *face* as much as of the skew — how tall its ink is,
        // where its anti-aliasing starts — and two runs on the Ubuntu runner
        // and this sandbox measured it a pixel or two apart. What is the
        // engine's, and the same on every host, is the proportion: two shears
        // on the same glyph move its ink by amounts in the ratio of the
        // shears. That is what is asked here.
        const int plain_shift = plain.ink.top_left - plain.ink.bottom_left;
        const int ten_shift = ten.ink.top_left - ten.ink.bottom_left;
        const int steep_shift = forty_five.ink.top_left - forty_five.ink.bottom_left;
        const int plain_rows = plain.ink.bottom - plain.ink.top;
        // Only of a host that drew a glyph and leaned it: a host with no face
        // at all draws its missing-glyph box through a path with nothing to
        // shear. The skew the command carries, above, is checked everywhere.
        if (plain_shift > 0 && steep_shift > plain_shift) {
            // An upright glyph leans by nothing; its ink box's left edge can
            // still step by a pixel between the top and bottom rows where
            // the outline's edge is hard (the FreeType-exact rasterizer
            // since Phase 1773 draws that edge without the old sampler's
            // smear), so the tolerance is the one pixel of measurement the
            // proportion asserts below already allow three of.
            assert(std::abs(upright.ink.top_left - upright.ink.bottom_left) <= 1);
            assert(plain_rows > 0);
            auto scales_with = [](int shift, int reference, float ratio) {
                return std::fabs(static_cast<float>(shift) - ratio * static_cast<float>(reference)) <= 3.0f;
            };
            // tan(45deg) is 1 and the default shear is 0.25, so a 45deg run
            // leans four times as far as a bare `oblique`; ten degrees leans
            // tan(10deg)/0.25 as far. Whole-pixel rounding on each row, and an
            // ink edge that moves by a row or two with the slant, is the three
            // pixels of slack.
            assert(scales_with(steep_shift, plain_shift, 4.0f));
            assert(scales_with(ten_shift, plain_shift, tan10 / 0.25f));
            assert(ten_shift <= plain_shift && plain_shift <= steep_shift);
            // A 45deg lean moves the ink by its own height whatever the face,
            // and at least by half of it however the ink is measured.
            assert(steep_shift >= plain_rows / 2);
            // `italic` leans by the same default shear, because it is the same
            // one: a page that names no angle is drawn as it always was.
            assert(italic.ink.top_left - italic.ink.bottom_left == plain_shift);
        }
    }
}
