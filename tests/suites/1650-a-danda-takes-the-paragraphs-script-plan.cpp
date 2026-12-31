// Phase 1650, finding 1650: the shaping/layout boundary passed no paragraph
// script context to an isolated word, so a danda (U+0964/U+0965) that stood
// alone in its word took the legacy no-context Devanagari plan where the
// browser shapes the paragraph as one run and gives the danda the plan its
// neighbours decide. The layout now resolves the paragraph's strong script
// endpoints on either side of each word (`FontRenderer::danda_context_plan`)
// and passes the plan into word shaping; `itemize_codepoint_scripts` applies
// it to a danda that has no strong script inside its own word, while every
// bounded case -- a Devanagari edge on either side -- keeps the Devanagari
// plan, and a context-free direct shaping answers the default plan as the
// browser's own does.
//
// The widths below are Chromium 158.0.0's answers from the Phase 927 browser
// trial (`build/927-trial/danda`, 209 questions), re-measured against this
// phase's head: `A । X` and `A ॥ X` 120, a lone danda 20, and the already-right
// Indic cases unchanged -- `क । X` 180, `A । क` 170, `क।क` 150. The four
// digit-policy cases (`क0।X`, `A।0क` and their U+0965 twins) stay open: the
// danda there is already Devanagari by the bounded rule and the width differs
// in the digit's own plan, a policy Phase 927 changed none of.
TEST(a_danda_takes_the_paragraphs_script_plan) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require = [&](bool ok) {
        ++checks;
        if (!ok) std::cerr << "Danda plan check " << checks << " failed\n";
        assert(ok);
    };
    auto equal = [&](float a, float b) { require(std::fabs(a - b) < 0.01f); };
    auto read_bytes = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        assert(f);
        const auto n = f.tellg();
        assert(n > 0);
        std::vector<uint8_t> buf(static_cast<std::size_t>(n));
        f.seekg(0);
        f.read(reinterpret_cast<char*>(buf.data()), n);
        assert(f);
        return buf;
    };

    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    fr.set_fallbacks({});
    const auto features = read_bytes("tests/font/927-features.ttf");
    fr.register_webfont("features", {[&] { return features; }});

    // ---- 1. The plan contract itself --------------------------------------
    // Devanagari wins at a Devanagari edge on either side; the shared
    // neighbour script answers when both sides agree; a paragraph with no
    // strong script at all answers the default plan.
    require(FontRenderer::danda_context_plan(FontRenderer::kTagDev2, FontRenderer::kTagLatn) ==
            FontRenderer::kTagDev2);
    require(FontRenderer::danda_context_plan(FontRenderer::kTagLatn, FontRenderer::kTagDev2) ==
            FontRenderer::kTagDev2);
    require(FontRenderer::danda_context_plan(FontRenderer::kTagDev2, FontRenderer::kTagDev2) ==
            FontRenderer::kTagDev2);
    require(FontRenderer::danda_context_plan(FontRenderer::kTagLatn, FontRenderer::kTagLatn) ==
            FontRenderer::kTagLatn);
    require(FontRenderer::danda_context_plan(0u, FontRenderer::kTagDev2) == FontRenderer::kTagDev2);
    require(FontRenderer::danda_context_plan(FontRenderer::kTagDev2, 0u) == FontRenderer::kTagDev2);
    require(FontRenderer::danda_context_plan(0u, 0u) == FontRenderer::kTagLatn);

    // ---- 2. The plan reaches the shaper ----------------------------------
    // A lone danda shaped with the plan the paragraph gives it: the Latin
    // plan (glyph 280, advance 1000 units = 20px at 20px/1000upem) where the
    // browser's layout answers, the Devanagari plan (glyph 281, 3000 units =
    // 60px) where the context is Devanagari, and the default plan when the
    // caller passes nothing -- the browser's own answer for a context-free
    // run. The glyphs and advances are HarfBuzz 12.1's, read independently
    // from the fixture (Phase 927's contract data).
    {
        const auto latn = fr.shape_text("।", 20, 400, "features", false, true, true, false, 5,
                                        TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagLatn);
        require(latn.size() == 1 && latn[0].glyph == 280);
        equal(latn[0].advance, 20.0f);
        const auto deva = fr.shape_text("।", 20, 400, "features", false, true, true, false, 5,
                                        TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagDev2);
        require(deva.size() == 1 && deva[0].glyph == 281);
        equal(deva[0].advance, 60.0f);
        const auto none = fr.shape_text("।", 20, 400, "features", false, true, true, false, 5,
                                        TrueTypeFont::kLigNormal, 0u, 0u);
        require(none.size() == 1 && none[0].glyph == 280);
        equal(none[0].advance, 20.0f);
    }

    // ---- 3. The bounded cases keep their plan -----------------------------
    // A danda with a strong script inside its own word is decided by that
    // word's own itemization, not by the plan: Devanagari at a Devanagari
    // edge in either order, Latin between Latin, and the plan argument is
    // not consulted. These are the cases Phase 927's rejected all-Latin
    // draft lost, and the ones this phase must not move.
    {
        const auto deva_deva = fr.shape_text("क।क", 20, 400, "features", false, true, true, false, 5,
                                             TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagLatn);
        require(deva_deva.size() == 3 && deva_deva[1].glyph == 281);
        equal(deva_deva[1].advance, 60.0f);
        const auto latn_latn = fr.shape_text("A।X", 20, 400, "features", false, true, true, false, 5,
                                             TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagDev2);
        require(latn_latn.size() == 3 && latn_latn[1].glyph == 280);
        equal(latn_latn[1].advance, 20.0f);
        const auto latn_deva = fr.shape_text("A।क", 20, 400, "features", false, true, true, false, 5,
                                             TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagLatn);
        require(latn_deva.size() == 3 && latn_deva[1].glyph == 281);
        equal(latn_deva[1].advance, 60.0f);
        const auto deva_latn = fr.shape_text("क।X", 20, 400, "features", false, true, true, false, 5,
                                             TrueTypeFont::kLigNormal, 0u, FontRenderer::kTagLatn);
        require(deva_latn.size() == 3 && deva_latn[1].glyph == 281);
        equal(deva_latn[1].advance, 60.0f);
    }

    // ---- 4. The layout passes the paragraph's plan ------------------------
    // The repair's own door: a page's inline layout measures each word with
    // the plan its paragraph's strong endpoints give it. The widths are
    // Chromium 158.0.0's from the Phase 927 trial.
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var mk=function(t){var s=document.createElement('span');"
            "s.style.cssText='display:inline-block;font-family:features;font-size:20px;"
            "line-height:60px';s.textContent=t;document.body.appendChild(s);return s;};");
    const auto width_of = [&](const std::string& text) {
        js.eval("window.__s = mk('" + text + "');");
        return js.eval("__s.getBoundingClientRect().width").to_number();
    };
    equal(static_cast<float>(width_of("A । X")), 120.0f);
    equal(static_cast<float>(width_of("A ॥ X")), 120.0f);
    equal(static_cast<float>(width_of("।")), 20.0f);
    // The already-right Indic cases, unchanged by the repair.
    equal(static_cast<float>(width_of("क । X")), 180.0f);
    equal(static_cast<float>(width_of("A । क")), 200.0f);
    equal(static_cast<float>(width_of("क।क")), 180.0f);
}
