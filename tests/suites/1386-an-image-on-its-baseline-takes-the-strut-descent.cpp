// Phase 1386, finding 1386: a plain inline picture on its line's baseline takes its
// height into the line's ascent and keeps the strut's descent under it, so a
// 20px picture in a 16px/20px line makes a 25px line, as Chromium 158 does. The
// margins of the picture and its vertical alignment keep their answers. Chromium
// 158 gives these lines (docs/probe-1386/chrome.out). Open, and not asserted here:
// the baseline of a 20px/24px line (the engine's text baseline is 18, Chromium's
// 19) and `vertical-align: middle` and `text-bottom`.
TEST(an_image_on_its_baseline_takes_the_strut_descent) {
    using namespace litebird;
    TestPage page(TestPage::Built(
        [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>body{margin:0} div{width:300px}</style></head><body>
<div id="da" style="font:16px/20px monospace"><img id="ia" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;margin-bottom:20px"></div><div id="aa"></div>
<div id="db" style="font:16px/20px monospace"><img id="ib" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;margin-top:20px"></div><div id="ab"></div>
<div id="dc" style="font:16px/20px monospace"><img id="ic" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;margin:10px 0"></div><div id="ac"></div>
<div id="dd" style="font:16px/20px monospace"><img id="id" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px"></div><div id="ad"></div>
<div id="de" style="font:16px/20px monospace"><img id="ie" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;margin-top:-6px"></div><div id="ae"></div>
<div id="df" style="font:16px/20px monospace"><img id="if" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;vertical-align:bottom"></div><div id="af"></div>
<div id="dg" style="font:16px/20px monospace"><img id="ig" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px;vertical-align:top"></div><div id="ag"></div>
<div id="dh" style="font:16px/20px monospace"><img id="ih" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:40px"></div><div id="ah"></div>
<div id="di" style="font:16px/20px monospace"><img id="ii" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:10px"></div><div id="ai"></div>
<div id="dj" style="font:10px/12px monospace"><img id="ij" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:10px"></div><div id="aj"></div>
<div id="dk" style="font:10px/12px monospace"><img id="ik" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:5px"></div><div id="ak"></div>
<div id="dm1" style="font:16px/20px monospace">text <img id="im1" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px"> more text</div><div id="am1"></div>
<div id="dm2" style="font:16px/20px monospace"><img id="im2" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="height:8px;width:30px"> x</div><div id="am2"></div>
<div id="dm3" style="font:16px/20px monospace">a<img id="im3" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="height:30px;width:15px">b<br>c</div><div id="am3"></div>
<div id="dm4" style="font:16px/20px monospace"><img id="im4" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:12px;margin-top:-3px"> tail</div><div id="am4"></div>
<div id="dm5" style="font:10px/12px monospace">text <img id="im5" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="width:20px;height:20px"> more text</div><div id="am5"></div>
<div id="dm6" style="font:10px/12px monospace"><img id="im6" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC" style="height:8px;width:30px"> x</div><div id="am6"></div>
</body></html>
)HTML");
    const std::string lines = page.js.eval(R"JS(
        var keys = ['a','b','c','d','e','f','g','h','i','j','k','m1','m2','m3','m4','m5','m6'];
        var out = [];
        for (var n = 0; n < keys.length; n++) {
            var k = keys[n], d = document.getElementById('d' + k), a = document.getElementById('a' + k);
            var im = document.getElementById('i' + k) || document.getElementById('im' + k.slice(1));
            var r = d.getBoundingClientRect(), ar = a.getBoundingClientRect();
            out.push(k + ' h=' + r.height + ' next=' + ar.top + ' img=' + (im ? im.getBoundingClientRect().top : 'none'));
        }
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(a h=45 next=45 img=0
b h=45 next=90 img=65
c h=45 next=135 img=100
d h=25 next=160 img=135
e h=20 next=180 img=155
f h=20 next=200 img=180
g h=20 next=220 img=200
h h=45 next=265 img=220
i h=20 next=285 img=270
j h=13 next=298 img=285
k h=12 next=310 img=302
m1 h=25 next=335 img=310
m2 h=20 next=355 img=342
m3 h=55 next=410 img=355
m4 h=20 next=430 img=413
m5 h=23 next=453 img=430
m6 h=12 next=465 img=454)TXT";
    if (lines != expected) std::fprintf(stderr, "FAILURES:\n%s\n--- expected:\n%s\n", lines.c_str(), expected.c_str());
    assert(lines == expected);
}
