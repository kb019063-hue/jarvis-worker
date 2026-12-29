// Phase 1581: a sheared device pixel's source footprint is a parallelogram,
// not the axis-aligned rectangle around it. Medium and high box filtering
// average the source texels by their exact intersection area with that
// parallelogram, for drawImage and CanvasPattern alike. Large footprints use
// the existing mip chains; repeating patterns wrap on the selected level and
// drawImage clamps at the source edge. Pure rotations, axis-aligned draws,
// nearest sampling, low-quality bilinear sampling and bicubic upscaling keep
// their established paths. These are geometry checks, not a claim of
// browser-equivalence for filtered values.
TEST(a_parallelogram_footprint_is_area_filtered) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    auto S = [&](const std::string& source) { return js.eval_ast(source).to_string(); };

    S(R"JS(
      var checker=document.createElement('canvas');checker.width=9;checker.height=9;
      var cg=checker.getContext('2d');
      for(var y=0;y<9;y++)for(var x=0;x<9;x++){
        cg.fillStyle=(x+y)%2?'black':'white';cg.fillRect(x,y,1,1);
      }
      var stripes=document.createElement('canvas');stripes.width=256;stripes.height=256;
      var sg=stripes.getContext('2d');sg.fillStyle='black';sg.fillRect(0,0,256,256);
      sg.fillStyle='white';sg.fillRect(0,0,128,256);
      function redRows(c){
        var d=c.getContext('2d').getImageData(0,0,8,8).data,out=[];
        for(var y=0;y<8;y++){var row=[];for(var x=0;x<8;x++)row.push(d[(y*8+x)*4]);out.push(row.join(','))}
        return out.join('\n');
      }
      function canvas8(){var c=document.createElement('canvas');c.width=8;c.height=8;return c;}
      function patternChecker(q,enabled){
        var c=canvas8(),g=c.getContext('2d');g.imageSmoothingEnabled=enabled;g.imageSmoothingQuality=q;
        var p=g.createPattern(checker,'repeat');
        // The inverse columns are (3,0) and (-.75,3): a 3-by-3-ish
        // downscale whose footprint is not an axis-aligned rectangle.
        p.setTransform({a:1/3,b:0,c:1/12,d:1/3,e:0,f:0});
        g.fillStyle=p;g.fillRect(0,0,8,8);return redRows(c);
      }
      function drawChecker(q,enabled){
        var c=canvas8(),g=c.getContext('2d');g.imageSmoothingEnabled=enabled;g.imageSmoothingQuality=q;
        g.transform(1,0,0.25,1,0,0);g.drawImage(checker,0,0,6,6);return redRows(c);
      }
      function patternStripes(q,enabled){
        var c=canvas8(),g=c.getContext('2d');g.imageSmoothingEnabled=enabled;g.imageSmoothingQuality=q;
        var p=g.createPattern(stripes,'repeat');
        // The inverse columns are (128,0) and (-32,64). The first column
        // overruns the 64-pixel bound; the selected pattern mip is 4x4.
        p.setTransform({a:1/128,b:0,c:1/256,d:1/64,e:0,f:0});
        g.fillStyle=p;g.fillRect(0,0,8,8);return redRows(c);
      }
      function drawStripes(q,enabled){
        var c=canvas8(),g=c.getContext('2d');g.imageSmoothingEnabled=enabled;g.imageSmoothingQuality=q;
        g.transform(1/128,0,1/256,1/64,0,0);g.drawImage(stripes,0,0);return redRows(c);
      }
    )JS");

    auto pixel = [](const std::string& rows, int x, int y) {
        std::size_t line = 0, at = 0;
        while (line < static_cast<std::size_t>(y) && at != std::string::npos) {
            at = rows.find('\n', at) + 1;
            ++line;
        }
        for (int i = 0; i < x; ++i) at = rows.find(',', at) + 1;
        return std::atoi(rows.c_str() + at);
    };
    auto expect_row = [&](const std::string& rows, int y, const std::vector<int>& want) {
        for (std::size_t x = 0; x < want.size(); ++x) {
            if (pixel(rows, static_cast<int>(x), y) != want[x])
                std::cerr << "row " << y << ", column " << x << ": "
                          << pixel(rows, static_cast<int>(x), y) << " != " << want[x] << "\n";
            assert(pixel(rows, static_cast<int>(x), y) == want[x]);
        }
    };

    // At checker pattern device (0,0), the exact footprint gives
    // 141.666... -> 142. The old axis-aligned box gave 141; bilinear gave
    // 159 and nearest gave 255. The next row distinguishes the shear too.
    const std::string pattern_medium = S("patternChecker('medium',true)");
    expect_row(pattern_medium, 0, {142, 124, 131, 142, 124, 131, 142, 124});
    expect_row(pattern_medium, 1, {113, 124, 131, 113, 124, 131, 113, 124});
    assert(S("patternChecker('high',true)") == pattern_medium);
    const std::string pattern_low = S("patternChecker('low',true)");
    expect_row(pattern_low, 0, {159, 96, 159, 159, 96, 159, 159, 96});
    assert(pattern_low != pattern_medium);
    expect_row(S("patternChecker('medium',false)"), 0, {255, 0, 255, 255, 0, 255, 255, 0});

    // The same shear in drawImage has inverse columns (1.5,0) and
    // (-.375,1.5). Its first exact-area answers are 138 and 145; Phase 779's
    // old rectangular-box answers were 152 and 131.
    const std::string draw_medium = S("drawChecker('medium',true)");
    expect_row(draw_medium, 0, {138, 145, 113, 110, 142, 145, 0, 0});
    assert(S("drawChecker('high',true)") == draw_medium);
    expect_row(S("drawChecker('low',true)"), 0, {183, 135, 72, 120, 183, 135, 0, 0});

    // A 256x256 two-colour tile makes the mip arithmetic independent of the
    // polygon code. The pattern's selected 4x4 level has two white columns
    // and two black ones; exact area weights give these repeating answers.
    const std::string pattern_mip = S("patternStripes('medium',true)");
    expect_row(pattern_mip, 0, {223, 32, 223, 32, 223, 32, 223, 32});
    expect_row(pattern_mip, 1, {159, 96, 159, 96, 159, 96, 159, 96});
    expect_row(pattern_mip, 2, {96, 159, 96, 159, 96, 159, 96, 159});
    expect_row(pattern_mip, 3, {32, 223, 32, 223, 32, 223, 32, 223});
    assert(S("patternStripes('high',true)") == pattern_mip);
    expect_row(S("patternStripes('low',true)"), 0, {255, 0, 255, 0, 255, 0, 255, 0});
    expect_row(S("patternStripes('medium',false)"), 0, {255, 0, 255, 0, 255, 0, 255, 0});

    // drawImage takes its first halved level (128x128 here), but clamps at
    // the source edge rather than repeating it. Thus its first pixel is
    // white (255), unlike the repeating pattern's 223 at the same centre.
    const std::string draw_mip = S("drawStripes('medium',true)");
    expect_row(draw_mip, 0, {255, 32, 0, 0, 0, 0, 0, 0});
    expect_row(draw_mip, 1, {255, 96, 0, 0, 0, 0, 0, 0});
    expect_row(draw_mip, 2, {0, 159, 0, 0, 0, 0, 0, 0});
    expect_row(draw_mip, 3, {0, 223, 0, 0, 0, 0, 0, 0});
    assert(S("drawStripes('high',true)") == draw_mip);
    expect_row(S("drawStripes('low',true)"), 0, {255, 0, 0, 0, 0, 0, 0, 0});
    expect_row(S("drawStripes('medium',false)"), 0, {255, 0, 0, 0, 0, 0, 0, 0});
}
