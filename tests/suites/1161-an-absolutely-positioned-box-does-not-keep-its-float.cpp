// Phase 1161, finding 1161: a box that is out of flow has the computed
// `float` of `none` (CSS 2.1 §9.7), so nothing is floated and the read path
// answers `none` where the declaration says `left` — for an element and for a
// generated box alike. Chromium 158's answers are the ones asserted here.
TEST(an_absolutely_positioned_box_does_not_keep_its_float) {
    using namespace litebird;
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        document.body.style.cssText='margin:0;font:16px/20px monospace';
        document.body.innerHTML =
            '<style>' +
            '.box{position:absolute;float:left;left:300px;top:40px;width:40px;height:30px}' +
            '.b1::before{content:"x";position:absolute;float:left;left:300px;top:40px;width:40px;height:30px}' +
            '.b2::before{content:"";display:block;position:absolute;float:left;left:300px;top:40px;width:40px;height:30px}' +
            '.b3::before{content:"";position:absolute;float:left;left:300px;top:40px;width:40px;height:30px}' +
            '</style>' +
            '<div style="width:400px">' +
            '<p style="margin:0"><span id="s1" class="box"></span><b id="w1">word</b></p>' +
            '<p id="p2" class="b1" style="margin:0"><b id="w2">word</b></p>' +
            '<p id="p3" class="b2" style="margin:0"><b id="w3">word</b></p>' +
            '<p id="p4" class="b3" style="margin:0"><b id="w4">word</b></p>' +
            '<div id="c1" style="position:absolute;float:left">x</div>' +
            '<div id="c2" style="position:fixed;float:right">x</div>' +
            '<div id="c3" style="position:relative;float:left">x</div>' +
            '<div id="c4" style="float:right">x</div>' +
            '<div id="c5" style="position:absolute">x</div>' +
            '<div id="c6" style="position:absolute;float:left;float:right">x</div>' +
            '<div id="c7" style="position:sticky;float:left">x</div>' +
            '</div>';
    )JS");
    const auto computed = [&](const char* id, const char* pseudo, const char* name) {
        const std::string second =
            std::string(pseudo).empty() ? std::string() : std::string(", '") + pseudo + "'";
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')" + second +
                                   ")." + name)
            .to_string();
    };
    const auto word_left = [&](const char* id) {
        return js.eval(std::string("document.getElementById('") + id + "').getBoundingClientRect().left")
            .to_string();
    };

    // The element, its `::before` with text, with `display: block` and with no
    // text: the word after the box starts the line in every one of them, and
    // the computed `float` is `none` in every one of them.
    assert(word_left("w1") == "0");
    assert(computed("s1", "", "float") == "none");
    assert(computed("s1", "", "position") == "absolute");
    assert(word_left("w2") == "0");
    assert(computed("p2", "::before", "float") == "none");
    assert(computed("p2", "::before", "display") == "block");
    assert(word_left("w3") == "0");
    assert(computed("p3", "::before", "float") == "none");
    assert(computed("p3", "::before", "display") == "block");
    assert(word_left("w4") == "0");
    assert(computed("p4", "::before", "float") == "none");

    // The declaration is what the page wrote, and it stays written: only the
    // computed value is `none`.
    assert(js.eval("document.getElementById('c1').style.getPropertyValue('float')").to_string() == "left");
    assert(js.eval("getComputedStyle(document.getElementById('s1')).getPropertyValue('float')").to_string() ==
           "none");

    // `fixed` is out of flow too; `relative`, `sticky` and no position at all
    // keep their float.
    assert(computed("c1", "", "float") == "none");
    assert(computed("c2", "", "float") == "none");
    assert(computed("c3", "", "float") == "left");
    assert(computed("c4", "", "float") == "right");
    assert(computed("c5", "", "float") == "none");
    assert(computed("c6", "", "float") == "none");
    assert(computed("c7", "", "float") == "left");

    // A declaration written over a live one is read back computed as ever: an
    // out-of-flow box stays `none` whatever the page writes to `float`, and a
    // box that comes back into flow gets its float again.
    js.eval("c1.style.float='right'");
    assert(computed("c1", "", "float") == "none");
    js.eval("c4.style.position='absolute'");
    assert(computed("c4", "", "float") == "none");
    js.eval("c4.style.position='static'");
    assert(computed("c4", "", "float") == "right");
    // A rule's `float` is the same answer as an inline one.
    js.eval("var c8=document.createElement('div');c8.id='c8';c8.textContent='x';"
            "document.querySelector('div').appendChild(c8);"
            "var st=document.createElement('style');"
            "st.textContent='#c8 { position: absolute; float: left }';"
            "document.head.appendChild(st)");
    assert(computed("c8", "", "float") == "none");
    assert(computed("c8", "", "position") == "absolute");

    // The generated box: an out-of-flow `::after` is not a float either, and
    // the text after the element does not move over.
    js.eval(R"JS(
        document.body.style.cssText='margin:0;font:16px/20px monospace';
        document.body.innerHTML =
            '<style>#e::after{content:"y";position:fixed;float:left;left:300px;top:40px;width:40px;height:30px}' +
            '#f{position:absolute}</style>' +
            '<div style="width:400px"><p style="margin:0"><span id="e"></span><b id="w">word</b></p></div>' +
            '<div id="f" style="float:left">x</div>';
    )JS");
    assert(js.eval("document.getElementById('w').getBoundingClientRect().left").to_string() == "0");
    assert(js.eval("getComputedStyle(document.getElementById('e'), '::after').float").to_string() == "none");
    assert(js.eval("getComputedStyle(document.getElementById('e'), '::after').position").to_string() == "fixed");
    assert(js.eval("getComputedStyle(document.getElementById('f')).float").to_string() == "none");
}
