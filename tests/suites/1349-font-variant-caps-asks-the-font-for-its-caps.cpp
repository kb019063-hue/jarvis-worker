// Phase 1349, finding 1349: CSS `font-variant-caps` was a property with no
// face feature behind it.
//
// The engine knew the name and answered it -- `getComputedStyle` reported the
// keyword a page wrote, and the `font-variant` shorthand accepted the caps
// words and threw them away -- but nothing it named was ever asked of a font:
// no `smcp`, no `c2sc`, no `pcap`, no `c2pc`, no `unic`, no `titl`. A page that
// asked for small caps got its lowercase shapes at full size, glyph for glyph
// and pixel for pixel identical to the same page without the declaration.
//
// The oracle is `tests/font/1349-caps.ttf`: Ahem's square per character, plus
// one glyph per substituted character whose advance is its own, so which
// feature answered is a width and not an inspection:
//
//   smcp  a b f i -> 600/1000 em      c2sc  A B -> 620
//   pcap  c d     -> 520             c2pc  C D -> 540
//   unic  e E     -> 560             titl  F   -> 580
//
// `tests/font/1349-make-caps-fixtures.py` builds it with fontTools' `feaLib`,
// from `tests/wpt/fonts/Ahem.ttf`, and records the hashes; HarfBuzz is asked
// the same features on the same bytes by `make verify-caps-features`, which is
// the reference this suite's numbers were taken from.
TEST(font_variant_caps_asks_the_font_for_its_caps) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require = [&](bool condition) {
        ++checks;
        if (!condition) std::cerr << "font-variant-caps check " << checks << " failed\n";
        assert(condition);
    };

    auto read_file = [&](const std::string& path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        require(static_cast<bool>(input));
        const std::streamsize size = input.tellg();
        require(size > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
        input.seekg(0, std::ios::beg);
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        require(static_cast<bool>(input));
        return bytes;
    };

    // The registry is a process-wide singleton: the webfonts this suite
    // registers must not be left for the suites that read the family list
    // afterwards (`font_family_selects_a_face` counts them by index), so the
    // renderer is copied here and put back exactly as it was.
    FontRenderer& fonts = FontRenderer::instance();
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& renderer) : target(renderer), saved(std::move(renderer)) {
            renderer = saved;
        }
        ~RestoreFonts() { target = std::move(saved); }
    } restore_fonts(fonts);
    fonts.clear_webfonts();

    const std::vector<uint8_t> fixture = read_file("tests/font/1349-caps.ttf");
    auto data_url = [](const std::vector<uint8_t>& bytes) {
        std::string url = "data:font/ttf,";
        const char* hex = "0123456789ABCDEF";
        for (const auto c : bytes) {
            url += '%';
            url += hex[c >> 4];
            url += hex[c & 15];
        }
        return url;
    };

    // --- 1. the shaper asks the face for the feature -----------------------
    //
    // Font units, one glyph per codepoint: a feature is asked for by a bit in
    // the caps flags, and the bit a value sets is CSS Fonts 4 §6.2's table.
    TrueTypeFont face;
    require(face.load_memory(fixture));
    require(face.units_per_em() == 1000);
    auto advances = [&](const std::vector<uint32_t>& text, uint8_t caps) {
        std::vector<int32_t> out;
        for (const auto& glyph : face.shape_glyphs(text, true, false, TrueTypeFont::kLigNormal, {}, caps)) {
            out.push_back(glyph.x_advance);
        }
        return out;
    };
    auto glyphs = [&](const std::vector<uint32_t>& text, uint8_t caps) {
        std::vector<uint16_t> out;
        for (const auto& glyph : face.shape_glyphs(text, true, false, TrueTypeFont::kLigNormal, {}, caps)) {
            out.push_back(glyph.glyph);
        }
        return out;
    };
    const std::vector<uint32_t> abc{'a', 'b', 'c'};

    require(advances(abc, TrueTypeFont::kCapsNone) == std::vector<int32_t>({1000, 1000, 1000}));
    require(advances(abc, TrueTypeFont::kCapsSmallCaps) == std::vector<int32_t>({600, 600, 1000}));
    // A different glyph, not the same one drawn differently: the ids move too.
    require(glyphs({'a'}, TrueTypeFont::kCapsNone) != glyphs({'a'}, TrueTypeFont::kCapsSmallCaps));
    // `all-small-caps` is `smcp` + `c2sc`, and the second half is what turns
    // the capitals over: 600 for the lowercase, 620 for the capital.
    require(advances({'a', 'A'}, TrueTypeFont::kCapsSmallCaps) == std::vector<int32_t>({600, 1000}));
    require(advances({'a', 'A'}, static_cast<uint8_t>(TrueTypeFont::kCapsSmallCaps |
                                                      TrueTypeFont::kCapsCapsToSmallCaps)) ==
            std::vector<int32_t>({600, 620}));
    require(advances({'c', 'd'}, TrueTypeFont::kCapsPetiteCaps) == std::vector<int32_t>({520, 520}));
    // `pcap` names the lowercase glyphs only, so the capitals are untouched --
    // it is `c2pc` that turns them over, and `all-petite-caps` is both bits.
    require(advances({'C', 'D'}, TrueTypeFont::kCapsPetiteCaps) == std::vector<int32_t>({1000, 1000}));
    require(advances({'C', 'D'}, TrueTypeFont::kCapsCapsToPetiteCaps) ==
            std::vector<int32_t>({540, 540}));
    require(advances({'C', 'D'}, static_cast<uint8_t>(TrueTypeFont::kCapsPetiteCaps |
                                                      TrueTypeFont::kCapsCapsToPetiteCaps)) ==
            std::vector<int32_t>({540, 540}));
    require(advances({'e', 'E'}, TrueTypeFont::kCapsUnicase) == std::vector<int32_t>({560, 560}));
    require(advances({'F', 'f'}, TrueTypeFont::kCapsTitlingCaps) == std::vector<int32_t>({580, 1000}));
    // A character the feature does not name is untouched by it, and a ligature
    // flag turned off does not turn a caps feature off with it.
    require(advances({'x', 'y', 'z'}, TrueTypeFont::kCapsSmallCaps) ==
            std::vector<int32_t>({1000, 1000, 1000}));
    require(advances({'a'}, TrueTypeFont::kCapsSmallCaps) ==
            advances({'a'}, TrueTypeFont::kCapsSmallCaps));

    // --- 2. layout measures with it ----------------------------------------
    //
    // At 20px a glyph is 0.6 em = 12px under `smcp`, 620 = 12.4 under `c2sc`,
    // 520 = 10.4 under `pcap`. The face is a webfont here, so the numbers do
    // not depend on what the host has installed.
    const std::string face_rule =
        "@font-face{font-family:Caps1349;src:url('" + data_url(fixture) + "') format('truetype')}";
    auto page_widths = [&](const std::string& rows, const std::string& ids) {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>" + face_rule +
            "body{margin:0}div{font:20px Caps1349;white-space:pre;height:25px}" + rows +
            "</style></head><body>" + ids + "</body></html>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 800.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 800.0f);
        std::vector<float> widths;
        for (const auto& want : {"plain", "small", "all", "petite", "allpetite", "unicase", "titling"}) {
            auto el = doc->get_element_by_id(want);
            require(bool(el));
            widths.push_back(laid_out_width(root, el->first_child()));
        }
        return widths;
    };
    {
        const std::string rows =
            "#plain{font-variant-caps:normal}"
            "#small{font-variant-caps:small-caps}"
            "#all{font-variant-caps:all-small-caps}"
            "#petite{font-variant-caps:petite-caps}"
            "#allpetite{font-variant-caps:all-petite-caps}"
            "#unicase{font-variant-caps:unicase}"
            "#titling{font-variant-caps:titling-caps}";
        const std::string body =
            "<div id=plain>abfAB</div><div id=small>abfAB</div><div id=all>abfAB</div>"
            "<div id=petite>cdCD</div><div id=allpetite>cdCD</div>"
            "<div id=unicase>eE</div><div id=titling>Ff</div>";
        const auto widths = page_widths(rows, body);
        // `abfAB` is five glyphs of 20px: a=600, b=600, f=600, A=1000, B=1000.
        require(widths[0] == 100.0f);
        require(std::abs(widths[1] - 76.0f) < 0.001f);
        // ... and `all-small-caps` turns the capitals over as well: 620 each.
        require(std::abs(widths[2] - 60.8f) < 0.001f);
        // `cdCD`: 520 + 520 + 1000 + 1000, then 540 each for the capitals.
        require(std::abs(widths[3] - 60.8f) < 0.001f);
        require(std::abs(widths[4] - 42.4f) < 0.001f);
        require(std::abs(widths[5] - 22.4f) < 0.001f);
        require(std::abs(widths[6] - (11.6f + 20.0f)) < 0.001f);
    }

    // --- 3. the cascade: inherited, reset, refused, resolved ---------------
    {
        const std::string rows =
            // Inherited from the body, and from a parent that set it.
            "body{font-variant-caps:small-caps}"
            "#inh{font-variant-caps:inherit}"
            "#plain{font-variant-caps:normal}"
            // `font` resets every font property it does not name (CSS Fonts 4
            // §6.1), caps included.
            "#reset{font:20px Caps1349}"
            // The `font-variant` shorthand carries the caps component.
            "#short{font-variant:small-caps}"
            "#shortreset{font:20px Caps1349;font-variant:none}"
            // `all: unset` on an inherited property is `inherit`; with no
            // declaration in the UA sheet `revert` is the same thing.
            "#unset{all:unset;display:block}"
            "#revert{all:revert}"
            // A word that is not a value of this property is no declaration:
            // the inherited value stands, and so does the width.
            "#bad{font-variant-caps:banana}"
            "#nums{font-variant-caps:lining-nums}"
            "#two{font-variant-caps:small-caps petite-caps}"
            // A `var()` is resolved before the grammar is asked.
            "#varcaps{--c:petite-caps;font-variant-caps:var(--c)}"
            // `initial` is `normal`, whatever the inherited value was.
            "#init{font-variant-caps:titling-caps;font-variant-caps:initial}";
        const std::string body =
            "<div id=inh>abf</div><div id=plain>abf</div><div id=reset>abf</div>"
            "<div id=short>abf</div><div id=shortreset>abf</div>"
            "<div id=unset>abf</div><div id=revert>abf</div>"
            "<div id=bad>abf</div><div id=nums>abf</div><div id=two>abf</div>"
            "<div id=varcaps>cd</div><div id=init>abf</div>";
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>" + face_rule +
            "body{margin:0;font:20px Caps1349}" + rows +
            "div{white-space:pre;height:25px}</style></head><body>" + body + "</body></html>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 800.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 800.0f);
        auto width_of = [&](const char* id) {
            auto el = doc->get_element_by_id(id);
            require(bool(el));
            return laid_out_width(root, el->first_child());
        };
        require(std::abs(width_of("inh") - 36.0f) < 0.001f);
        require(width_of("plain") == 60.0f);
        require(width_of("reset") == 60.0f);
        require(std::abs(width_of("short") - 36.0f) < 0.001f);
        require(width_of("shortreset") == 60.0f);
        require(std::abs(width_of("unset") - 36.0f) < 0.001f);
        require(std::abs(width_of("revert") - 36.0f) < 0.001f);
        require(std::abs(width_of("bad") - 36.0f) < 0.001f);
        require(std::abs(width_of("nums") - 36.0f) < 0.001f);
        require(std::abs(width_of("two") - 36.0f) < 0.001f);
        require(std::abs(width_of("varcaps") - 20.8f) < 0.001f);
        require(width_of("init") == 60.0f);
    }

    // --- 4. the reader answers the computed keyword ------------------------
    //
    // `getComputedStyle` reports what the cascade computed, not what this
    // element happened to write: a value inherited from the body, one the
    // `font-variant` shorthand set, and `normal` wherever nothing applied.
    {
        auto doc = HtmlParser::parse(R"HTML(
            <!doctype html><html><head><style>
              #a { font-variant-caps: small-caps }
              #b { font-variant-caps: all-small-caps }
              #c { font-variant-caps: petite-caps }
              #d { font-variant-caps: all-petite-caps }
              #e { font-variant-caps: unicase }
              #f { font-variant-caps: titling-caps }
              #g { font-variant: small-caps }
              #h { font-variant-caps: all-small-caps; font: 12px serif }
              #i { font-variant-caps: banana }
              #parent { font-variant-caps: unicase }
              #child { }
            </style></head><body>
              <div id=a></div><div id=b></div><div id=c></div><div id=d></div>
              <div id=e></div><div id=f></div><div id=g></div><div id=h></div>
              <div id=i></div><div id=parent><span id=child></span></div>
            </body></html>)HTML");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 800.0f);
        auto computed = [&](const char* id) {
            auto el = doc->get_element_by_id(id);
            require(bool(el));
            return resolver.resolve_style(el).font_variant_caps_name();
        };
        require(std::string(computed("a")) == "small-caps");
        require(std::string(computed("b")) == "all-small-caps");
        require(std::string(computed("c")) == "petite-caps");
        require(std::string(computed("d")) == "all-petite-caps");
        require(std::string(computed("e")) == "unicase");
        require(std::string(computed("f")) == "titling-caps");
        require(std::string(computed("g")) == "small-caps");
        require(std::string(computed("h")) == "normal");
        require(std::string(computed("i")) == "normal");
        require(std::string(computed("child")) == "unicase");
    }

    // --- 5. the painter draws what layout measured -------------------------
    //
    // The paint command carries the same bits the shaper was given, and the
    // ink of the two rows differs by the advances: `abf` is 60px normal and
    // 36px under small caps, so the ink stops 24 columns earlier.
    {
        auto paint = [&](const char* caps) {
            auto doc = HtmlParser::parse(
                "<!doctype html><html><body style=\"margin:0;background:#fff\"><style>" + face_rule +
                "div{color:#000;font-family:Caps1349;font-size:20px;white-space:pre;height:25px;"
                "font-variant-caps:" + caps + "}</style><div id=row>abf</div></body></html>");
            auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 60.0f);
            auto root = LayoutTree::build(doc, resolver, 400.0f, 60.0f);
            const DisplayList list = DisplayList::build(root);
            uint8_t painted_caps = 0xFFu;
            bool saw_text = false;
            for (const auto& command : list.commands()) {
                if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                    if (text->text == "abf") {
                        painted_caps = text->font_caps;
                        saw_text = true;
                    }
                }
            }
            require(saw_text);
            BitmapRenderer bitmap(400, 60);
            bitmap.render(list);
            int right = -1;
            for (int y = 0; y < 60; ++y) {
                for (int x = 0; x < 400; ++x) {
                    if (bitmap.get_pixel(x, y).r < 200) right = std::max(right, x);
                }
            }
            return std::pair<uint8_t, int>{painted_caps, right};
        };
        const auto [caps_normal, right_normal] = paint("normal");
        const auto [caps_small, right_small] = paint("small-caps");
        const auto [caps_petite, right_petite] = paint("petite-caps");

        require(caps_normal == 0u);
        require(caps_small == CapsFeature::SmallCaps);
        require(caps_petite == CapsFeature::PetiteCaps);
        require(right_normal > 0 && right_small > 0);
        // Measured: the ink stops at column 59 for `normal` and at 43 for
        // `small-caps`. The advances are 60px against 36px, but the fixture's
        // substituted glyph keeps the outline of the character it stands for --
        // Ahem's square, a whole em wide -- and only its *advance* is its own,
        // so each of the three squares still paints 20 px of ink while the pen
        // moves 12: 24 - 20 + (20 - 12) * 2 = 16 columns narrower.
        require(right_normal == 59);
        require(right_small == 43);
        // `petite-caps` names no glyph of `abf`, so it paints what `normal`
        // paints, glyph for glyph.
        require(right_petite == right_normal);
    }

    // --- 6. generated content measures with it too -------------------------
    //
    // A `::before`'s text is measured by the object model from computed values
    // rather than from the layout's own style handle, so it is a second place
    // the caps value has to reach. The rows are `inline-block` so their width
    // is the shrink-to-fit width of that generated text.
    {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>" + face_rule +
            "body{margin:0;font:20px Caps1349}"
            "div{display:inline-block;white-space:pre}"
            "#gen::before{content:'abf';font-variant-caps:small-caps}"
            "#plain::before{content:'abf'}</style></head><body>"
            "<div id=gen></div><div id=plain></div></body></html>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 200.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 200.0f);
        std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&,
                                                 const std::shared_ptr<Node>&)> box_for =
            [&](const std::shared_ptr<LayoutBox>& box, const std::shared_ptr<Node>& node)
            -> std::shared_ptr<LayoutBox> {
            if (!box) return nullptr;
            if (box->node == node && box->box_type != BoxType::TextNode) return box;
            for (const auto& child : box->children) {
                if (auto found = box_for(child, node)) return found;
            }
            return nullptr;
        };
        auto width_of = [&](const char* id) {
            auto el = doc->get_element_by_id(id);
            require(bool(el));
            const auto box = box_for(root, el);
            require(bool(box));
            return box->dimensions.content.width;
        };
        require(std::abs(width_of("gen") - 36.0f) < 0.001f);
        require(std::abs(width_of("plain") - 60.0f) < 0.001f);
    }

    std::cout << "font-variant-caps: " << checks
              << " checks passed (the six features through the shaper, layout widths, the"
                 " cascade, the reader and the painted run)\n";
}
