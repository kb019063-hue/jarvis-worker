// Phase 864: a `media` attribute changed after the sheet exists reaches the
// cascade and its list. Phase 857 gave the sheet its MediaList but read the
// sheet's stored text where `main` had read the element's attribute live, so
// `setAttribute('media', …)`, the reflected `style.media` write and
// `removeAttribute('media')` stopped reaching `getComputedStyle` (the step
// back #857's landing caught; jsdom 31.0.0 follows all three and reads the
// attribute's text back through the list). Measured against jsdom 31.0.0 and
// Chromium 158.0.0, which agree on every pin here:
//
//   the attribute is the list's live source: a set, a reflected write or a
//     removal overwrites the list — even after a `mediaText` write — and the
//     cascade follows; `removeAttribute` makes the list `''` (matching all);
//   a `mediaText` write still does not touch the attribute (Phase 857's
//     decoupling, unchanged), and the cascade reads the LIST;
//   a media query list matches when ANY of its alternatives matches;
//   `mediaText = null` writes `''` (undefined writes `"undefined"`);
//   the list serialises on read: trimmed, lowercased, runs of whitespace
//     collapsed, the feature's colon `feature: value`, alternatives joined
//     with `, `; appendMedium and deleteMedium work on the serialised items;
//   `sheet.media = …` is put forwards to `mediaText` (a `@media` rule's
//     `media` is not — the assignment is a plain expando there, and is left
//     as the references leave it).
TEST(a_later_media_attribute_reaches_the_cascade_and_its_list) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style id='s' media='screen'>#e { color: rgb(13, 14, 15); }</style>"
              "<style id='s2' media='print'>#f { color: rgb(1, 2, 3); }</style>"
              "</head><body><div id='e'>e</div><div id='f'>f</div></body></html>");
    const char* color_e = "getComputedStyle(document.getElementById('e')).color";
    const char* color_f = "getComputedStyle(document.getElementById('f')).color";

    // The attribute's change reaches the list and the cascade, on a sheet the
    // cascade applied and on one it did not.
    page.js.eval("document.getElementById('s').setAttribute('media', 'print');");
    page.js.eval("document.getElementById('s2').setAttribute('media', 'screen');");
    assert(page.js.eval(color_e).to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval(color_f).to_string() == "rgb(1, 2, 3)");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "print");
    assert(page.js.eval("document.styleSheets[1].media.mediaText").to_string() == "screen");

    // The reflected `style.media` write reaches the list the same way.
    page.js.eval("document.getElementById('s').media = 'all';");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "all");

    // A `mediaText` write is the list's own: the cascade follows it and the
    // attribute stays as it was written (Phase 857, unchanged).
    page.js.eval("document.styleSheets[0].media.mediaText = 'print';");
    assert(page.js.eval(color_e).to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("document.getElementById('s').getAttribute('media')").to_string() == "all");

    // And the next attribute change overwrites the list again.
    page.js.eval("document.getElementById('s').setAttribute('media', 'screen');");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");

    // A removal makes the list the empty string, which matches everything.
    page.js.eval("document.styleSheets[0].media.mediaText = 'print';");
    page.js.eval("document.getElementById('s').removeAttribute('media');");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "");

    // A media query list matches when any of its alternatives matches.
    page.js.eval("document.styleSheets[0].media.mediaText = 'print, screen';");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    page.js.eval("document.styleSheets[0].media.mediaText = 'screen, print';");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    page.js.eval("document.styleSheets[0].media.mediaText = 'print';");
    assert(page.js.eval(color_e).to_string() == "rgb(0, 0, 0)");

    // `mediaText = null` writes the empty string; `undefined` writes the
    // string `"undefined"` (WebIDL's non-nullable DOMString).
    page.js.eval("document.styleSheets[0].media.mediaText = null;");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "");
    page.js.eval("document.styleSheets[0].media.mediaText = undefined;");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "undefined");
    page.js.eval("document.styleSheets[0].media.mediaText = 'screen';");

    // The list serialises on read: trimmed, lowercased, whitespace collapsed,
    // the feature's colon `feature: value`, alternatives joined with `, `.
    page.js.eval("document.styleSheets[0].media.mediaText ="
                 " '  SCREEN ,  print and (orientation:landscape)  ';");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() ==
           "screen, print and (orientation: landscape)");
    assert(page.js.eval("String(document.styleSheets[0].media)").to_string() ==
           "screen, print and (orientation: landscape)");
    assert(page.js.eval("document.styleSheets[0].media.length").to_string() == "2");
    assert(page.js.eval("document.styleSheets[0].media.item(0)").to_string() == "screen");
    assert(page.js.eval("document.styleSheets[0].media.item(1)").to_string() ==
           "print and (orientation: landscape)");
    // appendMedium works on the serialised items: padded text joins
    // serialised, and a medium the list already holds is refused.
    page.js.eval("document.styleSheets[0].media.appendMedium('  PRINT  ');");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() ==
           "screen, print and (orientation: landscape), print");
    page.js.eval("document.styleSheets[0].media.mediaText = 'screen';");
    page.js.eval("document.styleSheets[0].media.appendMedium('SCREEN');");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");
    // deleteMedium finds its medium as serialised.
    page.js.eval("document.styleSheets[0].media.mediaText = 'screen, print';");
    page.js.eval("document.styleSheets[0].media.deleteMedium('PRINT');");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");

    // `sheet.media = …` is put forwards to `mediaText`, and the cascade
    // follows; the element's attribute is not written.
    page.js.eval("document.styleSheets[0].media = 'print';");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "print");
    assert(page.js.eval(color_e).to_string() == "rgb(0, 0, 0)");
    // The attribute is absent here (it was removed above) and the put-forwards
    // must not bring it back: a list write never touches the element.
    assert(page.js.eval("String(document.getElementById('s').getAttribute('media'))").to_string() == "null");
    page.js.eval("document.styleSheets[0].media = 'screen';");
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
}
