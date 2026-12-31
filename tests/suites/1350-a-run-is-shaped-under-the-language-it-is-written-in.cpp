// Phase 1350, finding 1350: a run is shaped under the language system the
// language it is written in selects. `ot_language_tags` maps BCP-47 subtags
// to OpenType language tags; a script's matched `LangSys` record's feature
// list REPLACES that script's `defaultLangSys` (per table — no record for
// the language means the default answers), and an absent `defaultLangSys`
// is NO features, not the first named record. HarfBuzz 12.1.0 answers the
// same on the same fixture (`tools/shaping/`, `1350-locl.ttf`); every row
// below is pinned to that differential. `lang`/`xml:lang` on an element
// reaches measurement and layout — inherited, overridden by an element's
// own attribute, and stopped by an empty one.
TEST(a_run_is_shaped_under_the_language_it_is_written_in) {
    using namespace litebird;
    auto read = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        assert(f);
        auto n = f.tellg();
        assert(n > 0);
        std::vector<uint8_t> b(static_cast<std::size_t>(n));
        f.seekg(0);
        f.read(reinterpret_cast<char*>(b.data()), n);
        assert(f);
        return b;
    };

    // --- The BCP-47 -> OpenType mapping -------------------------------
    // Four-character tags are OpenType's; `0x53524220` is `'SRB '`.
    const uint32_t SRB = 0x53524220u, MKD = 0x4D4B4420u, RUS = 0x52555320u;
    const uint32_t ROM = 0x524F4D20u, MOL = 0x4D4F4C20u, ZHS = 0x5A485320u;
    const uint32_t ZHT = 0x5A485420u, PTB = 0x50544220u, PTG = 0x50544720u;
    const uint32_t CAT = 0x43415420u, ESP = 0x45535020u, ECP = 0x45435020u;
    const uint32_t FRA = 0x46524120u, FRC = 0x46524320u, SKY = 0x534B5920u;
    const uint32_t SKS = 0x534B5320u, DEU = 0x44455520u, TRK = 0x54524B20u;
    const uint32_t KUR = 0x4B555220u, SND = 0x534E4420u, URD = 0x55524420u;
    assert(ot_language_tags("sr") == std::vector<uint32_t>{SRB});
    assert(ot_language_tags("sr-Latn") == std::vector<uint32_t>{SRB});
    assert(ot_language_tags("sr-Cyrl") == std::vector<uint32_t>{SRB});
    assert(ot_language_tags("SR-LATN") == std::vector<uint32_t>{SRB});
    assert(ot_language_tags("sr_Latn") == std::vector<uint32_t>{SRB});
    assert(ot_language_tags("mk") == std::vector<uint32_t>{MKD});
    assert(ot_language_tags("ru") == std::vector<uint32_t>{RUS});
    assert(ot_language_tags("ro") == std::vector<uint32_t>{ROM});
    assert(ot_language_tags("mo") == (std::vector<uint32_t>{MOL, ROM}));
    assert(ot_language_tags("ro-md") == (std::vector<uint32_t>{MOL, ROM}));
    assert(ot_language_tags("zh-hans") == std::vector<uint32_t>{ZHS});
    assert(ot_language_tags("zh-cn") == std::vector<uint32_t>{ZHS});
    assert(ot_language_tags("zh-hant") == std::vector<uint32_t>{ZHT});
    assert(ot_language_tags("zh-tw") == std::vector<uint32_t>{ZHT});
    assert(ot_language_tags("pt-br") == std::vector<uint32_t>{PTB});
    assert(ot_language_tags("pt") == std::vector<uint32_t>{PTG});
    assert(ot_language_tags("ca") == std::vector<uint32_t>{CAT});
    assert(ot_language_tags("es") == std::vector<uint32_t>{ESP});
    assert(ot_language_tags("es-419") == (std::vector<uint32_t>{ECP, ESP}));
    assert(ot_language_tags("fr") == std::vector<uint32_t>{FRA});
    assert(ot_language_tags("fr-ca") == (std::vector<uint32_t>{FRC, FRA}));
    assert(ot_language_tags("sk") == (std::vector<uint32_t>{SKY, SKS}));
    assert(ot_language_tags("de") == std::vector<uint32_t>{DEU});
    assert(ot_language_tags("tr") == std::vector<uint32_t>{TRK});
    assert(ot_language_tags("ku") == std::vector<uint32_t>{KUR});
    assert(ot_language_tags("sd") == std::vector<uint32_t>{SND});
    assert(ot_language_tags("ur") == std::vector<uint32_t>{URD});
    // Unmapped, unknown and empty answers mean `defaultLangSys`.
    assert(ot_language_tags("und").empty());
    assert(ot_language_tags("").empty());
    assert(ot_language_tags("zz").empty());
    assert(ot_language_tags("zz-ZZ").empty());

    // --- Language-system selection on the fixture font ----------------
    // `1350-locl.ttf` (built by tools/shaping/make_locl_fixture.py): GSUB
    // `ccmp` de->delocl under `dflt` only, `locl` be->belocl under `SRB `
    // only; GPOS `kern` pe te -100 under `dflt` only. Rows are
    // (glyph, x_advance) in font units. `sr` shapes `belocl` but NOT
    // `delocl` — the matched record replaces the default — while the kern
    // survives, because GPOS has no `SRB ` record at all and the default
    // answers. `und`/`ru`/`mk`/`zz` shape the default forms.
    const auto fixture = read("tests/font/1350-locl.ttf");
    TrueTypeFont font;
    assert(font.load_memory(fixture));
    const std::vector<uint32_t> run = {0x0431, 0x0433, 0x0434, 0x043F, 0x0442};
    struct Row { uint32_t glyph; int advance; };
    const std::vector<Row> default_rows = {
        {1, 500}, {2, 600}, {7, 800}, {4, 500}, {5, 700}};
    const std::vector<Row> serbian_rows = {
        {6, 900}, {2, 600}, {3, 600}, {4, 500}, {5, 700}};
    auto check_rows = [&](std::string_view lang, const std::vector<Row>& want) {
        const auto got = font.shape_glyphs(run, true, false, TrueTypeFont::kLigNormal,
                                           {}, TrueTypeFont::kCapsNone, ot_language_tags(lang));
        assert(got.size() == want.size());
        for (std::size_t i = 0; i < want.size(); ++i) {
            if (got[i].glyph != want[i].glyph || got[i].x_advance != want[i].advance) {
                std::cerr << "1350 row mismatch lang='" << lang << "' at " << i
                          << ": got (" << got[i].glyph << "," << got[i].x_advance
                          << ") want (" << want[i].glyph << "," << want[i].advance
                          << ")\n";
                assert(false);
            }
        }
    };
    check_rows("und", default_rows);
    check_rows("", default_rows);
    check_rows("ru", default_rows);   // no `RUS ` record -> default
    check_rows("mk", default_rows);   // no `MKD ` record -> default
    check_rows("zz", default_rows);   // unmapped -> default
    check_rows("sr", serbian_rows);   // `SRB ` record replaces the default
    check_rows("sr-Latn", serbian_rows);
    // The kern under `sr`: GPOS has no `SRB ` record, so the default's
    // kern still answers (pe's advance 500, kerned from 600) — this is
    // HarfBuzz 12.1.0's answer on the same font.
    {
        const auto got = font.shape_glyphs(run, true, false, TrueTypeFont::kLigNormal,
                                           {}, TrueTypeFont::kCapsNone, ot_language_tags("sr"));
        assert(got[3].x_advance == 500);
    }

    // An absent `defaultLangSys` is NO features — `1350-nodflt.ttf` has
    // only a `SRB ` record. `und`/`ru`/`zz` shape the raw forms (the
    // builders used to promote the first named record to everyone's
    // default, giving them `belocl`); `sr` gets its record's.
    TrueTypeFont nodflt;
    assert(nodflt.load_memory(read("tests/font/1350-nodflt.ttf")));
    const std::vector<Row> raw_rows = {
        {1, 500}, {2, 600}, {3, 600}, {4, 600}, {5, 700}};
    const std::vector<Row> nodflt_serbian_rows = {
        {6, 900}, {2, 600}, {3, 600}, {4, 600}, {5, 700}};
    auto check_nodflt = [&](std::string_view lang, const std::vector<Row>& want) {
        const auto got = nodflt.shape_glyphs(run, true, false, TrueTypeFont::kLigNormal,
                                             {}, TrueTypeFont::kCapsNone, ot_language_tags(lang));
        assert(got.size() == want.size());
        for (std::size_t i = 0; i < want.size(); ++i) {
            if (got[i].glyph != want[i].glyph || got[i].x_advance != want[i].advance) {
                std::cerr << "1350 nodflt row mismatch lang='" << lang << "' at "
                          << i << "\n";
                assert(false);
            }
        }
    };
    check_nodflt("und", raw_rows);
    check_nodflt("ru", raw_rows);
    check_nodflt("zz", raw_rows);
    check_nodflt("sr", nodflt_serbian_rows);

    // --- The public matcher carries the language ----------------------
    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    fr.register_webfont("locl1350", {[fixture] { return fixture; }});
    const std::string text = "\xD0\xB1\xD0\xB3\xD0\xB4\xD0\xBF\xD1\x82";  // бгдпт
    // measure_text: 3100 vs 3300 font units * 20px / 1000 upem = 62 vs 66.
    const float w_sr = fr.measure_text(text, 20, 400, "locl1350", false, true,
                                       5, true, false, TrueTypeFont::kLigNormal,
                                       0u, /*script_context_danda=*/0u, 0.0f, 0.0f, TrueTypeFont::kCapsNone, "sr");
    const float w_ru = fr.measure_text(text, 20, 400, "locl1350", false, true,
                                       5, true, false, TrueTypeFont::kLigNormal,
                                       0u, /*script_context_danda=*/0u, 0.0f, 0.0f, TrueTypeFont::kCapsNone, "ru");
    const float w_und = fr.measure_text(text, 20, 400, "locl1350", false, true,
                                        5, true, false, TrueTypeFont::kLigNormal);
    assert(std::fabs(w_sr - 66.0f) < 0.01f);
    assert(std::fabs(w_ru - 62.0f) < 0.01f);
    assert(std::fabs(w_und - 62.0f) < 0.01f);
    // shape_text: the first shaped glyph says which form was chosen.
    const auto sh_sr = fr.shape_text(text, 20, 400, "locl1350", false, true,
                                     true, false, 5, TrueTypeFont::kLigNormal,
                                     0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, TrueTypeFont::kCapsNone, "sr");
    const auto sh_ru = fr.shape_text(text, 20, 400, "locl1350", false, true,
                                     true, false, 5, TrueTypeFont::kLigNormal,
                                     0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, TrueTypeFont::kCapsNone, "ru");
    assert(!sh_sr.empty() && !sh_ru.empty());
    assert(std::fabs(sh_sr[0].advance - 18.0f) < 0.01f);   // belocl 900 * 20/1000
    assert(std::fabs(sh_ru[0].advance - 10.0f) < 0.01f);   // be 500 * 20/1000

    // --- `lang` reaches layout through the tree -----------------------
    const auto bytes = read("tests/font/1350-locl.ttf");
    std::string b64;
    {
        static const char kEnc[] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        unsigned val = 0;
        int bits = -8;
        for (uint8_t c : bytes) {
            val = (val << 8) + c;
            bits += 8;
            while (bits >= 0) {
                b64.push_back(kEnc[(val >> bits) & 0x3F]);
                bits -= 6;
            }
        }
        if (bits > -6) b64.push_back(kEnc[((val << 8) >> (bits + 8)) & 0x3F]);
        while (b64.size() % 4) b64.push_back('=');
    }
    const std::string head =
        "<!doctype html><style>"
        "@font-face { font-family: locl1350; src: url(data:font/ttf;base64," +
        b64 + ") }"
        "body { margin: 0 } p { margin: 0; font-family: locl1350; font-size: 20px }"
        "</style>";
    auto width_of = [&](const std::string& html, const char* id) {
        TestPage page(TestPage::WithUrl{});
        page.load(head + html);
        return std::stof(page.js.eval(
            std::string("String(document.getElementById('") + id +
            "').getBoundingClientRect().width)").to_string());
    };
    const char* run_html =
        "<p lang='sr'><span id='a'>бгдпт</span></p>"            // inherited
        "<p lang='ru'><span id='b'>бгдпт</span></p>"            // inherited
        "<p lang='ru'><span id='c' lang='sr'>бгдпт</span></p>"  // own wins
        "<p lang='sr'><span id='d' lang=''>бгдпт</span></p>"    // empty stops
        "<p lang='sr'><span id='e' xml:lang='ru'>бгдпт</span></p>"  // inert in HTML
        "<p lang='ru'><span id='f' lang='sr-Latn'>бгдпт</span></p>";  // subtag
    assert(std::fabs(width_of(run_html, "a") - 66.0f) < 0.5f);
    assert(std::fabs(width_of(run_html, "b") - 62.0f) < 0.5f);
    assert(std::fabs(width_of(run_html, "c") - 66.0f) < 0.5f);
    assert(std::fabs(width_of(run_html, "d") - 62.0f) < 0.5f);
    // `xml:lang` written in an HTML document is not a language attribute
    // (Phase 735 measured Chrome 158): the inherited `sr` stands.
    assert(std::fabs(width_of(run_html, "e") - 66.0f) < 0.5f);
    assert(std::fabs(width_of(run_html, "f") - 66.0f) < 0.5f);
}
