// Phase 779: a rotated or sheared drawImage samples at the quality its
// footprint asks for. Phase 701 filtered the axis-aligned transformed
// drawImage — each device pixel's axis-aligned box in image space, reflections
// included — and left rotation and shear on the bilinear tent at every
// quality, which this suite's predecessor asserted as `low` equal to `high`.
// The filter decision now reads the footprint off the composite inverse's
// column lengths, the same measure the pattern sampler takes (Phases 752 and
// 764): exact per axis for a quarter turn (whose footprint is an axis-aligned
// square again), the footprint's area but shifted against it for an
// arbitrary rotation, an over-measure for a shear.
//
// The source here is the 9x9 checker Phase 701's suite builds: white where
// x + y is even.
TEST(a_rotated_or_sheared_drawimage_samples_at_the_quality_its_footprint_asks_for) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    auto S = [&](const std::string& s) { return js.eval_ast(s).to_string(); };

    S(R"JS(
      var src=document.createElement('canvas');src.width=9;src.height=9;var s=src.getContext('2d');
      for(var y=0;y<9;y++)for(var x=0;x<9;x++){s.fillStyle=(x+y)%2?'black':'white';s.fillRect(x,y,1,1)}
      function draw(q,enabled,mode){var c=document.createElement('canvas');c.width=8;c.height=8;
        var g=c.getContext('2d');g.imageSmoothingQuality=q;g.imageSmoothingEnabled=enabled;
        if(mode==='turn')g.translate(4,0),g.rotate(Math.PI/2);
        else if(mode==='shear')g.transform(1,0,0.25,1,0,0);
        else if(mode==='turn1to1'){g.translate(4,0);g.rotate(Math.PI/2)}
        g.drawImage(src,0,0,mode==='turn1to1'?9:6,mode==='turn1to1'?9:6);
        var d=g.getImageData(0,0,8,8).data,out=[];
        for(var y=0;y<8;++y){var row=[];for(var x=0;x<8;++x)row.push(d[(y*8+x)*4]);out.push(row.join(','))}
        return out.join('\n')}
      var big=document.createElement('canvas');big.width=129;big.height=129;var b=big.getContext('2d');
      for(var y=0;y<129;y++)for(var x=0;x<129;x++){b.fillStyle=(x+y)%2?'black':'white';b.fillRect(x,y,1,1)}
      function drawbound(q,enabled){var c=document.createElement('canvas');c.width=8;c.height=8;
        var g=c.getContext('2d');g.imageSmoothingQuality=q;g.imageSmoothingEnabled=enabled;
        g.translate(1,1);g.rotate(Math.PI/2);g.drawImage(big,0,0,2,2);
        var d=g.getImageData(0,0,8,8).data,out=[];
        for(var y=0;y<8;++y){var row=[];for(var x=0;x<8;++x)row.push(d[(y*8+x)*4]);out.push(row.join(','))}
        return out.join('\n')}
    )JS");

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
    // 1. A quarter-turned downscale. `translate(4, 0)`, `rotate(PI/2)`,
    //    `drawImage(src, 0, 0, 6, 6)`: the 9-pixel source is drawn into a
    //    6-pixel destination turned by 90 degrees, so one device pixel
    //    covers 1.5 by 1.5 source pixels — and because a quarter turn maps
    //    the unit square to an axis-aligned square again, the box filter at
    //    `medium` and `high` covers the footprint *exactly*. The device
    //    centre (x + .5, y + .5) lands at source (1.5y + 0.75, 5.25 - 1.5x),
    //    so the fill covers device x = 0..3, y = 0..5 and the answers are,
    //    cross-checked against an independent walk of the same filters:
    //    `medium`/`high` 113 and 142 where `low`'s tent answers 96 and 159.
    // ----------------------------------------------------------------
    const std::string turned_low = S("draw('low',true,'turn')");
    const std::string turned_medium = S("draw('medium',true,'turn')");
    for (int y = 0; y < 6; ++y) {
        for (int x = 0; x < 4; ++x) {
            // The sample x flips the checker's phase once per column and
            // 1.5 y flips it once per two rows — the pattern has period 4
            // in y, which the y % 4 below carries.
            const int want_low = ((x == 0 || x == 1) == (y % 4 < 2)) ? 96 : 159;
            const int want_box = ((x == 0 || x == 1) == (y % 4 < 2)) ? 113 : 142;
            if (pixel(turned_low, x, y) != want_low) {
                std::cerr << "turned low (" << x << "," << y << "): " << pixel(turned_low, x, y)
                          << ", want " << want_low << "\n";
            }
            assert(pixel(turned_low, x, y) == want_low);
            if (pixel(turned_medium, x, y) != want_box) {
                std::cerr << "turned medium (" << x << "," << y << "): " << pixel(turned_medium, x, y)
                          << ", want " << want_box << "\n";
            }
            assert(pixel(turned_medium, x, y) == want_box);
        }
    }
    assert(turned_low != turned_medium);
    // `high` boxes the downscale exactly as `medium` does.
    assert(S("draw('high',true,'turn')") == turned_medium);
    // Smoothing off answers nearest blocks: source pixel (1.5y + 0.75
    // floored, 5.25 - 1.5x floored) — row 0 reads 0, 0, 255, 255.
    for (int x = 0; x < 4; ++x) {
        const int want = x < 2 ? 0 : 255;
        assert(pixel(S("draw('low',false,'turn')"), x, 0) == want);
    }

    // ----------------------------------------------------------------
    // 2. A sheared downscale. `transform(1, 0, 0.25, 1, 0, 0)` and the same
    //    6-pixel destination: the footprint's columns are (1.5, 0) and
    //    (-0.375, 1.5) — 1.5 and 1.55 long — so `medium` and `high` box a
    //    parallelogram no axis-aligned filter covers exactly, over-measured
    //    by the 1.5 by 1.55 box, and the answers part ways with `low`'s
    //    tent across the whole fill. Row 0 reads, for x = 0..7:
    //    `low` 183, 135, 72, 120, 183, 135, 191, 191 and
    //    `medium` 138, 145, 113, 110, 142, 145, 0, 0. The last two
    //    medium centres are outside the sheared destination, so both are zero.
    // ----------------------------------------------------------------
    const std::string sheared_low = S("draw('low',true,'shear')");
    const std::string sheared_medium = S("draw('medium',true,'shear')");
    const int shear_low_row0[8] = {183, 135, 72, 120, 183, 135, 191, 191};
    const int shear_box_row0[8] = {138, 145, 113, 110, 142, 145, 0, 0};
    const int shear_low_row3[8] = {64, 120, 72, 135, 183, 120, 72, 64};
    const int shear_box_row3[8] = {0, 110, 113, 145, 142, 110, 117, 0};
    // The destination's own bounds skip the pixels whose centre maps
    // outside it: row 0 is painted for x = 0..5 and row 3 for x = 1..6 —
    // the shear slides the destination a quarter pixel right per row — and
    // only those are asserted.
    for (int x = 0; x < 6; ++x) {
        if (pixel(sheared_low, x, 0) != shear_low_row0[x]) {
            std::cerr << "sheared low (" << x << ",0): " << pixel(sheared_low, x, 0)
                      << ", want " << shear_low_row0[x] << "\n";
        }
        assert(pixel(sheared_low, x, 0) == shear_low_row0[x]);
        assert(pixel(sheared_medium, x, 0) == shear_box_row0[x]);
    }
    for (int x = 1; x < 7; ++x) {
        assert(pixel(sheared_low, x, 3) == shear_low_row3[x]);
        assert(pixel(sheared_medium, x, 3) == shear_box_row3[x]);
    }
    assert(sheared_low != sheared_medium);
    assert(S("draw('high',true,'shear')") == sheared_medium);

    // ----------------------------------------------------------------
    // 3. A quarter-turned 1:1 draw is its own pixels under every quality:
    //    the device centre lands on a source pixel centre (the turn and the
    //    9-into-9 destination cancel), the tent, the box and the Catmull-Rom
    //    kernel are all the identity there, and the fill is the exact
    //    checkerboard — white where y + 3 - x is even — on device x = 0..3,
    //    y = 0..8. Smoothing off answers the same blocks.
    // ----------------------------------------------------------------
    for (const char* q : {"low", "medium", "high"}) {
        const std::string c = S(std::string("draw('") + q + "',true,'turn1to1')");
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 4; ++x) {
                const int want = ((y + 3 - x) % 2 == 0) ? 255 : 0;
                if (pixel(c, x, y) != want) {
                    std::cerr << "turn1to1 " << q << " (" << x << "," << y << "): " << pixel(c, x, y)
                              << ", want " << want << "\n";
                }
                assert(pixel(c, x, y) == want);
            }
        }
    }
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 4; ++x) {
            assert(pixel(S("draw('low',false,'turn1to1')"), x, y) == (((y + 3 - x) % 2 == 0) ? 255 : 0));
        }
    }

    // ----------------------------------------------------------------
    // 4. The 64-pixel bound under rotation: a 129-pixel checker drawn into
    //    a 2-pixel turned destination has a 64.5-pixel footprint, past the
    //    bound. This used to assert every quality on the same bilinear
    //    path (`low` equal to `high`, the deliberate fallback this suite
    //    recorded); since Phase 885 the footprint takes a mip level, and
    //    `medium`/`high` average the whole footprint on it — the level's
    //    texels read 128 everywhere this draw lands — while `low` keeps
    //    the bilinear tent's 159 (the tent's 0.625 white weight on the
    //    checker). With smoothing off both qualities still take the same
    //    nearest path.
    // ----------------------------------------------------------------
    assert(pixel(S("drawbound('high',true)"), 0, 1) == 128);
    assert(pixel(S("drawbound('high',true)"), 0, 2) == 128);
    assert(pixel(S("drawbound('medium',true)"), 0, 1) == 128);
    assert(pixel(S("drawbound('medium',true)"), 0, 2) == 128);
    assert(pixel(S("drawbound('low',true)"), 0, 1) == 159);
    assert(pixel(S("drawbound('low',true)"), 0, 2) == 159);
    assert(S("drawbound('low',true)!==drawbound('high',true)") == "true");
    assert(S("drawbound('low',false)===drawbound('high',false)") == "true");

}
