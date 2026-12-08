// Phase 937, finding 937: one table, read by neither path. CSS Color 4 §6.2
// names the system colours and says what each is; this engine had none of them,
// and its two paths disagreed about the same nine characters -- `@supports
// (color: ActiveBorder)` entered its block, and the declaration inside it was
// dropped as an invalid value. Twenty-three reftest pairs are that sentence
// written out.
//
// A deprecated name is the colour of the name that replaced it. That is not a
// reading of the names: it is what `deprecated-sameas-001`..`-023` each ask,
// and the mapping below is the one those twenty-three pages state, one page per
// pair. `ButtonShadow` is here because the reftest is where it was found --
// §6.2 makes it the darker part of `ButtonFace`, and the first table this phase
// wrote made it `ButtonBorder` by the look of the word and failed `-006` by
// 122/255 on every row of the box.
//
// The last section is the point of the phase: what `@supports` answers and what
// is painted are one answer, not two.
TEST(the_system_colours_are_a_colour) {
    using namespace litebird;

    TestPage page;
    auto& js = page.js;
    js.load_page(
        "<style>"
        // One rule per name, so each box's computed colour can be read back.
        ".canvas { background-color: Canvas }"
        ".canvastext { color: CanvasText }"
        ".buttonface { background-color: ButtonFace }"
        ".buttonborder { background-color: ButtonBorder }"
        ".graytext { color: GrayText }"
        // The pairs as the corpus writes them: a deprecated name, and the name
        // it must equal, in one rule each.
        ".activeborder { background-color: ActiveBorder }"
        ".buttonshadow { background-color: ButtonShadow }"
        ".threedface { background-color: ThreeDFace }"
        ".menu { background-color: Menu }"
        ".windowtext { color: WindowText }"
        ".inactivecaptiontext { color: InactiveCaptionText }"
        // Inside `@supports`, the shape the failing pairs have: the block is
        // only entered if the keyword is supported, so a dropped declaration
        // leaves the `red` underneath.
        ".t1 { background-color: red }"
        "@supports (color: ActiveBorder) { .t1 { background-color: ActiveBorder } }"
        "</style>"
        "<div class=canvas id=canvas style='width:10px;height:10px'></div>"
        "<div class=canvastext id=canvastext>x</div>"
        "<div class=buttonface id=buttonface style='width:10px;height:10px'></div>"
        "<div class=buttonborder id=buttonborder style='width:10px;height:10px'></div>"
        "<div class=graytext id=graytext>x</div>"
        "<div class=activeborder id=activeborder style='width:10px;height:10px'></div>"
        "<div class=buttonshadow id=buttonshadow style='width:10px;height:10px'></div>"
        "<div class=threedface id=threedface style='width:10px;height:10px'></div>"
        "<div class=menu id=menu style='width:10px;height:10px'></div>"
        "<div class=windowtext id=windowtext>x</div>"
        "<div class=inactivecaptiontext id=inactivecaptiontext>x</div>"
        "<div class=t1 id=t1 style='width:10px;height:10px'></div>"
    );

    auto cs = [&](const char* id, const char* prop) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                       "')).getPropertyValue('" + prop + "')")
            .to_string();
    };

    // ---- 1. the five names the specification still has are colours ---------
    // Light scheme: a white canvas with black text on it, a light grey button
    // face with a dark border around it, and greyed-out text.
    assert(cs("canvas", "background-color") == "rgb(255, 255, 255)");
    assert(cs("canvastext", "color") == "rgb(0, 0, 0)");
    assert(cs("buttonface", "background-color") == "rgb(240, 240, 240)");
    assert(cs("buttonborder", "background-color") == "rgb(118, 118, 118)");
    assert(cs("graytext", "color") == "rgb(109, 109, 109)");

    // ---- 2. a deprecated name is the colour of its replacement ------------
    // This is the whole of the twenty-three pairs: not an approximation, the
    // same colour, and the reason each reference page is one flat box.
    assert(cs("activeborder", "background-color") == cs("buttonborder", "background-color"));
    assert(cs("buttonshadow", "background-color") == cs("buttonface", "background-color"));
    assert(cs("threedface", "background-color") == cs("buttonface", "background-color"));
    assert(cs("menu", "background-color") == cs("canvas", "background-color"));
    assert(cs("windowtext", "color") == cs("canvastext", "color"));
    assert(cs("inactivecaptiontext", "color") == cs("graytext", "color"));

    // ---- 3. every deprecated name, and what §6.2 says it is ---------------
    // Asked directly, so a name added to the table without a pair to check it
    // still has an assertion to meet. `deprecated-sameas-001`..`-023` gave the
    // mapping; the pairs that were never vendored are here too.
    struct Pair {
        const char* name;
        const char* equals;
    };
    const Pair pairs[] = {
        {"ActiveBorder", "ButtonBorder"},      {"ActiveCaption", "Canvas"},
        {"AppWorkspace", "Canvas"},            {"Background", "Canvas"},
        {"ButtonHighlight", "ButtonFace"},     {"ButtonShadow", "ButtonFace"},
        {"CaptionText", "CanvasText"},         {"InactiveBorder", "ButtonBorder"},
        {"InactiveCaption", "Canvas"},         {"InactiveCaptionText", "GrayText"},
        {"InfoBackground", "Canvas"},          {"InfoText", "CanvasText"},
        {"Menu", "Canvas"},                    {"MenuText", "CanvasText"},
        {"Scrollbar", "Canvas"},               {"ThreeDDarkShadow", "ButtonBorder"},
        {"ThreeDFace", "ButtonFace"},          {"ThreeDHighlight", "ButtonBorder"},
        {"ThreeDLightShadow", "ButtonBorder"}, {"ThreeDShadow", "ButtonBorder"},
        {"Window", "Canvas"},                  {"WindowFrame", "ButtonBorder"},
        {"WindowText", "CanvasText"},
    };
    for (const Pair& pair : pairs) {
        std::string equals = pair.equals;
        std::string name = pair.name;
        std::string probe = "var a=document.createElement('div');a.style.color='";
        probe += equals;
        probe += "';var b=document.createElement('div');b.style.color='";
        probe += name;
        probe += "';document.body.appendChild(a);document.body.appendChild(b);";
        probe += "getComputedStyle(a).getPropertyValue('color')+'|'+";
        probe += "getComputedStyle(b).getPropertyValue('color')";
        const std::string answer = js.eval(probe).to_string();
        const auto bar = answer.find('|');
        assert(bar != std::string::npos);
        assert(answer.substr(0, bar) == answer.substr(bar + 1));
        // ...and the name is a colour at all, not two empty answers agreeing.
        assert(!answer.substr(0, bar).empty());
    }

    // ---- 4. what `@supports` answers is what is painted -------------------
    // `CSS.supports` said yes to these before this phase, and the declaration
    // was dropped: the box painted the `red` it was given as a fallback. One
    // answer now, in both directions.
    assert(js.eval("CSS.supports('color', 'ActiveBorder')").to_string() == "true");
    assert(js.eval("CSS.supports('color', 'ButtonFace')").to_string() == "true");
    // The block was entered, so the winning declaration is the system colour --
    // not the red.
    assert(cs("t1", "background-color") == "rgb(118, 118, 118)");

    // ---- 5. and what is *not* a colour is still not one, in the engine ----
    // `CSS.supports('color', ...)` is not asked here: it answers true for any
    // keyword of a supported property, which is the whole of that function's
    // defect and is another row's (the `CSS.supports` stub). What this phase
    // owns is whether the value is a colour to *paint*, and a name that is not
    // in §6.2's table is not: it must leave the declaration invalid and the
    // computed colour empty, the way it did before for all of them.
    js.load_page(
        "<div id=typo style='color: ButtonBordr'>x</div>"
        "<div id=real style='color: CanvasText'>x</div>");
    // A declaration the colour parser refuses leaves the inherited colour in
    // place -- black here; one it accepts wins. Two names, one letter apart.
    assert(cs("typo", "color") == "rgb(0, 0, 0)");
    assert(cs("real", "color") == "rgb(0, 0, 0)");
    // ...so the typo is told apart by a colour it cannot be: `Canvas` is white,
    // and `Canvs` must not be.
    js.load_page(
        "<div id=canvas2 style='color: Canvas'>x</div>"
        "<div id=typo2 style='color: Canvs'>x</div>");
    assert(cs("canvas2", "color") == "rgb(255, 255, 255)");
    assert(cs("typo2", "color") == "rgb(0, 0, 0)");
}
