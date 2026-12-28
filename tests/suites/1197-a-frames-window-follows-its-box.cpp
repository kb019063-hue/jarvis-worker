// Phase 1197, finding 1197: a frame's window follows its layout box rather than
// staying fixed at the 300 by 150 snapshot from element creation. CSS sizing,
// percentage dimensions, box-sizing, min/max clamping, flex/grid containers,
// unrendered frames (`display: none`, `display: contents`, detached), nested
// frames, and dynamic resizes all update the frame's viewport on demand and
// re-evaluate its media queries (`matchMedia`, `@media`, `<style media>`,
// `@import`, shadow `:host`, constructed sheets). `device-width`,
// `device-height`, and `device-aspect-ratio` read the root screen viewport
// rather than the frame's own box, and `Window.matchMedia` returns `null` when
// detached with any kept `MediaQueryList.matches` returning `false`.
//
// All expectations are measured against Chromium 158.0.0 (`tools/watch/chrome.sh`)
// at 800x600.
TEST(a_frames_window_follows_its_box) {
    using namespace litebird;

    // ----------------------------------------------------------------
    // 1. Task 152's six frame cases and HTML/CSS sizing edge cases on
    //    an 800x600 page, matching Chromium 158.
    // ----------------------------------------------------------------
    {
        TestPage page(TestPage::Built(
            [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
        page.load(R"html(<!doctype html><html><body style="margin:8px">
<iframe id="bare"></iframe>
<iframe id="attr_px" width="500" height="400"></iframe>
<iframe id="attr_pct" width="50%"></iframe>
<iframe id="attr_bad" width="-10" height="abc"></iframe>
<iframe id="attr_zero" width="0" height="0"></iframe>
<iframe id="css_px" style="width:250px;height:700px"></iframe>
<iframe id="disp_none" style="display:none"></iframe>
<iframe id="disp_contents" style="display:contents;width:250px;height:120px"></iframe>
<iframe id="border_box" style="box-sizing:border-box;width:200px;height:100px;border:10px solid;padding:5px"></iframe>
<iframe id="border_box_auto" style="box-sizing:border-box;border:10px solid;padding:5px"></iframe>
<iframe id="minmax" style="width:250px;min-width:100px;max-width:220px;height:60px;min-height:90px"></iframe>
<div style="width:400px;height:300px"><iframe id="css_pct" style="width:50%;height:50%"></iframe></div>
<div style="display:flex;width:400px;height:200px"><iframe id="flex_item" style="flex:1;height:100%"></iframe></div>
<div style="display:flex;width:400px"><iframe id="flex_auto_h" style="flex:1;height:50%"></iframe></div>
<div style="display:grid;grid-template-columns:150px;grid-template-rows:120px"><iframe id="grid_item" style="width:100%;height:100%"></iframe></div>
</body></html>)html");

        auto size_of = [&](const char* id) {
            return page.js.eval(
                std::string("(function(){var f=document.getElementById('") + id +
                "'),w=f.contentWindow,d=f.contentDocument.documentElement;"
                "return w.innerWidth+'x'+w.innerHeight+','+d.clientWidth+'x'+d.clientHeight;})()")
                .to_string();
        };

        assert(size_of("bare") == "300x150,300x150");
        assert(size_of("attr_px") == "500x400,500x400");
        assert(size_of("attr_pct") == "392x150,392x150");
        assert(size_of("attr_bad") == "300x150,300x150");
        assert(size_of("attr_zero") == "0x0,0x0");
        assert(size_of("css_px") == "250x700,250x700");
        assert(size_of("disp_none") == "0x0,0x0");
        assert(size_of("disp_contents") == "0x0,0x0");
        assert(size_of("border_box") == "170x70,170x70");
        assert(size_of("border_box_auto") == "300x150,300x150");
        assert(size_of("minmax") == "220x90,220x90");
        assert(size_of("css_pct") == "200x150,200x150");
        assert(size_of("flex_item") == "400x200,400x200");
        assert(size_of("flex_auto_h") == "400x150,400x150");
        assert(size_of("grid_item") == "150x120,150x120");

        // `width: 100%` on a block-level iframe with 0 body margin gives 800x150.
        page.js.eval("document.body.style.margin='0';");
        page.js.eval("var f=document.getElementById('bare');f.style.display='block';f.style.width='100%';f.style.border='none';");
        assert(size_of("bare") == "800x150,800x150");

        // Task 152 row 6: made as 300x150, then resized to 640x480.
        page.js.eval("var f=document.getElementById('bare');f.style.width='640px';f.style.height='480px';");
        assert(size_of("bare") == "640x480,640x480");
    }

    // ----------------------------------------------------------------
    // 2. Frame media queries, `device-*`, `<style media>`, `@media`,
    //    `@import`, shadow `:host`, constructed sheets, and live resize.
    // ----------------------------------------------------------------
    {
        TestPage page(TestPage::Built(
            [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
        page.load(R"html(<!doctype html><html><body style="margin:0">
<div id="wrap" style="width:200px"><iframe id="f" style="width:50%;height:120px"></iframe></div>
<iframe id="f300"></iframe>
</body></html>)html");

        // Check `device-*` in a 300x150 frame asks the 800x600 screen, not the frame.
        assert(page.js.eval(R"js((function(){
            var f = document.getElementById('f300'), w = f.contentWindow, d = f.contentDocument;
            d.head.innerHTML =
                '<style>' +
                '  #a{width:1px}#b{width:1px}' +
                '  @media (width:300px){#a{width:11px}}' +
                '  @media (width:800px){#a{width:22px}}' +
                '  @media (device-width:800px) and (device-height:600px) and (device-aspect-ratio:4/3){#b{width:33px}}' +
                '</style>' +
                '<style id="sm300" media="(width:300px)">#c{width:44px}</style>' +
                '<style id="sm800" media="(width:800px)">#d{width:55px}</style>';
            d.body.innerHTML = '<div id="a"></div><div id="b"></div><div id="c"></div><div id="d"></div><div id="h"></div>';
            var sr = d.getElementById('h').attachShadow({mode:'open'});
            sr.innerHTML = '<style>@media (width:300px){:host{width:66px}}</style>';
            var sheet = new w.CSSStyleSheet();
            sheet.replaceSync('#e{width:77px}');
            sheet.media.mediaText = '(width:300px)';
            d.adoptedStyleSheets = [sheet];
            var e = d.createElement('div'); e.id = 'e'; d.body.appendChild(e);

            return [
                w.matchMedia('(width:300px)').matches,
                w.matchMedia('(width:800px)').matches,
                w.matchMedia('(device-width:800px)').matches,
                w.matchMedia('(device-height:600px)').matches,
                w.matchMedia('(device-aspect-ratio:4/3)').matches,
                w.matchMedia('(device-width:300px)').matches,
                w.getComputedStyle(d.getElementById('a')).width,
                w.getComputedStyle(d.getElementById('b')).width,
                w.getComputedStyle(d.getElementById('c')).width,
                w.getComputedStyle(d.getElementById('d')).width,
                w.getComputedStyle(d.getElementById('h')).width,
                w.getComputedStyle(d.getElementById('e')).width,
                d.getElementById('sm300').sheet.media.mediaText,
                d.styleSheets[1].media.mediaText
            ].join('|');
        })())js").to_string() ==
            "true|false|true|true|true|false|11px|33px|44px|284px|66px|77px|(width: 300px)|(width: 300px)");

        // Resize the 300x150 frame to 640x480 and verify live MQL + `@media` + `<style media>`.
        assert(page.js.eval(R"js((function(){
            var f = document.getElementById('f300'), w = f.contentWindow, d = f.contentDocument;
            var m640 = w.matchMedia('(width:640px)');
            var before = m640.matches;
            d.head.innerHTML += '<style>@media (width:640px){#a{width:88px}}</style>';
            f.style.width = '640px';
            f.style.height = '480px';
            var after = m640.matches;
            var wA = w.getComputedStyle(d.getElementById('a')).width;
            var wC = w.getComputedStyle(d.getElementById('c')).width;
            var wH = w.getComputedStyle(d.getElementById('h')).width;
            var wE = w.getComputedStyle(d.getElementById('e')).width;
            return [before, after, w.innerWidth, w.innerHeight, wA, wC, wH, wE].join('|');
        })())js").to_string() == "false|true|640|480|88px|624px|624px|624px");

        // Dynamic parent wrapper resize propagates through percentage iframe width,
        // and a held CSSStyleDeclaration reflects the resized frame.
        assert(page.js.eval(R"js((function(){
            var f = document.getElementById('f'), w = f.contentWindow, d = f.contentDocument;
            d.head.innerHTML = '<style>#x{width:1px}@media (min-width:150px){#x{width:50px}}</style>';
            d.body.innerHTML = '<div id="x"></div>';
            var liveCs = w.getComputedStyle(d.getElementById('x'));
            var w1 = liveCs.width;
            document.getElementById('wrap').style.width = '400px';
            var w2 = liveCs.width;
            return w1 + '->' + w2 + ',' + w.innerWidth;
        })())js").to_string() == "1px->50px,200");
    }

    // ----------------------------------------------------------------
    // 3. Nested frames, `0x0` orientation/aspect-ratio, square orientation,
    //    `display: none` ancestor, and detached frame `matchMedia`.
    // ----------------------------------------------------------------
    {
        TestPage page(TestPage::Built(
            [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
        page.load(R"html(<!doctype html><html><body>
<iframe id="zero_parent" style="width:0;height:0;border:none"></iframe>
<iframe id="square" style="width:100px;height:100px;border:none"></iframe>
<iframe id="tall0" style="width:0;height:100px;border:none"></iframe>
<iframe id="wide0" style="width:100px;height:0;border:none"></iframe>
<iframe id="det" style="width:200px;height:100px;border:none"></iframe>
</body></html>)html");

        // Nested 100x80 child inside a 0x0 rendered parent keeps its own 100x80 box,
        // and hiding the parent collapses both to 0x0.
        assert(page.js.eval(R"js((function(){
            var zp = document.getElementById('zero_parent');
            var sub = zp.contentDocument.createElement('iframe');
            sub.style.cssText = 'width:100px;height:80px;border:none';
            zp.contentDocument.body.appendChild(sub);
            var zw = zp.contentWindow, sw = sub.contentWindow;
            var r0 = [
                zw.innerWidth, zw.innerHeight, sw.innerWidth, sw.innerHeight,
                zw.matchMedia('(width)').matches, zw.matchMedia('(height)').matches,
                zw.matchMedia('(aspect-ratio)').matches, zw.matchMedia('(device-width:800px)').matches,
                zw.matchMedia('(orientation:portrait)').matches, zw.matchMedia('(orientation:landscape)').matches,
                sw.matchMedia('(orientation:landscape)').matches, sw.matchMedia('(orientation:portrait)').matches
            ].join(',');
            zp.style.display = 'none';
            var r1 = [zw.innerWidth, zw.innerHeight, sw.innerWidth, sw.innerHeight].join(',');
            zp.style.display = 'block';
            var r2 = [zw.innerWidth, zw.innerHeight, sw.innerWidth, sw.innerHeight].join(',');
            return r0 + '|' + r1 + '|' + r2;
        })())js").to_string() ==
            "0,0,100,80,false,false,true,true,true,false,true,false|0,0,0,0|0,0,100,80");

        // Orientation on square, and aspect-ratio with zero components.
        assert(page.js.eval(R"js((function(){
            var sq = document.getElementById('square').contentWindow;
            var t0 = document.getElementById('tall0').contentWindow;
            var w0 = document.getElementById('wide0').contentWindow;
            return [
                sq.matchMedia('(orientation:portrait)').matches,
                sq.matchMedia('(orientation:landscape)').matches,
                t0.matchMedia('(aspect-ratio:0/1)').matches,
                w0.matchMedia('(aspect-ratio:1/0)').matches,
                w0.matchMedia('(aspect-ratio = 1/0)').matches,
                w0.matchMedia('(min-aspect-ratio:1/2)').matches
            ].join(',');
        })())js").to_string() == "true,false,true,true,true,true");

        // Dynamic navigation (`srcdoc`) on an already laid-out frame preserves its CSS box.
        page.js.eval(R"js(
            var f = document.getElementById('det');
            f.srcdoc = '<!doctype html><style>@media (width:200px){#x{width:42px}}</style><div id="x"></div>';
        )js");
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        assert(page.js.eval(R"js((function(){
            var f = document.getElementById('det'), w = f.contentWindow, d = f.contentDocument;
            return [w.innerWidth, w.innerHeight, w.getComputedStyle(d.getElementById('x')).width].join(',');
        })())js").to_string() == "200,100,42px");

        // Detached frame: `matchMedia(...) === null`, kept MQL returns `false` even for `(color)`.
        assert(page.js.eval(R"js((function(){
            var f = document.getElementById('det'), w = f.contentWindow;
            var mColor = w.matchMedia('(color)');
            var mMax = w.matchMedia('(max-width:100px)');
            var mMin = w.matchMedia('(min-width:1px)');
            f.remove();
            return [
                w.innerWidth, w.innerHeight,
                w.matchMedia('(color)') === null,
                mColor.matches, mMax.matches, mMin.matches
            ].join(',');
        })())js").to_string() == "0,0,true,false,false,false");
    }

    // ----------------------------------------------------------------
    // 4. Media query grammar & evaluation fixes matched to Chromium 158:
    //    nested `not`/`or`, unknown propagation, MQ5 boolean contexts,
    //    and `@media` `hover: none` vs `matchMedia`.
    // ----------------------------------------------------------------
    {
        TestPage page(TestPage::Built(
            [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
        page.load(R"html(<!doctype html><html><head><style>
#n1,#n2,#n3,#n4,#n5,#n6,#n7,#n8,#n9{width:1px}
@media not ((color) and (hover)) { #n1{width:9px} }
@media (not (unknown-feat)) { #n2{width:9px} }
@media not (color) and (hover) { #n3{width:9px} }
@media (color) and ((hover) or (monochrome)) { #n4{width:9px} }
@media (color-gamut) and (display-mode) and (update) { #n5{width:9px} }
@media not (only screen) { #n6{width:9px} }
@media (width: calc(50vw + 400px)) { #n7{width:9px} }
@media (hover: none) and (pointer: none) { #n8{width:9px} }
@media (unknown-feat: foo) { #n9{width:9px} }
</style></head><body>
<div id="n1"></div><div id="n2"></div><div id="n3"></div><div id="n4"></div>
<div id="n5"></div><div id="n6"></div><div id="n7"></div><div id="n8"></div><div id="n9"></div>
</body></html>)html");

        assert(page.js.eval(R"js((function(){
            var ids = ['n1','n2','n3','n4','n5','n6','n7','n8','n9'];
            return ids.map(function(id){
                return getComputedStyle(document.getElementById(id)).width;
            }).join(',') + '|' + [
                matchMedia('not ((color) and (monochrome))').matches,
                matchMedia('(not (unknown-feat))').matches,
                matchMedia('not (color) and (hover)').matches,
                matchMedia('(color-gamut)').matches,
                matchMedia('(display-mode)').matches,
                matchMedia('(update)').matches,
                matchMedia('not (only screen)').matches
            ].join(',');
        })())js").to_string() ==
            "9px,1px,1px,1px,9px,1px,9px,9px,1px|true,false,false,true,true,true,false");
    }

    // ----------------------------------------------------------------
    // 5. Out-of-flow, flex, fit-content, and grid sizing for deferred
    //    <iframe> boxes matched to Chromium 158 (p1197_abs_flex + extras).
    // ----------------------------------------------------------------
    {
        TestPage page(TestPage::Built(
            [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
        page.load(R"html(<!doctype html><head><style>
            body { margin: 0; padding: 0; }
            iframe { border: 0; padding: 0; margin: 0; }
            #cb1 { position: relative; width: 300px; height: 120px; }
            #f_abs_insets { position: absolute; left: 20px; right: 30px; top: 10px; bottom: 25px; }
            #cb2 { position: relative; width: 500px; height: 300px; }
            #f_abs_center { position: absolute; left: 0; right: 0; top: 0; bottom: 0; margin: auto; }
            #flex_row { display: flex; width: 400px; }
            #f_flex1 { flex: 1; height: 80px; }
            #f_flex_w { width: 120px; }
            #flex_min0 { display: flex; width: 500px; }
            #f_min0 { min-width: 0; }
            #flex_bb { display: flex; width: 200px; }
            #f_bb { flex: 1; box-sizing: border-box; width: 120px; padding: 10px; }
            #flex_bb_shrink { display: flex; width: 150px; }
            #f_bb_shrink { flex: 1; box-sizing: border-box; width: 120px; padding: 10px; }
            #fit_wrap { width: fit-content; }
            #f_fit { height: 200px; }
            #grid_stretch { display: grid; grid-template-rows: 200px; }
            #f_grid_stretch { width: 100px; align-self: stretch; }
        </style></head><body>
            <div id="cb1"><iframe id="f_abs_insets"></iframe></div>
            <div id="cb2"><iframe id="f_abs_center"></iframe></div>
            <div id="flex_row"><iframe id="f_flex1"></iframe><iframe id="f_flex_w"></iframe></div>
            <div id="flex_min0"><iframe id="f_min0"></iframe></div>
            <div id="flex_bb"><iframe id="f_bb"></iframe></div>
            <div id="flex_bb_shrink"><iframe id="f_bb_shrink"></iframe><div style="width:100px;flex-shrink:0"></div></div>
            <div id="fit_wrap"><iframe id="f_fit"></iframe></div>
            <div id="grid_stretch"><iframe id="f_grid_stretch"></iframe></div>
            <iframe id="f_fixed" style="position:fixed;left:0;right:0;top:0;bottom:0;margin:auto"></iframe>
        </body></html>)html");

        assert(page.js.eval(R"js((function(){
            function row(id) {
                var el = document.getElementById(id);
                var cb = el.parentElement.getBoundingClientRect();
                var r = el.getBoundingClientRect();
                var w = el.contentWindow;
                return id + '=>' + Math.round(r.left - cb.left) + ',' + Math.round(r.top - cb.top) +
                       ' ' + Math.round(r.width) + 'x' + Math.round(r.height) +
                       ' ' + w.innerWidth + 'x' + w.innerHeight;
            }
            var rf = document.getElementById('f_fixed').getBoundingClientRect();
            var wf = document.getElementById('f_fixed').contentWindow;
            var fitRect = document.getElementById('fit_wrap').getBoundingClientRect();
            return [
                row('f_abs_insets'),
                row('f_abs_center'),
                row('f_flex1'),
                row('f_flex_w'),
                row('f_min0'),
                row('f_bb'),
                row('f_bb_shrink'),
                row('f_grid_stretch'),
                'fit=>' + Math.round(fitRect.width) + 'x' + Math.round(fitRect.height),
                'fixed=>' + Math.round(rf.left) + ',' + Math.round(rf.top) + ' ' +
                    Math.round(rf.width) + 'x' + Math.round(rf.height) + ' ' +
                    wf.innerWidth + 'x' + wf.innerHeight
            ].join('|');
        })())js").to_string() ==
            "f_abs_insets=>20,10 300x150 300x150|"
            "f_abs_center=>100,75 300x150 300x150|"
            "f_flex1=>0,0 300x80 300x80|"
            "f_flex_w=>300,0 120x150 120x150|"
            "f_min0=>0,0 300x150 300x150|"
            "f_bb=>0,0 200x170 180x150|"
            "f_bb_shrink=>0,0 120x170 100x150|"
            "f_grid_stretch=>0,0 100x200 100x200|"
            // Task 1386: an iframe on a baseline takes the strut's descent under it, as
            // Chromium 158 does (fit=>300x204, tests/suites/1386-*.cpp). It was 200.
            "fit=>300x204|"
            "fixed=>250,225 300x150 300x150");
    }
}
