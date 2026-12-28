// Phase 722, finding 722: CSS Color 4 §7.1 clamps one component of hsl()/hsla()
// at parsed-value time -- a saturation below 0% -- and converts every other
// one as written. A saturation above 100% and a lightness outside [0, 100]
// therefore produce an sRGB colour that can be outside the gamut, and that
// colour is the one `color(srgb ...)` spells with the same three numbers: the
// two spellings must paint alike and serialize alike.
//
// The oracle is the vendored reftest corpus: css-color/hsl-009.html, -010 and
// -011 each write one colour three times (legacy hsl(), modern hsl(), and
// color(srgb ...)) and their reference page paints the color() spelling alone.
TEST(hsl_converts_an_out_of_range_component_and_clamps_only_a_negative_saturation) {
    using namespace litebird;
    CssColor c, ref;

    // The same colour as the reference spelling: the same three sRGB numbers,
    // the same computed value, the same pixels -- and not a legacy colour,
    // because the legacy rgb() form cannot hold a component outside [0, 1].
    auto same_colour_as = [&](const char* text, const char* ref_text) {
        assert(CssColor::parse(text, c));
        assert(CssColor::parse(ref_text, ref));
        const CssColor srgb = c.convert_to(ColorSpace::Srgb);
        for (int i = 0; i < 3; ++i) assert(std::fabs(srgb.c[i] - ref.c[i]) < 1e-9);
        assert(c.space == ColorSpace::Srgb && !c.legacy_srgb);
        assert(c.serialize_computed() == ref.serialize_computed());
        assert(c.to_srgb8() == ref.to_srgb8());
    };

    same_colour_as("hsl(60deg, 5701%, 100.96%)", "color(srgb 0.462304 0.462304 1.556896)");
    same_colour_as("hsl(60 5701% 100.96%)", "color(srgb 0.462304 0.462304 1.556896)");
    same_colour_as("hsl(240deg, 7176%, -0.85%)", "color(srgb 0.60146 0.60146 -0.61846)");
    same_colour_as("hsl(240 7176% -0.85%)", "color(srgb 0.60146 0.60146 -0.61846)");
    same_colour_as("hsl(120deg, 140%, 50%)", "color(srgb -0.2 1.2 -0.2)");
    same_colour_as("hsl(120 140% 50%)", "color(srgb -0.2 1.2 -0.2)");

    // The conversion itself, in the notation the reference page uses.
    assert(CssColor::parse("hsl(60deg, 5701%, 100.96%)", c));
    assert(c.serialize_computed() == "color(srgb 0.462304 0.462304 1.556896)");
    assert(CssColor::parse("hsl(240 7176% -0.85%)", c));
    assert(c.serialize_computed() == "color(srgb 0.60146 0.60146 -0.61846)");
    assert(CssColor::parse("hsl(120 140% 50%)", c));
    assert(c.serialize_computed() == "color(srgb -0.2 1.2 -0.2)");

    // Alpha is unaffected: it is still clamped to [0, 1], and it rides along.
    assert(CssColor::parse("hsl(120 140% 50% / 0.5)", c));
    assert(c.serialize_computed() == "color(srgb -0.2 1.2 -0.2 / 0.5)");
    assert(CssColor::parse("hsla(120, 140%, 50%, 0.5)", c));
    assert(c.serialize_computed() == "color(srgb -0.2 1.2 -0.2 / 0.5)");

    // A negative saturation is clamped to 0% at parsed-value time, so the hue
    // is powerless and the colour is the gray its lightness names
    // (css-color/hsl-clamp-negative-saturation.html and its hsla twin).
    assert(CssColor::parse("hsl(0, -50%, 40%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(102, 102, 102)");
    assert(CssColor::parse("hsl(30, -50%, 60%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(153, 153, 153)");
    assert(CssColor::parse("hsl(30 -50% 60%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(153, 153, 153)");
    assert(CssColor::parse("hsla(0, -50%, 40%, 0.4)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgba(102, 102, 102, 0.4)");

    // An out-of-range component that still converts inside the gamut stays a
    // legacy sRGB colour: a lightness of 0% or 100% washes the saturation out,
    // whatever number it was written with.
    assert(CssColor::parse("hsl(0, 200%, 100%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(255, 255, 255)");
    assert(CssColor::parse("hsl(0 200% 0%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(0, 0, 0)");

    // What was already right is unchanged: an in-gamut absolute colour is
    // legacy, a `none` component keeps the HSL spelling, and a relative colour
    // is color(srgb ...).
    assert(CssColor::parse("hsl(120, 100%, 50%)", c));
    assert(c.legacy_srgb && c.serialize_computed() == "rgb(0, 255, 0)");
    assert(CssColor::parse("hsl(120 none 50%)", c));
    assert(!c.legacy_srgb && c.serialize_computed() == "hsl(120 none 50%)");
    assert(CssColor::parse("hsl(from rebeccapurple h s calc(50% * l / 100))", c));
    assert(c.serialize_computed() == "color(srgb 0.2 0.1 0.3)");

    // A component that is not a number at all has no such reading, and keeps
    // the clamped one it had: no NaN reaches a painted pixel.
    assert(CssColor::parse("hsl(120 calc(infinity) 50%)", c));
    assert(c.to_srgb8() == Color(0, 255, 0, 255));
    assert(CssColor::parse("hsl(120 100% calc(-infinity))", c));
    assert(c.to_srgb8() == Color(0, 0, 0, 255));
}
