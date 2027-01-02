// Phase 1487, finding 1487: `font-feature-settings` is the low-level door to
// the same six OpenType features `font-variant-caps` names, and it opened onto
// nothing.
//
// Phase 1349 made the property ask a face for `smcp`/`c2sc`/`pcap`/`c2pc`/
// `unic`/`titl`; Phase 1395 synthesised them where the face has none.
// `font-feature-settings: "smcp" 1` -- CSS Fonts 4 §6.5's declaration, the one
// a page writes when it wants *this* feature and no others -- was parsed by
// `parse_font_feature_ligatures`, which knows four ligature tags and dropped
// these six on the floor: the declaration was a declaration of nothing.
//
// The fixture is Phase 1349's `tests/font/1349-caps.ttf`: Ahem with the six
// features and a substitution of its own advance per character, so which
// feature was asked for is a width and not an inspection of pixels --
//
//   smcp  a b f i  600      c2sc  A B  620      pcap  c d  520
//   c2pc  C D  540          unic  e E  560      titl  F    580
//
// and every other character is Ahem's one em. At 20px `abf` is 60px with
// nothing asked for and 36px under `"smcp" 1`; `AB` is 40px and 24.8px under
// `"c2sc" 1`. Chromium 158 answers the same page with 36, 24.813, 60 for
// `small-caps` with `"smcp" 0`, 36 for `"smcp" 1000`, 60 for `"kern" 1`, 24.406
// for `aA` under `"smcp" 1,"c2sc" 1` and 23.609 for `Ff` under
// `titling-caps` with `"smcp" 1` -- the extra 1/64 being its `LayoutUnit`
// snapping, which this engine does not do; the numbers are written beside the
// checks. The tags compose with the property the way §6.5 orders them --
// the low-level declaration applies last, so `font-variant-caps: small-caps`
// with `"smcp" 0` asks for nothing at all -- and the composition is what the
// shaper is handed and what the measurement cache is keyed by.
TEST(font_feature_settings_asks_the_font_for_its_caps) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require_at = [&](bool condition, int line) {
        ++checks;
        if (!condition) std::cerr << "font-feature-settings caps check " << checks
                                  << " failed at line " << line << "\n";
        assert(condition);
    };
