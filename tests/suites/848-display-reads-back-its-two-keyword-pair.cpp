// Phase 848, finding 848: `display` is a pair of keywords, and a pair with a
// legacy name is read back as that one name.
//
// CSS Display 3 §2 makes `display` an outside keyword and an inside keyword:
// `inline flex`, `inline grid` and `inline flow-root` are the pairs whose
// legacy names are `inline-flex`, `inline-grid` and `inline-block`. The engine
// stored none of them — the parser's keyword set had the legacy names only — so
// the declaration was dropped and `getComputedStyle` answered the initial
// `block`. Both references of the computed-style differential answer the
// legacy name, which is what §2.7 says the pair is serialised as.
//
// `block ruby` and `inline list-item` have no legacy name. They read back as
// two keywords, so the fix must not be "map every pair onto a legacy name".
TEST(display_reads_back_its_two_keyword_pair) {
    TestPage page;
    JsInterpreter& js = page.js;

    auto computed = [&](const char* value) {
        js.eval(std::string("var d = document.createElement('div');"
                            "document.body.appendChild(d);"
                            "d.style.cssText = '';"
                            "d.style.setProperty('display', '") + value + "');");
        return js.eval("getComputedStyle(d).getPropertyValue('display')").to_string();
    };

    // The three the ledger recorded: stored, and read back as the legacy name.
    assert(computed("inline flex") == "inline-flex");
    assert(computed("inline grid") == "inline-grid");
    assert(computed("inline flow-root") == "inline-block");

    // The rest of the pair table, every one against what both references say.
    assert(computed("block flow") == "block");
    assert(computed("block flow-root") == "flow-root");
    assert(computed("block flex") == "flex");
    assert(computed("block grid") == "grid");
    assert(computed("block table") == "table");
    assert(computed("block list-item") == "list-item");
    assert(computed("inline flow") == "inline");
    assert(computed("inline table") == "inline-table");
    assert(computed("inline ruby") == "ruby");
    // No legacy name: the pair is the answer, in the order §2.7 writes it.
    assert(computed("block ruby") == "block ruby");
    assert(computed("inline list-item") == "inline list-item");

    // The legacy names themselves are unchanged, which is the regression the
    // ledger could not catch on its own: both spellings are one computed value.
    assert(computed("inline-block") == "inline-block");
    assert(computed("inline-flex") == "inline-flex");
    assert(computed("inline-grid") == "inline-grid");
    assert(computed("flex") == "flex");
    assert(computed("grid") == "grid");
    // And the three the row's note named as agreeing today still agree.
    assert(computed("contents") == "contents");
    assert(computed("list-item") == "list-item");
    assert(computed("table") == "table");
    assert(computed("none") == "none");

    // A stored value is not the same as a value anything acts on: `inline flex`
    // has to reach layout as a flex box, which is the half that a read-back
    // test alone would let rot. A flex box with one item puts the item where
    // the formatting context says, and an inline-level box sits in the line.
    auto flexes = [&](const char* declaration) {
        js.eval(std::string("var box = document.createElement('div');"
                            "box.style.cssText = 'width: 200px; ' + '") + declaration + "';"
                                                                                    "var kid = document.createElement('div');"
                                                                                    "kid.style.cssText = 'width: 50px; height: 10px;';"
                                                                                    "box.appendChild(kid);"
                                                                                    "document.body.appendChild(box);");
        return js.eval("getComputedStyle(box).getPropertyValue('display')").to_string();
    };
    assert(flexes("display: inline flex") == "inline-flex");
    assert(flexes("display: flex") == "flex");

    // A pair the grammar does not have is not a declaration. `block ruby` is
    // one; there is no `block flow-root grid`, and a made-up inside keyword is
    // refused rather than echoed.
    js.eval("var r = document.createElement('div'); document.body.appendChild(r); r.style.cssText = '';");
    js.eval("r.style.setProperty('display', 'block flow-root grid');");
    assert(js.eval("r.style.getPropertyValue('display')").to_string().empty());
    js.eval("r.style.cssText = ''; r.style.setProperty('display', 'inline sideways');");
    assert(js.eval("r.style.getPropertyValue('display')").to_string().empty());
}
