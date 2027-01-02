// Phase 1288, finding 1288: the six longhands `mask` had no property for --
// `mask-position`, `mask-size`, `mask-origin`, `mask-clip`, `mask-composite`
// and `mask-mode` -- are properties now, with their own grammars, initial and
// computed values, and the shorthand writes them and reads a layer back from
// them. Every value asserted here was measured in Chromium 158.0.8127.0 with
// `tools/watch/chrome.sh`, and the last group is the price of a store that is
// text: the attribute carries the longhand the shorthand's text would lose.
TEST(the_rest_of_masks_longhands) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>#s { mask: none }</style></head>"
              "<body><div id='c'></div><div id='s'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var c=document.getElementById('c');"
            "function d(n){return c.style.getPropertyValue(n)}"
            "function k(n){return getComputedStyle(c).getPropertyValue(n)}"
            "function set(v){c.style.cssText='';c.style.setProperty('mask',v)}"
            "function put(n,v){c.style.cssText='';c.style.setProperty(n,v)}");
    auto d = [&](const char* name) { return js.eval(std::string("d('") + name + "')").to_string(); };
    auto k = [&](const char* name) { return js.eval(std::string("k('") + name + "')").to_string(); };
    auto ev = [&](const char* code) { return js.eval(code).to_string(); };

    // The six are properties with the initial values CSS Masking 1 gives them,
    // and they compute them (`0% 0%` for a position, `border-box` for the two
    // boxes, `add` for the operator and `match-source` for the mode).
    assert(k("mask-position") == "0% 0%");
    assert(k("mask-size") == "auto");
    assert(k("mask-origin") == "border-box");
    assert(k("mask-clip") == "border-box");
    assert(k("mask-composite") == "add");
    assert(k("mask-mode") == "match-source");

    // A layer's position and size are in the store the browser keeps them in
    // (`center` is two words, `0` is `0px center`) and compute as a
    // background's do (`center` is `50% 50%`); the layer's text has them.
    js.eval("set('url(a.png) center / contain no-repeat')");
    assert(d("mask") == "url(\"a.png\") center center / contain no-repeat");
    assert(d("mask-position") == "center center");
    assert(d("mask-size") == "contain");
    assert(k("mask-position") == "50% 50%");
    assert(k("mask-size") == "contain");
    // Phase 1779: the computed mask url is made absolute (Phase 963's rule,
    // extended to the mask family); the declared reads above keep `a.png`.
    assert(k("mask") == "url(\"https://example.test/a.png\") 50% 50% / contain no-repeat");
    js.eval("set('0')");
    assert(d("mask-position") == "0px center");
    assert(d("mask") == "0px center");
    assert(k("mask-position") == "0px 50%");
    assert(k("mask") == "0px 50%");

    // The image `none` and the repeat `space` are not initial values, so the
    // read-back keeps the repeat and drops the image: `mask: none space` reads
    // `space` -- Chromium 158's answer.
    js.eval("set('none space')");
    assert(d("mask-image") == "none");
    assert(d("mask-repeat") == "space");
    assert(d("mask") == "space");
    assert(k("mask-image") == "none");
    assert(k("mask") == "space");

    // One layer per computed image: a list written at the longhand is cut or
    // repeated to that count (`mask-origin: content-box, padding-box` on one
    // image computes `content-box`), and a list written through the shorthand
    // keeps the layers the images give it.
    js.eval("put('mask-origin', 'content-box, padding-box')");
    assert(d("mask-origin") == "content-box, padding-box");
    assert(k("mask-origin") == "content-box");
    js.eval("c.style.cssText='';c.style.setProperty('mask','url(a.png), url(b.png)');"
            "c.style.setProperty('mask-repeat', 'space, round')");
    assert(k("mask-image") == "url(\"https://example.test/a.png\"), url(\"https://example.test/b.png\")");
    assert(k("mask-position") == "0% 0%, 0% 0%");
    assert(k("mask-size") == "auto, auto");
    assert(k("mask-repeat") == "space, round");
    assert(k("mask") == "url(\"https://example.test/a.png\") space, url(\"https://example.test/b.png\") round");
    // A one-word mode beside two images is the one word twice.
    js.eval("c.style.cssText='';c.style.setProperty('mask','url(a.png), url(b.png)');"
            "c.style.setProperty('mask-mode', 'alpha')");
    assert(k("mask-mode") == "alpha, alpha");
    assert(k("mask") == "url(\"https://example.test/a.png\") alpha, url(\"https://example.test/b.png\") alpha");

    // The shorthand resets every one of the eight: a box written before it is
    // gone, and a five-part position computes one offset per axis.
    js.eval("c.style.cssText='';c.style.setProperty('mask-origin', 'content-box');"
            "c.style.setProperty('mask', 'none')");
    assert(d("mask-origin") == "border-box");
    js.eval("set('right 10px bottom 20px')");
    assert(d("mask-position") == "right 10px bottom 20px");
    assert(k("mask-position") == "calc(100% - 10px) calc(100% - 20px)");

    // `mask-border-*` has no property here, and none to reset: Chromium 158
    // has none either (CSS Masking 1's eight longhands are not implemented in
    // it), so `mask` writes nothing a page can read back.
    js.eval("put('mask-border-source', 'url(a.png)')");
    assert(d("mask-border-source") == "");
    assert(ev("c.style.cssText") == "");

    // The store is text here, and the shorthand's text is lossy for a store a
    // later longhand changed: `mask: none, none` beside `mask-image: none`
    // reads `mask: none, none` and holds one image. `cssText` is the shorthand
    // alone, as Chromium 158's is; the attribute -- which is read again -- is
    // the shorthand and, after it, the longhand that differs.
    js.eval("c.style.cssText='';c.style.setProperty('mask', 'none, none');"
            "c.style.setProperty('mask-image', 'none')");
    assert(ev("c.style.cssText") == "mask: none, none;");
    assert(ev("c.getAttribute('style')") == "mask: none, none; mask-image: none;");
    assert(d("mask") == "none, none");
    assert(d("mask-image") == "none");
    assert(d("mask-repeat") == "repeat, repeat");
    assert(k("mask-image") == "none");
    assert(k("mask-repeat") == "repeat");
    assert(k("mask") == "none");
    // A copy made from that attribute reads the same store, image and all.
    js.eval("var a=c.cloneNode(false);document.body.appendChild(a)");
    assert(ev("a.style.mask") == "none, none");
    assert(ev("getComputedStyle(a).getPropertyValue('mask-image')") == "none");
    assert(ev("getComputedStyle(a).getPropertyValue('mask-repeat')") == "repeat");
    // A gradient's colours compute as they do for a background image.
    js.eval("set('linear-gradient(red, blue)')");
    assert(k("mask-image") == "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))");
}
