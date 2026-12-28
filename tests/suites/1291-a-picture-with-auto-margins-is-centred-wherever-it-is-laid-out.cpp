// Phase 1291, finding 1291: the auto margins of a flex item are split over
// the line's free space and in its cross axis (Box Alignment 3 §3.1, where
// `align-self` and stretch are ignored beside them), so a picture with
// `margin: 0 auto` is centred wherever it is laid out -- as a flex item,
// absolutely positioned, or in a block -- and an auto margin reads back as
// the used length, not the keyword (a block `div`'s, and vertically). A
// plain inline `span`'s keeps the keyword: Chromium 158 reads `auto` for a
// non-replaced inline box and `0px` for a picture or an atomic inline. The
// controls of row 92 (Phase 1227) stay. Not asserted here: a picture whose
// cross size the line stretches with no auto margin beside it takes its
// other size from the ratio before any margin is split (a sizing question of
// its own).
TEST(a_picture_with_auto_margins_is_centred_wherever_it_is_laid_out) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    const std::string pic =
        "src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\"";
    js.load_page("<!doctype html><html><head><meta charset=\"utf-8\"><style>body{margin:0;font-size:0;line-height:0}</style></head><body>"
                 "<div id=w1 style=\"width:200px;display:flex\"><img id=f1 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-left:auto;margin-right:auto\"></div>"
                 "<div id=w2 style=\"width:200px;display:flex\"><img id=f2 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-left:auto\"></div>"
                 "<div id=w3 style=\"width:200px;display:flex\"><img id=f3 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-right:auto\"></div>"
                 "<div id=w4 style=\"width:200px;display:flex\"><img id=f4 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"width:80px;margin-left:auto\"></div>"
                 "<div id=w5 style=\"width:200px;display:flex\"><img id=f5 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"width:80px;margin:0 auto\"></div>"
                 "<div id=w6 style=\"width:200px;display:flex\"><i id=sib style=\"width:50px;height:20px;display:block\"></i><img id=f6 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-left:auto\"></div>"
                 "<div id=w7 style=\"width:200px;height:100px;display:flex;flex-direction:column\"><img id=f7 src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"height:20px;flex:none;margin-top:auto;margin-bottom:auto\"></div>"
                 "<div id=w8 style=\"position:relative;width:200px;height:60px\"><img id=ab src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"position:absolute;left:0;right:0;margin-left:auto;margin-right:auto\"></div>"
                 "<div id=w9 style=\"position:relative;width:200px;height:60px\"><img id=al src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"position:absolute;left:0;right:0;margin-left:auto\"></div>"
                 "<div id=wa style=\"width:200px\"><div id=dv style=\"width:40px;height:10px;margin-left:auto;margin-right:auto\">x</div></div>"
                 "<div id=wb style=\"width:200px\"><div id=dl style=\"width:40px;height:10px;margin-left:auto\">x</div></div>"
                 "<div id=wc style=\"width:200px\"><img id=ig src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-left:auto;margin-right:auto\"></div>"
                 "<div id=wf style=\"width:300px;height:200px;display:flex;flex-direction:column\"><img id=fcim src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin:0 auto\"></div>"
                 "<div id=wg style=\"width:300px;height:80px;display:flex\"><img id=frim src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin:auto\"></div>"
                 "<div id=wh style=\"position:relative;width:200px;height:100px\"><img id=avim src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"position:absolute;top:0;bottom:0;margin-top:auto;margin-bottom:auto\"></div>"
                 "<div id=wi style=\"width:200px\"><div id=db style=\"width:40px;height:10px;margin-top:auto\">b</div></div>"
                 "<div id=wj style=\"width:200px\"><span id=sp style=\"margin:0 auto\">hi</span></div>"
                 "<div id=wk style=\"width:200px\"><img id=imv src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-top:auto\"></div>"
                 "<div id=wl style=\"width:200px\"><span id=sv style=\"margin-top:auto;margin-bottom:auto\">v</span></div>"
                 "<div id=we style=\"width:200px\"><img id=bg src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"display:block;margin-left:auto;margin-right:auto\"></div>"
                 "<div id=wd style=\"width:200px\"><img id=fl src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"float:left;margin-left:auto;margin-right:auto\"></div>"
                 "</body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function at(id, wrap) {
            var b = document.getElementById(id).getBoundingClientRect();
            var w = document.getElementById(wrap).getBoundingClientRect();
            return Math.round((b.left - w.left) * 100) / 100;
        }
        function yat(id, wrap) {
            var b = document.getElementById(id).getBoundingClientRect();
            var w = document.getElementById(wrap).getBoundingClientRect();
            return Math.round((b.top - w.top) * 100) / 100;
        }
        function m(id) {
            var s = getComputedStyle(document.getElementById(id));
            return s.marginLeft + ' ' + s.marginRight;
        }
        function mv(id) {
            var s = getComputedStyle(document.getElementById(id));
            return s.marginTop + ' ' + s.marginBottom;
        }
        // Chromium 158 values (the probes of Phase 1291).
        // A flex item's auto margins split the line's free space (CSS Flexbox
        // §9.5).
        eq('flex-both x', at('f1', 'w1'), 80);
        eq('flex-both margins', m('f1'), '80px 80px');
        eq('flex-left x', at('f2', 'w2'), 160);
        eq('flex-left margins', m('f2'), '160px 0px');
        eq('flex-right x', at('f3', 'w3'), 0);
        eq('flex-right margins', m('f3'), '0px 160px');
        eq('flex-80-left x', at('f4', 'w4'), 120);
        eq('flex-80-left margins', m('f4'), '120px 0px');
        eq('flex-80-both x', at('f5', 'w5'), 60);
        eq('flex-80-both margins', m('f5'), '60px 60px');
        eq('flex-second x', at('f6', 'w6'), 160);
        eq('flex-second margins', m('f6'), '110px 0px');
        // The column axis splits its free space the same way: the picture is
        // centred vertically (and its vertical margins read the split).
        eq('flex-col y', yat('f7', 'w7'), 40);
        eq('flex-col margins', mv('f7'), '40px 40px');
        // The cross axis: auto margins take the free space and `align-self` --
        // stretch included -- is ignored beside them (Box Alignment 3 §3.1).
        eq('col-cross x', at('fcim', 'wf'), 130);
        eq('col-cross width', document.getElementById('fcim').getBoundingClientRect().width, 40);
        eq('col-cross margins', m('fcim'), '130px 130px');
        eq('row-cross x', at('frim', 'wg'), 130);
        eq('row-cross y', yat('frim', 'wg'), 30);
        eq('row-cross height', document.getElementById('frim').getBoundingClientRect().height, 20);
        eq('row-cross margins', m('frim') + ' ' + mv('frim'), '130px 130px 30px 30px');
        // An absolutely positioned picture's auto margins split the space its
        // insets leave (CSS 2.1 §10.3.7 and §10.6.4).
        eq('abs-both x', at('ab', 'w8'), 80);
        eq('abs-both margins', m('ab'), '80px 80px');
        eq('abs-left x', at('al', 'w9'), 160);
        eq('abs-left margins', m('al'), '160px 0px');
        eq('abs-vert y', yat('avim', 'wh'), 40);
        eq('abs-vert margins', mv('avim'), '40px 40px');
        // A block box's auto margins split its container's free space, and a
        // block `div` reads the split back -- not just a picture. A vertical
        // one resolves to 0 in block layout (CSS 2.1 §10.6) and reads `0px`.
        eq('div-both x', at('dv', 'wa'), 80);
        eq('div-both margins', m('dv'), '80px 80px');
        eq('div-left x', at('dl', 'wb'), 160);
        eq('div-left margins', m('dl'), '160px 0px');
        eq('div-vert margin', mv('db'), '0px 0px');
        // The controls of row 92 (Phase 1227) still hold, and a plain inline
        // box keeps the keyword where a picture reads `0px` (Virel's trial).
        eq('inline margins', m('ig'), '0px 0px');
        eq('inline vertical', mv('imv'), '0px 0px');
        eq('float margins', m('fl'), '0px 0px');
        eq('span margins', m('sp'), 'auto auto');
        eq('span vertical', mv('sv'), 'auto auto');
        eq('block-picture x', at('bg', 'we'), 80);
        eq('block-picture margins', m('bg'), '80px 80px');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    if (!failures.empty()) std::abort();
}
