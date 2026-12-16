// Phase 893, finding 893: `all: revert` gives the element back what the
// user-agent sheet says of it -- every property, not `display` alone -- and
// what a script is told is the same sheet the page was laid out with.
//
// Phase 817 answered `revert` from the user-agent layer for the properties the
// cascade loop reaches, but `font-size`, `color` and `color-scheme` are settled
// *above* that loop and the loop skips them, so `all` never reached those three
// at all. An `h1` under `.r { all: revert }` kept 16px and the inherited colour
// instead of the sheet's own size and colour. Phase 817's own suite missed it
// because it tested one `<div>`, which the sheet gives no font, weight, margin
// or colour, so the defect is invisible on it; the task file asked for "one
// element of each kind above", and the landing session asked for each element
// beside the plain one it has to equal.
//
// **The numbers below are the ones this reader answers a plain element with**,
// not the layout resolver's copy of the sheet. `StyleResolver.cpp` has a sheet
// of its own in which a heading is 28px and a link is `#0066cc`; the reader
// cascades `kElementDefaults`, where a heading is `2em` and a link is
// `rgb(0, 0, 238)`. Asking `revert` the layout sheet's numbers made an `h1`
// with `all: revert` read back as 28px while the plain `h1` beside it read
// 32px -- two answers from one page (finding 893, the landing session's second
// point). Every one of the 18 numbers here is checked against the plain
// element of the same page in section 1b, except HTML cell padding since
// Phase 1112: it is a presentational hint and `revert` removes it.
//
// The other half is one block: a declaration followed by `all` was undone for
// `getComputedStyle` and not for layout and paint, so a script was told of a
// box that is not on the page.
TEST(all_revert_reaches_the_user_agent_sheet) {
    using namespace litebird;

    TestPage page;
    auto& js = page.js;
    js.load_page(
        "<style>"
        ".r { all: revert }"
        "#e { color: rgb(200, 0, 0); all: unset }"
        "#r { color: rgb(200, 0, 0); all: revert }"
        "#s1 { font-size: 30px; all: revert }"
        "#u1 { font-size: 30px; all: unset }"
        "#i1 { font-size: 30px; all: initial }"
        // A parent that sets everything a child can inherit, so that a child
        // which inherits nothing is caught: the landing session's point that
        // a page of elements directly under `body` has nothing to inherit and
        // so cannot see this defect.
        "#inherits { color: rgb(10, 20, 30); font-size: 24px; font-weight: 700;"
        " font-style: italic; text-align: center; line-height: 3 }"
        "</style>"
        "<h1 class=r id=h1>H</h1>"
        "<p class=r id=p>P</p>"
        "<ul class=r id=ul><li>i</li></ul>"
        "<b class=r id=b>b</b>"
        "<i class=r id=i>i</i>"
        "<a class=r id=a href='#'>a</a>"
        "<pre class=r id=pre>p</pre>"
        "<div id=e>e</div><div id=r>r</div>"
        "<div id=s1>s</div><div id=u1>u</div><div id=i1>x</div>"
        // Section 1b: the plain element each `.r` element above has to equal.
        "<h1 id=h1p>H</h1>"
        "<p id=pp>P</p>"
        "<ul id=ulp><li>i</li></ul>"
        "<b id=bp>b</b>"
        "<i id=ip>i</i>"
        "<a id=ap href='#'>a</a>"
        "<pre id=prep>p</pre>"
        "<table><tr><td id=td class=r>c</td><td id=tdp>c</td></tr></table>"
        // Section 3: the pair page, inside a parent that sets every
        // inheritable property these cases read.
        "<div id=inherits>"
        "<span id=pz1>z</span><span id=az1 style='all: revert'>z</span>"
        "<span id=pz2>z</span><span id=az2 style='all: unset'>z</span>"
        "<span id=pz3>z</span><span id=az3 style='all: inherit'>z</span>"
        "</div>"
    );

    auto cs = [&](const char* id, const char* prop) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                       "')).getPropertyValue('" + prop + "')")
            .to_string();
    };

    // ---- 1. `all: revert` under a class: every property kind --------------
    // The reader's sheet says `h1 { font-size: 2em; font-weight: bold;
    // margin: 0.67em 0 }` against a 16px root, `p { margin: 1em 0 }`,
    // `ul { margin: 1em 0; padding-left: 40px }`, `b, strong { font-weight:
    // bolder }`, `i { font-style: italic }`, `a:link { color: rgb(0, 0, 238);
    // text-decoration: underline }`, `pre { font-family: monospace }` and
    // HTML cell padding was once treated as a UA rule; Phase 1112 corrects
    // that exception to a presentational hint.
    assert(cs("h1", "font-size") == "32px");
    assert(cs("h1", "font-weight") == "700");
    assert(cs("h1", "margin-top") == "21.44px");
    assert(cs("p", "margin-top") == "16px");
    assert(cs("ul", "margin-top") == "16px");
    assert(cs("ul", "padding-left") == "40px");
    assert(cs("b", "font-weight") == "700");
    assert(cs("i", "font-style") == "italic");
    assert(cs("a", "color") == "rgb(0, 0, 238)");
    assert(cs("a", "text-decoration-line") == "underline");
    assert(cs("pre", "font-family") == "monospace");
    assert(cs("pre", "white-space") == "pre");
    // Phase 1112: Chromium's default cell padding is a presentational hint,
    // not a UA declaration. `all: revert` rolls it back to zero.
    assert(cs("td", "padding-top") == "0px");
    assert(cs("tdp", "padding-top") == "1px");

    // ---- 1b. and each of them is what the plain element reads ------------
    // The landing session's check: the element with `all: revert` and the
    // same element without it must not be two different pages.
    for (const auto& [reverted, plain] :
         {std::pair<const char*, const char*>{"h1", "h1p"}, {"p", "pp"}, {"ul", "ulp"}, {"b", "bp"},
          {"i", "ip"}, {"a", "ap"}, {"pre", "prep"}, {"td", "tdp"}}) {
        for (const char* property :
             {"font-size", "font-weight", "font-style", "margin-top", "padding-left", "padding-top", "color",
              "font-family", "white-space", "text-decoration-line"}) {
            if (std::string(reverted) == "td" &&
                (std::string(property) == "padding-top" || std::string(property) == "padding-left")) continue;
            assert(cs(reverted, property) == cs(plain, property));
        }
    }

    // ---- 2. and the layout path agrees: `display` is still the sheet's ----
    assert(cs("h1", "display") == "block");
    assert(cs("b", "display") == "inline");
    assert(cs("pre", "display") == "block");

    // ---- 3. one block, a declaration then `all`: the `all` wins -----------
    // `color` is inherited, so `all: unset` is `inherit`: the parent's colour,
    // not the `rgb(200, 0, 0)` written before it and not the initial black.
    assert(cs("e", "color") == "rgb(0, 0, 0)");
    assert(cs("r", "color") == "rgb(0, 0, 0)");
    // `font-size` is inherited too, and the initial value is `medium` = 16px.
    assert(cs("s1", "font-size") == "16px");
    assert(cs("u1", "font-size") == "16px");
    assert(cs("i1", "font-size") == "16px");

    // ---- 4. the pair page: inherited values survive `revert`/`unset` -----
    // A span under a parent that sets everything has nothing of its own, so
    // `revert` (the reader's sheet says nothing about a `span`) is `unset`,
    // and `unset` on an inherited property is the parent's value. Answering
    // the initial value here read a reverting span black and 400 where the
    // plain span beside it was the parent's colour and weight.
    for (const char* property : {"color", "font-size", "font-weight", "font-style", "text-align", "line-height"}) {
        assert(cs("az1", property) == cs("pz1", property));  // all: revert
        assert(cs("az2", property) == cs("pz2", property));  // all: unset
        assert(cs("az3", property) == cs("pz3", property));  // all: inherit
    }
    // ...and the values are the parent's, not the initial ones.
    assert(cs("az1", "color") == "rgb(10, 20, 30)");
    assert(cs("az1", "font-size") == "24px");
    assert(cs("az1", "font-weight") == "700");
    assert(cs("az1", "font-style") == "italic");
    assert(cs("az1", "text-align") == "center");
    // A bare number `line-height` multiplies the font size of whoever has it,
    // so `3` on the 24px parent is 72px -- not 3 x the initial 16px.
    assert(cs("az1", "line-height") == "72px");
}
