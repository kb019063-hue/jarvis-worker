// Phase 1068: use DOMMatrix2DInit, not the old nonstandard six-number pattern overload.
// All sampling/paint expectations below are unchanged.
// Phase 764: a pattern's tile follows the CTM. A pattern fill is subject to
// the current transformation matrix — the tile is placed by the CTM composed
// with the pattern's own `setTransform`, so scale(4, 4) magnifies the tile to
// 8x8 device pixels, a translation shifts the tiling's phase, and a rotation
// turns it — where until now the tile was placed in device space and a scaled
// fill drew more, smaller tiles of it. The sampler takes the composed inverse
// from its call sites, and both the tile point and the filter's footprint
// come off it, so the quality selection runs on the composite too.
//
// The tile here is 2x2: white, black / black, white. Tile pixel (x, y) is
// white when x == y.
TEST(a_patterns_tile_follows_the_ctm) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval("var tile = document.createElement('canvas'); tile.width = 2; tile.height = 2;"
            "var tg = tile.getContext('2d');"
            "tg.fillStyle = '#ffffff'; tg.fillRect(0, 0, 1, 1); tg.fillRect(1, 1, 1, 1);"
            "tg.fillStyle = '#000000'; tg.fillRect(1, 0, 1, 1); tg.fillRect(0, 1, 1, 1);");

    // Fills `rect` (a fillRect argument list) of an 8x8 canvas with `setup`
    // run first and reads it back as one row of bytes per line, 8 pixels a
    // line. The rect must cover the canvas whole: a partially covered pixel
    // blends with the background and no longer shows the filter's answer.
    auto fill_rect = [](JsInterpreter& js, const std::string& setup, const std::string& rect) {
        return js.eval("(function(){" + setup +
                       "pg.fillStyle = pat; pg.fillRect(" + rect + ");"
                       "var d = pg.getImageData(0, 0, 8, 8).data; var out = [];"
                       "for (var y = 0; y < 8; ++y) { var row = [];"
                       "  for (var x = 0; x < 8; ++x) row.push(d[(y * 8 + x) * 4]);"
                       "  out.push(row.join(',')); }"
                       "return out.join('\\n'); })()").to_string();
    };
    auto fill = [&fill_rect](JsInterpreter& js, const std::string& setup) {
        return fill_rect(js, setup, "0, 0, 8, 8");
    };
    const char* base = "var cc = document.createElement('canvas'); cc.width = 8; cc.height = 8;"
                       "var pg = cc.getContext('2d'); pg.imageSmoothingEnabled = true;";

    auto pixel = [](const std::string& canvas, int x, int y) {
        // The nth line, its nth comma-separated value.
        std::size_t line = 0;
        std::size_t at = 0;
        while (line < static_cast<std::size_t>(y) && at != std::string::npos) {
            at = canvas.find('\n', at) + 1;
            ++line;
        }
        for (int i = 0; i < x; ++i) at = canvas.find(',', at) + 1;
        return std::atoi(canvas.c_str() + at);
    };

    // ----------------------------------------------------------------
    // 1. scale(4, 4) magnifies the tile: the device pixel centre at
    //    (x + 0.5, y + 0.5) lands at tile ((x + 0.5) / 4, (y + 0.5) / 4),
    //    the footprint is 0.25 by 0.25, and the canvas holds one 8x8 tile
    //    instead of sixteen 2x2 ones. `low` and `medium` both bilinear —
    //    an upscale is nothing `medium` boxes — giving, row for row, the
    //    blends below (cross-checked against an independent walk of the
    //    same filter); `high` bicubic-filters the upscale; smoothing off
    //    answers nearest 4-pixel blocks.
    // ----------------------------------------------------------------
    const std::string magnified_low = fill(js, std::string(base) +
                                           "pg.scale(4, 4);"
                                           "var pat = pg.createPattern(tile, 'repeat');");
    const std::string expected_magnified =
        "135,151,151,135,120,104,104,120\n"
        "151,199,199,151,104,56,56,104\n"
        "151,199,199,151,104,56,56,104\n"
        "135,151,151,135,120,104,104,120\n"
        "120,104,104,120,135,151,151,135\n"
        "104,56,56,104,151,199,199,151\n"
        "104,56,56,104,151,199,199,151\n"
        "120,104,104,120,135,151,151,135";
    if (magnified_low != expected_magnified) std::cerr << "magnified low:\\n" << magnified_low << "\\n";
    assert(magnified_low == expected_magnified);

    const std::string magnified_medium = fill(js, std::string(base) +
                                              "pg.imageSmoothingQuality = 'medium';"
                                              "pg.scale(4, 4);"
                                              "var pat = pg.createPattern(tile, 'repeat');");
    assert(magnified_medium == expected_magnified);

    const std::string magnified_high = fill(js, std::string(base) +
                                            "pg.imageSmoothingQuality = 'high';"
                                            "pg.scale(4, 4);"
                                            "var pat = pg.createPattern(tile, 'repeat');");
    if (pixel(magnified_high, 0, 0) != 145) std::cerr << "magnified high (0,0): " << pixel(magnified_high, 0, 0) << "\\n";
    assert(pixel(magnified_high, 0, 0) == 145);
    assert(pixel(magnified_high, 1, 0) == 170);
    assert(pixel(magnified_high, 4, 0) == 110);
    assert(pixel(magnified_high, 5, 0) == 85);
    assert(magnified_high != expected_magnified);

    const std::string magnified_nearest = fill(js, std::string(base) +
                                               "pg.imageSmoothingEnabled = false;"
                                               "pg.scale(4, 4);"
                                               "var pat = pg.createPattern(tile, 'repeat');");
    for (int x = 0; x < 8; ++x) {
        const int expected = x < 4 ? 255 : 0;
        if (pixel(magnified_nearest, x, 0) != expected) {
            std::cerr << "magnified nearest (" << x << ",0): " << pixel(magnified_nearest, x, 0) << "\\n";
        }
        assert(pixel(magnified_nearest, x, 0) == expected);
    }

    // ----------------------------------------------------------------
    // 2. translate(3, 1) shifts the tiling's phase: the fill is the
    //    identity fill walked three pixels west and one north, wrapped —
    //    the sample point (x + 0.5 - 3, y + 0.5 - 1) has the same tile
    //    fraction as the identity one three pixels over.
    // ----------------------------------------------------------------
    const std::string identity = fill(js, std::string(base) +
                                     "var pat = pg.createPattern(tile, 'repeat');");
    const std::string shifted = fill_rect(js, std::string(base) +
                                          "pg.translate(3, 1);"
                                          "var pat = pg.createPattern(tile, 'repeat');",
                                          "-3, -1, 11, 9");
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int want = pixel(identity, (x - 3 + 16) % 8, (y - 1 + 8) % 8);
            if (pixel(shifted, x, y) != want) {
                std::cerr << "shifted (" << x << "," << y << "): " << pixel(shifted, x, y)
                          << ", want " << want << "\\n";
            }
            assert(pixel(shifted, x, y) == want);
        }
    }

    // ----------------------------------------------------------------
    // 3. scale(0.5, 0.5) shrinks the tile to one device pixel: the device
    //    centre lands on a tile *corner* — tile (2x + 1, 2y + 1) — where
    //    the bilinear tent and the 2x2 box weigh the same four pixels
    //    equally, so `low` and `medium` grey to 128 alike and only
    //    smoothing off aliases to the exact checkerboard.
    // ----------------------------------------------------------------
    const std::string shrunk_medium = fill_rect(js, std::string(base) +
                                                "pg.imageSmoothingQuality = 'medium';"
                                                "pg.scale(0.5, 0.5);"
                                                "var pat = pg.createPattern(tile, 'repeat');",
                                                "0, 0, 16, 16");
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            if (pixel(shrunk_medium, x, y) != 128) {
                std::cerr << "shrunk medium (" << x << "," << y << "): " << pixel(shrunk_medium, x, y) << "\\n";
            }
            assert(pixel(shrunk_medium, x, y) == 128);
        }
    }
    const std::string shrunk_low = fill_rect(js, std::string(base) +
                                             "pg.scale(0.5, 0.5);"
                                             "var pat = pg.createPattern(tile, 'repeat');",
                                             "0, 0, 16, 16");
    assert(shrunk_low == shrunk_medium);

    // With a quarter-pixel phase the two filters part ways: translating a
    // quarter pixel before the scale puts the device centre at tile
    // (2x + 0.5, 2y + 1), and on a tile that is black but for one white
    // pixel, the box answers the white pixel's *area* inside the 2x2
    // footprint — 255/4, rounded 64 — while the bilinear tent, sitting
    // exactly on a pixel column with half its height in the white row,
    // answers 128.
    js.eval("var spot = document.createElement('canvas'); spot.width = 4; spot.height = 4;"
            "var sg = spot.getContext('2d');"
            "sg.fillStyle = '#000000'; sg.fillRect(0, 0, 4, 4);"
            "sg.fillStyle = '#ffffff'; sg.fillRect(0, 0, 1, 1);");
    const std::string spot_medium = fill_rect(js, std::string(base) +
                                              "pg.imageSmoothingQuality = 'medium';"
                                              "pg.translate(0.25, 0); pg.scale(0.5, 0.5);"
                                              "var pat = pg.createPattern(spot, 'repeat');",
                                              "-1, -1, 18, 18");
    if (pixel(spot_medium, 0, 0) != 64) std::cerr << "spot medium (0,0): " << pixel(spot_medium, 0, 0) << "\\n";
    assert(pixel(spot_medium, 0, 0) == 64);
    assert(pixel(spot_medium, 2, 2) == 64);
    const std::string spot_low = fill_rect(js, std::string(base) +
                                           "pg.translate(0.25, 0); pg.scale(0.5, 0.5);"
                                           "var pat = pg.createPattern(spot, 'repeat');",
                                           "-1, -1, 18, 18");
    if (pixel(spot_low, 0, 0) != 128) std::cerr << "spot low (0,0): " << pixel(spot_low, 0, 0) << "\\n";
    assert(pixel(spot_low, 0, 0) == 128);
    assert(pixel(spot_low, 2, 2) == 128);
    assert(spot_low != spot_medium);

    // ----------------------------------------------------------------
    // 4. The composite can land exactly on 1:1: scale(4, 4) with the
    //    pattern's own setTransform(0.25) cancels, the footprint is 1 by 1,
    //    and the fill is the identity fill's exact checkerboard under every
    //    quality — the decision reads the composite, not either transform
    //    alone.
    // ----------------------------------------------------------------
    const std::string composite = fill(js, std::string(base) +
                                       "pg.imageSmoothingQuality = 'high';"
                                       "pg.scale(4, 4);"
                                       "var pat = pg.createPattern(tile, 'repeat');"
                                       "pat.setTransform({a:0.25,b:0,c:0,d:0.25,e:0,f:0});");
    const std::string expected_tile =
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255";
    if (composite != expected_tile) std::cerr << "composite fill:\\n" << composite << "\\n";
    assert(composite == expected_tile);

    // ----------------------------------------------------------------
    // 5. A quarter turn turns the tile: under transform(0, 1, -1, 0, 0, 0)
    //    the inverse carries the device point to tile (y, -x), the
    //    footprint stays 1 by 1 — a rotation's columns are unit length —
    //    and the fill is exact, white where x + y is odd. The rect is
    //    shifted to where the rotation puts it over the canvas.
    // ----------------------------------------------------------------
    const std::string rotated = fill_rect(js, std::string(base) +
                                          "pg.transform(0, 1, -1, 0, 0, 0);"
                                          "var pat = pg.createPattern(tile, 'repeat');",
                                          "0, -8, 8, 8");
    const std::string expected_rotated =
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0";
    if (rotated != expected_rotated) std::cerr << "rotated fill:\\n" << rotated << "\\n";
    assert(rotated == expected_rotated);
}
