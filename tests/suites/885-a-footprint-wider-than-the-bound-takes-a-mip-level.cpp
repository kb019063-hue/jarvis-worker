// Phase 1068: adapt the old six-number pattern inputs to DOMMatrix2DInit;
// the generated matrix components and every sampling expectation are unchanged.
// Phase 885: a footprint wider than the box walk's 64-tile-pixel bound takes
// a mip level, for drawImage and patterns alike. Since Phase 701 the box walk
// averaged the whole destination pixel's footprint, but footprints wider than
// 64 pixels on an axis were cut to 64 first (drawImage clamped the window;
// Phase 752's pattern sampler clamped it too), so a heavy downscale averaged
// only the middle of its footprint and the mean moved with wherever the cut
// fell — and the transformed path fell back to the bilinear tent, which
// aliases at any reduction. Now a footprint wider than the bound descends the
// bitmap's halved levels (each texel the area average of the 2x2 block above
// it, an odd edge averaging what it has) and samples there: drawImage takes
// the first level whose footprint is inside the bound and averages the whole
// footprint on it; the pattern sampler descends until the window is at most
// two pixels and takes it unclamped; the transformed draw joins them. A
// footprint inside the bound keeps the walk bit for bit, and every pin below
// the bound is the old number.
TEST(a_footprint_wider_than_the_bound_takes_a_mip_level) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // The shared source: 512x512, four 128-wide columns, uniform
    // vertically. The first column is the bias probe: white for source x
    // 0..95, black for 96..127 — a destination pixel whose footprint covers
    // the whole column's first 128 pixels averages 48/64 * 255 = 191, while
    // the old 64-pixel cut (a window of [32, 96] at the footprint's centre)
    // read only white and returned 255. The other columns are solid grey:
    // 170, 85, black. A destination pixel of the 4-pixel draw covers exactly
    // one column, and of the 8-pixel draw exactly half of one or two.
    js.eval("var src = document.createElement('canvas'); src.width = 512; src.height = 512;"
            "var sg = src.getContext('2d');"
            "sg.fillStyle = '#ffffff'; sg.fillRect(0, 0, 96, 512);"
            "sg.fillStyle = '#000000'; sg.fillRect(96, 0, 32, 512);"
            "sg.fillStyle = 'rgb(170,170,170)'; sg.fillRect(128, 0, 128, 512);"
            "sg.fillStyle = 'rgb(85,85,85)'; sg.fillRect(256, 0, 128, 512);"
            "sg.fillStyle = '#000000'; sg.fillRect(384, 0, 128, 512);");

    // Reads a w*h region as one comma string of one channel, row by row.
    auto channel = [&](int x, int y, int w, int h, const char* cc, int c) {
        return js.eval(std::string("(function(){"
                                   "var d = ") + cc + ".getContext('2d').getImageData(" +
                       std::to_string(x) + "," + std::to_string(y) + "," +
                       std::to_string(w) + "," + std::to_string(h) + ").data;"
                       "var out = []; for (var i = 0; i < d.length; i += 4) out.push(d[i + " +
                       std::to_string(c) + "]); return out.join(','); })()").to_string();
    };

    // ----------------------------------------------------------------
    // 1. The axis-aligned draw overruns the bound: 512 source pixels into
    //    4 destination ones, a footprint of 128. It takes the first mip
    //    level (256x256, footprint 64) and averages its whole window on
    //    it, so the column probe returns the true column mean 191 — the
    //    clamped walk would have returned 255. The solid columns come
    //    through exactly: the windows land on [64,128], [128,192] and
    //    [192,256] of the level, each wholly inside one column.
    // ----------------------------------------------------------------
    js.eval("var d1 = document.createElement('canvas'); d1.width = 4; d1.height = 4;"
            "var g1 = d1.getContext('2d');"
            "g1.imageSmoothingEnabled = true; g1.imageSmoothingQuality = 'medium';"
            "g1.drawImage(src, 0, 0, 4, 4);");
    const std::string mip_row = "191,170,85,0,191,170,85,0,191,170,85,0,191,170,85,0";
    for (int c = 0; c < 3; ++c) {
        const std::string got = channel(0, 0, 4, 4, "d1", c);
        if (got != mip_row) std::cerr << "drawImage mip channel " << c << ": " << got << "\n";
        assert(got == mip_row);
    }
    assert(channel(0, 0, 4, 4, "d1", 3) ==
           "255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255");

    // ----------------------------------------------------------------
    // 2. A footprint of exactly 64 has not overrun the bound: the walk
    //    runs on the source, bit for bit. 512 into 8: the windows are
    //    [0,64] (white), [64,128] (half white, half black: 128), [128,192]
    //    and [192,256] (the 170 column), [256,320] and [320,384] (the 85
    //    column), [384,448] and [448,512] (black).
    // ----------------------------------------------------------------
    js.eval("var d2 = document.createElement('canvas'); d2.width = 8; d2.height = 8;"
            "var g2 = d2.getContext('2d');"
            "g2.imageSmoothingEnabled = true; g2.imageSmoothingQuality = 'medium';"
            "g2.drawImage(src, 0, 0, 8, 8);");
    const std::string bound_row =
        "255,128,170,170,85,85,0,0,255,128,170,170,85,85,0,0,"
        "255,128,170,170,85,85,0,0,255,128,170,170,85,85,0,0,"
        "255,128,170,170,85,85,0,0,255,128,170,170,85,85,0,0,"
        "255,128,170,170,85,85,0,0,255,128,170,170,85,85,0,0";
    for (int c = 0; c < 3; ++c) {
        const std::string got = channel(0, 0, 8, 8, "d2", c);
        if (got != bound_row) std::cerr << "drawImage bound channel " << c << ": " << got << "\n";
        assert(got == bound_row);
    }

    // ----------------------------------------------------------------
    // 3. Phase 626's pin still holds verbatim: a 9x9 checker into 3x3, a
    //    footprint of 3, is box-filtered on the source exactly as
    //    recorded there — nothing below the bound moved.
    // ----------------------------------------------------------------
    js.eval("var chk = document.createElement('canvas'); chk.width = 9; chk.height = 9;"
            "var cg = chk.getContext('2d');"
            "for (var y = 0; y < 9; y++) for (var x = 0; x < 9; x++) {"
            "  cg.fillStyle = ((x + y) % 2 === 0) ? '#ffffff' : '#000000';"
            "  cg.fillRect(x, y, 1, 1); }"
            "var d3 = document.createElement('canvas'); d3.width = 3; d3.height = 3;"
            "var g3 = d3.getContext('2d');"
            "g3.imageSmoothingEnabled = true; g3.imageSmoothingQuality = 'medium';"
            "g3.drawImage(chk, 0, 0, 3, 3);");
    const std::string six26 = "142,113,142,113,142,113,142,113,142";
    for (int c = 0; c < 3; ++c) {
        const std::string got = channel(0, 0, 3, 3, "d3", c);
        if (got != six26) std::cerr << "checker channel " << c << ": " << got << "\n";
        assert(got == six26);
    }

    // ----------------------------------------------------------------
    // 4. The transformed draw joins in: translate(50, 50) then a scale
    //    of 1/128 lays the same 512x512 image out as the same 4x4 device
    //    block, and the footprint — |inv.a| * W / dest_w = 128 — overruns
    //    the bound, so the same mip level answers: 191, 170, 85, 0.
    // ----------------------------------------------------------------
    js.eval("var d4 = document.createElement('canvas'); d4.width = 200; d4.height = 200;"
            "var g4 = d4.getContext('2d');"
            "g4.imageSmoothingEnabled = true; g4.imageSmoothingQuality = 'medium';"
            "g4.translate(50, 50); g4.scale(1 / 128, 1 / 128);"
            "g4.drawImage(src, 0, 0);");
    const std::string tf_mip_row = "191,170,85,0,191,170,85,0,191,170,85,0,191,170,85,0";
    for (int c = 0; c < 3; ++c) {
        const std::string got = channel(50, 50, 4, 4, "d4", c);
        if (got != tf_mip_row) std::cerr << "transformed mip channel " << c << ": " << got << "\n";
        assert(got == tf_mip_row);
    }

    // ----------------------------------------------------------------
    // 5. The transformed draw inside the bound is untouched: a scale of
    //    1/32 is a footprint of 32, the walk runs on the source, and the
    //    windows at device x 50..53 are [0,32], [32,64], [64,96] (all
    //    white) and [96,128] (the black quarter).
    // ----------------------------------------------------------------
    js.eval("var d5 = document.createElement('canvas'); d5.width = 200; d5.height = 200;"
            "var g5 = d5.getContext('2d');"
            "g5.imageSmoothingEnabled = true; g5.imageSmoothingQuality = 'medium';"
            "g5.translate(50, 50); g5.scale(1 / 32, 1 / 32);"
            "g5.drawImage(src, 0, 0);");
    const std::string tf_bound_row = "255,255,255,0";
    for (int c = 0; c < 3; ++c) {
        const std::string got = channel(50, 50, 4, 1, "d5", c);
        if (got != tf_bound_row) std::cerr << "transformed bound channel " << c << ": " << got << "\n";
        assert(got == tf_bound_row);
    }

    // The pattern tiles: 256x256, four 128-pixel quadrants — white, 170,
    // 85, black — and a striped variant of the same tile whose top-left
    // quadrant keeps a two-pixel white stripe at its edge. Under a pattern
    // transform of 1/128 one device pixel covers 128 tile pixels — a whole
    // quadrant — and the footprint overruns the bound, so the sampler
    // descends to the 4x4 level, where the window is two pixels wide and
    // lands exactly on the level's texels: each device pixel is the mean of
    // the four texels its footprint covers, read through the repetition rule
    // on the level's own 4x4 dims.
    js.eval("var tile = document.createElement('canvas'); tile.width = 256; tile.height = 256;"
            "var tg = tile.getContext('2d');"
            "tg.fillStyle = '#ffffff'; tg.fillRect(0, 0, 128, 128);"
            "tg.fillStyle = 'rgb(170,170,170)'; tg.fillRect(128, 0, 128, 128);"
            "tg.fillStyle = 'rgb(85,85,85)'; tg.fillRect(0, 128, 128, 128);"
            "tg.fillStyle = '#000000'; tg.fillRect(128, 128, 128, 128);"
            "var striped = document.createElement('canvas'); striped.width = 256; striped.height = 256;"
            "var hg = striped.getContext('2d');"
            "hg.fillStyle = '#000000'; hg.fillRect(0, 0, 256, 256);"
            "hg.fillStyle = 'rgb(170,170,170)'; hg.fillRect(128, 0, 128, 128);"
            "hg.fillStyle = 'rgb(85,85,85)'; hg.fillRect(0, 128, 128, 128);"
            "hg.fillStyle = '#ffffff'; hg.fillRect(0, 0, 2, 128);");

    // Fills a 200x200 canvas with a tile under `transform` and a repetition
    // rule, and returns one pixel as r,g,b,a.
    auto pattern_pixel = [&](const char* tile_name, const char* repetition,
                             const char* transform, int x, int y) {
        return js.eval(std::string("(function(){"
                                   "var cc = document.createElement('canvas'); cc.width = 200; cc.height = 200;"
                                   "var pg = cc.getContext('2d'); pg.imageSmoothingEnabled = true;"
                                   "pg.imageSmoothingQuality = 'medium';"
                                   "var pat = pg.createPattern(") + tile_name + ", '" +
                       repetition + "');"
                       "pat.setTransform((function(a,b,c,d,e,f){return {a:a,b:b,c:c,d:d,e:e,f:f};})(" + transform + "));"
                       "pg.fillStyle = pat; pg.fillRect(0, 0, 200, 200);"
                       "var d = pg.getImageData(" + std::to_string(x) + "," + std::to_string(y) +
                       ", 1, 1).data;"
                       "return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3]; })()").to_string();
    };

    // ----------------------------------------------------------------
    // 6. The quadrant tile overruns the bound. Each device pixel's
    //    footprint is one quadrant, and the answer is that quadrant's own
    //    colour, repeating with the level's four-texel period; a device
    //    pixel past the tile's edge wraps onto the level's first texels
    //    and returns the top-left quadrant again, while under `no-repeat`
    //    the same reads clamp onto the level's last texel, the 170
    //    quadrant's right edge.
    // ----------------------------------------------------------------
    const std::string quadrant_values[][2] = {
        {"255,255,255,255", "255,255,255,255"},  // (0,0) and (2,0)
        {"170,170,170,255", "170,170,170,255"},  // (1,0) and (3,0)
        {"85,85,85,255",    "170,170,170,255"},  // (0,1); no-repeat clamps (2,0)
        {"0,0,0,255",       "0,0,0,255"},        // (1,1)
    };
    const char* quad_transform = "1 / 128, 0, 0, 1 / 128, 0, 0";
    for (int i = 0; i < 4; ++i) {
        const int x = i % 2, y = i / 2;
        const std::string repeated = pattern_pixel("tile", "repeat", quad_transform, x, y);
        if (repeated != quadrant_values[i][0]) std::cerr << "quadrant repeat (" << x << "," << y << "): " << repeated << "\n";
        assert(repeated == quadrant_values[i][0]);
    }
    const std::string wrapped_past = pattern_pixel("tile", "repeat", quad_transform, 2, 0);
    if (wrapped_past != "255,255,255,255") std::cerr << "quadrant wrap: " << wrapped_past << "\n";
    assert(wrapped_past == "255,255,255,255");
    const std::string clamped_past = pattern_pixel("tile", "no-repeat", quad_transform, 2, 0);
    if (clamped_past != "170,170,170,255") std::cerr << "quadrant no-repeat: " << clamped_past << "\n";
    assert(clamped_past == "170,170,170,255");

    // ----------------------------------------------------------------
    // 7. The striped tile's corner is what the old cut lost. At the
    //    origin the footprint covers the whole top-left quadrant, and the
    //    old 64-pixel window — [32, 96] of the tile, centred on the sample
    //    point — missed the stripe entirely and returned the quadrant's
    //    black. The level's corner texel carries the stripe's chain of
    //    means: 255 at the first halving (the stripe fills its whole 2x2
    //    block), then 128, 64, 32, 16 and 8 down the left edge — while the
    //    bottom-left texels are the 85 quadrant's own solid mean, the
    //    stripe never reaching across the quadrant boundary. The origin
    //    pixel averages texels 8, 0, 8, 0; the one below it the solid 85s;
    //    the one beside it the untouched 170s.
    // ----------------------------------------------------------------
    const std::string striped_origin = pattern_pixel("striped", "repeat", quad_transform, 0, 0);
    if (striped_origin != "4,4,4,255") std::cerr << "striped origin: " << striped_origin << "\n";
    assert(striped_origin == "4,4,4,255");
    const std::string striped_below = pattern_pixel("striped", "repeat", quad_transform, 0, 1);
    if (striped_below != "85,85,85,255") std::cerr << "striped below: " << striped_below << "\n";
    assert(striped_below == "85,85,85,255");
    const std::string striped_beside = pattern_pixel("striped", "repeat", quad_transform, 1, 0);
    if (striped_beside != "170,170,170,255") std::cerr << "striped beside: " << striped_beside << "\n";
    assert(striped_beside == "170,170,170,255");

    // ----------------------------------------------------------------
    // 8. A footprint of 32 has not overrun the bound: the walk runs on
    //    the tile, unclamped because 32 < 64, its 32-pixel windows land
    //    exactly on the quadrants, and the answers are the quadrant
    //    colours again — the fourth device column wrapping onto the tile's
    //    second, as the repetition rule names.
    // ----------------------------------------------------------------
    const char* walk_transform = "1 / 32, 0, 0, 1 / 32, 0, 0";
    const std::string walked_a = pattern_pixel("tile", "repeat", walk_transform, 0, 0);
    if (walked_a != "255,255,255,255") std::cerr << "walk a: " << walked_a << "\n";
    assert(walked_a == "255,255,255,255");
    const std::string walked_b = pattern_pixel("tile", "repeat", walk_transform, 4, 0);
    if (walked_b != "170,170,170,255") std::cerr << "walk b: " << walked_b << "\n";
    assert(walked_b == "170,170,170,255");
    const std::string walked_c = pattern_pixel("tile", "repeat", walk_transform, 0, 4);
    if (walked_c != "85,85,85,255") std::cerr << "walk c: " << walked_c << "\n";
    assert(walked_c == "85,85,85,255");
    const std::string walked_d = pattern_pixel("tile", "repeat", walk_transform, 12, 0);
    if (walked_d != "170,170,170,255") std::cerr << "walk d: " << walked_d << "\n";
    assert(walked_d == "170,170,170,255");

    // ----------------------------------------------------------------
    // 9. The chain's floor: a 2x2 checker tile under a transform of 1/128
    //    has one halved level, 1x1, and even the widest footprint samples
    //    it — the window collapses onto the single texel, the tile's mean,
    //    128. At 1/64 the walk is still the sampler, and its window of 64
    //    tile pixels is exactly 32 tile periods, half white and half
    //    black: 128 again, by the walk's own arithmetic.
    // ----------------------------------------------------------------
    js.eval("var small = document.createElement('canvas'); small.width = 2; small.height = 2;"
            "var vg = small.getContext('2d');"
            "vg.fillStyle = '#ffffff'; vg.fillRect(0, 0, 1, 1); vg.fillRect(1, 1, 1, 1);"
            "vg.fillStyle = '#000000'; vg.fillRect(1, 0, 1, 1); vg.fillRect(0, 1, 1, 1);");
    auto small_pixel = [&](const char* transform) {
        return js.eval(std::string("(function(){"
                                   "var cc = document.createElement('canvas'); cc.width = 200; cc.height = 200;"
                                   "var pg = cc.getContext('2d'); pg.imageSmoothingEnabled = true;"
                                   "pg.imageSmoothingQuality = 'medium';"
                                   "var pat = pg.createPattern(small, 'repeat');"
                                   "pat.setTransform((function(a,b,c,d,e,f){return {a:a,b:b,c:c,d:d,e:e,f:f};})(") + transform + "));"
                       "pg.fillStyle = pat; pg.fillRect(0, 0, 200, 200);"
                       "var d = pg.getImageData(100, 100, 1, 1).data;"
                       "return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3]; })()").to_string();
    };
    const std::string floored = small_pixel("1 / 128, 0, 0, 1 / 128, 0, 0");
    if (floored != "128,128,128,255") std::cerr << "pattern floored: " << floored << "\n";
    assert(floored == "128,128,128,255");
    const std::string walked = small_pixel("1 / 64, 0, 0, 1 / 64, 0, 0");
    if (walked != "128,128,128,255") std::cerr << "pattern walked: " << walked << "\n";
    assert(walked == "128,128,128,255");
}
