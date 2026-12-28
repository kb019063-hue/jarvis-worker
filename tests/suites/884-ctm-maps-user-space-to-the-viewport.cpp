// Phase 884, finding 884: getCTM() and getScreenCTM() did not exist.
//
// Phase 374 gave the SVG element objects their interfaces and Phase 433 gave
// SVGGraphicsElement a getBBox() that reads the renderer's own geometry. The
// two members that say *where* that geometry sits were still absent, so every
// call threw:
//
//   svg.getCTM()          TypeError: getCTM is not a function
//   g.getCTM()            TypeError: getCTM is not a function
//   rect.getScreenCTM()   TypeError: getScreenCTM is not a function
//   typeof SVGMatrix      undefined
//
// SVG 2 §5.13.4 makes getCTM() the matrix from an element's user space to its
// nearest `<svg>` ancestor's viewport coordinate system, and getScreenCTM() the
// same matrix including the viewport's place on the page. The values here were
// taken from the pinned headless Chromium; jsdom has no getCTM at all, so
// Chromium is the only reference this engine can be measured against.
//
// Two things the browser decided, rather than the prose:
//
//   1. §5.13.4 reads as though an element's own transform were excluded. It is
//      included: a `g` with `transform="translate(5,5) scale(2)"` answers
//      [20,0,0,20,50,50], not the root's [10,0,0,10,0,0]. Only the root
//      `<svg>`'s own transform is outside the space it defines.
//   2. A quarter turn is exact. Chromium answers [0,1,-1,0] for rotate(90) and
//      [-1,0,0,-1] for rotate(180), where cosine and sine of the radian leave
//      6.1e-17 behind; but rotate(89.9999) still answers its 1.73e-6. So it is
//      the axis-aligned case that is special, not a tolerance.
//
// The matrix is the one the painter composes: svg_element_ctm() walks the same
// ancestor chain and calls the same parse_svg_transform() and
// compute_viewbox_matrix() the renderer does, so a page and the painter cannot
// drift apart.
TEST(ctm_maps_user_space_to_the_viewport) {
    TestPage page;
    auto& js = page.js;
    auto S = [&](const char* code) { return js.eval(code).to_string(); };

    // Each of these is one string literal on one line: this engine's parser does
    // not join adjacent literals across a newline, so a wrapped one would be
    // truncated rather than parsed.
    S("document.body.innerHTML = '<svg id=\"s\" width=\"200\" height=\"100\" viewBox=\"0 0 20 10\"><g id=\"g\" transform=\"translate(5,5) scale(2)\"><rect id=\"r\" x=\"1\" y=\"2\" width=\"3\" height=\"4\"/><g id=\"nest\" transform=\"rotate(90)\"><rect id=\"r2\" width=\"1\" height=\"1\"/></g></g></svg>';");
    assert(S("document.getElementById('r')") != "null");

    // The six members, as "a,b,c,d,e,f", to six places. A rounded string keeps
    // the assertion readable and stops a difference in the last bit of a float
    // from standing in for a difference in the matrix.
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

    // --- The method exists and answers the interface, not a bare object. ---
    assert(S("typeof document.getElementById('r').getCTM") == "function");
    assert(S("typeof document.getElementById('r').getScreenCTM") == "function");
    assert(S("typeof SVGMatrix") == "function");
    assert(S("document.getElementById('r').getCTM() instanceof SVGMatrix") == "true");
    assert(S("Object.prototype.toString.call(document.getElementById('r').getCTM())") ==
           "[object SVGMatrix]");
    assert(S("document.getElementById('r').getCTM().constructor.name") == "SVGMatrix");

    // --- The root: the view box scaling, and nothing else. ---
    // 200x100 for a 20x10 view box is ten units to the pixel in both directions.
    // The root's own coordinate system is the one it defines, so its own
    // transform is not part of what it reports.
    assert(ctm("s") == "10,0,0,10,0,0");

    // --- An element's own transform IS included, and so are its ancestors'. ---
    // translate(5,5) then scale(2) puts user space at x20 with origin 50,50.
    assert(ctm("g") == "20,0,0,20,50,50");
    assert(ctm("r") == "20,0,0,20,50,50");
    // rotate(90) under that: exact zeroes, not cosine of pi/2's 6.1e-17.
    assert(ctm("nest") == "0,20,-20,0,50,50");
    assert(ctm("r2") == "0,20,-20,0,50,50");

    // --- A view box that does not match the box keeps its aspect ratio. ---
    // The default is xMidYMid meet, not a stretch: 400x100 for a 20x10 view box
    // is scale 10 both ways, and the 200 pixels left over are split evenly, so
    // the origin sits at x=100. Chromium agrees on all four numbers.
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"st\" width=\"400\" height=\"100\" viewBox=\"0 0 20 10\"><g id=\"stg\" transform=\"translate(1,2)\"><rect width=\"1\" height=\"1\"/></g></svg>');");
    assert(ctm("st") == "10,0,0,10,100,0");
    assert(ctm("stg") == "10,0,0,10,110,20");

    // --- preserveAspectRatio="none" is the one that stretches. ---
    // The same view box and box, told not to keep the ratio: 20 across and 10
    // down, so translate(1,2) lands at 20,20.
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"nn\" width=\"400\" height=\"100\" viewBox=\"0 0 20 10\" preserveAspectRatio=\"none\"><g id=\"nng\" transform=\"translate(1,2)\"><rect width=\"1\" height=\"1\"/></g></svg>');");
    assert(ctm("nng") == "20,0,0,10,20,20");

    // --- preserveAspectRatio is honoured. ---
    // A 100x100 view box in a 400x200 window is scale 2, centred: xMidYMid puts
    // its origin at x=100, y=0.
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"pa\" width=\"400\" height=\"200\" viewBox=\"0 0 100 100\" preserveAspectRatio=\"xMidYMid meet\"><g id=\"pag\"><rect width=\"1\" height=\"1\"/></g></svg>');");
    assert(ctm("pag") == "2,0,0,2,100,0");

    // --- A quarter turn is exact; any other angle is its cosine and sine. ---
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"t\" width=\"1000\" height=\"1000\"></svg>');");
    auto turn = [&](const char* deg) {
        S((std::string("var tg=document.createElementNS('http://www.w3.org/2000/svg','g');"
                       "tg.setAttribute('transform','rotate(") +
           deg + ")');document.getElementById('t').appendChild(tg);")
              .c_str());
        return S("(function(){var m=tg.getCTM();return [m.a,m.b,m.c,m.d].map(function(v){"
                 "return Math.round(v*1e6)/1e6;}).join(',');})()");
    };
    assert(turn("0") == "1,0,0,1");
    assert(turn("90") == "0,1,-1,0");
    assert(turn("180") == "-1,0,0,-1");
    assert(turn("270") == "0,-1,1,0");
    assert(turn("360") == "1,0,0,1");
    // 89.9999 of a degree is not a quarter turn and must not be snapped to one:
    // its sine is 0.9999999999985018 and its cosine 1.7310547e-6.
    assert(turn("89.9999") == "0.000002,1,-1,0.000002");
    // A right angle reached from the negative direction is the same right angle.
    assert(turn("-90") == "0,-1,1,0");
    assert(turn("450") == "0,1,-1,0");

    // --- A skew is applied, not dropped. ---
    // skewX(20) leaves a alone and puts tan(20 degrees) in c.
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"k\" width=\"100\" height=\"100\"><rect id=\"kr\" width=\"10\" height=\"10\" transform=\"skewX(20)\"/></svg>');");
    assert(S("(function(){var m=document.getElementById('kr').getCTM();"
             "return Math.round(m.c*1e6)/1e6 + ',' + m.a + ',' + m.b + ',' + m.d;})()") ==
           "0.36397,1,0,1");

    // --- matrix() is the matrix it spells. ---
    S("document.body.insertAdjacentHTML('beforeend', '<svg id=\"mx\" width=\"100\" height=\"100\"><g id=\"mxg\" transform=\"matrix(1,2,3,4,5,6)\"><rect width=\"1\" height=\"1\"/></g></svg>');");
    assert(ctm("mxg") == "1,2,3,4,5,6");

    // --- getScreenCTM is getCTM plus the viewport's place on the page. ---
    // An element inside an SVG has no layout box; the `<svg>` root does, and its
    // client box is the offset. So the difference between the two matrices is
    // exactly that box, which is what a browser's answer is made of.
    const std::string box = S("(function(){var r=document.getElementById('s')"
                              ".getBoundingClientRect();return [r.x,r.y].join(',');})()");
    const std::string difference =
        S("(function(){var e=document.getElementById('r');"
          "var c=e.getCTM(),s=e.getScreenCTM();"
          "return [s.e-c.e,s.f-c.f].join(',');})()");
    assert(difference == box);
    assert(screen("r") != ctm("r"));

    // The linear part is the same matrix; only the translation moves.
    assert(S("(function(){var e=document.getElementById('g');"
             "var c=e.getCTM(),s=e.getScreenCTM();"
             "return [c.a,c.b,c.c,c.d].join(',')==[s.a,s.b,s.c,s.d].join(',');})()") ==
           "true");

    // --- Detached: no viewport, so the identity. ---
    // An element created but never inserted has no coordinate system to be
    // measured against. Chromium answers the identity matrix rather than null,
    // for a lone `rect` and for a `g` inside a detached `svg` alike, and this
    // answers what the browser answers: the transform it carries is not part of
    // a space that does not exist yet.
    S("var lone=document.createElementNS('http://www.w3.org/2000/svg','rect');");
    assert(S("(function(){var m=lone.getCTM();return [m.a,m.b,m.c,m.d,m.e,m.f].join(',');})()") ==
           "1,0,0,1,0,0");
    assert(S("(function(){var m=lone.getScreenCTM();return [m.a,m.d,m.e,m.f].join(',');})()") ==
           "1,1,0,0");
    S("var orphanSvg=document.createElementNS('http://www.w3.org/2000/svg','svg');"
      "var orphanG=document.createElementNS('http://www.w3.org/2000/svg','g');"
      "orphanG.setAttribute('transform','translate(3,4)');orphanSvg.appendChild(orphanG);");
    assert(S("(function(){var m=orphanG.getCTM();return [m.a,m.d,m.e,m.f].join(',');})()") ==
           "1,1,0,0");

    // --- The members are writable on the instance, as Chromium's are. ---
    // SVG 2 §7.6 removed the mutators; it did not make the six fields readonly,
    // and Chromium's `m.a = 99` reads back 99. A fresh call answers the computed
    // matrix again, so a write is a write to the object the page holds.
    S("var probe=document.getElementById('r').getCTM();");
    assert(S("probe.a") == "20");
    assert(S("probe.f") == "50");
    S("probe.a = 99;");
    assert(S("probe.a") == "99");
    assert(ctm("r") == "20,0,0,20,50,50");
    assert(S("typeof Object.getOwnPropertyDescriptor(SVGMatrix.prototype,'a').get") ==
           "function");
    assert(S("typeof Object.getOwnPropertyDescriptor(SVGMatrix.prototype,'a').set") ==
           "function");
    // Reading a member off the prototype itself is not an SVGMatrix, so the
    // getter refuses it -- the same brand check SVGRect's members make.
    assert(S("(function(){try{SVGMatrix.prototype.a;return 'read';}"
             "catch(e){return e.name;}})()") == "TypeError");
}