#define CHECK1487(condition) require_at((condition), __LINE__)

    auto read_file = [&](const std::string& path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        CHECK1487(static_cast<bool>(input));
        const std::streamsize size = input.tellg();
        CHECK1487(size > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
        input.seekg(0, std::ios::beg);
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        CHECK1487(static_cast<bool>(input));
        return bytes;
    };

    // The registry is a process-wide singleton, and a family left behind is
    // counted by the suites that list families: put it back as it was found.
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

    const std::vector<uint8_t> caps_bytes = read_file("tests/font/1349-caps.ttf");
    CHECK1487(fonts.register_webfont("Caps1487", {[&] { return caps_bytes; }}) >= 0);

    // --- 1. the face under the shaper: the bits the tags will set -----------
    //
    // The same fixture Phase 1349 grades the property with, asked directly:
    // the shaper's answer for the six tags is what this phase has to deliver to
    // it from the low-level declaration.
    auto width = [&](const char* text, uint8_t caps) {
        return fonts.measure_text(text, 20.0f, 400, "Caps1487", false, true, 5, true, false,
                                  TrueTypeFont::kLigNormal, 0u, /*script_context_danda=*/0u, 0.0f, 0.0f, caps);
    };
    const auto caps_none = static_cast<uint8_t>(TrueTypeFont::kCapsNone);
    const auto caps_smcp = static_cast<uint8_t>(TrueTypeFont::kCapsSmallCaps);
    const auto caps_c2sc = static_cast<uint8_t>(TrueTypeFont::kCapsCapsToSmallCaps);
    const auto caps_pcap = static_cast<uint8_t>(TrueTypeFont::kCapsPetiteCaps);
    const auto caps_unic = static_cast<uint8_t>(TrueTypeFont::kCapsUnicase);
    const auto caps_titl = static_cast<uint8_t>(TrueTypeFont::kCapsTitlingCaps);
    CHECK1487(std::abs(width("abf", caps_none) - 60.0f) < 0.001f);
    CHECK1487(std::abs(width("abf", caps_smcp) - 36.0f) < 0.001f);
    CHECK1487(std::abs(width("AB", caps_none) - 40.0f) < 0.001f);
    CHECK1487(std::abs(width("AB", caps_c2sc) - 24.8f) < 0.001f);
    CHECK1487(std::abs(width("cd", caps_pcap) - 20.8f) < 0.001f);
    CHECK1487(std::abs(width("eE", caps_unic) - 22.4f) < 0.001f);
    CHECK1487(std::abs(width("F", caps_titl) - 11.6f) < 0.001f);

    // --- 2. a page asks for them through `font-feature-settings` ------------
    //
    // Every case below is the width of one laid-out run on a page whose `<div>`
    // carries the declarations, so the value went through the parser, the
    // cascade, `ComputedStyle::caps_flags()`, the layout measurement and the
    // registry -- the whole way, and not a shaper called with bits by hand.
    auto page_width = [&](const std::string& declarations, const std::string& text) {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><body style=\"margin:0\"><style>"
            "div{font-family:Caps1487;font-size:20px;white-space:pre;" + declarations +
            "}</style><div id=row>" + text + "</div></body></html>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 200.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 200.0f);
        auto el = doc->get_element_by_id("row");
        CHECK1487(bool(el));
        return laid_out_width(root, el->first_child());
    };

    // The declaration alone, for each of the six tags.
    CHECK1487(std::abs(page_width("", "abf") - 60.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 1", "abf") - 36.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"c2sc\" 1", "AB") - 24.8f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"c2sc\" 1", "AB") - 24.8125f) < 0.02f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"pcap\" 1", "cd") - 20.8f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"c2pc\" 1", "CD") - 21.6f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"unic\" 1", "eE") - 22.4f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"titl\" 1", "F") - 11.6f) < 0.001f);
    // Two tags in one list, and the comma is the separator: `a` from `smcp`,
    // `A` from `c2sc` -- 600 and 620 units, 12 + 12.4 = 24.4px.
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 1,\"c2sc\" 1", "aA") - 24.4f) <
              0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 1,\"c2sc\" 1", "aA") - 24.40625f) <
              0.02f);

    // An unquoted or malformed list is not a declaration of this property, and
    // the inherited value stands -- here, nothing.
    CHECK1487(std::abs(page_width("font-feature-settings:smcp 1", "abf") - 60.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" -1", "abf") - 60.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smc\" 1", "abf") - 60.0f) < 0.001f);

    // `on`/`off` are the keywords of the value, `0`/`1` the numbers, and every
    // positive integer enables: `smcp` is the same three ways.
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" on", "abf") - 36.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 1000", "abf") - 36.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" off", "abf") - 60.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 0", "abf") - 60.0f) < 0.001f);
    // The same tag twice: the last one is the one that stands, which is the
    // order the walk applies them in (and the order the ligature lane has
    // always applied its own).
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 1,\"smcp\" 0", "abf") - 60.0f) <
              0.001f);
    CHECK1487(std::abs(page_width("font-feature-settings:\"smcp\" 0,\"smcp\" 1", "abf") - 36.0f) <
              0.001f);
    // `normal` is the value that asks for nothing, and it is not a tag.
    CHECK1487(std::abs(page_width("font-feature-settings:normal;font-variant-caps:small-caps",
                                  "abf") - 36.0f) < 0.001f);
    // A tag this engine has no feature for is a declaration that parses and
    // changes nothing here: `kern` is Ahem's pair table, and this face has none
    // of that either, so the two rows are the same width and neither is
    // dropped.
    CHECK1487(std::abs(page_width("font-feature-settings:\"kern\" 1", "abf") - 60.0f) < 0.001f);
    // The ligature lane still works through the same walk.
    CHECK1487(std::abs(page_width("font-feature-settings:\"liga\" 0", "abf") - 60.0f) < 0.001f);

    // --- 3. the two doors compose, and the low-level one is last ------------
    //
    // CSS Fonts 4 §6.5: `font-feature-settings` is applied after the
    // high-level properties, so a disabled tag wins over a property that asked
    // for the same feature, and an enabled one fills in what the property did
    // not ask for.
    CHECK1487(std::abs(page_width("font-variant-caps:small-caps", "abf") - 36.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-variant-caps:small-caps;font-feature-settings:\"smcp\" 1",
                                  "abf") - 36.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-variant-caps:small-caps;font-feature-settings:\"smcp\" 0",
                                  "abf") - 60.0f) < 0.001f);
    // The property's other half survives the disable: `all-small-caps` is
    // `smcp` and `c2sc`, and only `smcp` was turned off, so the capitals are
    // still substituted -- 620 units each, 24.8px for `AB` -- while the
    // lowercase letters are untouched, 40px for `ab`.
    CHECK1487(std::abs(page_width("font-variant-caps:all-small-caps;font-feature-settings:\"smcp\" 0",
                                  "AB") - 24.8f) < 0.001f);
    CHECK1487(std::abs(page_width("font-variant-caps:all-small-caps;font-feature-settings:\"smcp\" 0",
                                  "ab") - 40.0f) < 0.001f);
    // And a tag the property did not name stands on its own: `titling-caps`
    // asks for `titl` only.
    CHECK1487(std::abs(page_width("font-variant-caps:titling-caps;font-feature-settings:\"smcp\" 1",
                                  "Ff") - 11.6f - 12.0f) < 0.001f);
    CHECK1487(std::abs(page_width("font-variant-caps:titling-caps;font-feature-settings:\"smcp\" 1",
                                  "Ff") - 23.609375f) < 0.02f);

    // --- 4. inherited, and the four copies the ligature pair has -----------
    //
    // `font-feature-settings` inherits (§6.5 gives it the font group's
    // inheritance), so a child of a `<div>` that enabled `smcp` has it too --
    // and the four places this engine copies the ligature bytes have to copy
    // these as well, or the child is measured under one style and drawn under
    // another.
    {
        auto child_width = [&](const std::string& parent_decls, const std::string& child_decls,
                               const std::string& text) {
            auto doc = HtmlParser::parse(
                "<!doctype html><html><body style=\"margin:0\"><style>"
                "div{font-family:Caps1487;font-size:20px;white-space:pre}\n"
                "#outer{" + parent_decls + "}#row{" + child_decls + "}"
                "</style><div id=outer><div id=row>" + text + "</div></div></body></html>");
            auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 200.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 200.0f);
            auto inner = doc->get_element_by_id("row");
            CHECK1487(bool(inner));
            return laid_out_width(root, inner->first_child());
        };
        // Inherited: 36px, the parent's substitution.
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1", "", "abf") - 36.0f) <
                  0.001f);
        // `inherit` is the same value spelled out; `initial` asks for nothing;
        // `normal` clears it; `unset` inherits it back.
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:inherit", "abf") - 36.0f) < 0.001f);
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:initial", "abf") - 60.0f) < 0.001f);
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:normal", "abf") - 60.0f) < 0.001f);
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:unset", "abf") - 36.0f) < 0.001f);
        // `all: unset` restores the inherited snapshot -- including this pair,
        // which is the copy taken at the `all` snapshot in the resolver, and
        // the `display` the reset also takes away, so the box is asked for
        // again after it.
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:normal;all:unset;display:block", "abf") - 36.0f) <
                  0.001f);
        // A declaration of `font-feature-settings` in the child replaces the
        // whole value: the parent's `smcp` is not added to the `c2sc` written
        // here, so the lowercase letters are still Ahem's em and only the
        // capitals move.
        CHECK1487(std::abs(child_width("font-feature-settings:\"smcp\" 1",
                                       "font-feature-settings:\"c2sc\" 1", "aA") - 32.4f) < 0.001f);
    }

    // --- 5. one page, two rows: the measurement cache keeps them apart ------
    //
    // `MeasureKey` carries the composed caps bits, so a cached 60px `abf` must
    // not be served to the row that asked for `"smcp" 1`. Both rows are in one
    // page and are measured in the same pass.
    {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><body style=\"margin:0\"><style>"
            "div{font-family:Caps1487;font-size:20px;white-space:pre}"
            "</style>"
            "<div id=plain>abf</div>"
            "<div id=asked style=\"font-feature-settings:'smcp' 1\">abf</div>"
            "</body></html>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 200.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 200.0f);
        auto plain_el = doc->get_element_by_id("plain");
        auto asked_el = doc->get_element_by_id("asked");
        CHECK1487(bool(plain_el) && bool(asked_el));
        const float plain = laid_out_width(root, plain_el->first_child());
        const float asked = laid_out_width(root, asked_el->first_child());
        CHECK1487(std::abs(plain - 60.0f) < 0.001f);
        CHECK1487(std::abs(asked - 36.0f) < 0.001f);
        // And the painter is given the same bits the layout measured with: the
        // command carries `smcp` for the asked row and nothing for the other.
        const DisplayList list = DisplayList::build(root);
        int plain_caps = -1, asked_caps = -1;
        for (const auto& command : list.commands()) {
            if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                if (text->text != "abf") continue;
                if (text->position.y < 20.0f) plain_caps = text->font_caps;
                else asked_caps = text->font_caps;
            }
        }
        CHECK1487(plain_caps == static_cast<int>(TrueTypeFont::kCapsNone));
        CHECK1487(asked_caps == static_cast<int>(TrueTypeFont::kCapsSmallCaps));
        // The ink follows: the substituted glyph keeps the character's own
        // square and only its advance moves, so the asked row is drawn in the
        // same 20px squares that end 36px across instead of 60px across.
        BitmapRenderer bitmap(800, 200);
        bitmap.render(list);
        int plain_right = -1, asked_right = -1;
        for (int y = 0; y < 200; ++y) {
            for (int x = 0; x < 800; ++x) {
                if (bitmap.get_pixel(x, y).r >= 200) continue;
                if (y < 20) plain_right = std::max(plain_right, x);
                else asked_right = std::max(asked_right, x);
            }
        }
        CHECK1487(plain_right > 0 && asked_right > 0);
        // 60px of pen against 36px: the last square starts at 40 and at 24.
        CHECK1487(plain_right >= asked_right + 14);
    }

    std::cout << "font-feature-settings caps: " << checks
              << " checks passed (the six tags through the page, the two doors composing,"
                 " inheritance and the four copies, and the cache)\n";
}
