// Phase 857: a sheet's `media` list. The property did not exist — `String(sheet.media
// && sheet.media.mediaText)` read `undefined` where jsdom 31.0.0 and Chromium 158.0.0
// (the rule-list differential's two references, agreeing on all of these) answer a
// MediaList. Phase 853's differential found 200 answers of that shape, one per case.
//
// The measured answers this suite pins, each taken from the two references through
// the differential's own probes:
//   sheet.media                         a MediaList object, the same one every read
//   mediaText (no attribute)            ''
//   mediaText (media="print")           'print'
//   length / item(i)                    the comma-separated alternatives, item past the end null
//   media['print']                      undefined (the indices are the only names)
//   String(media)                       the mediaText (the stringifier)
//   mediaText = 'screen'                writes the list, NOT the element's attribute
//   appendMedium                        dedupes, joins with ', '
//   deleteMedium of a missing medium    NotFoundError
//   the cascade                         reads the LIST: a mediaText write re-evaluates the
//                                       sheet while the attribute stays as written
//   new CSSStyleSheet()                 mediaText '' (the init option's default)
//   new CSSStyleSheet({media:'print'})  mediaText 'print'
TEST(a_sheets_media_list_is_missing) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>p { color: rgb(0, 0, 255); }</style></head>"
              "<body><p id='p'>probe</p></body></html>");

    // The property is there, and it is a MediaList: the same object every read,
    // stringify as its mediaText, and the empty string for a sheet written
    // without a `media` attribute.
    assert(page.js.eval("typeof document.styleSheets[0].media").to_string() == "object");
    assert(page.js.eval("var m = document.styleSheets[0].media;"
                        "m === document.styleSheets[0].media").to_string() == "true");
    assert(page.js.eval("String(document.styleSheets[0].media)").to_string() == "");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "");
    assert(page.js.eval("document.styleSheets[0].media.length").to_string() == "0");
    assert(page.js.eval("String(document.styleSheets[0].media.item(0))").to_string() == "null");
    // The indexed access past the end is `undefined` where `item(0)` is null:
    // WebIDL's indexed getter answers undefined when there is no such index.
    assert(page.js.eval("String(document.styleSheets[0].media[0])").to_string() == "undefined");
    // The indices are the only supported property names; a medium is not one.
    assert(page.js.eval("String(document.styleSheets[0].media['print'])").to_string() == "undefined");

    // appendMedium joins with ', ' and refuses a medium the list already has.
    page.js.eval("document.styleSheets[0].media.appendMedium('screen');");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");
    assert(page.js.eval("document.styleSheets[0].media.length").to_string() == "1");
    page.js.eval("document.styleSheets[0].media.appendMedium('SCREEN');");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");

    // The element's attribute is the list's starting text and nothing more: a
    // write to the list does not go back to the element.
    assert(page.js.eval("String(document.querySelector('style').getAttribute('media'))").to_string() == "null");

    // deleteMedium of a medium the list does not hold is a NotFoundError, and
    // the list is unchanged.
    assert(page.js.eval("(function () { try { document.styleSheets[0].media.deleteMedium('print');"
                        " return 'none'; } catch (x) { return x.name; } })()").to_string() == "NotFoundError");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "screen");

    // The cascade reads the LIST, not the attribute: a sheet written without a
    // media attribute applies, still applies with the list at 'screen', and
    // stops applying the moment the list holds a query that does not match.
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color").to_string() == "rgb(0, 0, 255)");
    page.js.eval("document.styleSheets[0].media.mediaText = 'print';");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color").to_string() == "rgb(0, 0, 0)");
    page.js.eval("document.styleSheets[0].media.mediaText = 'screen';");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color").to_string() == "rgb(0, 0, 255)");

    // A sheet whose `media` attribute names a query that does not match is
    // still a sheet: it is in `document.styleSheets`, answers `cssRules`, and
    // only the cascade skips it. Its list starts as the attribute's text.
    TestPage printed;
    printed.load("<!doctype html><html><head><style media=\"print\">p { color: rgb(0, 0, 255); }</style></head>"
                 "<body><p id='p'>probe</p></body></html>");
    assert(printed.js.eval("document.styleSheets.length").to_string() == "1");
    assert(printed.js.eval("typeof document.styleSheets[0].cssRules").to_string() == "object");
    assert(printed.js.eval("document.styleSheets[0].cssRules.length").to_string() == "1");
    assert(printed.js.eval("String(document.styleSheets[0].media)").to_string() == "print");
    assert(printed.js.eval("document.styleSheets[0].media.length").to_string() == "1");
    assert(printed.js.eval("document.styleSheets[0].media.item(0)").to_string() == "print");
    assert(printed.js.eval("getComputedStyle(document.getElementById('p')).color").to_string() == "rgb(0, 0, 0)");
    // Writing 'screen' into the list applies the sheet; the attribute stays 'print'.
    printed.js.eval("document.styleSheets[0].media.mediaText = 'screen';");
    assert(printed.js.eval("getComputedStyle(document.getElementById('p')).color").to_string() == "rgb(0, 0, 255)");
    assert(printed.js.eval("document.querySelector('style').getAttribute('media')").to_string() == "print");
    assert(printed.js.eval("String(document.styleSheets[0].media)").to_string() == "screen");

    // A sheet a script constructs carries the option's media, and the empty
    // string when there is no option — what both references answer.
    TestPage built;
    built.load("<!doctype html><html><head></head><body></body></html>");
    assert(built.js.eval("var own = new CSSStyleSheet();"
                         "String(own.media)").to_string() == "");
    assert(built.js.eval("own.media.mediaText").to_string() == "");
    assert(built.js.eval("own.media.length").to_string() == "0");
    assert(built.js.eval("typeof own.media").to_string() == "object");
    assert(built.js.eval("var theirs = new CSSStyleSheet({media: 'print'});"
                         "theirs.media.mediaText").to_string() == "print");
    assert(built.js.eval("theirs.media.length").to_string() == "1");
    assert(built.js.eval("theirs.media.item(0)").to_string() == "print");

    // The list a `@media` rule holds is the same interface, and still answers
    // the rule's query (Phase 853's behaviour, unchanged by the sheet's list).
    TestPage ruled;
    ruled.load("<!doctype html><html><head><style>@media print { p { color: rgb(0, 0, 255); } }</style></head>"
               "<body><p id='p'>probe</p></body></html>");
    assert(ruled.js.eval("document.styleSheets[0].cssRules[0].media.mediaText").to_string() == "print");
    assert(ruled.js.eval("document.styleSheets[0].cssRules[0].media.length").to_string() == "1");
    assert(ruled.js.eval("String(document.styleSheets[0].cssRules[0].media)").to_string() == "print");
}
