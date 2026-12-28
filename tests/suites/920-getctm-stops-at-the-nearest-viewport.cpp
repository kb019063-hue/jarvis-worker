// Phase 920, finding 920: `getCTM()` of a nested `<svg>`, and of what is in
// it, was the outer one's; the matrix had no `inverse()`.
//
// Phase 884 gave SVG elements `getCTM()` and `getScreenCTM()`, but the walk
// composed only `transform` attributes down from the outermost `<svg>`: a
// nested `<svg>` sets up a viewport of its own -- `x`, `y`, `width`, `height`
// and `viewBox` -- and here both it and its children answered with the outer
// matrix. The five operations on the matrix itself (`inverse`, `multiply`,
// `translate`, `scale`, `rotate`) were absent with them, every call a
// TypeError, so the pointer script `pt.matrixTransform(el.getScreenCTM()
// .inverse())` could not run at all.
//
// Every value below was measured against Chromium 158 with
// tools/conformance/verify_svg_ctm.py, which now runs 72 probes against the
// same pinned reference. Two things the browser settled, rather than the
// prose:
//
//   1. `getCTM()` stops at the nearest viewport (SVG 2 §8.2): a `<rect>` in
//      an inner `<svg>` is measured against the inner viewport, while the
//      inner `<svg>` itself is measured against its parent's. `getScreenCTM()`
//      folds every viewport on the way out in instead, and the root's own box
//      is added to that full composition.
//   2. The five methods post-multiply (`m.translate(1, 2)` moves `m`'s
//      translation by `m`'s own scale) through plain cosine and sine -- no
//      snap to exact zeroes, unlike `transform="rotate(90)"` -- and a
//      singular matrix throws `InvalidStateError`, not a TypeError.
TEST(getctm_of_a_nested_svg_stops_at_the_nearest_viewport) {
    TestPage page;
    auto& js = page.js;
    auto S = [&](const char* code) { return js.eval(code).to_string(); };

    // Each of these is one string literal on one line: this engine's parser
    // does not join adjacent literals across a newline, so a wrapped one
    // would be truncated rather than parsed. The first `<svg>` is Phase
    // 884's page, whose matrix the method values below were measured on; the
    // second is the nested viewport of the task's own probe.
    S("document.body.innerHTML = '<svg id=\"s\" width=\"200\" height=\"100\" viewBox=\"0 0 20 10\"><g id=\"g\" transform=\"translate(5,5) scale(2)\"><rect id=\"r\" x=\"1\" y=\"2\" width=\"3\" height=\"4\"/></g></svg><svg id=\"no\" width=\"200\" height=\"100\" viewBox=\"0 0 100 50\"><svg id=\"ni\" x=\"10\" y=\"10\" width=\"50\" height=\"25\" viewBox=\"0 0 10 5\"><rect id=\"nr\" width=\"1\" height=\"1\"/><g id=\"ng\" transform=\"translate(2,3)\"><rect id=\"ntr\" width=\"1\" height=\"1\"/></g></svg></svg>';");
    assert(S("document.getElementById('ni')") != "null");

    // The six members, as "a,b,c,d,e,f", to six places, as in Phase 884's
    // suite: a rounded string keeps the assertion readable and stops a
    // difference in the last bit of a float from standing in for a
    // difference in the matrix.
    auto ctm = [&](const char* id) {
        return S((std::string("(function(){var m=document.getElementById('") + id +
                  "').getCTM();return [m.a,m.b,m.c,m.d,m.e,m.f].map(function(v){"
                  "return Math.round(v*1e6)/1e6;}).join(',');})()")
                     .c_str());
    };
    auto screen = [&](const char* id) {
        return S((std::string("(function(){var m=document.getElementById('") + id +
                  "').getScreenCTM();return [m.a,m.b,m.c,m.d,m.e,m.f].map(function(v){"
                  "return Math.round(v*1e6)/1e6;}).join(',');})()")
                     .c_str());
    };

    // --- The nested viewport, as the task's table measured it. ---
    // The outer `<svg>` is unchanged by the fix: its own view box scaling,
    // 200x100 for a 100x50 view box, is scale 2 with no translation.
    assert(ctm("no") == "2,0,0,2,0,0");
    // The inner `<svg>` composes its parent's viewport with its own: the
    // view box 0 0 10 5 into 50x25 is scale 5, placed at (10,10), all of it
    // then scaled by the outer's 2 -- 10,0,0,10,20,20, where the outer's
    // 2,0,0,2,0,0 used to be answered.
    assert(ctm("ni") == "10,0,0,10,20,20");
    // A `<rect>` in the inner one stops at the nearest viewport: the inner
    // one's, scale 5 at (10,10), with the outer's scaling above it left out.
    assert(ctm("nr") == "5,0,0,5,10,10");
    // The element's own transform composes inside that, as anywhere.
    assert(ctm("ng") == "5,0,0,5,20,25");
    assert(ctm("ntr") == "5,0,0,5,20,25");
    // The outer's own children are untouched by all this: Phase 884's page
    // still answers its measured matrices.
    assert(ctm("s") == "10,0,0,10,0,0");
    assert(ctm("g") == "20,0,0,20,50,50");
    assert(ctm("r") == "20,0,0,20,50,50");

    // --- getScreenCTM: every viewport on the way out, then the box. ---
    // The linear part is the full composition for everything under the
    // nested viewport -- scale 10, the outer's 2 times the inner's 5 -- and
    // the translation is that composition's, measured as the difference
    // from the root `<svg>`'s own box so the assertion does not depend on
    // where this page's layout puts the box.
    auto screen_offset = [&](const char* id) {
        return S((std::string("(function(){var m=document.getElementById('") + id +
                  "').getScreenCTM();var b=document.getElementById('no')"
                  ".getBoundingClientRect();return [Math.round((m.e-b.x)*1e6)/1e6,"
                  "Math.round((m.f-b.y)*1e6)/1e6].join(',');})()")
                     .c_str());
    };
    assert(S("(function(){var m=document.getElementById('ni').getScreenCTM();"
             "return [m.a,m.b,m.c,m.d].map(function(v){return Math.round(v*1e6)/1e6;})"
             ".join(',');})()") == "10,0,0,10");
    assert(S("(function(){var m=document.getElementById('nr').getScreenCTM();"
             "return [m.a,m.b,m.c,m.d].map(function(v){return Math.round(v*1e6)/1e6;})"
             ".join(',');})()") == "10,0,0,10");
    assert(screen_offset("no") == "0,0");
    assert(screen_offset("ni") == "20,20");
    assert(screen_offset("nr") == "20,20");
    assert(screen_offset("ng") == "40,50");
    assert(screen_offset("ntr") == "40,50");
    // And the outer's screen matrix is still its CTM plus its own box.
    assert(S("(function(){var e=document.getElementById('no');"
             "var c=e.getCTM(),s=e.getScreenCTM(),b=e.getBoundingClientRect();"
             "return [s.e-c.e-b.x,s.f-c.f-b.y].map(function(v){"
             "return Math.round(v*1e6)/1e6;}).join(',');})()") == "0,0");

    // --- The five operations, as Chromium 158 answers them. ---
    // `m` is `r`'s matrix: 20,0,0,20,50,50.
    auto members = [&](const char* expr) {
        return S((std::string("(function(){var m=") + expr +
                  ";return [m.a,m.b,m.c,m.d,m.e,m.f].map(function(v){"
                  "return Math.round(v*1e6)/1e6;}).join(',');})()")
                     .c_str());
    };
    // inverse: 1/20 in the diagonal, and the translation divided out with
    // the sign the solve demands -- (c*f - d*e)/det and (b*e - a*f)/det.
    assert(members("document.getElementById('r').getCTM().inverse()") ==
           "0.05,0,0,0.05,-2.5,-2.5");
    // inverse of inverse, and inverse times the matrix: the identity.
    assert(members("document.getElementById('r').getCTM().inverse()"
                   ".multiply(document.getElementById('r').getCTM())") ==
           "1,0,0,1,0,0");
    // multiply post-multiplies: this then the argument.
    assert(members("document.getElementById('r').getCTM()"
                   ".multiply(document.getElementById('g').getCTM())") ==
           "400,0,0,400,1050,1050");
    // translate moves by the matrix's own scale: (1,2) at scale 20 lands at
    // (20,40) on top of the existing (50,50).
    assert(members("document.getElementById('r').getCTM().translate(1,2)") ==
           "20,0,0,20,70,90");
    // scale multiplies the linear part and leaves the translation: 20 -> 40.
    assert(members("document.getElementById('r').getCTM().scale(2)") ==
           "40,0,0,40,50,50");
    // The interface declares one argument; a second is ignored, not an error.
    assert(members("document.getElementById('r').getCTM().scale(2,3)") ==
           "40,0,0,40,50,50");
    // translate declares two; one is an error, as in Chromium.
    assert(S("(function(){try{document.getElementById('r').getCTM().translate(3);"
             "return 'ran';}catch(e){return e.name;}})()") == "TypeError");
    // rotate post-multiplies a plain quarter turn: 20,0,0,20 rotated is
    // [0,20,-20,0] to six places, with the translation unmoved.
    assert(members("document.getElementById('r').getCTM().rotate(90)") ==
           "0,20,-20,0,50,50");
    // But NOT snapped: the cosine of the quarter turn survives as 1.2e-15
    // times the scale, six significant digits of it, where the attribute
    // `transform="rotate(90)"` answers an exact zero.
    assert(S("(function(){var m=document.getElementById('r').getCTM().rotate(90);"
             "return [m.a,m.b,m.c,m.d].map(function(v){return v.toPrecision(6);})"
             ".join(',');})()") == "1.22465e-15,20.0000,-20.0000,1.22465e-15");
    // Every call answers a fresh SVGMatrix; the receiver is not written to.
    assert(S("(function(){var m=document.getElementById('r').getCTM();"
             "return m.translate(1,2)===m;})()") == "false");
    assert(S("document.getElementById('r').getCTM().inverse().constructor.name") ==
           "SVGMatrix");
    // A matrix with no inverse throws the standard's DOMException, and a
    // plain object is not a matrix to multiply with.
    assert(S("(function(){try{document.getElementById('r').getCTM().scale(0)"
             ".inverse();return 'ran';}catch(e){return e.name;}})()") ==
           "InvalidStateError");
    assert(S("(function(){try{document.getElementById('r').getCTM()"
             ".multiply({a:2,b:0,c:0,d:2,e:0,f:0});return 'ran';}"
             "catch(e){return e.name;}})()") == "TypeError");
    // The receiver's own six members are still the writable fields Phase
    // 884 measured: a method call does not disturb them.
    assert(members("document.getElementById('r').getCTM()") == "20,0,0,20,50,50");
}
