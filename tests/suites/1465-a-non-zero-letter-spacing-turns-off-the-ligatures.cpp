// Phase 1465, finding 1465: a non-zero `letter-spacing` does not turn off the
// optional ligatures, and a ligature glyph takes one spacing where the browser
// puts one after each of the characters it stands for.
//
// CSS Text 3 §3.1, `letter-spacing`: "When the effective spacing between two
// characters is not zero (due to either justification or a non-zero value of
// `letter-spacing`), user agents should not apply optional ligatures." The
// task row this phase took (`docs/tasks/1320-the-rest-of-the-two-word-separations.md`,
// "Ligature suppression is not measured") said the engine's shaper kept the
// flags `font-variant-ligatures` and `font-feature-settings` set whatever the
// spacing was, and that nobody had read what Chromium 158 does with `fi` at
// `letter-spacing: 1px`.
//
// Measured on 27 December 2026 through `tools/watch/chrome.sh` (Chromium
// 158.0.0) on `<span style="font:100px 'DejaVu Sans'">fi</span>`, an inline
// span's `getBoundingClientRect().width`:
//
//   letter-spacing: normal        63        (the face has an `fi` ligature)
//   letter-spacing: 10px          83        (+20: one after each character)
//   the same with `font-variant-ligatures: none`
//                                 83        (the same ink and the same width)
//
// The engine answered 62.99 and **72.99**: the ligature stayed, and one
// spacing was added for its single glyph. With `font-variant-ligatures: none`
// it already answered 82.99, so the spacing arithmetic was right and the
// ligature was the difference.
//
// The face the host gives this suite is not Chromium's, so the assertions
// below use the CC0 fixture `tests/font/977-space.ttf` (1000 upem; `A` 1000,
// `B` 1200, the `A B` ligature 1600), where 20px text is 32px ligated, 44px
// unligated, and the spaces are the only other term.

TEST(a_non_zero_letter_spacing_turns_off_the_ligatures) {
    using namespace litebird;

    // ---- 1. What the computed style asks the shaper for -------------------
    //
    // `ComputedStyle::ligature_flags()` is the one door every consumer reads:
    // `PaintCommand.cpp` sets `font_ligatures` from it (five places, the
    // canvas and SVG text among them) and `FloatTableLayout.cpp` measures
    // with it. A non-zero `letter-spacing` takes the four optional groups
    // out of the answer; required ligatures (`rlig`) are not in the mask.
    ComputedStyle plain;
    assert(plain.letter_spacing_px == 0.0f);
    assert(plain.ligature_flags() == FontVariantLigatures::Normal);

    ComputedStyle spaced = plain;
    spaced.letter_spacing_px = 10.0f;
    assert(spaced.ligature_flags() == 0u);

    // `normal` is zero and keeps them; a negative spacing is not zero and
    // does not (Chromium 158 disables them for `-2px` as well).
    ComputedStyle negative = plain;
    negative.letter_spacing_px = -2.0f;
    assert(negative.ligature_flags() == 0u);

    ComputedStyle tiny = plain;
    tiny.letter_spacing_px = 0.5f;
    assert(tiny.ligature_flags() == 0u);

    // A discretionary or historical request from `font-feature-settings`
    // ("dlig" / "hlig") is optional too, so the spacing takes it as well.
    ComputedStyle asked = plain;
    asked.font_feature_lig_enable = FontVariantLigatures::Discretionary;
    assert(asked.ligature_flags() ==
           static_cast<uint8_t>(FontVariantLigatures::Normal | FontVariantLigatures::Discretionary));
    asked.letter_spacing_px = 1.0f;
    assert(asked.ligature_flags() == 0u);

    // A page that asked for none keeps none, spacing or no spacing.
    ComputedStyle none = plain;
    none.font_variant_ligatures = FontVariantLigatures::None;
    assert(none.ligature_flags() == 0u);
    none.letter_spacing_px = 3.0f;
    assert(none.ligature_flags() == 0u);

    // ---- 2. The shaper's own arithmetic, on the fixture face ---------------
    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    fr.set_fallbacks({});

    std::ifstream file("tests/font/977-space.ttf", std::ios::binary | std::ios::ate);
    assert(file);
    const auto size = file.tellg();
    assert(size > 0);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    assert(file);
    fr.register_webfont("dunlinlig", {[&] { return bytes; }});

    const uint8_t asked_flags = TrueTypeFont::kLigNormal;
    // Ligated, unspaced: one glyph, 1600/1000 of 20px.
    assert(std::fabs(fr.measure_text("AB", 20.0f, 400, "dunlinlig", false, true) - 32.0f) < 0.01f);
    // What the engine did when it kept the ligature and added the spacing
    // after its one glyph: 32 + 10. It is right arithmetic for the wrong
    // glyphs -- one space for two characters -- and the number the phase
    // measured against Chromium's 83.
    assert(std::fabs(fr.measure_text("AB", 20.0f, 400, "dunlinlig", false, true, 5, true,
                                     false, asked_flags, 0u, /*script_context_danda=*/0u, 10.0f, 0.0f) - 42.0f) < 0.01f);
    // The flags the style hands the shaper once the spacing is not zero: the
    // ligature is not made, so the two characters are two glyphs and take two
    // spaces -- 20 + 24 + 20.
    const uint8_t spaced_flags = spaced.ligature_flags();
    assert(spaced_flags == 0u);
    assert(std::fabs(fr.measure_text("AB", 20.0f, 400, "dunlinlig", false, true, 5, true,
                                     false, spaced_flags, 0u, /*script_context_danda=*/0u, 10.0f, 0.0f) - 64.0f) < 0.01f);
    // Spacing but no ligature asked for already: the same 64, which is why
    // the browser's two answers above are equal.
    assert(std::fabs(fr.measure_text("AB", 20.0f, 400, "dunlinlig", false, true, 5, true,
                                     false, 0u, 0u, /*script_context_danda=*/0u, 10.0f, 0.0f) - 64.0f) < 0.01f);

    // ---- 3. The line a page gets -------------------------------------------
    //
    // The width a page is laid out at is the measurement above, so the page
    // answers the browser's numbers: 32 unspaced (ligature), 64 spaced (no
    // ligature, two spaces).
    auto layout_width = [](const std::string& css_extra) {
        const std::string html =
            "<!doctype html><html><body style=\"margin:0\">"
            "<span id=\"t\" style=\"display:inline-block;font-family:dunlinlig;"
            "font-size:20px;white-space:pre;" + css_extra + "\">AB</span></body></html>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        std::shared_ptr<LayoutBox> target;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& box) {
                if (!box) return;
                if (box->node && box->node->is_element() &&
                    box->node->as_element()->get_attribute("id") == "t") {
                    target = box;
                    return;
                }
                for (const auto& child : box->children) walk(child);
            };
        walk(root);
        assert(target);
        return target->dimensions.content.width;
    };
    assert(std::fabs(layout_width("") - 32.0f) < 0.01f);
    assert(std::fabs(layout_width("letter-spacing:0;") - 32.0f) < 0.01f);
    assert(std::fabs(layout_width("letter-spacing:10px;") - 64.0f) < 0.01f);
    assert(std::fabs(layout_width("letter-spacing:10px;font-variant-ligatures:none;") - 64.0f) < 0.01f);
    assert(std::fabs(layout_width("font-variant-ligatures:none;") - 44.0f) < 0.01f);
}
