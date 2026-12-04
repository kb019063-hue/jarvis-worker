// Phase 752, finding 752: the quality a pattern samples at, and its sheared
// scale. A pattern's tile is placed in device space and magnified by its own
// `setTransform` alone; the footprint of one device pixel in tile space — the
// per-axis length of the inverse's columns — is what decides whether a filter
// runs and which one. The scale used to be the longer axis of the *CTM's*
// inverse, inverted besides: a scaled fill bilinear-streaked its 1:1 tiles
// (the clamp stretched the edge column across every tile), a magnified tile
// was never filtered at all, `imageSmoothingQuality` selected nothing, and a
// filtered stencil clamped at the tile edge instead of reading the neighbour
// tile the repetition rule names.
//
// The tile here is 2x2: white, black / black, white. Tile pixel (x, y) is
// white when x == y.
TEST(a_pattern_samples_at_the_quality_its_footprint_asks_for) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval("var tile = document.createElement('canvas'); tile.width = 2; tile.height = 2;"
            "var tg = tile.getContext('2d');"
            "tg.fillStyle = '#ffffff'; tg.fillRect(0, 0, 1, 1); tg.fillRect(1, 1, 1, 1);"
            "tg.fillStyle = '#000000'; tg.fillRect(1, 0, 1, 1); tg.fillRect(0, 1, 1, 1);");

    // Fills an 8x8 canvas with `setup` run first and reads it back as one row
    // of bytes per line, 8 pixels a line.
    auto fill = [](JsInterpreter& js, const std::string& setup) {
        return js.eval("(function(){" + setup +
                       "pg.fillStyle = pat; pg.fillRect(0, 0, 8, 8);"
                       "var d = pg.getImageData(0, 0, 8, 8).data; var out = [];"
                       "for (var y = 0; y < 8; ++y) { var row = [];"
                       "  for (var x = 0; x < 8; ++x) row.push(d[(y * 8 + x) * 4]);"
                       "  out.push(row.join(',')); }"
                       "return out.join('\\n'); })()").to_string();
    };
    const char* base = "var cc = document.createElement('canvas'); cc.width = 8; cc.height = 8;"
                       "var pg = cc.getContext('2d'); pg.imageSmoothingEnabled = true;";

    // ----------------------------------------------------------------
    // 1. A 1:1 pattern is its own pixels, and a scaled CTM changes
    //    nothing: the tile is placed in device space, so the fill under
    //    scale(4, 4) tiles exactly as the identity one does. The old
    //    CTM-derived scale filtered these 1:1 tiles and the clamp
    //    streaked the edge column across them.
    // ----------------------------------------------------------------
    const std::string identity = fill(js, std::string(base) +
                                     "var pat = pg.createPattern(tile, 'repeat');");
    const std::string expected_tile =
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255";
    if (identity != expected_tile) std::cerr << "identity fill:\n" << identity << "\n";
    assert(identity == expected_tile);

    const std::string scaled = fill(js, std::string(base) +
                                    "pg.scale(4, 4);"
                                    "var pat = pg.createPattern(tile, 'repeat');");
    if (scaled != expected_tile) std::cerr << "scale(4,4) fill:\n" << scaled << "\n";
    assert(scaled == expected_tile);

    const std::string scaled_medium = fill(js, std::string(base) +
                                           "pg.imageSmoothingQuality = 'medium';"
                                           "pg.scale(4, 4);"
                                           "var pat = pg.createPattern(tile, 'repeat');");
    assert(scaled_medium == expected_tile);

    // A sheared CTM: the tile is still 1:1 where it lands, whatever the
    // fill's shape. The old scale read the shear's 1.41 axis norm out of the
    // CTM's inverse and blurred: at (2, 2) the clamped stencil sat on the
    // black edge column and answered 0. The rect shears into a parallelogram
    // whose row y covers device x = 0..y, tiled exactly.
    const std::string sheared = fill(js, std::string(base) +
                                     "pg.transform(1, 0, 1, 1, 0, 0);"
                                     "var pat = pg.createPattern(tile, 'repeat');");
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
    std::cerr << "sheared canvas:\n" << sheared << "\n";
    assert(pixel(sheared, 0, 0) == 255); // covered, tile (0,0) white
    assert(pixel(sheared, 2, 2) == 255); // was 0 under the blurred scale
    assert(pixel(sheared, 1, 1) == 255); // covered, tile (1,1) white
    assert(pixel(sheared, 1, 2) == 0);   // covered, tile (1,0) black
    assert(pixel(sheared, 4, 5) == 0);   // covered, tile (0,1) black
    assert(pixel(sheared, 5, 5) == 255);

    // ----------------------------------------------------------------
    // 2. A magnified tile is filtered: `setTransform(4, 0, 0, 4, 0, 0)`
    //    makes one tile pixel four device pixels across, the footprint is
    //    0.25 by 0.25, and `low` samples it bilinearly. The device pixel
    //    centre at x + 0.5 lands at tile x/4, so the first row samples tile
    //    x = 0.125, 0.375, ..., 1.875 at tile y = 0.125. The stencil reads
    //    through the repetition rule (the tile is one 8x8 repeat here), and
    //    the bilinear blend of the white and black cells gives, for x =
    //    0..7: 135, 151, 151, 135, 120, 104, 104, 120 — white weight 0.53,
    //    0.59, 0.59, 0.53, 0.47, 0.41, 0.41, 0.47 of 255, cross-checked
    //    against an independent walk of the same filter. The old fast path
    //    passed a hardcoded scale of 1 and never filtered: nearest 2-pixel
    //    blocks, 255 and 0.
    // ----------------------------------------------------------------
    const std::string magnified = fill(js, std::string(base) +
                                       "var pat = pg.createPattern(tile, 'repeat');"
                                       "pat.setTransform(4, 0, 0, 4, 0, 0);");
    const std::string expected_magnified_row0 = "135,151,151,135,120,104,104,120";
    const std::string row0 = magnified.substr(0, magnified.find('\n'));
    if (row0 != expected_magnified_row0) std::cerr << "magnified row 0: " << row0 << "\n";
    assert(row0 == expected_magnified_row0);
    // Nothing aliases: every value of the magnified fill lies strictly
    // between the tile's two colours.
    assert(magnified.find("255") == std::string::npos);
    assert(magnified.find(",0,") != magnified.find(row0));

    // ----------------------------------------------------------------
    // 3. The quality selects the filter on a shrunken tile. A 4x4 tile
    //    that is black except one white pixel at (0, 0), drawn at a third
    //    size (`setTransform(1/3, ...)`): one device pixel covers a 3x3
    //    block of tile pixels, and the device pixel at (0, 0) covers tile
    //    x = 0..3, y = 0..3 — the white pixel falls wholly inside it, so
    //    the box filter at `medium` answers its area share, 255/9 = 28.33,
    //    rounded 28. Bilinear at `low` samples the point (1.5, 1.5), which
    //    sits on the black pixel (1, 1) with its stencil inside the black
    //    run, and answers 0. Nearest — what the old hardcoded scale of 1
    //    did — also answered 0.
    // ----------------------------------------------------------------
    js.eval("var spot = document.createElement('canvas'); spot.width = 4; spot.height = 4;"
            "var sg = spot.getContext('2d');"
            "sg.fillStyle = '#000000'; sg.fillRect(0, 0, 4, 4);"
            "sg.fillStyle = '#ffffff'; sg.fillRect(0, 0, 1, 1);");
    const std::string spot_medium = fill(js, std::string(base) +
                                         "pg.imageSmoothingQuality = 'medium';"
                                         "var pat = pg.createPattern(spot, 'repeat');"
                                         "pat.setTransform(1 / 3, 0, 0, 1 / 3, 0, 0);");
    // The tile displays at 8/6 and repeats every four device pixels; a
    // device pixel answers 28 when its 3x3 footprint — wrapped, through the
    // repetition rule — covers a white tile pixel, 0 when it does not. Rows
    // 0-2 and 4-6 of the canvas read 28,28,28,0 and rows 3 and 7 read 0.
    if (pixel(spot_medium, 0, 0) != 28) std::cerr << "spot medium (0,0): " << pixel(spot_medium, 0, 0) << "\n";
    assert(pixel(spot_medium, 0, 0) == 28);
    assert(pixel(spot_medium, 1, 1) == 28);
    assert(pixel(spot_medium, 2, 2) == 28);
    assert(pixel(spot_medium, 3, 3) == 0);
    assert(pixel(spot_medium, 3, 0) == 0);

    const std::string spot_low = fill(js, std::string(base) +
                                      "var pat = pg.createPattern(spot, 'repeat');"
                                      "pat.setTransform(1 / 3, 0, 0, 1 / 3, 0, 0);");
    if (pixel(spot_low, 0, 0) != 0) std::cerr << "spot low (0,0): " << pixel(spot_low, 0, 0) << "\n";
    assert(pixel(spot_low, 0, 0) == 0);
    assert(pixel(spot_low, 2, 2) == 0);
    assert(spot_low != spot_medium);

    // A balanced fine checkerboard at half size greys to its true mean
    // everywhere at `medium` — the case the box filter exists for. Each
    // device pixel covers a 2x2 block, two cells white and two black, so
    // every answer is 255/2 = 127.5, rounded 128.
    js.eval("var fine = document.createElement('canvas'); fine.width = 4; fine.height = 4;"
            "var fg = fine.getContext('2d');"
            "for (var y = 0; y < 4; ++y) for (var x = 0; x < 4; ++x) {"
            "  fg.fillStyle = ((x + y) % 2 === 0) ? '#ffffff' : '#000000';"
            "  fg.fillRect(x, y, 1, 1); }");
    const std::string shrunk_medium = fill(js, std::string(base) +
                                           "pg.imageSmoothingQuality = 'medium';"
                                           "var pat = pg.createPattern(fine, 'repeat');"
                                           "pat.setTransform(0.5, 0, 0, 0.5, 0, 0);");
    const std::string expected_grey =
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128\n"
        "128,128,128,128,128,128,128,128";
    if (shrunk_medium != expected_grey) std::cerr << "shrunk medium:\n" << shrunk_medium << "\n";
    assert(shrunk_medium == expected_grey);

    // ----------------------------------------------------------------
    // 4. A rotated tile is not blurred: the inverse's columns stay unit
    //    length under rotation, the footprint is 1 by 1, and the tile is
    //    its own pixels however the quality is set. `setTransform(0, 1,
    //    -1, 0, 0, 0)` turns the tile a quarter turn: device (x, y) reads
    //    tile (y, x) — columns swap.
    // ----------------------------------------------------------------
    const std::string rotated = fill(js, std::string(base) +
                                     "var pat = pg.createPattern(tile, 'repeat');"
                                     "pat.setTransform(0, 1, -1, 0, 0, 0);");
    // Device (x, y) reads tile (y, -x) through the inverse; the sample
    // centres put the first row's stencil on tile (0, -1) — wrapped, the
    // black (0, 1) — so the quarter-turned checkerboard runs one half-cell
    // ahead of the unrotated one.
    const std::string expected_rotated =
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0\n"
        "0,255,0,255,0,255,0,255\n"
        "255,0,255,0,255,0,255,0";
    if (rotated != expected_rotated) std::cerr << "rotated:\n" << rotated << "\n";
    assert(rotated == expected_rotated);
}
