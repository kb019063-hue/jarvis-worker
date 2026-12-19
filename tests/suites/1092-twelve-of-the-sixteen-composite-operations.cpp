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

            // The landing return also exercised globalAlpha=0.5 with a
            // drawImage source: unlike the 81 fill/fill cells above, these
            // include fractional premultiplied source bytes and the image
            // path's own scaling. Pin all eleven reported pixels plus the
            // separate source-over round-trip cell caught by the full grid.
            function alphaCell(op, dst, src, alpha, imageSource) {
                var target = document.createElement('canvas');
                target.width = target.height = 4;
                var x = target.getContext('2d');
                x.fillStyle = dst;
                x.fillRect(0, 0, 3, 3);
                x.globalCompositeOperation = op;
                x.globalAlpha = alpha;
                if (imageSource) {
                    var sourceCanvas = document.createElement('canvas');
                    sourceCanvas.width = sourceCanvas.height = 3;
                    var y = sourceCanvas.getContext('2d');
                    y.fillStyle = src;
                    y.fillRect(0, 0, 3, 3);
                    x.drawImage(sourceCanvas, 1, 1);
                } else {
                    x.fillStyle = src;
                    x.fillRect(1, 1, 3, 3);
                }
                return Array.prototype.join.call(x.getImageData(1, 1, 1, 1).data, ',');
            }
            // The returned #1092 trial was one or two channels off in these
            // five cells that Chromium and main already agreed on. Keep them
            // as explicit regressions beside the 81 base cells.
            var previouslyCorrect = [
                ['overlay', 'rgba(120,120,120,.9)', 'rgba(0,0,0,.6)', '45,45,45,245'],
                ['lighten', 'rgba(120,120,120,.9)', 'rgba(255,255,255,.1)', '135,135,135,233'],
                ['hard-light', 'rgba(10,200,30,.25)', 'rgba(0,0,255,.5)', '2,40,210,160'],
                ['hard-light', 'rgba(120,120,120,.9)', 'rgba(255,255,255,.1)', '135,135,135,233'],
                ['hard-light', 'rgba(120,120,120,.9)', 'rgba(0,0,0,.6)', '45,45,45,245']
            ];
            for (var k = 0; k < previouslyCorrect.length; k++) {
                var p = previouslyCorrect[k];
                var got = cell(p[0], '', p[1], p[2]);
                if (got !== p[3]) {
                    bad.push('main-correct ' + p[0] + ' on ' + p[1] + ' of ' + p[2] +
                        ': got ' + got + ', want ' + p[3]);
                }
            }

            var alphaRegressions = [
                ['source-over', 'rgba(255,0,0,.5)', 'rgb(255,255,0)', .3, '255,118,0,166'],
                ['hard-light', 'rgba(255,0,0,.5)', 'rgb(255,255,0)', .3, '255,118,0,166'],
                ['source-over', 'rgba(255,0,0,.5)', 'rgb(255,255,0)', .7, '255,210,0,217'],
                ['hard-light', 'rgba(255,0,0,.5)', 'rgb(255,255,0)', .7, '255,210,0,217']
            ];
            for (var k = 0; k < alphaRegressions.length; k++) {
                var p = alphaRegressions[k];
                var got = alphaCell(p[0], p[1], p[2], p[3], false);
                if (got !== p[4]) {
                    bad.push('main-correct globalAlpha ' + p[0] + ' ' + p[3] +
                        ': got ' + got + ', want ' + p[4]);
                }
            }

            // The return's full fractional-alpha page: every operation at both
            // alpha values, over three destination/source pairs, for both solid
            // fills and drawImage sources (312 Chromium-pinned pixels).
            var gaWant = [
                '255,118,0,166', '255,118,0,166', '48,121,206,255', '48,121,205,255',
                '100,100,142,234', '100,100,142,234', '255,255,0,39', '255,255,0,39',
                '201,100,50,61', '197,99,49,62', '0,0,255,34', '0,0,255,35',
                '255,255,0,38', '255,255,0,38', '0,0,0,0', '0,0,0,0',
                '0,0,255,4', '0,0,255,4', '255,78,0,128', '255,78,0,128',
                '48,121,206,255', '48,121,205,255', '102,102,140,230', '102,102,140,230',
                '255,58,0,166', '255,58,0,166', '0,128,255,255', '0,128,255,255',
                '118,118,122,234', '118,118,122,234', '255,0,0,39', '255,0,0,39',
                '0,130,255,61', '0,128,255,62', '120,120,120,34', '124,124,124,35',
                '255,0,0,89', '255,0,0,89', '0,128,255,194', '0,128,255,193',
                '120,120,120,196', '120,120,120,195', '255,126,0,77', '255,126,0,77',
                '0,130,255,61', '0,128,255,62', '107,107,134,38', '111,111,131,39',
                '255,96,0,205', '255,96,0,205', '48,152,255,255', '48,152,255,255',
                '108,108,146,255', '108,108,147,255', '255,255,0,77', '255,255,0,77',
                '201,100,50,61', '197,99,49,62', '0,0,255,38', '0,0,255,39',
                '255,76,0,128', '255,76,0,128', '0,128,255,194', '0,128,255,193',
                '118,118,123,199', '118,118,122,199', '255,58,0,166', '255,58,0,166',
                '0,109,206,255', '0,109,205,255', '100,100,122,234', '100,100,122,234',
                '255,118,0,166', '255,118,0,166', '48,140,255,255', '48,140,255,255',
                '118,118,142,234', '118,118,142,234', '255,58,0,166', '255,58,0,166',
                '0,122,255,255', '0,121,255,255', '100,100,139,234', '100,100,139,234',
                '255,58,0,166', '255,58,0,166', '0,121,206,255', '0,121,205,255',
                '100,100,122,234', '100,100,122,234', '255,118,0,166', '255,118,0,166',
                '48,128,255,255', '48,128,255,255', '118,118,142,234', '118,118,142,234',
                '255,58,0,166', '255,58,0,166', '0,148,255,255', '0,148,255,255',
                '118,118,142,234', '118,118,142,234', '255,58,0,166', '255,58,0,166',
                '0,97,255,255', '0,97,255,255', '100,100,122,234', '100,100,122,234',
                '255,118,0,166', '255,118,0,166', '35,121,218,255', '35,121,218,255',
                '100,100,142,234', '100,100,142,234', '255,58,0,166', '255,58,0,166',
                '0,125,255,255', '0,125,255,255', '108,108,130,234', '108,108,130,234',
                '197,118,0,166', '197,118,0,166', '48,104,243,255', '48,104,243,255',
                '118,118,124,234', '118,118,124,234', '197,118,0,166', '197,118,0,166',
                '48,128,243,255', '48,128,243,255', '118,118,124,234', '118,118,124,234',
                '217,78,0,166', '217,78,0,166', '50,114,194,255', '50,114,193,255',
                '118,118,122,234', '118,118,122,234', '255,58,0,166', '255,58,0,166',
                '10,126,240,255', '10,126,240,255', '118,118,122,234', '118,118,122,234',
                '217,78,0,166', '217,78,0,166', '43,116,201,255', '43,116,200,255',
                '116,116,142,234', '116,116,142,234', '255,109,51,166', '255,109,51,166',
                '9,132,255,255', '9,132,255,255', '105,105,108,234', '104,104,108,234',
                '255,210,0,217', '255,210,0,217', '112,112,140,255', '112,112,140,255',
                '75,75,171,239', '75,75,171,239', '255,255,0,90', '255,255,0,90',
                '200,100,50,143', '200,100,50,143', '0,0,255,81', '0,0,255,81',
                '255,255,0,89', '255,255,0,89', '0,0,0,0', '0,0,0,0',
                '0,0,255,9', '0,0,255,9', '255,179,0,128', '255,179,0,128',
                '112,112,140,255', '112,112,140,255', '78,78,167,230', '78,78,167,230',
                '255,105,0,217', '255,105,0,217', '0,128,255,255', '0,128,255,255',
                '115,115,125,239', '115,115,125,239', '255,0,0,90', '255,0,0,90',
                '0,128,255,143', '0,128,255,143', '120,120,120,81', '120,120,120,81',
                '255,0,0,38', '255,0,0,38', '0,128,255,112', '0,128,255,112',
                '120,120,120,149', '120,120,120,149', '255,127,0,179', '255,127,0,179',
                '0,128,255,143', '0,128,255,143', '108,108,133,90', '108,108,133,90',
                '255,179,0,255', '255,179,0,255', '112,184,255,255', '112,184,255,255',
                '108,108,198,255', '108,108,198,255', '255,255,0,179', '255,255,0,179',
                '200,100,50,143', '200,100,50,143', '0,0,255,90', '0,0,255,90',
                '255,179,0,127', '255,179,0,127', '0,128,255,112', '0,128,255,112',
                '113,113,128,158', '113,113,128,158', '255,105,0,217', '255,105,0,217',
                '0,84,140,255', '0,84,140,255', '75,75,125,239', '75,75,125,239',
                '255,210,0,217', '255,210,0,217', '112,156,255,255', '112,156,255,255',
                '115,115,171,239', '115,115,171,239', '255,105,0,217', '255,105,0,217',
                '0,113,255,255', '0,113,255,255', '75,75,165,239', '75,75,165,239',
                '255,105,0,217', '255,105,0,217', '0,112,140,255', '0,112,140,255',
                '75,75,125,239', '75,75,125,239', '255,210,0,217', '255,210,0,217',
                '112,128,255,255', '112,128,255,255', '115,115,171,239', '115,115,171,239',
                '255,105,0,217', '255,105,0,217', '0,174,255,255', '0,174,255,255',
                '115,115,171,239', '115,115,171,239', '255,105,0,217', '255,105,0,217',
                '0,56,255,255', '0,56,255,255', '75,75,125,239', '75,75,125,239',
                '255,210,0,217', '255,210,0,217', '81,112,168,255', '81,112,168,255',
                '75,75,171,239', '75,75,171,239', '255,105,0,217', '255,105,0,217',
                '0,120,255,255', '0,120,255,255', '94,94,143,239', '94,94,143,239',
                '149,210,0,217', '149,210,0,217', '112,72,227,255', '112,72,227,255',
                '115,115,130,239', '115,115,130,239', '149,210,0,217', '149,210,0,217',
                '112,128,227,255', '112,128,227,255', '115,115,130,239', '115,115,130,239',
                '186,140,0,217', '186,140,0,217', '117,95,112,255', '117,95,112,255',
                '115,115,125,239', '115,115,125,239', '255,105,0,217', '255,105,0,217',
                '24,122,220,255', '24,122,220,255', '115,115,125,239', '115,115,125,239',
                '186,140,0,217', '186,140,0,217', '100,101,128,255', '101,101,128,255',
                '110,110,171,239', '110,110,171,239', '255,194,89,217', '255,194,89,217',
                '20,138,255,255', '20,138,255,255', '84,84,94,239', '84,84,94,239',
            ];
            var gaPairs = [
                [SCEN[0][0], 'rgb(255, 255, 0)'],
                ['rgb(0, 128, 255)', 'rgba(200, 100, 50, 0.8)'],
                ['rgba(120, 120, 120, 0.9)', 'rgba(0, 0, 255, 0.5)']
            ];
            var gaOps = [
                'source-over', 'source-in', 'source-out', 'source-atop',
                'destination-over', 'destination-in', 'destination-out', 'destination-atop',
                'lighter', 'copy', 'xor', 'multiply', 'screen', 'overlay', 'darken',
                'lighten', 'color-dodge', 'color-burn', 'hard-light', 'soft-light',
                'difference', 'exclusion', 'hue', 'saturation', 'color', 'luminosity'
            ];
            var gaValues = [0.3, 0.7];
            var gaIndex = 0;
            for (var gi = 0; gi < gaValues.length; gi++) {
                for (var oi = 0; oi < gaOps.length; oi++) {
                    for (var pi = 0; pi < gaPairs.length; pi++) {
                        var gp = gaPairs[pi];
                        var fillGot = alphaCell(gaOps[oi], gp[0], gp[1], gaValues[gi], false);
                        var fillWant = gaWant[gaIndex++];
                        if (fillGot !== fillWant) {
                            bad.push('GA grid fill ' + gaOps[oi] + ' ' + gaValues[gi] +
                                ' on ' + gp[0] + ' of ' + gp[1] + ': got ' + fillGot + ', want ' + fillWant);
                        }
                        var imageGot = alphaCell(gaOps[oi], gp[0], gp[1], gaValues[gi], true);
                        var imageWant = gaWant[gaIndex++];
                        if (imageGot !== imageWant) {
                            bad.push('GA grid image ' + gaOps[oi] + ' ' + gaValues[gi] +
                                ' on ' + gp[0] + ' of ' + gp[1] + ': got ' + imageGot + ', want ' + imageWant);
                        }
                    }
                }
            }
            if (gaIndex !== gaWant.length) bad.push('GA grid expected count ' + gaWant.length + ', used ' + gaIndex);

            var alphaCases = [
                ['source-over', 'rgba(0,160,220,.25)', 'rgba(25,70,230,.5)', 1, '16,107,225,112'],
                ['source-over', 'rgba(12,190,65,.75)', 'rgba(25,70,230,.5)', 1, '16,153,116,207'],
                ['source-over', 'rgba(12,190,65,.75)', 'rgba(200,160,20,.25)', 1, '42,185,58,199'],
                ['source-over', 'rgba(12,190,65,.75)', 'rgba(255,0,255,.75)', 1, '120,106,149,215'],
                ['source-over', 'rgba(240,40,10,.5)', 'rgba(255,0,255,.75)', 1, '248,17,143,176'],
                ['destination-over', 'rgba(12,190,65,.75)', 'rgba(25,70,230,.5)', 1, '14,180,78,207'],
                ['hard-light', 'rgba(240,40,10,.5)', 'rgba(255,0,255,.75)', 0, '248,17,143,176'],
                ['hard-light', 'rgba(240,40,10,.5)', 'rgba(255,0,255,.75)', 1, '248,17,143,176'],
                ['hard-light', 'rgba(12,190,65,.75)', 'rgb(0,0,255)', 0, '5,81,174,223'],
                ['hard-light', 'rgba(12,190,65,.75)', 'rgb(0,0,255)', 1, '5,81,174,223'],
                ['hard-light', 'rgba(12,190,65,.75)', 'rgba(255,0,255,.75)', 1, '120,106,149,215'],
                ['color', 'rgb(255,0,0)', 'rgba(25,70,230,.5)', 0, '197,18,58,255']
            ];
            for (var j = 0; j < alphaCases.length; j++) {
                var c = alphaCases[j];
                var got = alphaCell(c[0], c[1], c[2], 0.5, c[3]);
                if (got !== c[4]) {
                    bad.push('globalAlpha ' + c[0] + ' image=' + c[3] +
                        ': got ' + got + ', want ' + c[4]);
                }
            }
            return bad.join('; ');
        })()
    )JS").to_string();
    assert(bad.empty());
}
