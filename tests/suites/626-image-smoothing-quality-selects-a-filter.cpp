// Phase 626, finding 626: `imageSmoothingQuality` selects a filter, and a
// downscale stops aliasing. Since Phase 382 the quality was stored and
// reported but selected nothing -- `low`, `medium` and `high` all filtered
// bilinearly -- and a downscale was bilinear too, so a fine checkerboard
// shrunk far enough aliased into a few of its cells where a box filter
// would grey it out. Now `low` is bilinear, `medium` and `high` box-filter
// a downscale (every source pixel the destination covers contributes), and
// `high` bicubic-filters an upscale. A 1:1 draw is exact under all three.
TEST(image_smoothing_quality_selects_a_filter) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // A 9x9 checkerboard of 1px black/white cells, downscaled to 3x3. Each
    // destination pixel covers a 3x3 block of the source. Bilinear samples
    // the block's centre, which at a 3x reduction lands exactly on a source
    // pixel centre, so `low` returns that one cell -- 255 or 0, aliased. The
    // box filter averages all nine cells, five of one colour and four of the
    // other, so `medium` and `high` give the true mean: 142 or 113.
    js.eval("var src = document.createElement('canvas'); src.width = 9; src.height = 9;"
            "var sg = src.getContext('2d');"
            "for (var y = 0; y < 9; y++) for (var x = 0; x < 9; x++) {"
            "  sg.fillStyle = ((x + y) % 2 === 0) ? '#ffffff' : '#000000';"
            "  sg.fillRect(x, y, 1, 1); }");

    auto downscale = [&](const char* quality) {
        return js.eval(std::string(
                           "(function(){"
                           "var cc = document.createElement('canvas'); cc.width = 3; cc.height = 3;"
                           "var gg = cc.getContext('2d'); gg.imageSmoothingEnabled = true;"
                           "gg.imageSmoothingQuality = '") +
                       quality +
                       "';"
                       "gg.drawImage(src, 0, 0, 3, 3);"
                       "var d = gg.getImageData(0, 0, 3, 3).data;"
                       "var out = []; for (var i = 0; i < d.length; i += 4) out.push(d[i]);"
                       "return out.join(','); })()")
            .to_string();
    };

    // 1. `low` aliases: it returns single cells, 255 or 0.
    assert(downscale("low") == "255,0,255,0,255,0,255,0,255");

    // 2. `medium` and `high` box-filter: each pixel is the mean of its 3x3
    //    block, 142 where the block holds five white cells, 113 where five
    //    black.
    for (const char* q : {"medium", "high"}) {
        assert(downscale(q) == "142,113,142,113,142,113,142,113,142");
    }

    // 3. The quality is what made the difference.
    assert(downscale("low") != downscale("medium"));

    // 4. A 1:1 draw is exact at every quality -- the box of one pixel and the
    //    bicubic at a centre both reproduce the source.
    for (const char* q : {"low", "medium", "high"}) {
        const std::string row = js.eval(std::string(
                                            "(function(){"
                                            "var cc = document.createElement('canvas'); cc.width = 9; cc.height = 9;"
                                            "var gg = cc.getContext('2d'); gg.imageSmoothingEnabled = true;"
                                            "gg.imageSmoothingQuality = '") +
                                        q +
                                        "';"
                                        "gg.drawImage(src, 0, 0, 9, 9);"
                                        "var d = gg.getImageData(0, 0, 9, 9).data;"
                                        "return [d[0], d[4], d[8], d[12]].join(','); })()")
                                    .to_string();
        // The first row of the checkerboard: white, black, white, black.
        assert(row == "255,0,255,0");
    }

    // 5. An upscale differs between `low` (bilinear) and `high` (bicubic):
    //    the smoother filter does not crease the same way at the boundary
    //    between two source pixels. A 2x2 of red/green/blue/white to 8x8.
    js.eval("var s2 = document.createElement('canvas'); s2.width = 2; s2.height = 2;"
            "var g2 = s2.getContext('2d');"
            "g2.fillStyle = '#ff0000'; g2.fillRect(0, 0, 1, 1);"
            "g2.fillStyle = '#00ff00'; g2.fillRect(1, 0, 1, 1);"
            "g2.fillStyle = '#0000ff'; g2.fillRect(0, 1, 1, 1);"
            "g2.fillStyle = '#ffffff'; g2.fillRect(1, 1, 1, 1);");
    auto upscale_row = [&](const char* quality) {
        return js.eval(std::string(
                           "(function(){"
                           "var cc = document.createElement('canvas'); cc.width = 8; cc.height = 8;"
                           "var gg = cc.getContext('2d'); gg.imageSmoothingEnabled = true;"
                           "gg.imageSmoothingQuality = '") +
                       quality +
                       "';"
                       "gg.drawImage(s2, 0, 0, 8, 8);"
                       "var d = gg.getImageData(0, 0, 8, 8).data;"
                       "var out = []; for (var x = 0; x < 8; x++) { var i = x * 4;"
                       "  out.push(d[i] + ',' + d[i+1] + ',' + d[i+2]); }"
                       "return out.join(' | '); })()")
            .to_string();
    };
    const std::string up_low = upscale_row("low");
    const std::string up_high = upscale_row("high");
    // Both start at red on the left edge and end at green on the right.
    assert(up_low.rfind("255,0,0", 0) == 0);
    assert(up_high.rfind("255,0,0", 0) == 0);
    // But the filters differ somewhere along the row.
    assert(up_low != up_high);

    // 6. With smoothing off, quality changes nothing: nearest neighbour.
    {
        auto off = [&](const char* quality) {
            return js.eval(std::string(
                               "(function(){"
                               "var cc = document.createElement('canvas'); cc.width = 3; cc.height = 3;"
                               "var gg = cc.getContext('2d'); gg.imageSmoothingEnabled = false;"
                               "gg.imageSmoothingQuality = '") +
                           quality +
                           "';"
                           "gg.drawImage(src, 0, 0, 3, 3);"
                           "var d = gg.getImageData(0, 0, 3, 3).data;"
                           "var out = []; for (var i = 0; i < d.length; i += 4) out.push(d[i]);"
                           "return out.join(','); })()")
                .to_string();
        };
        assert(off("low") == off("high"));
    }
}
