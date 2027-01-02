// Phase 1817: a `CSSLayerStatementRule`'s `nameList` is the one frozen array
// CSSOM 6.4.13 gives it — the same object on every read, frozen against
// writes, holding the layer names in the order the statement wrote them.
// Before this phase each read built a fresh, unfrozen `Array`.
TEST(a_layer_statements_name_list_is_the_one_frozen_array) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "@layer b, a;"
              "@layer solo;"
              "@layer a { #x {} }"
              "</style></head><body><div id='x'></div></body></html>");
    JsInterpreter& js = page.js;
    auto ev = [&](const char* code) { return js.eval(code).to_string(); };

    // The statement rule itself, and what its nameList holds.
    assert(ev("document.styleSheets[0].cssRules[0].constructor.name") == "CSSLayerStatementRule");
    assert(ev("document.styleSheets[0].cssRules[0].nameList.length") == "2");
    assert(ev("document.styleSheets[0].cssRules[0].nameList[0]") == "b");
    assert(ev("document.styleSheets[0].cssRules[0].nameList[1]") == "a");
    assert(ev("Array.prototype.join.call(document.styleSheets[0].cssRules[0].nameList, ',')") == "b,a");
    assert(ev("document.styleSheets[0].cssRules[1].nameList.join(',')") == "solo");

    // One array per rule: the same object on every read, and an Array.
    assert(ev("(function(){var r=document.styleSheets[0].cssRules[0];"
              "return r.nameList === r.nameList;})()") == "true");
    assert(ev("Array.isArray(document.styleSheets[0].cssRules[0].nameList)") == "true");

    // Frozen: `Object.isFrozen` says so, and no write takes — an added
    // element, a replaced one and a shortened length all leave it as it was,
    // whether the write throws (strict doors) or is refused quietly.
    assert(ev("Object.isFrozen(document.styleSheets[0].cssRules[0].nameList)") == "true");
    assert(ev("(function(){var r=document.styleSheets[0].cssRules[0];var list=r.nameList;"
              "try { list.push('c'); } catch (e) {}"
              "try { list[0] = 'z'; } catch (e) {}"
              "try { list.length = 0; } catch (e) {}"
              "return list.length + ':' + list.join(',');})()") == "2:b,a");
    assert(ev("(function(){'use strict';var list=document.styleSheets[0].cssRules[0].nameList;"
              "try { list.push('c'); return 'pushed'; } catch (e) { return 'refused'; }})()") == "refused");
    // The block after the statements is a different rule, naming its layer
    // through `name` rather than a list.
    assert(ev("document.styleSheets[0].cssRules[2].constructor.name") == "CSSLayerBlockRule");
    assert(ev("document.styleSheets[0].cssRules[2].name") == "a");
}
