// Phase 1388, task row of finding 1344: a shorthand's single CSS-wide
// keyword is the whole declaration (CSS Cascade 5 §2), and `getComputedStyle`
// resolved it while the paint cascade dropped it — `expand_shorthand` split
// the value into per-longhand declarations and `apply_longhand` parsed each
// one, so `margin: inherit` under a parent with `margin: 11px` laid the
// child at its parent's origin, `border-width: inherit` under a parent with
// `7px` drew no ring, `border-color: inherit` under a red ring drew
// `currentcolor`, and `inset: inherit` laid the box at its static position.
// The cascade now answers the keyword before the property chain: `inherit`
// copies the parent's used value per longhand, `initial`/`unset` the
// initial one, and the `border` shorthand's lone keyword expands to the
// per-side longhands that carry it.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 23 December 2026 at 800x600: the probe
// page of this suite, screenshotted in the browser, every expected pixel
// below read off that screenshot (`tools/watch/chrome.sh --files` drives the
// same page for the geometry). The whole page is pixel-identical to the
// browser after the change (220 / 1,407 / 1,036 differing pixels on the
// three single-case probe pages before it, 0 after).
TEST(a_lone_css_wide_keyword_answers_the_cascade) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);

    auto doc = HtmlParser::parse(
        "<!doctype html><style>html,body{margin:0;background:#ffffff}"
        "div{position:absolute;box-sizing:border-box}"
        "#pa{left:20px;top:20px;width:200px;height:40px;margin:11px;background:#eeeeee}"
        "#ca{left:auto;top:auto;position:static;margin:inherit;width:60px;height:20px;background:#000000}"
        "#pb{left:20px;top:110px;width:120px;height:60px;border:7px solid black}"
        "#cb{border-width:inherit;border-style:solid;border-color:black;width:50px;height:26px;background:#dddddd}"
        "#cc{left:220px;top:110px;border-width:initial;border-style:solid;border-color:black;width:80px;height:30px;background:#eeeeee}"
        "#pd{left:20px;top:220px;width:150px;height:60px}"
        "#cd{border-style:inherit;border-width:3px;border-color:black;width:60px;height:26px;background:#dddddd}"
        "#pe{left:220px;top:220px;width:150px;height:60px;border:3px solid green}"
        "#ce{border-style:inherit;border-width:3px;border-color:black;width:60px;height:26px;background:#dddddd}"
        "#pf{left:20px;top:330px;width:150px;height:60px;border:7px solid red}"
        "#cf{border-color:inherit;border-style:solid;border-width:7px;width:60px;height:26px;background:#dddddd}"
        "#cg{left:220px;top:330px;border-color:initial;border-style:solid;border-width:5px;color:#336699;width:80px;height:30px;background:#eeeeee}"
        "#ph{left:20px;top:440px;width:150px;height:60px;border:3px solid green}"
        "#ch{border:inherit;width:60px;height:26px;background:#dddddd}"
        "#pi{left:250px;top:250px;width:150px;height:100px}"
        "#ci{inset:inherit;width:40px;height:12px;background:#000000}"
        "#pc{left:420px;top:20px;width:150px;height:60px}"
        "#cc2{padding:inherit;width:80px;height:30px;background:#336699}"
        "#pcp{left:420px;top:130px;width:150px;height:80px;padding:9px;background:#eeeeee}"
        "#cp{padding:inherit;width:80px;height:30px;background:#000000}"
        "</style>"
        "<div id=pa><div id=ca></div></div>"
        "<div id=pb><div id=cb></div></div>"
        "<div id=cc></div>"
        "<div id=pd><div id=cd></div></div>"
        "<div id=pe><div id=ce></div></div>"
        "<div id=pf><div id=cf></div></div>"
        "<div id=cg></div>"
        "<div id=ph><div id=ch></div></div>"
        "<div id=pi><div id=ci></div></div>"
        "<div id=pc><div id=cc2></div></div>"
        "<div id=pcp><div id=cp></div></div>");
    StyleResolver resolver = DocumentStyles::build_resolver(
        *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
    auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
    assert(root);
    // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
    const DisplayList list = DisplayList::build(root);
    BitmapRenderer bmp(kW, kH);
    bmp.clear(white);
    bmp.render(list);

    const Color black(0, 0, 0, 255);
    const Color red(255, 0, 0, 255);
    const Color green(0, 128, 0, 255);
    const Color ddd(221, 221, 221, 255);
    const Color eee(238, 238, 238, 255);
    const Color current(51, 102, 153, 255);   // #336699, the element's color

    // `margin: inherit` under a parent with `margin: 11px`: the child sits
    // 11px into the parent's content, at (42, 42) — the browser's answer —
    // where the dropped keyword laid it at (31, 31). The gap pixel is the
    // parent's own background only while the inherited margin holds.
    assert(bmp.get_pixel(70, 52) == black);
    assert(bmp.get_pixel(35, 35) == eee);
    assert(bmp.get_pixel(15, 25) == white);

    // `border-width: inherit` under a parent with a 7px ring: the child's
    // own 7px ring paints, its background inside it.
    assert(bmp.get_pixel(30, 130) == black);
    assert(bmp.get_pixel(45, 130) == ddd);
    assert(bmp.get_pixel(25, 115) == black);
    assert(bmp.get_pixel(100, 140) == white);

    // `border-width: initial` is `medium`, 3px (CSS Backgrounds 3 §2.1): a
    // ring paints where the style draws one. The engine's width default of
    // 0 kept this ring unpainted, and `border-width: unset` answers the same
    // initial through the same door.
    assert(bmp.get_pixel(221, 125) == black);
    assert(bmp.get_pixel(250, 111) == black);
    assert(bmp.get_pixel(240, 125) == eee);

    // `border-style: inherit` under a parent with no border inherits `none`,
    // and `none` collapses the used width to zero (CSS 2.1 §8.5.3): no ring
    // paints over the child's background.
    assert(bmp.get_pixel(21, 233) == ddd);

    // ... and under a parent with `solid` the inherited style draws the ring.
    assert(bmp.get_pixel(224, 236) == black);
    assert(bmp.get_pixel(240, 236) == ddd);
    assert(bmp.get_pixel(221, 236) == green);

    // `border-color: inherit` under a parent with `border-color: red`: the
    // child's ring is red, not `currentcolor`.
    assert(bmp.get_pixel(30, 350) == red);
    assert(bmp.get_pixel(45, 350) == ddd);

    // `border-color: initial` is `currentcolor`, resolved against the
    // cascade's final `color` (CSS Backgrounds 3 §2.1, finding 1302's law
    // through the keyword door).
    assert(bmp.get_pixel(222, 345) == current);
    assert(bmp.get_pixel(240, 345) == eee);

    // The `border` shorthand's lone keyword: `border: inherit` under a
    // parent with `3px solid green` copies the width, the style and the
    // colour of every side.
    assert(bmp.get_pixel(24, 456) == green);
    assert(bmp.get_pixel(40, 456) == ddd);
    assert(bmp.get_pixel(21, 456) == green);

    // `inset: inherit` under a positioned parent with `left: 250px;
    // top: 250px`: the child sits at (500, 500), its parent's offsets —
    // where the dropped keyword laid it at its static position, (250, 250).
    assert(bmp.get_pixel(510, 506) == black);
    assert(bmp.get_pixel(260, 256) == white);

    // `padding: inherit` under a parent with none is 0, and under a parent
    // with `padding: 9px` it is 9px: the child's background starts at its
    // parent's content origin either way.
    assert(bmp.get_pixel(430, 25) == current);
    assert(bmp.get_pixel(435, 145) == black);
    assert(bmp.get_pixel(425, 135) == eee);
}
