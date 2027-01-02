// Phase 1136, finding 1136: `mask-image` takes `none` or a list of images, and
// a value that is neither is not a value at all.
//
// Chromium 158 refuses `mask-image: bogus` — in the style object, in a style
// rule's style object and in a sheet — and leaves the property as it was.
// This engine kept the text, so `el.style.maskImage = 'bogus'` answered
// `bogus` and `getComputedStyle(el).maskImage` answered `bogus` where the
// browser kept the previous value (or the initial `none`).
//
// The oracle is Chromium 158.0.8127.0, measured on 15 December 2026 with
// `body { margin: 0 }`: `none`, `url("x.png")` and
// `linear-gradient(red, blue)` are values; `none, none` is a list of two
// initial images; `bogus` is not, and a sheet's `mask-image: bogus` leaves
// the computed value at the initial `none`.
//
// The shapes beside it are kept too, because they are what the browser keeps:
// the `-webkit-` gradients and `-webkit-cross-fade()` (an old sheet writes a
// mask that way), a function closed by the end of the input
// (`linear-gradient(red, blue`), a value that cannot be judged before
// substitution (`var(--m)`, `env(x)`, `if()` and `light-dark()`), and a
// comment beside the value (`url(a.png) /* c */`). A `url(` with nothing in
// it reads back `url("")` too, as `url()` does; a string left open closes as
// well (`url("a.png` reads back `url("a.png")`), and so does an inner
// function (`linear-gradient(red, rgb(0, 0, 255` reads back with two closing
// parens). Only two references in one layer (`url(a.png) url(b.png)`) are
// refused.
//
// The page is loaded into a document with no tree yet (`TestPage::Built`),
// for the reason the table suite records: a default `TestPage` already holds
// an empty page, and `load_page` would append a second `<html>` beside it.
TEST(a_mask_image_that_is_no_image_is_refused) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  #s { mask-image: bogus }
  #t { mask-image: url(y.png) }
