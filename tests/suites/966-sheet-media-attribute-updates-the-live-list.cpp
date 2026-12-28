// Phase 966: observe the list before a cascade, including repeated writes of
// the same attribute value. Expected answers measured in jsdom 31 and Blink.
TEST(sheet_media_attribute_updates_the_live_list) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style id='s' media='screen'>#e { color: rgb(13, 14, 15) }</style>"
              "</head><body><div id='e'></div></body></html>");
    page.js.eval("var s=document.getElementById('s'); var sh=s.sheet; var l=sh.media; var e=document.getElementById('e'); var cs=getComputedStyle(e);");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    page.js.eval("s.setAttribute('media','print')");
    // No computed-style read before any of these list operations.
    assert(page.js.eval("l.mediaText").to_string() == "print");
    assert(page.js.eval("String(l)").to_string() == "print");
    assert(page.js.eval("l.item(0)").to_string() == "print");
    assert(page.js.eval("l.length").to_string() == "1");
    assert(page.js.eval("cs.color").to_string() == "rgb(0, 0, 0)");
    page.js.eval("s.removeAttribute('media')");
    assert(page.js.eval("l.mediaText").to_string() == "");
    assert(page.js.eval("l.length").to_string() == "0");
    assert(page.js.eval("String(l.item(0))").to_string() == "null");
    assert(page.js.eval("cs.color").to_string() == "rgb(13, 14, 15)");

    // A second removal of an absent attribute is not a write. Neither that
    // nor an unrelated or namespaced attribute may undo a list edit.
    page.js.eval("l.mediaText='print'; s.removeAttribute('media'); s.setAttribute('title','x'); s.setAttributeNS('urn:x','x:media','screen')");
    assert(page.js.eval("l.mediaText").to_string() == "print");
    assert(page.js.eval("cs.color").to_string() == "rgb(0, 0, 0)");
    page.js.eval("s.setAttribute('media','screen'); l.mediaText='print'; s.setAttribute('media','screen')");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    assert(page.js.eval("cs.color").to_string() == "rgb(13, 14, 15)");
    page.js.eval("l.mediaText='print'; s.media='screen'");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    page.js.eval("l.mediaText='print'; s.setAttributeNS(null,'media','screen')");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    page.js.eval("l.mediaText='print'; s.getAttributeNode('media').value='screen'");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    page.js.eval("s.setAttribute('media','print'); s.setAttribute('media','screen')");
    assert(page.js.eval("l.mediaText").to_string() == "screen");
    page.js.eval("s.setAttribute('media','print'); l.appendMedium('screen')");
    assert(page.js.eval("l.mediaText").to_string() == "print, screen");
    assert(page.js.eval("cs.color").to_string() == "rgb(13, 14, 15)");
    // List writes remain independent of the attribute.
    assert(page.js.eval("s.getAttribute('media')").to_string() == "print");
    page.js.eval("s.remove(); l.mediaText='print'; s.setAttribute('media','screen')");
    assert(page.js.eval("l.mediaText").to_string() == "print");
    assert(page.js.eval("cs.color").to_string() == "rgb(0, 0, 0)");
}
