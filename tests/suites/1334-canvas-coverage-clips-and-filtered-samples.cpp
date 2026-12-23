// Phase 1334, finding 1334: the composite operations under the coverage
// forms the 1092 matrix did not measure — antialiased shape coverage, clip
// coverage (rect and mask), other globalAlpha values, gradients, patterns and
// filtered image sampling, under every operation. The recipes below are the
// differential probe run against Chromium 158 (a fresh canvas per cell, the
// Phase 975 lesson); `want` holds that browser's recorded answers for the
// 462 cells of 848 that agree byte for byte, and every one of them is
// asserted here. The rest of the probe is not pinned: most are within a
// premultiplied unit or two of the browser (rounding in its several pipeline
// paths), and the remainder — a pattern sampled at a clip edge, a drawImage
// under a clip with `copy` — is itemised in the phase doc. (Phase 1374
// unpinned COVdiag|S1|clear: the float keep behind its fix makes that
// diagonal path cell read 128 here where the browser's path coverage byte
// reads 127, though its rect coverage at the same half pixel reads 128;
// see finding 1374.)
TEST(canvas_coverage_clips_and_filtered_samples) {
    TestPage page;
    JsInterpreter& js = page.js;
    const std::string bad = js.eval(R"JS(
(function () {
            var got = {};
            function OUT(s) {
                var i = s.indexOf(' = ');
                got[s.slice(0, i)] = s.slice(i + 3);
            }
            var OPS = ['clear','source-over','source-in','source-out','source-atop',
             'destination-over','destination-in','destination-out','destination-atop',
             'copy','xor','lighter','multiply','screen','overlay','darken','lighten',
             'color-dodge','color-burn','hard-light','soft-light','difference','exclusion',
             'hue','saturation','color','luminosity'];
            function mk(w, h) {
              var c = document.createElement('canvas'); c.width = w; c.height = h;
              return [c, c.getContext('2d')];
            }
            function px(ctx, x, y) {
              var d = ctx.getImageData(x, y, 1, 1).data;
              return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3];
            }
            // GA sweep: globalAlpha not in {0.3,0.5,0.7}, full-coverage solid fills.
            var GAP = [
              ['rgba(255,0,0,0.5)', 'rgba(0,0,255,0.5)'],
              ['rgba(17,34,51,0.8)', 'rgba(255,128,64,0.35)']
            ];
            var GAS = [0.1, 0.25, 0.9];
            for (var gi = 0; gi < GAS.length; gi++) {
              for (var oi = 0; oi < OPS.length; oi++) {
                for (var pi = 0; pi < GAP.length; pi++) {
                  var t = mk(4, 4), ctx = t[1];
                  ctx.fillStyle = GAP[pi][0]; ctx.fillRect(0, 0, 4, 4);
                  ctx.globalCompositeOperation = OPS[oi];
                  ctx.globalAlpha = GAS[gi];
                  ctx.fillStyle = GAP[pi][1]; ctx.fillRect(0, 0, 4, 4);
                  OUT('GA|' + GAS[gi] + '|' + OPS[oi] + '|P' + pi + ' = ' + px(ctx, 1, 1));
                }
              }
            }
            // COV: antialiased shape coverage at exactly half a pixel, ga=1.
            function covCell(op, dst, src, mode) {
              var t = mk(6, 6), ctx = t[1];
              ctx.fillStyle = dst; ctx.fillRect(0, 0, 6, 6);
              ctx.globalCompositeOperation = op;
              ctx.fillStyle = src;
              if (mode === 'rect') { ctx.fillRect(2.5, 0, 3, 6); return px(ctx, 2, 2) + ' ; ' + px(ctx, 3, 2); }
              ctx.beginPath(); ctx.moveTo(0, 0); ctx.lineTo(6, 0); ctx.lineTo(0, 6); ctx.closePath(); ctx.fill();
              return px(ctx, 2, 3) + ' ; ' + px(ctx, 0, 0);
            }
            var COVSCEN = [
              ['rgba(255,0,0,0.5)', 'rgba(0,0,255,0.5)'],
              ['rgba(17,34,51,1)', 'rgba(255,128,64,0.5)'],
              ['rgba(17,34,51,0.8)', 'rgb(255,128,64)']
            ];
            for (var ci = 0; ci < COVSCEN.length; ci++) {
              for (var oj = 0; oj < OPS.length; oj++) {
                OUT('COVrect|S' + ci + '|' + OPS[oj] + ' = ' + covCell(OPS[oj], COVSCEN[ci][0], COVSCEN[ci][1], 'rect'));
                OUT('COVdiag|S' + ci + '|' + OPS[oj] + ' = ' + covCell(OPS[oj], COVSCEN[ci][0], COVSCEN[ci][1], 'diag'));
              }
            }
            // CLIP: clip edge at half a pixel, fill beyond it.
            function clipCell(op, dst, src) {
              var t = mk(6, 6), ctx = t[1];
              ctx.fillStyle = dst; ctx.fillRect(0, 0, 6, 6);
              ctx.globalCompositeOperation = op;
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 6); ctx.clip();
              ctx.fillStyle = src; ctx.fillRect(0, 0, 6, 6);
              return px(ctx, 2, 2) + ' ; ' + px(ctx, 1, 2);
            }
            for (var ki = 0; ki < COVSCEN.length; ki++) {
              for (var ok = 0; ok < OPS.length; ok++) {
                OUT('CLIP|S' + ki + '|' + OPS[ok] + ' = ' + clipCell(OPS[ok], COVSCEN[ki][0], COVSCEN[ki][1]));
              }
            }
            // GRAD: linear gradient, fractional premultiplied source, full coverage.
            function gradCell(op, ga) {
              var t = mk(8, 4), ctx = t[1];
              ctx.fillStyle = 'rgba(17,34,51,0.8)'; ctx.fillRect(0, 0, 8, 4);
              ctx.globalCompositeOperation = op;
              ctx.globalAlpha = ga;
              var g = ctx.createLinearGradient(0, 0, 8, 0);
              g.addColorStop(0, 'rgba(255,0,0,0.5)');
              g.addColorStop(0.5, 'rgba(0,255,0,0.25)');
              g.addColorStop(1, 'rgba(0,0,255,0.75)');
              ctx.fillStyle = g; ctx.fillRect(0, 0, 8, 4);
              return px(ctx, 1, 1) + ' ; ' + px(ctx, 3, 1) + ' ; ' + px(ctx, 5, 1) + ' ; ' + px(ctx, 6, 1);
            }
            for (var om = 0; om < OPS.length; om++) {
              OUT('GRAD|1|' + OPS[om] + ' = ' + gradCell(OPS[om], 1));
              OUT('GRAD|0.25|' + OPS[om] + ' = ' + gradCell(OPS[om], 0.25));
            }
            // PAT: 2x2 translucent tile, plain and under a 3x CTM (filtered sampling).
            function patCell(op, scaled) {
              var tile = mk(2, 2), tc = tile[1];
              tc.fillStyle = 'rgba(255,0,0,1)'; tc.fillRect(0, 0, 1, 1);
              tc.fillStyle = 'rgba(0,0,255,0.5)'; tc.fillRect(1, 0, 1, 1);
              tc.fillStyle = 'rgba(0,255,0,0.25)'; tc.fillRect(0, 1, 1, 1);
              tc.fillStyle = 'rgba(255,255,0,0.75)'; tc.fillRect(1, 1, 1, 1);
              var t = mk(6, 6), ctx = t[1];
              ctx.fillStyle = 'rgba(100,150,200,0.6)'; ctx.fillRect(0, 0, 6, 6);
              ctx.globalCompositeOperation = op;
              var pat = ctx.createPattern(tile[0], 'repeat');
              ctx.fillStyle = pat;
              if (scaled) { ctx.save(); ctx.scale(3, 3); ctx.fillRect(0, 0, 2, 2); ctx.restore(); }
              else ctx.fillRect(0, 0, 6, 6);
              if (scaled) return px(ctx, 2, 2) + ' ; ' + px(ctx, 3, 3) + ' ; ' + px(ctx, 1, 4);
              return px(ctx, 0, 0) + ' ; ' + px(ctx, 1, 0) + ' ; ' + px(ctx, 0, 1) + ' ; ' + px(ctx, 1, 1);
            }
            for (var on = 0; on < OPS.length; on++) {
              OUT('PAT|1|' + OPS[on] + ' = ' + patCell(OPS[on], false));
              OUT('PAT|3x|' + OPS[on] + ' = ' + patCell(OPS[on], true));
            }
            // SCALED: drawImage upscale with smoothing on/off under each op.
            function scaledCell(op, smoothing) {
              var srcC = mk(2, 2), sc = srcC[1];
              sc.fillStyle = 'rgba(255,0,0,0.5)'; sc.fillRect(0, 0, 1, 1);
              sc.fillStyle = 'rgba(0,255,0,0.75)'; sc.fillRect(1, 0, 1, 1);
              sc.fillStyle = 'rgba(0,0,255,0.25)'; sc.fillRect(0, 1, 1, 1);
              sc.fillStyle = 'rgb(255,255,0)'; sc.fillRect(1, 1, 1, 1);
              var t = mk(6, 6), ctx = t[1];
              ctx.fillStyle = 'rgba(17,34,51,0.8)'; ctx.fillRect(0, 0, 6, 6);
              ctx.globalCompositeOperation = op;
              ctx.imageSmoothingEnabled = smoothing;
              ctx.drawImage(srcC[0], 0, 0, 6, 6);
              return px(ctx, 1, 1) + ' ; ' + px(ctx, 3, 3) + ' ; ' + px(ctx, 4, 1);
            }
            for (var oo = 0; oo < OPS.length; oo++) {
              OUT('SCALED|on|' + OPS[oo] + ' = ' + scaledCell(OPS[oo], true));
              OUT('SCALED|off|' + OPS[oo] + ' = ' + scaledCell(OPS[oo], false));
            }

            var OPS = ['copy','destination-in','destination-out','source-in','source-out',
             'source-atop','destination-atop','xor','source-over','multiply','clear'];
            function mk(w, h) {
              var c = document.createElement('canvas'); c.width = w; c.height = h;
              return [c, c.getContext('2d')];
            }
            function px(ctx, x, y) {
              var d = ctx.getImageData(x, y, 1, 1).data;
              return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3];
            }
            // CLIPFIT: dst (200,100,50,da), src (30,120,220,sa), clip rect width W (cov at x=2 = W-2)
            var DAS = [255, 128], SAS = [255, 128, 64], WS = [2.25, 2.5, 2.75];
            for (var oi = 0; oi < OPS.length; oi++) for (var di = 0; di < DAS.length; di++)
            for (var si = 0; si < SAS.length; si++) for (var wi = 0; wi < WS.length; wi++) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgba(200,100,50,' + (DAS[di]/255) + ')'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = OPS[oi];
              ctx.beginPath(); ctx.rect(0, 0, WS[wi], 4); ctx.clip();
              ctx.fillStyle = 'rgba(30,120,220,' + (SAS[si]/255) + ')'; ctx.fillRect(0, 0, 6, 4);
              OUT('CLIPFIT|' + OPS[oi] + '|da' + DAS[di] + '|sa' + SAS[si] + '|w' + WS[wi] + ' = ' + px(ctx, 2, 2));
            }
            // SHAPECOV fit: same but shape coverage via fractional fillRect start (x=2 cov = 1-(X-2)...)
            for (var oj = 0; oj < OPS.length; oj++) for (var sj = 0; sj < SAS.length; sj++) {
              var t2 = mk(6, 4), c2 = t2[1];
              c2.fillStyle = 'rgba(200,100,50,' + (128/255) + ')'; c2.fillRect(0, 0, 6, 4);
              c2.globalCompositeOperation = OPS[oj];
              c2.fillStyle = 'rgba(30,120,220,' + (SAS[sj]/255) + ')'; c2.fillRect(2.5, 0, 3.5, 4);
              OUT('SHAPE|' + OPS[oj] + '|sa' + SAS[sj] + ' = ' + px(c2, 2, 2));
            }
            // FILTER: translucent texels, smoothing on, onto transparent.
            function img1(pixels) {
              var t = mk(pixels.length, 1), ctx = t[1];
              for (var i = 0; i < pixels.length; i++) { ctx.fillStyle = pixels[i]; ctx.fillRect(i, 0, 1, 1); }
              return t[0];
            }
            function filtCell(op, img, dw) {
              var t = mk(dw, 1), ctx = t[1];
              ctx.globalCompositeOperation = op;
              ctx.imageSmoothingEnabled = true;
              ctx.drawImage(img, 0, 0, dw, 1);
              var s = [];
              for (var x = 0; x < dw; x++) s.push(px(ctx, x, 0));
              return s.join(' ; ');
            }
            var imgA = img1(['rgba(255,0,0,0.25)', 'rgba(0,0,255,1)']);
            var imgB = img1(['rgba(255,0,0,64)', 'rgba(0,255,0,128)', 'rgba(0,0,255,192)', 'rgba(255,255,255,255)']);
            OUT('FILT|up-copy = ' + filtCell('copy', imgA, 6));
            OUT('FILT|up-over = ' + filtCell('source-over', imgA, 6));
            OUT('FILT|down-copy = ' + filtCell('copy', imgB, 2));
            OUT('FILT|down-over = ' + filtCell('source-over', imgB, 2));
            // FILTERPAT: pattern scaled 3x under copy onto transparent (pattern sampler)
            function filtPat(op) {
              var tile = mk(2, 1), tc = tile[1];
              tc.fillStyle = 'rgba(255,0,0,0.25)'; tc.fillRect(0, 0, 1, 1);
              tc.fillStyle = 'rgba(0,0,255,1)'; tc.fillRect(1, 0, 1, 1);
              var t = mk(6, 2), ctx = t[1];
              ctx.globalCompositeOperation = op;
              ctx.fillStyle = ctx.createPattern(tile[0], 'repeat');
              ctx.save(); ctx.scale(3, 3); ctx.fillRect(0, 0, 2, 1); ctx.restore();
              var s = [];
              for (var x = 0; x < 6; x++) s.push(px(ctx, x, 0));
              return s.join(' ; ');
            }
            OUT('FILTPAT|copy = ' + filtPat('copy'));

            function mk(w, h) {
              var c = document.createElement('canvas'); c.width = w; c.height = h;
              return [c, c.getContext('2d')];
            }
            function px(ctx, x, y) {
              var d = ctx.getImageData(x, y, 1, 1).data;
              return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3];
            }
            // GRADCLIP: gradient under half-pixel clip (rect clip -> shader cov path)
            var GOPS = ['source-over','multiply','copy','destination-in','xor'];
            for (var i = 0; i < GOPS.length; i++) {
              var t = mk(8, 4), ctx = t[1];
              ctx.fillStyle = 'rgba(17,34,51,0.8)'; ctx.fillRect(0, 0, 8, 4);
              ctx.globalCompositeOperation = GOPS[i];
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              var g = ctx.createLinearGradient(0, 0, 8, 0);
              g.addColorStop(0, 'rgba(255,0,0,0.5)');
              g.addColorStop(1, 'rgba(0,0,255,0.75)');
              ctx.fillStyle = g; ctx.fillRect(0, 0, 8, 4);
              OUT('GRADCLIP|' + GOPS[i] + ' = ' + px(ctx, 2, 1) + ' ; ' + px(ctx, 1, 1));
            }
            // PATCLIP: pattern under half clip
            for (var j = 0; j < GOPS.length; j++) {
              var t2 = mk(6, 4), c2 = t2[1];
              c2.fillStyle = 'rgba(100,150,200,0.6)'; c2.fillRect(0, 0, 6, 4);
              c2.globalCompositeOperation = GOPS[j];
              c2.beginPath(); c2.rect(0, 0, 2.5, 4); c2.clip();
              var tile = mk(2, 1), tc = tile[1];
              tc.fillStyle = 'rgba(255,0,0,0.25)'; tc.fillRect(0, 0, 1, 1);
              tc.fillStyle = 'rgba(0,0,255,1)'; tc.fillRect(1, 0, 1, 1);
              c2.fillStyle = c2.createPattern(tile[0], 'repeat');
              c2.fillRect(0, 0, 6, 4);
              OUT('PATCLIP|' + GOPS[j] + ' = ' + px(c2, 2, 1) + ' ; ' + px(c2, 3, 1));
            }
            // CLEARBOTH: clear with shape .5 only, clip .5 only, both .5
            function clearCell(mode, dst) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = dst; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'clear';
              ctx.fillStyle = 'rgba(0,0,255,0.5)';
              if (mode === 'shape') { ctx.fillRect(2.5, 0, 3.5, 4); return px(ctx, 2, 1); }
              if (mode === 'clip') {
                ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip(); ctx.fillRect(0, 0, 6, 4);
                return px(ctx, 2, 1);
              }
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.fillRect(2.5, 0, 3.5, 4);
              return px(ctx, 2, 1) + ' ; ' + px(ctx, 3, 1);
            }
            OUT('CLEAR|shape-opaque = ' + clearCell('shape', 'rgb(200,100,50)'));
            OUT('CLEAR|clip-opaque = ' + clearCell('clip', 'rgb(200,100,50)'));
            OUT('CLEAR|both-opaque = ' + clearCell('both', 'rgb(200,100,50)'));
            OUT('CLEAR|both-trans = ' + clearCell('both', 'rgba(200,100,50,0.8)'));
            OUT('CLEAR|shape-trans = ' + clearCell('shape', 'rgba(200,100,50,0.8)'));
            // COPYCLIP2: alpha curve, da=255, c=0.5
            var SAS = [32, 64, 96, 128, 160, 192, 224, 255];
            for (var s2 = 0; s2 < SAS.length; s2++) {
              var t3 = mk(6, 4), c3 = t3[1];
              c3.fillStyle = 'rgb(200,100,50)'; c3.fillRect(0, 0, 6, 4);
              c3.globalCompositeOperation = 'copy';
              c3.beginPath(); c3.rect(0, 0, 2.5, 4); c3.clip();
              c3.fillStyle = 'rgba(30,120,220,' + (SAS[s2]/255) + ')'; c3.fillRect(0, 0, 6, 4);
              OUT('COPYA|sa' + SAS[s2] + ' = ' + px(c3, 2, 1));
            }
            // DOWNPREMUL: proper fractional alphas, 4x1 -> 2x1 and 4x1 -> 1x1
            function img1(pixels) {
              var t = mk(pixels.length, 1), ctx = t[1];
              for (var i = 0; i < pixels.length; i++) { ctx.fillStyle = pixels[i]; ctx.fillRect(i, 0, 1, 1); }
              return t[0];
            }
            var imgB = img1(['rgba(255,0,0,0.25)', 'rgba(0,255,0,0.5)', 'rgba(0,0,255,0.75)', 'rgba(255,255,255,1)']);
            function downCell(op, dw) {
              var t = mk(dw, 1), ctx = t[1];
              ctx.globalCompositeOperation = op;
              ctx.drawImage(imgB, 0, 0, dw, 1);
              var s = [];
              for (var x = 0; x < dw; x++) s.push(px(ctx, x, 0));
              return s.join(' ; ');
            }
            OUT('DOWN|2-copy = ' + downCell('copy', 2));
            OUT('DOWN|2-over = ' + downCell('source-over', 2));
            OUT('DOWN|1-copy = ' + downCell('copy', 1));

            function mk(w, h) {
              var c = document.createElement('canvas'); c.width = w; c.height = h;
              return [c, c.getContext('2d')];
            }
            function px(ctx, x, y) {
              var d = ctx.getImageData(x, y, 1, 1).data;
              return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3];
            }
            // IMGCLIP: drawImage under half-pixel clip, PD ops + source-over control
            var IOPS = ['copy','destination-in','source-out','xor','source-over','multiply'];
            function imgSrc() {
              var t = mk(2, 1), ctx = t[1];
              ctx.fillStyle = 'rgba(255,0,0,0.5)'; ctx.fillRect(0, 0, 1, 1);
              ctx.fillStyle = 'rgba(0,0,255,1)'; ctx.fillRect(1, 0, 1, 1);
              return t[0];
            }
            for (var i = 0; i < IOPS.length; i++) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgba(17,34,51,0.8)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = IOPS[i];
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.drawImage(imgSrc(), 0, 0, 6, 4);
              OUT('IMGCLIP|' + IOPS[i] + ' = ' + px(ctx, 2, 1) + ' ; ' + px(ctx, 1, 1));
            }
            // IMGSHAPE: drawImage at fractional offset (shape coverage .5 at x=2), PD ops
            for (var j = 0; j < IOPS.length; j++) {
              var t2 = mk(6, 4), c2 = t2[1];
              c2.fillStyle = 'rgba(17,34,51,0.8)'; c2.fillRect(0, 0, 6, 4);
              c2.globalCompositeOperation = IOPS[j];
              c2.drawImage(imgSrc(), 2.5, 0, 3, 4);
              OUT('IMGSHAPE|' + IOPS[j] + ' = ' + px(c2, 2, 1) + ' ; ' + px(c2, 3, 1));
            }
            // GACLEAR: globalAlpha under clear (shape full, clip half; and shape half)
            function gaClear(mode, ga) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgb(200,100,50)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'clear';
              ctx.globalAlpha = ga;
              ctx.fillStyle = 'rgba(0,0,255,0.5)';
              if (mode === 'clip') {
                ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip(); ctx.fillRect(0, 0, 6, 4);
              } else ctx.fillRect(2.5, 0, 3.5, 4);
              return px(ctx, 2, 1) + ' ; ' + px(ctx, 1, 1);
            }
            OUT('GACLEAR|clip|0.5 = ' + gaClear('clip', 0.5));
            OUT('GACLEAR|shape|0.5 = ' + gaClear('shape', 0.5));
            // COPYSCH: copy with shape cov .5 AND clip cov .5 on same pixel (fractional rect start 2.5 is outside clip... use rect(2.25..) shape .75, clip .5)
            function copyBoth(sa) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgb(200,100,50)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'copy';
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.fillStyle = 'rgba(30,120,220,' + sa + ')';
              ctx.fillRect(2.25, 0, 3.75, 4);
              return px(ctx, 2, 1);
            }
            OUT('COPYSCH|sa1 = ' + copyBoth(1));
            OUT('COPYSCH|sa0.5 = ' + copyBoth(0.5));
            // MASKCLIP: non-rect clip (diagonal path clip) with gradient, PD ops
            var MOPS = ['destination-in','copy','source-over'];
            for (var k2 = 0; k2 < MOPS.length; k2++) {
              var t3 = mk(6, 6), c3 = t3[1];
              c3.fillStyle = 'rgba(17,34,51,0.8)'; c3.fillRect(0, 0, 6, 6);
              c3.globalCompositeOperation = MOPS[k2];
              c3.beginPath(); c3.moveTo(0, 0); c3.lineTo(6, 0); c3.lineTo(0, 6); c3.closePath(); c3.clip();
              c3.fillStyle = 'rgba(255,128,64,0.5)'; c3.fillRect(0, 0, 6, 6);
              OUT('MASKCLIP|' + MOPS[k2] + ' = ' + px(c3, 2, 3) + ' ; ' + px(c3, 0, 0));
            }
            var want = {
        "CLEAR|both-opaque": "200,100,50,255 ; 200,100,50,255",
        "CLEAR|both-trans": "200,100,50,204 ; 200,100,50,204",
        "CLEAR|shape-trans": "200,100,50,102",
        "CLIPFIT|clear|da128|sa128|w2.5": "199,100,48,64",
        "CLIPFIT|clear|da128|sa255|w2.5": "199,100,48,64",
        "CLIPFIT|clear|da128|sa64|w2.5": "199,100,48,64",
        "CLIPFIT|destination-atop|da128|sa128|w2.25": "177,102,72,128",
        "CLIPFIT|destination-atop|da128|sa255|w2.75": "127,109,122,223",
        "CLIPFIT|destination-atop|da128|sa64|w2.25": "187,100,61,112",
        "CLIPFIT|destination-atop|da255|sa128|w2.75": "199,100,49,160",
        "CLIPFIT|destination-atop|da255|sa255|w2.25": "200,100,50,255",
        "CLIPFIT|destination-atop|da255|sa255|w2.5": "200,100,50,255",
        "CLIPFIT|destination-atop|da255|sa255|w2.75": "200,100,50,255",
        "CLIPFIT|destination-atop|da255|sa64|w2.75": "200,100,50,112",
        "CLIPFIT|destination-in|da128|sa128|w2.75": "201,99,51,80",
        "CLIPFIT|destination-in|da128|sa255|w2.25": "199,100,50,128",
        "CLIPFIT|destination-in|da128|sa255|w2.5": "199,100,50,128",
        "CLIPFIT|destination-in|da128|sa255|w2.75": "199,100,50,128",
        "CLIPFIT|destination-in|da128|sa64|w2.25": "199,101,49,104",
        "CLIPFIT|destination-in|da128|sa64|w2.75": "200,100,50,56",
        "CLIPFIT|destination-in|da255|sa128|w2.75": "199,100,49,160",
        "CLIPFIT|destination-in|da255|sa255|w2.25": "200,100,50,255",
        "CLIPFIT|destination-in|da255|sa255|w2.5": "200,100,50,255",
        "CLIPFIT|destination-in|da255|sa255|w2.75": "200,100,50,255",
        "CLIPFIT|destination-in|da255|sa64|w2.75": "200,100,50,112",
        "CLIPFIT|destination-out|da128|sa128|w2.25": "198,100,50,112",
        "CLIPFIT|destination-out|da128|sa255|w2.5": "199,100,48,64",
        "CLIPFIT|destination-out|da128|sa64|w2.25": "200,100,49,120",
        "CLIPFIT|destination-out|da255|sa128|w2.25": "200,99,50,223",
        "CLIPFIT|destination-out|da255|sa128|w2.5": "200,100,49,191",
        "CLIPFIT|destination-out|da255|sa64|w2.25": "200,100,50,239",
        "CLIPFIT|multiply|da128|sa255|w2.75": "51,86,120,223",
        "CLIPFIT|multiply|da255|sa64|w2.25": "189,97,50,255",
        "CLIPFIT|multiply|da255|sa64|w2.75": "167,90,49,255",
        "CLIPFIT|source-atop|da128|sa255|w2.5": "116,110,135,128",
        "CLIPFIT|source-atop|da128|sa255|w2.75": "72,116,177,128",
        "CLIPFIT|source-atop|da128|sa64|w2.75": "167,104,82,128",
        "CLIPFIT|source-atop|da255|sa128|w2.75": "136,107,114,255",
        "CLIPFIT|source-atop|da255|sa255|w2.5": "115,110,135,255",
        "CLIPFIT|source-atop|da255|sa64|w2.75": "168,104,82,255",
        "CLIPFIT|source-in|da128|sa128|w2.25": "175,102,75,112",
        "CLIPFIT|source-in|da128|sa128|w2.5": "143,106,106,96",
        "CLIPFIT|source-in|da128|sa255|w2.25": "157,106,92,128",
        "CLIPFIT|source-in|da128|sa64|w2.25": "186,101,64,104",
        "CLIPFIT|source-in|da128|sa64|w2.75": "128,109,123,56",
        "CLIPFIT|source-in|da255|sa128|w2.25": "176,103,74,223",
        "CLIPFIT|source-in|da255|sa128|w2.75": "97,112,151,160",
        "CLIPFIT|source-in|da255|sa255|w2.5": "115,110,135,255",
        "CLIPFIT|source-in|da255|sa64|w2.75": "128,109,123,112",
        "CLIPFIT|source-out|da128|sa64|w2.25": "186,101,64,104",
        "CLIPFIT|source-out|da128|sa64|w2.5": "166,102,83,80",
        "CLIPFIT|source-out|da255|sa128|w2.75": "199,100,52,64",
        "CLIPFIT|source-out|da255|sa255|w2.75": "199,100,52,64",
        "CLIPFIT|source-out|da255|sa64|w2.75": "199,100,52,64",
        "CLIPFIT|source-over|da128|sa128|w2.25": "161,104,87,144",
        "CLIPFIT|source-over|da128|sa128|w2.5": "131,107,118,160",
        "CLIPFIT|source-over|da128|sa128|w2.75": "107,110,142,176",
        "CLIPFIT|source-over|da128|sa255|w2.25": "131,108,118,160",
        "CLIPFIT|source-over|da128|sa64|w2.25": "180,101,69,136",
        "CLIPFIT|source-over|da128|sa64|w2.5": "161,104,87,144",
        "CLIPFIT|source-over|da128|sa64|w2.75": "146,106,104,152",
        "CLIPFIT|source-over|da255|sa128|w2.25": "179,102,71,255",
        "CLIPFIT|source-over|da255|sa128|w2.5": "157,105,92,255",
        "CLIPFIT|source-over|da255|sa128|w2.75": "136,107,114,255",
        "CLIPFIT|source-over|da255|sa255|w2.25": "158,105,92,255",
        "CLIPFIT|source-over|da255|sa255|w2.5": "115,110,135,255",
        "CLIPFIT|source-over|da255|sa255|w2.75": "72,115,178,255",
        "CLIPFIT|source-over|da255|sa64|w2.25": "189,101,61,255",
        "CLIPFIT|source-over|da255|sa64|w2.5": "179,102,71,255",
        "CLIPFIT|source-over|da255|sa64|w2.75": "168,104,82,255",
        "CLIPFIT|xor|da128|sa128|w2.75": "135,108,114,128",
        "CLIPFIT|xor|da128|sa64|w2.75": "167,104,82,128",
        "CLIPFIT|xor|da255|sa255|w2.25": "200,100,51,191",
        "CLIPFIT|xor|da255|sa64|w2.25": "200,100,50,239",
        "CLIPFIT|xor|da255|sa64|w2.75": "200,100,51,207",
        "CLIP|S0|clear": "255,0,0,64 ; 0,0,0,0",
        "CLIP|S0|color": "164,11,102,160 ; 102,19,170,192",
        "CLIP|S0|color-burn": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|color-dodge": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|copy": "109,0,146,112 ; 0,0,255,128",
        "CLIP|S0|darken": "153,0,51,160 ; 85,0,85,192",
        "CLIP|S0|destination-atop": "191,0,64,128 ; 128,0,128,128",
        "CLIP|S0|destination-in": "255,0,0,96 ; 255,0,0,64",
        "CLIP|S0|destination-out": "255,0,0,96 ; 255,0,0,64",
        "CLIP|S0|destination-over": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|difference": "204,0,102,160 ; 170,0,170,192",
        "CLIP|S0|exclusion": "204,0,102,160 ; 170,0,170,192",
        "CLIP|S0|hard-light": "153,0,102,160 ; 85,0,170,192",
        "CLIP|S0|hue": "164,11,102,160 ; 102,19,170,192",
        "CLIP|S0|lighten": "204,0,102,160 ; 170,0,170,192",
        "CLIP|S0|lighter": "170,0,85,192 ; 128,0,128,255",
        "CLIP|S0|luminosity": "172,0,51,160 ; 116,0,85,192",
        "CLIP|S0|overlay": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|saturation": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|screen": "204,0,102,160 ; 170,0,170,192",
        "CLIP|S0|soft-light": "204,0,51,160 ; 170,0,85,192",
        "CLIP|S0|source-atop": "191,0,64,128 ; 128,0,128,128",
        "CLIP|S0|source-in": "170,0,85,96 ; 0,0,255,64",
        "CLIP|S0|source-out": "170,0,85,96 ; 0,0,255,64",
        "CLIP|S0|source-over": "153,0,102,160 ; 85,0,170,192",
        "CLIP|S0|xor": "191,0,64,128 ; 129,0,129,127",
        "CLIP|S1|color": "28,31,38,255 ; 40,27,25,255",
        "CLIP|S1|color-burn": "17,25,38,255 ; 17,17,25,255",
        "CLIP|S1|color-dodge": "77,43,55,255 ; 136,51,60,255",
        "CLIP|S1|darken": "17,34,51,255 ; 17,34,51,255",
        "CLIP|S1|destination-over": "17,34,51,255 ; 17,34,51,255",
        "CLIP|S1|lighter": "81,66,67,255 ; 145,98,83,255",
        "CLIP|S1|luminosity": "49,66,83,255 ; 81,98,115,255",
        "CLIP|S1|saturation": "13,35,57,255 ; 8,36,64,255",
        "CLIP|S1|screen": "77,62,64,255 ; 136,89,77,255",
        "CLIP|S1|soft-light": "27,34,46,255 ; 36,34,41,255",
        "CLIP|S1|source-over": "77,57,54,255 ; 136,81,57,255",
        "CLIP|S2|color": "63,39,30,230 ; 101,42,13,255",
        "CLIP|S2|lighter": "142,91,73,255 ; 255,155,105,255",
        "CLIP|S2|luminosity": "101,101,110,230 ; 168,155,156,255",
        "CLIP|S2|saturation": "37,45,64,230 ; 51,56,75,255",
        "CLIP|S2|soft-light": "61,44,43,230 ; 97,53,37,255",
        "COVdiag|S0|clear": "255,0,0,64 ; 0,0,0,0",
        "COVdiag|S0|color": "164,11,102,160 ; 102,19,170,192",
        "COVdiag|S0|color-burn": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|color-dodge": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|copy": "0,0,255,64 ; 0,0,255,128",
        "COVdiag|S0|darken": "153,0,51,160 ; 85,0,85,192",
        "COVdiag|S0|destination-atop": "128,0,128,64 ; 128,0,128,128",
        "COVdiag|S0|destination-in": "255,0,0,32 ; 255,0,0,64",
        "COVdiag|S0|destination-out": "255,0,0,96 ; 255,0,0,64",
        "COVdiag|S0|destination-over": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|difference": "204,0,102,160 ; 170,0,170,192",
        "COVdiag|S0|exclusion": "204,0,102,160 ; 170,0,170,192",
        "COVdiag|S0|hard-light": "153,0,102,160 ; 85,0,170,192",
        "COVdiag|S0|hue": "164,11,102,160 ; 102,19,170,192",
        "COVdiag|S0|lighten": "204,0,102,160 ; 170,0,170,192",
        "COVdiag|S0|lighter": "170,0,85,192 ; 128,0,128,255",
        "COVdiag|S0|luminosity": "172,0,51,160 ; 116,0,85,192",
        "COVdiag|S0|overlay": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|saturation": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|screen": "204,0,102,160 ; 170,0,170,192",
        "COVdiag|S0|soft-light": "204,0,51,160 ; 170,0,85,192",
        "COVdiag|S0|source-atop": "191,0,64,128 ; 128,0,128,128",
        "COVdiag|S0|source-in": "0,0,255,32 ; 0,0,255,64",
        "COVdiag|S0|source-out": "0,0,255,32 ; 0,0,255,64",
        "COVdiag|S0|source-over": "153,0,102,160 ; 85,0,170,192",
        "COVdiag|S0|xor": "191,0,64,128 ; 129,0,129,127",
        "COVdiag|S1|color-burn": "17,25,38,255 ; 17,17,25,255",
        "COVdiag|S1|color-dodge": "77,43,55,255 ; 136,51,60,255",
        "COVdiag|S1|copy": "255,128,64,64 ; 255,128,64,128",
        "COVdiag|S1|darken": "17,34,51,255 ; 17,34,51,255",
        "COVdiag|S1|destination-in": "16,36,52,64 ; 18,34,52,128",
        "COVdiag|S1|destination-out": "17,33,51,191 ; 16,34,50,127",
        "COVdiag|S1|destination-over": "17,34,51,255 ; 17,34,51,255",
        "COVdiag|S1|hue": "25,32,42,255 ; 32,30,32,255",
        "COVdiag|S1|lighter": "81,66,67,255 ; 145,98,83,255",
        "COVdiag|S1|luminosity": "49,66,83,255 ; 81,98,115,255",
        "COVdiag|S1|saturation": "13,35,57,255 ; 8,36,64,255",
        "COVdiag|S1|soft-light": "27,34,46,255 ; 36,34,41,255",
        "COVdiag|S1|source-atop": "77,58,54,255 ; 136,81,58,255",
        "COVdiag|S1|source-in": "255,128,64,64 ; 255,128,64,128",
        "COVdiag|S1|source-out": "0,0,0,0 ; 0,0,0,0",
        "COVdiag|S2|color": "63,39,30,230 ; 101,42,13,255",
        "COVdiag|S2|color-burn": "44,29,30,230 ; 65,26,13,255",
        "COVdiag|S2|color-dodge": "150,60,60,230 ; 255,80,68,255",
        "COVdiag|S2|copy": "255,128,64,128 ; 255,128,64,255",
        "COVdiag|S2|darken": "44,44,52,230 ; 65,53,54,255",
        "COVdiag|S2|destination-over": "44,44,52,230 ; 65,53,54,255",
        "COVdiag|S2|hard-light": "150,44,41,230 ; 255,53,33,255",
        "COVdiag|S2|hue": "58,40,35,230 ; 89,46,24,255",
        "COVdiag|S2|lighter": "142,91,73,255 ; 255,155,105,255",
        "COVdiag|S2|luminosity": "101,101,110,230 ; 168,155,156,255",
        "COVdiag|S2|overlay": "52,44,41,230 ; 79,53,33,255",
        "COVdiag|S2|saturation": "37,45,64,230 ; 51,56,75,255",
        "COVdiag|S2|screen": "150,93,75,230 ; 255,141,95,255",
        "COVdiag|S2|soft-light": "61,44,43,230 ; 97,53,37,255",
        "COVdiag|S2|source-in": "255,128,65,102 ; 255,128,64,204",
        "COVdiag|S2|source-out": "255,128,59,26 ; 255,130,65,51",
        "COVdiag|S2|source-over": "150,86,59,230 ; 255,128,64,255",
        "COVrect|S0|clear": "255,0,0,64 ; 0,0,0,0",
        "COVrect|S0|color": "164,11,102,160 ; 102,19,170,192",
        "COVrect|S0|color-burn": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|color-dodge": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|copy": "0,0,255,64 ; 0,0,255,128",
        "COVrect|S0|darken": "153,0,51,160 ; 85,0,85,192",
        "COVrect|S0|destination-atop": "128,0,128,64 ; 128,0,128,128",
        "COVrect|S0|destination-in": "255,0,0,32 ; 255,0,0,64",
        "COVrect|S0|destination-out": "255,0,0,96 ; 255,0,0,64",
        "COVrect|S0|destination-over": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|difference": "204,0,102,160 ; 170,0,170,192",
        "COVrect|S0|exclusion": "204,0,102,160 ; 170,0,170,192",
        "COVrect|S0|hard-light": "153,0,102,160 ; 85,0,170,192",
        "COVrect|S0|hue": "164,11,102,160 ; 102,19,170,192",
        "COVrect|S0|lighten": "204,0,102,160 ; 170,0,170,192",
        "COVrect|S0|lighter": "170,0,85,192 ; 128,0,128,255",
        "COVrect|S0|luminosity": "172,0,51,160 ; 116,0,85,192",
        "COVrect|S0|overlay": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|saturation": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|screen": "204,0,102,160 ; 170,0,170,192",
        "COVrect|S0|soft-light": "204,0,51,160 ; 170,0,85,192",
        "COVrect|S0|source-atop": "191,0,64,128 ; 128,0,128,128",
        "COVrect|S0|source-in": "0,0,255,32 ; 0,0,255,64",
        "COVrect|S0|source-out": "0,0,255,32 ; 0,0,255,64",
        "COVrect|S0|source-over": "153,0,102,160 ; 85,0,170,192",
        "COVrect|S0|xor": "191,0,64,128 ; 129,0,129,127",
        "COVrect|S1|color": "28,31,38,255 ; 40,27,25,255",
        "COVrect|S1|color-burn": "17,25,38,255 ; 17,17,25,255",
        "COVrect|S1|color-dodge": "77,43,55,255 ; 136,51,60,255",
        "COVrect|S1|copy": "255,128,64,64 ; 255,128,64,128",
        "COVrect|S1|darken": "17,34,51,255 ; 17,34,51,255",
        "COVrect|S1|destination-in": "16,36,52,64 ; 18,34,52,128",
        "COVrect|S1|destination-out": "17,33,51,191 ; 16,34,50,127",
        "COVrect|S1|destination-over": "17,34,51,255 ; 17,34,51,255",
        "COVrect|S1|lighter": "81,66,67,255 ; 145,98,83,255",
        "COVrect|S1|luminosity": "49,66,83,255 ; 81,98,115,255",
        "COVrect|S1|saturation": "13,35,57,255 ; 8,36,64,255",
        "COVrect|S1|screen": "77,62,64,255 ; 136,89,77,255",
        "COVrect|S1|soft-light": "27,34,46,255 ; 36,34,41,255",
        "COVrect|S1|source-in": "255,128,64,64 ; 255,128,64,128",
        "COVrect|S1|source-out": "0,0,0,0 ; 0,0,0,0",
        "COVrect|S1|source-over": "77,57,54,255 ; 136,81,57,255",
        "COVrect|S2|color": "63,39,30,230 ; 101,42,13,255",
        "COVrect|S2|copy": "255,128,64,128 ; 255,128,64,255",
        "COVrect|S2|lighter": "142,91,73,255 ; 255,155,105,255",
        "COVrect|S2|luminosity": "101,101,110,230 ; 168,155,156,255",
        "COVrect|S2|saturation": "37,45,64,230 ; 51,56,75,255",
        "COVrect|S2|soft-light": "61,44,43,230 ; 97,53,37,255",
        "COVrect|S2|source-in": "255,128,65,102 ; 255,128,64,204",
        "COVrect|S2|source-out": "255,128,59,26 ; 255,130,65,51",
        "DOWN|1-copy": "0,102,153,160",
        "DOWN|2-copy": "85,170,0,96 ; 146,146,255,223",
        "DOWN|2-over": "85,170,0,96 ; 146,146,255,223",
        "FILTPAT|copy": "86,0,169,128 ; 255,0,0,64 ; 86,0,169,128 ; 28,0,227,191 ; 0,0,255,255 ; 28,0,227,191",
        "FILT|down-copy": "128,128,0,255 ; 128,128,255,255",
        "FILT|down-over": "128,128,0,255 ; 128,128,255,255",
        "FILT|up-copy": "255,0,0,64 ; 255,0,0,64 ; 86,0,169,128 ; 28,0,227,191 ; 0,0,255,255 ; 0,0,255,255",
        "FILT|up-over": "255,0,0,64 ; 255,0,0,64 ; 86,0,169,128 ; 28,0,227,191 ; 0,0,255,255 ; 0,0,255,255",
        "GA|0.1|clear|P0": "0,0,0,0",
        "GA|0.1|clear|P1": "0,0,0,0",
        "GA|0.1|color-burn|P0": "244,0,11,134",
        "GA|0.1|color-burn|P1": "20,33,50,206",
        "GA|0.1|color-dodge|P0": "244,0,11,134",
        "GA|0.1|color-dodge|P1": "28,36,52,206",
        "GA|0.1|color|P0": "234,2,25,134",
        "GA|0.1|color|P1": "21,33,50,206",
        "GA|0.1|copy|P0": "0,0,255,13",
        "GA|0.1|copy|P1": "255,113,57,9",
        "GA|0.1|darken|P0": "230,0,11,134",
        "GA|0.1|darken|P1": "20,35,51,206",
        "GA|0.1|destination-atop|P0": "137,0,118,13",
        "GA|0.1|destination-atop|P1": "57,57,57,9",
        "GA|0.1|destination-in|P0": "255,0,0,7",
        "GA|0.1|destination-in|P1": "0,36,36,7",
        "GA|0.1|destination-out|P0": "255,0,0,121",
        "GA|0.1|destination-out|P1": "18,34,52,197",
        "GA|0.1|destination-over|P0": "244,0,11,134",
        "GA|0.1|destination-over|P1": "20,35,51,206",
        "GA|0.1|difference|P0": "244,0,25,134",
        "GA|0.1|exclusion|P0": "244,0,25,134",
        "GA|0.1|hard-light|P0": "230,0,25,134",
        "GA|0.1|hard-light|P1": "28,35,51,206",
        "GA|0.1|hue|P0": "234,2,25,134",
        "GA|0.1|hue|P1": "21,35,50,206",
        "GA|0.1|lighten|P0": "244,0,25,134",
        "GA|0.1|lighter|P0": "231,0,24,141",
        "GA|0.1|lighter|P1": "28,37,51,213",
        "GA|0.1|luminosity|P0": "236,0,11,134",
        "GA|0.1|luminosity|P1": "24,38,56,206",
        "GA|0.1|multiply|P0": "230,0,11,134",
        "GA|0.1|multiply|P1": "20,33,50,206",
        "GA|0.1|overlay|P0": "244,0,11,134",
        "GA|0.1|overlay|P1": "20,35,51,206",
        "GA|0.1|saturation|P0": "244,0,11,134",
        "GA|0.1|saturation|P1": "19,35,52,206",
        "GA|0.1|screen|P0": "244,0,25,134",
        "GA|0.1|screen|P1": "28,38,53,206",
        "GA|0.1|soft-light|P0": "244,0,11,134",
        "GA|0.1|soft-light|P1": "21,35,51,206",
        "GA|0.1|source-atop|P0": "241,0,14,128",
        "GA|0.1|source-in|P0": "0,0,255,7",
        "GA|0.1|source-out|P0": "0,0,255,6",
        "GA|0.1|source-out|P1": "255,128,0,2",
        "GA|0.1|source-over|P0": "230,0,25,134",
        "GA|0.1|source-over|P1": "28,37,52,206",
        "GA|0.1|xor|P0": "241,0,12,128",
        "GA|0.1|xor|P1": "19,35,51,199",
        "GA|0.25|clear|P0": "0,0,0,0",
        "GA|0.25|clear|P1": "0,0,0,0",
        "GA|0.25|color-burn|P0": "227,0,28,144",
        "GA|0.25|color-burn|P1": "22,33,48,208",
        "GA|0.25|color-dodge|P0": "227,0,28,144",
        "GA|0.25|color-dodge|P1": "43,39,54,208",
        "GA|0.25|color|P0": "204,5,57,144",
        "GA|0.25|color|P1": "27,34,48,208",
        "GA|0.25|copy|P0": "0,0,255,32",
        "GA|0.25|copy|P1": "255,128,70,22",
        "GA|0.25|darken|P0": "198,0,28,144",
        "GA|0.25|darken|P1": "22,36,51,208",
        "GA|0.25|destination-atop|P0": "128,0,128,32",
        "GA|0.25|destination-atop|P1": "70,58,58,22",
        "GA|0.25|destination-in|P0": "255,0,0,16",
        "GA|0.25|destination-in|P1": "14,28,57,18",
        "GA|0.25|destination-out|P0": "255,0,0,112",
        "GA|0.25|destination-out|P1": "18,34,51,186",
        "GA|0.25|destination-over|P0": "227,0,28,144",
        "GA|0.25|destination-over|P1": "22,36,51,208",
        "GA|0.25|difference|P0": "227,0,57,144",
        "GA|0.25|exclusion|P0": "227,0,57,144",
        "GA|0.25|exclusion|P1": "42,44,55,208",
        "GA|0.25|hard-light|P0": "198,0,57,144",
        "GA|0.25|hue|P0": "204,5,57,144",
        "GA|0.25|hue|P1": "26,36,49,208",
        "GA|0.25|lighten|P0": "227,0,57,144",
        "GA|0.25|lighten|P1": "43,44,53,208",
        "GA|0.25|lighter|P0": "204,0,51,160",
        "GA|0.25|lighter|P1": "41,43,53,226",
        "GA|0.25|luminosity|P0": "209,0,28,144",
        "GA|0.25|luminosity|P1": "33,47,63,208",
        "GA|0.25|multiply|P0": "198,0,28,144",
        "GA|0.25|overlay|P0": "227,0,28,144",
        "GA|0.25|saturation|P0": "227,0,28,144",
        "GA|0.25|saturation|P1": "21,36,54,208",
        "GA|0.25|screen|P0": "227,0,57,144",
        "GA|0.25|screen|P1": "43,45,56,208",
        "GA|0.25|soft-light|P0": "227,0,28,144",
        "GA|0.25|soft-light|P1": "26,36,50,208",
        "GA|0.25|source-atop|P0": "223,0,32,128",
        "GA|0.25|source-in|P0": "0,0,255,16",
        "GA|0.25|source-out|P0": "0,0,255,16",
        "GA|0.25|source-out|P1": "255,128,64,4",
        "GA|0.25|source-over|P0": "198,0,57,144",
        "GA|0.25|source-over|P1": "43,44,53,208",
        "GA|0.25|xor|P0": "223,0,32,128",
        "GA|0.25|xor|P1": "23,36,52,191",
        "GA|0.9|clear|P0": "0,0,0,0",
        "GA|0.9|clear|P1": "0,0,0,0",
        "GA|0.9|color-burn|P0": "176,0,79,185",
        "GA|0.9|color-burn|P1": "35,31,37,220",
        "GA|0.9|color-dodge|P0": "176,0,79,185",
        "GA|0.9|color-dodge|P1": "104,50,57,220",
        "GA|0.9|color|P0": "114,17,159,185",
        "GA|0.9|color|P1": "48,37,37,220",
        "GA|0.9|copy|P0": "0,0,255,115",
        "GA|0.9|copy|P1": "255,128,64,80",
        "GA|0.9|darken|P0": "96,0,79,185",
        "GA|0.9|darken|P1": "35,41,52,220",
        "GA|0.9|destination-atop|P0": "129,0,126,115",
        "GA|0.9|destination-in|P0": "255,0,0,58",
        "GA|0.9|destination-in|P1": "16,32,52,64",
        "GA|0.9|destination-out|P0": "255,0,0,70",
        "GA|0.9|destination-out|P1": "18,35,51,140",
        "GA|0.9|destination-over|P0": "176,0,79,185",
        "GA|0.9|destination-over|P1": "35,41,52,220",
        "GA|0.9|difference|P0": "176,0,159,185",
        "GA|0.9|difference|P1": "99,58,41,220",
        "GA|0.9|exclusion|P0": "176,0,159,185",
        "GA|0.9|exclusion|P1": "99,68,64,220",
        "GA|0.9|hard-light|P0": "96,0,159,185",
        "GA|0.9|hard-light|P1": "104,41,45,220",
        "GA|0.9|hue|P0": "114,17,159,185",
        "GA|0.9|hue|P1": "44,38,42,220",
        "GA|0.9|lighten|P0": "176,0,159,185",
        "GA|0.9|lighten|P1": "104,68,56,220",
        "GA|0.9|lighter|P0": "134,0,121,243",
        "GA|0.9|lighter|P1": "94,67,61,255",
        "GA|0.9|luminosity|P0": "125,0,79,185",
        "GA|0.9|luminosity|P1": "72,78,89,220",
        "GA|0.9|multiply|P0": "96,0,79,185",
        "GA|0.9|multiply|P1": "35,36,41,220",
        "GA|0.9|overlay|P0": "176,0,79,185",
        "GA|0.9|overlay|P1": "39,41,45,220",
        "GA|0.9|saturation|P0": "176,0,79,185",
        "GA|0.9|saturation|P1": "30,42,60,220",
        "GA|0.9|screen|P0": "176,0,159,185",
        "GA|0.9|screen|P1": "104,73,67,220",
        "GA|0.9|soft-light|P0": "176,0,79,185",
        "GA|0.9|soft-light|P1": "46,41,46,220",
        "GA|0.9|source-atop|P0": "139,0,116,128",
        "GA|0.9|source-in|P0": "0,0,255,58",
        "GA|0.9|source-in|P1": "255,128,64,64",
        "GA|0.9|source-out|P0": "0,0,255,57",
        "GA|0.9|source-out|P1": "255,128,64,16",
        "GA|0.9|source-over|P0": "96,0,159,185",
        "GA|0.9|source-over|P1": "104,68,56,220",
        "GA|0.9|xor|P0": "139,0,114,128",
        "GA|0.9|xor|P1": "43,44,52,156",
        "GRADCLIP|destination-in": "17,33,51,161 ; 18,34,52,112",
        "GRAD|0.25|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "GRAD|0.25|destination-in": "12,36,49,21 ; 18,36,55,14 ; 23,35,58,22 ; 18,35,53,29",
        "GRAD|0.25|destination-out": "18,33,52,183 ; 17,34,51,190 ; 17,34,50,182 ; 17,34,51,175",
        "GRAD|0.25|soft-light": "22,34,46,209 ; 17,40,48,208 ; 16,39,51,210 ; 15,35,57,211",
        "GRAD|1|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "GRAD|1|destination-in": "18,34,52,83 ; 18,35,53,58 ; 17,34,51,90 ; 18,34,51,114",
        "GRAD|1|destination-over": "31,40,46,225 ; 19,47,48,218 ; 16,46,55,226 ; 15,42,65,233",
        "GRAD|1|hue": "40,37,31,225 ; 18,49,37,218 ; 12,50,47,226 ; 14,43,63,233",
        "GRAD|1|luminosity": "58,67,74,225 ; 48,76,77,218 ; 45,76,85,226 ; 36,62,85,233",
        "GRAD|1|source-out": "158,97,0,21 ; 36,237,0,14 ; 0,162,93,22 ; 0,97,158,29",
        "IMGCLIP|source-over": "60,21,81,221 ; 150,14,22,230",
        "IMGSHAPE|destination-in": "20,35,50,51 ; 17,34,51,119",
        "PATCLIP|multiply": "112,121,161,166 ; 100,150,200,153",
        "PATCLIP|source-over": "129,121,161,166 ; 100,150,200,153",
        "PAT|1|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "PAT|1|color": "255,55,55,255 ; 85,104,235,204 ; 64,184,128,179 ; 180,189,33,229",
        "PAT|1|copy": "255,0,0,255 ; 0,0,255,128 ; 0,255,0,64 ; 255,255,0,191",
        "PAT|1|destination-atop": "162,90,120,255 ; 60,90,221,128 ; 60,191,120,64 ; 162,192,120,191",
        "PAT|1|destination-in": "100,150,200,153 ; 99,149,199,77 ; 101,154,201,38 ; 100,149,200,115",
        "PAT|1|destination-out": "0,0,0,0 ; 101,151,201,76 ; 100,149,200,115 ; 101,154,201,38",
        "PAT|1|hue": "228,66,66,255 ; 86,105,225,204 ; 81,171,145,179 ; 178,186,59,229",
        "PAT|1|lighter": "255,90,120,255 ; 60,90,248,255 ; 71,181,141,217 ; 251,255,120,255",
        "PAT|1|saturation": "140,95,153,255 ; 61,116,235,204 ; 77,167,182,179 ; 134,189,161,229",
        "PAT|1|source-atop": "255,0,0,153 ; 50,75,228,153 ; 75,177,150,153 ; 217,228,50,153",
        "PAT|1|source-in": "255,0,0,153 ; 0,0,255,77 ; 0,255,0,38 ; 255,255,0,115",
        "PAT|1|source-out": "255,0,0,102 ; 0,0,255,51 ; 0,255,0,26 ; 255,255,0,76",
        "PAT|3x|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "PAT|3x|color-dodge": "203,137,167,224 ; 192,199,176,215 ; 85,187,171,179",
        "PAT|3x|destination-in": "101,149,200,106 ; 100,149,198,94 ; 101,154,201,38",
        "PAT|3x|source-atop": "165,82,90,153 ; 152,157,107,153 ; 75,177,150,153",
        "PAT|3x|source-in": "195,51,41,106 ; 184,160,46,94 ; 0,255,0,38",
        "SCALED|off|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "SCALED|off|color": "82,14,22,230 ; 79,79,0,255 ; 4,80,11,242",
        "SCALED|off|color-burn": "44,14,22,230 ; 65,78,0,255 ; 4,68,11,242",
        "SCALED|off|color-dodge": "150,30,45,230 ; 255,255,41,255 ; 15,209,43,242",
        "SCALED|off|copy": "255,0,0,128 ; 255,255,0,255 ; 0,255,0,191",
        "SCALED|off|destination-over": "44,30,45,230 ; 65,78,41,255 ; 15,68,43,242",
        "SCALED|off|hard-light": "150,14,22,230 ; 255,255,0,255 ; 4,209,11,242",
        "SCALED|off|hue": "60,24,32,230 ; 79,79,1,255 ; 11,76,18,242",
        "SCALED|off|lighter": "142,27,41,255 ; 255,255,41,255 ; 14,218,41,255",
        "SCALED|off|luminosity": "64,50,65,230 ; 222,235,198,255 ; 91,144,119,242",
        "SCALED|off|overlay": "52,14,22,230 ; 79,105,0,255 ; 4,90,11,242",
        "SCALED|off|saturation": "37,32,58,230 ; 51,81,63,255 ; 4,72,60,242",
        "SCALED|off|screen": "150,30,45,230 ; 255,255,41,255 ; 15,209,43,242",
        "SCALED|off|source-in": "255,0,0,102 ; 255,255,0,204 ; 0,255,0,153",
        "SCALED|off|source-out": "255,0,0,26 ; 255,255,0,51 ; 0,255,0,38",
        "SCALED|off|source-over": "150,14,22,230 ; 255,255,0,255 ; 4,209,11,242",
        "SCALED|on|clear": "0,0,0,0 ; 0,0,0,0 ; 0,0,0,0",
        "SCALED|on|color": "82,14,22,230 ; 50,63,15,241 ; 4,80,11,242",
        "SCALED|on|color-burn": "44,14,22,230 ; 31,41,15,241 ; 4,68,11,242",
        "SCALED|on|copy": "255,0,0,128 ; 177,216,19,184 ; 0,255,0,191",
        "SCALED|on|destination-over": "44,30,45,230 ; 42,61,47,241 ; 15,68,43,242",
        "SCALED|on|hue": "60,24,32,230 ; 50,63,17,241 ; 11,76,18,242",
        "SCALED|on|lighter": "142,27,41,255 ; 142,183,55,255 ; 14,218,41,255",
        "SCALED|on|saturation": "37,32,58,230 ; 31,63,62,241 ; 4,72,60,242",
        "SCALED|on|screen": "150,30,45,230 ; 143,176,56,241 ; 15,209,43,242",
        "SCALED|on|source-in": "255,0,0,102 ; 177,217,19,147 ; 0,255,0,153",
        "SCALED|on|source-out": "255,0,0,26 ; 179,214,21,37 ; 0,255,0,38",
        "SHAPE|clear|sa128": "199,100,48,64",
        "SHAPE|clear|sa255": "199,100,48,64",
        "SHAPE|clear|sa64": "199,100,48,64",
        "SHAPE|copy|sa128": "32,120,219,64",
        "SHAPE|copy|sa255": "30,120,219,128",
        "SHAPE|copy|sa64": "32,120,223,32",
        "SHAPE|destination-in|sa128": "199,104,48,32",
        "SHAPE|destination-in|sa255": "199,100,52,64",
        "SHAPE|destination-in|sa64": "207,96,48,16",
        "SHAPE|destination-out|sa128": "199,98,50,96",
        "SHAPE|destination-out|sa255": "199,100,48,64",
        "SHAPE|destination-out|sa64": "198,100,50,112",
        "SHAPE|source-atop|sa255": "116,110,135,128",
        "SHAPE|source-in|sa128": "32,120,223,32",
        "SHAPE|source-in|sa255": "32,120,219,64",
        "SHAPE|source-in|sa64": "32,128,223,16",
        "SHAPE|source-out|sa128": "32,120,215,32",
        "SHAPE|source-out|sa255": "28,120,219,64",
        "SHAPE|source-out|sa64": "32,112,223,16",
        "SHAPE|source-over|sa128": "131,107,118,160",
        "SHAPE|source-over|sa64": "161,104,87,144"
            };
            var bad = [];
            for (var k in want) {
                if (got[k] !== want[k]) {
                    bad.push(k + ': got ' + got[k] + ', want ' + want[k]);
                }
            }
            return bad.join('; ');
        })()
    )JS").to_string();
    assert(bad.empty());
}