</style>
<div id="d"></div>
<div id="s"></div>
<div id="t"></div>
</body></html>)HTML");

    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var d = document.getElementById('d');
        var initial = d.getAttribute('style') || '';
        d.style.maskImage = 'bogus';
        var refused = (d.getAttribute('style') || '') === initial && d.style.maskImage === '' &&
                      getComputedStyle(d).maskImage === 'none';
        d.style.maskImage = 'none';
        var none = d.style.maskImage === 'none' && getComputedStyle(d).maskImage === 'none';
        d.style.maskImage = 'bogus';
        var stillNone = d.style.maskImage === 'none';
        d.style.maskImage = 'url(x.png)';
        var url = d.style.maskImage === 'url("x.png")';
        d.style.maskImage = 'linear-gradient(red, blue)';
        var gradient = d.style.maskImage === 'linear-gradient(red, blue)';
        d.style.maskImage = 'none, none';
        var list = d.style.maskImage === 'none, none';
        d.style.maskImage = 'attr(x)';
        var attr = d.style.maskImage === 'attr(x)' && d.getAttribute('style').indexOf('mask-image: attr(x);') >= 0;
        d.style.maskImage = 'url(z.png)';
        d.style.maskImage = 'attr(x)';
        var attrOver = d.style.maskImage === 'attr(x)';
        d.style.maskImage = 'url(a.png';
        var openUrl = d.style.maskImage === 'url("a.png")' &&
                      d.getAttribute('style').indexOf('mask-image: url("a.png");') >= 0;
        d.style.maskImage = 'url(z.png)';
        d.style.maskImage = 'url("a.png';
        var openQuotedUrl = d.style.maskImage === 'url("a.png")';
        var sheet = document.createElement('style');
        sheet.textContent = '.q { mask-image: attr(x) }';
        document.head.appendChild(sheet);
        var rule = sheet.sheet.cssRules[0];
        var attrInRule = rule !== undefined && rule.cssText.indexOf('mask-image: attr(x)') >= 0;
        sheet.remove();
        d.style.maskImage = 'url()';
        var emptyReference = d.style.maskImage === 'url("")';
        d.style.maskImage = 'url(';
        var openEmptyReference = d.style.maskImage === 'url("")';
        d.style.maskImage = 'url(a.png) url(b.png)';
        var twoReferences = d.style.maskImage === 'url("")';
        d.style.maskImage = 'linear-gradient()';
        var emptyGradient = d.style.maskImage === 'url("")';
        var kept = function (value) {
            d.style.maskImage = 'url(z.png)';
            d.style.maskImage = value;
            return d.style.maskImage !== 'url("z.png")';
        };
        var webkitGradient = kept('-webkit-linear-gradient(red, blue)');
        var webkitGradientOld = kept('-webkit-gradient(linear, left top, left bottom, from(red), to(blue))');
        var webkitCrossFade = kept('-webkit-cross-fade(url(a.png), url(b.png), 50%)');
        var openGradient = kept('linear-gradient(red, blue') && d.style.maskImage === 'linear-gradient(red, blue)';
        var openNested = kept('linear-gradient(red, rgb(0, 0, 255') &&
                         d.style.maskImage === 'linear-gradient(red, rgb(0, 0, 255))';
        var openImageSet = kept('image-set(url(a.png) 1x') && d.style.maskImage === 'image-set(url("a.png") 1x)';
        var imageSetTwo = kept('image-set(url(a.png) 1x, url(b.png) 2x)');
        var varFallback = kept('var(--m) , none');
        var varLayer = kept('url(a.png), var(--m)');
        var envToken = kept('env(x)');
        var conditional = kept('if(media(print): none; else: url(a.png))');
        var lightDark = kept('light-dark(url(a.png), url(b.png))');
        var commentAfter = kept('url(a.png) /* c */');
        var commentBefore = kept('/* c */ url(a.png)');
        var webkitName = (function () {
            d.style.maskImage = 'url(z.png)';
            d.style.webkitMaskImage = '-webkit-linear-gradient(red, blue)';
            var ok = d.style.maskImage !== 'url("z.png")';
            d.style.webkitMaskImage = 'url(z.png)';
            return ok;
        })();
        var varInRule = (function () {
            var sh = document.createElement('style');
            sh.textContent = '.q { mask-image: var(--m) }';
            document.head.appendChild(sh);
            var r = sh.sheet.cssRules[0];
            var ok = r !== undefined && r.style.maskImage !== '';
            sh.remove();
            return ok;
        })();
        var webkitInRule = (function () {
            var sh = document.createElement('style');
            sh.textContent = '.q { -webkit-mask-image: -webkit-linear-gradient(red, blue) }';
            document.head.appendChild(sh);
            var r = sh.sheet.cssRules[0];
            var ok = r !== undefined && r.style.maskImage !== '';
            sh.remove();
            return ok;
        })();
        d.style.maskImage = '';
        var cleared = d.style.maskImage === '' && getComputedStyle(d).maskImage === 'none';
        d.style.setProperty('mask-image', 'bogus');
        var setPropertyRefused = d.style.maskImage === '';
        var s2 = document.getElementById('s');
        var sheetRefused = s2.style.maskImage === '' && getComputedStyle(s2).maskImage === 'none';
        var t = document.getElementById('t');
        // Phase 1779: the computed mask-image url is made absolute, as a computed
        // background-image url is (Phase 963); the declared value is untouched.
        var sheetKept = t.style.maskImage === '' && getComputedStyle(t).maskImage === 'url("https://example.test/y.png")';
        window.__mask = [refused, none, stillNone, url, gradient, list, emptyReference, openEmptyReference, twoReferences, emptyGradient, attr, attrOver, openUrl, openQuotedUrl, attrInRule, webkitGradient, webkitGradientOld, webkitCrossFade, openGradient, openNested, openImageSet, varFallback, varLayer, envToken, conditional, lightDark, commentAfter, commentBefore, webkitName, varInRule, webkitInRule, imageSetTwo, cleared, setPropertyRefused, sheetRefused, sheetKept];
    )JS");

    const std::string answers = js.eval("window.__mask.join(',')").to_string();
    assert(answers == "true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true,true");
}
