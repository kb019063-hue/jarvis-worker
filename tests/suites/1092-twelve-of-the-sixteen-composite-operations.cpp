// Phase 1092, finding 1092: the composite operations compose the way Chromium
// 158 composes them — premultiplied integer stages for Porter-Duff and the
// simple blends, premultiplied float stages for color-dodge, color-burn,
// soft-light, hue, saturation, color and luminosity. The recipe is row 89's:
// a base fill, the operation, a second fill, then getImageData, in all three
// scenarios. The expected cells are that browser's own answers, probed from
// it over these 27 operations x 3 scenarios (81 cells).
TEST(twelve_of_the_sixteen_composite_operations) {
    TestPage page;
    JsInterpreter& js = page.js;
    // An empty string back means every cell matched; anything else lists the
    // cells, with what this engine painted and what Chromium painted.
    const std::string bad = js.eval(R"JS(
        (function () {
            var SCEN = [
                ['rgba(255, 0, 0, 0.5)', 'rgba(0, 0, 255, 0.5)'],
                ['rgba(0, 255, 0, 0.25)', 'rgba(255, 0, 255, 0.75)'],
                ['rgba(17, 34, 51, 255)', 'rgba(255, 128, 64, 0.5)']
            ];
            var canvas = document.createElement('canvas');
            canvas.width = 4; canvas.height = 4;
            var ctx = canvas.getContext('2d');
            function cell(op, scen, dst, src) {
                ctx.globalCompositeOperation = 'source-over';
                ctx.clearRect(0, 0, 4, 4);
                ctx.fillStyle = dst;
                ctx.fillRect(0, 0, 4, 4);
                ctx.globalCompositeOperation = op;
                ctx.fillStyle = src;
                ctx.fillRect(0, 0, 4, 4);
                return Array.prototype.join.call(ctx.getImageData(1, 1, 1, 1).data, ',');
            }
            var want = [
        ['clear', 'A', '0,0,0,0'],
        ['source-over', 'A', '85,0,170,192'],
        ['source-in', 'A', '0,0,255,64'],
        ['source-out', 'A', '0,0,255,64'],
        ['source-atop', 'A', '128,0,128,128'],
        ['destination-over', 'A', '170,0,85,192'],
        ['destination-in', 'A', '255,0,0,64'],
        ['destination-out', 'A', '255,0,0,64'],
        ['destination-atop', 'A', '128,0,128,128'],
        ['copy', 'A', '0,0,255,128'],
        ['xor', 'A', '129,0,129,127'],
        ['lighter', 'A', '128,0,128,255'],
        ['multiply', 'A', '85,0,85,191'],
        ['screen', 'A', '170,0,170,192'],
        ['overlay', 'A', '170,0,85,192'],
        ['darken', 'A', '85,0,85,192'],
        ['lighten', 'A', '170,0,170,192'],
        ['color-dodge', 'A', '170,0,85,192'],
        ['color-burn', 'A', '170,0,85,192'],
        ['hard-light', 'A', '85,0,170,192'],
        ['soft-light', 'A', '170,0,85,192'],
        ['difference', 'A', '170,0,170,192'],
        ['exclusion', 'A', '170,0,170,192'],
        ['hue', 'A', '102,19,170,192'],
        ['saturation', 'A', '170,0,85,192'],
        ['color', 'A', '102,19,170,192'],
        ['luminosity', 'A', '116,0,85,192'],
        ['clear', 'B', '0,0,0,0'],
        ['source-over', 'B', '235,20,235,207'],
        ['source-in', 'B', '255,0,255,48'],
        ['source-out', 'B', '255,0,255,143'],
        ['source-atop', 'B', '191,64,191,64'],
        ['destination-over', 'B', '176,79,176,207'],
        ['destination-in', 'B', '0,255,0,48'],
        ['destination-out', 'B', '0,255,0,16'],
        ['destination-atop', 'B', '191,64,191,191'],
        ['copy', 'B', '255,0,255,191'],
        ['xor', 'B', '229,26,229,159'],
        ['lighter', 'B', '191,64,191,255'],
        ['multiply', 'B', '176,20,176,207'],
        ['screen', 'B', '235,79,235,207'],
        ['overlay', 'B', '176,79,176,207'],
        ['darken', 'B', '176,20,176,207'],
        ['lighten', 'B', '235,79,235,207'],
        ['color-dodge', 'B', '176,79,176,207'],
        ['color-burn', 'B', '176,79,176,207'],
        ['hard-light', 'B', '235,20,235,207'],
        ['soft-light', 'B', '176,79,176,207'],
        ['difference', 'B', '235,79,235,207'],
        ['exclusion', 'B', '235,79,235,207'],
        ['hue', 'B', '235,38,235,207'],
        ['saturation', 'B', '176,79,176,207'],
        ['color', 'B', '235,38,235,207'],
        ['luminosity', 'B', '176,60,176,207'],
        ['clear', 'C', '0,0,0,0'],
        ['source-over', 'C', '136,81,57,255'],
        ['source-in', 'C', '255,128,64,128'],
        ['source-out', 'C', '0,0,0,0'],
        ['source-atop', 'C', '136,81,58,255'],
        ['destination-over', 'C', '17,34,51,255'],
        ['destination-in', 'C', '18,34,52,128'],
        ['destination-out', 'C', '16,34,50,127'],
        ['destination-atop', 'C', '18,34,52,128'],
        ['copy', 'C', '255,128,64,128'],
        ['xor', 'C', '18,34,52,127'],
        ['lighter', 'C', '145,98,83,255'],
        ['multiply', 'C', '17,26,32,255'],
        ['screen', 'C', '136,89,77,255'],
        ['overlay', 'C', '26,34,39,255'],
        ['darken', 'C', '17,34,51,255'],
        ['lighten', 'C', '136,81,57,255'],
        ['color-dodge', 'C', '136,51,60,255'],
        ['color-burn', 'C', '17,17,25,255'],
        ['hard-light', 'C', '136,34,39,255'],
        ['soft-light', 'C', '36,34,41,255'],
        ['difference', 'C', '127,64,31,255'],
        ['exclusion', 'C', '127,80,69,255'],
        ['hue', 'C', '32,30,32,255'],
        ['saturation', 'C', '8,36,64,255'],
        ['color', 'C', '40,27,25,255'],
        ['luminosity', 'C', '81,98,115,255']
            ];
            var bad = [];
            for (var i = 0; i < want.length; i++) {
                var op = want[i][0], scen = want[i][1], wantPx = want[i][2];
                var s = SCEN['ABC'.indexOf(scen)];
                var got = cell(op, scen, s[0], s[1]);
                if (got !== wantPx) {
                    bad.push(op + '|' + scen + ': got ' + got + ', want ' + wantPx);
                }
            }
            return bad.join('; ');
        })()
    )JS").to_string();
    assert(bad.empty());
}
