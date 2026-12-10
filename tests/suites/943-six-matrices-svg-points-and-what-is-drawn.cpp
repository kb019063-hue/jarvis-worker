// Phase 943, finding 943: an `<svg>` has no `createSVGMatrix` or
// `createSVGPoint`, a matrix has six methods of eleven, and the
// getBoundingClientRect of what is in an `<svg>` was empty.
//
// Task 935's table, line by line: `typeof createSVGMatrix()` and
// `createSVGPoint()` answered `undefined` against the browser's
// `function`; six of the matrix's eleven methods (`scaleNonUniform`,
// `flipX`, `flipY`, `skewX`, `skewY`, `rotateFromVector`) were absent,
// every call a TypeError; `typeof DOMMatrix` was `undefined`; and
// `getBoundingClientRect` of a `<rect>` inside a nested `<svg>`, and of
// the nested `<svg>` itself, answered `0 0 0 0` against the drawn box.
//
// Every value below was measured against Chromium 158 with
// tools/conformance/verify_svg_ctm.py, which runs 100 probes against the
// same pinned reference, and with the controlled page probes recorded in
// the phase's write-up. Three things the browser settled rather than the
// prose:
//
//   1. The six methods post-multiply like the five of phase 920, and
//      `rotateFromVector` throws `InvalidAccessError` whenever either
//      component is zero -- `(0, 1)` and `(1, 0)` throw as `(0, 0)`
//      does, and a `1e-320` first component throws too, the `float`
//      conversion having zeroed it.
//   2. `getBoundingClientRect` of SVG geometry is the box of what is
//      drawn, mapped to the page: a nested `<svg>` answers the union of
//      its children (not its viewport box), an empty one its viewport's
//      origin with no size, and the outermost `<svg>` its layout box.
//   3. `createSVGMatrix` and `createSVGPoint` are SVGSVGElement's --
//      a `<rect>` throws the TypeError -- and `matrixTransform` takes an
//      SVGMatrix, a plain dictionary throwing.
TEST(a_matrix_has_six_more_methods_svg_points_and_svg_boxes) {
    TestPage page;
    auto& js = page.js;
    auto S = [&](const char* code) { return js.eval(code).to_string(); };
    auto Se = [&](const std::string& code) { return js.eval(code.c_str()).to_string(); };

    // One string literal on one line: this engine's parser does not join
    // adjacent literals across a newline, so a wrapped one would be
    // truncated rather than parsed. The page is the row's probe with an
    // explicit position (margin 0, the outer svg in an absolute div at
    // 10,20) so every box below is layout arithmetic a reader can do.
    S("document.body.innerHTML = '<div style=\"position:absolute;left:10px;top:20px\"><svg id=\"po\" width=\"200\" height=\"100\"><svg id=\"pi\" x=\"30\" y=\"40\" width=\"17\" height=\"17\"><rect id=\"pr\" x=\"1\" y=\"2\" width=\"10\" height=\"10\"/><rect id=\"prr\" x=\"1\" y=\"2\" width=\"10\" height=\"10\" transform=\"rotate(45)\"/><g id=\"pg\" transform=\"translate(5,6)\"><rect width=\"4\" height=\"4\"/></g></svg><svg id=\"pe\" x=\"120\" y=\"10\" width=\"17\" height=\"17\"></svg></svg></div><svg id=\"nw\" style=\"position:absolute;left:10px;top:20px\" width=\"400\" height=\"300\"><rect id=\"r7\" x=\"120\" y=\"10\" width=\"10\" height=\"10\" style=\"display:none\"/><rect id=\"r7b\" x=\"120\" y=\"30\" width=\"10\" height=\"10\" display=\"none\"/><g id=\"g7\" style=\"display:none\"><rect id=\"r7c\" x=\"120\" y=\"50\" width=\"10\" height=\"10\"/></g><defs id=\"d1\"><rect id=\"r10\" x=\"1\" y=\"1\" width=\"5\" height=\"5\"/></defs><clipPath id=\"cp\"><rect id=\"r11\" x=\"2\" y=\"2\" width=\"5\" height=\"5\"/></clipPath><mask id=\"mk\"><rect id=\"r12\" x=\"3\" y=\"3\" width=\"5\" height=\"5\"/></mask><pattern id=\"pt\" width=\"10\" height=\"10\"><rect id=\"r13\" x=\"4\" y=\"4\" width=\"5\" height=\"5\"/></pattern><marker id=\"mr\" markerWidth=\"10\" markerHeight=\"10\"><rect id=\"r14\" x=\"5\" y=\"5\" width=\"5\" height=\"5\"/></marker><symbol id=\"sy\" width=\"10\" height=\"10\"><rect id=\"r15\" x=\"6\" y=\"6\" width=\"5\" height=\"5\"/></symbol><rect id=\"rok\" x=\"10\" y=\"10\" width=\"10\" height=\"10\"/><use id=\"u1\" href=\"#sy\" x=\"50\" y=\"50\"/><rect id=\"rvis\" x=\"200\" y=\"10\" width=\"10\" height=\"10\" style=\"visibility:hidden\"/><g id=\"ge\"/><circle id=\"cr0\" cx=\"300\" cy=\"40\" r=\"0\"/><polygon id=\"po1\" points=\"320,40\"/><image id=\"im\" x=\"330\" y=\"40\" width=\"8\" height=\"9\"/><switch id=\"sw\"><rect x=\"345\" y=\"40\" width=\"6\" height=\"7\"/></switch></svg>';");
    assert(S("document.getElementById('pi')") != "null");

    // The six members of a matrix, as "a,b,c,d,e,f": the first four to
    // three places, the last two to two, as in the reference harness --
    // a rounded string keeps the assertion readable and stops a
    // difference in the last bit of a float from standing in for a
    // difference in the matrix.
    auto six = [&](const std::string& expr) {
        return Se("([" + expr +
                  "].map(function(v,i){var s=i<4?1000:100;return Math.round(v*s)/s;}).join(','))");
    };
    // A fresh matrix with the task's probe values: scale 20 at (50,50).
    const std::string fresh =
        "(function(){var m=document.getElementById('po').createSVGMatrix();"
        "m.a=20;m.d=20;m.e=50;m.f=50;return m;})()";

    // --- createSVGMatrix and createSVGPoint (the table's first line). ---
    assert(S("typeof document.getElementById('po').createSVGMatrix") == "function");
    assert(S("typeof document.getElementById('po').createSVGPoint") == "function");
    assert(S("(function(){var m=document.getElementById('po').createSVGMatrix();"
             "return [m.constructor.name,m.a,m.b,m.c,m.d,m.e,m.f].join(',');})()")
           == "SVGMatrix,1,0,0,1,0,0");
    // Every call answers a fresh matrix, never the same one twice.
    assert(S("(function(){var s=document.getElementById('po');"
             "return s.createSVGMatrix() !== s.createSVGMatrix();})()") == "true");
    assert(S("(function(){var p=document.getElementById('po').createSVGPoint();"
             "return [p.constructor.name,p.x,p.y].join(',');})()") == "SVGPoint,0,0");
    // The point's members are writable, and `matrixTransform` answers a
    // fresh point on the right of the matrix: (3,4) through a scale-2
    // matrix at (10,20) is (16,28), and through the identity (7,8).
    assert(S("(function(){var p=document.getElementById('po').createSVGPoint();"
             "p.x=5;p.y=2;return p.x + ',' + p.y;})()") == "5,2");
    assert(S("(function(){var p=document.getElementById('po').createSVGPoint();"
             "p.x=3;p.y=4;var m=document.getElementById('po').createSVGMatrix();"
             "m.a=2;m.d=2;m.e=10;m.f=20;var r=p.matrixTransform(m);"
             "return [r.constructor.name,r.x,r.y].join(',');})()")
           == "SVGPoint,16,28");
    assert(S("(function(){var p=document.getElementById('po').createSVGPoint();"
             "p.x=7;p.y=8;var r=p.matrixTransform(document.getElementById('po').createSVGMatrix());"
             "return r.x + ',' + r.y;})()") == "7,8");
    // Chromium 158 takes an SVGMatrix only: a dictionary is the TypeError
    // the brand check names, and a `<rect>` has no factory at all.
    assert(S("(function(){var p=document.getElementById('po').createSVGPoint();"
             "try{p.matrixTransform({a:1,d:1});return 'no';}catch(e){return e.name;}})()") == "TypeError");
    assert(S("(function(){try{document.getElementById('pr').createSVGMatrix();"
             "return 'no';}catch(e){return e.name;}})()") == "TypeError");

    // --- The six methods (the table's second line). ---
    // Each post-multiplies, as the five of phase 920 do: the matrix then
    // the argument, so the scale-20 matrix keeps its own scale in the
    // result.
    auto call = [&](const char* method, const char* args) {
        return Se("[" + fresh + "." + method + "(" + args + ").a, " + fresh + "." + method +
                  "(" + args + ").b, " + fresh + "." + method + "(" + args + ").c, " + fresh +
                  "." + method + "(" + args + ").d, " + fresh + "." + method + "(" + args +
                  ").e, " + fresh + "." + method + "(" + args + ").f]");
    };
    assert(six(call("scaleNonUniform", "2,3")) == "40,0,0,60,50,50");
    assert(six(call("flipX", "")) == "-20,0,0,20,50,50");
    assert(six(call("flipY", "")) == "20,0,0,-20,50,50");
    // skewX(30) shears x by tan(30 degrees) times y: 20 * 0.57735 = 11.547.
    assert(six(call("skewX", "30")) == "20,0,11.547,20,50,50");
    assert(six(call("skewY", "30")) == "20,11.547,0,20,50,50");
    // rotateFromVector(3,4) turns by atan2(4,3): the 3-4-5 direction,
    // cosine 0.6 and sine 0.8 times the scale 20.
    assert(six(call("rotateFromVector", "3,4")) == "12,16,-16,12,50,50");
    // A zero component has no direction to rotate from: Chromium 158
    // throws the InvalidAccessError for (0,1) as for (0,0), and for a
    // first component of 1e-320 that the float conversion zeroes.
    auto rfv = [&](const char* args) {
        return Se("(function(){try{var m=" + fresh + ".rotateFromVector(" + args +
                  ");return [m.a,m.b,m.c,m.d,m.e,m.f].map(function(v,i)"
                  "{var s=i<4?1000:100;return Math.round(v*s)/s;}).join(',');}"
                  "catch(e){return e.name;}})()");
    };
    assert(rfv("0,1") == "InvalidAccessError");
    assert(rfv("1,0") == "InvalidAccessError");
    assert(rfv("0,0") == "InvalidAccessError");
    assert(rfv("1e-320,1") == "InvalidAccessError");
    // `function.length` is the number of arguments the method demands:
    // the two flips take none, scaleNonUniform both of its factors, the
    // skews their angle, rotateFromVector its vector.
    auto length = [&](const char* name) {
        return S((std::string("document.getElementById('po').createSVGMatrix().") + name + ".length")
                     .c_str());
    };
    assert(length("flipX") == "0");
    assert(length("flipY") == "0");
    assert(length("scaleNonUniform") == "2");
    assert(length("skewX") == "1");
    assert(length("skewY") == "1");
    assert(length("rotateFromVector") == "2");

    // --- DOMMatrix (the table's third line, and its construction). ---
    assert(S("typeof DOMMatrix") == "function");
    assert(S("(function(){var m=new DOMMatrix();"
             "return [m.a,m.b,m.c,m.d,m.e,m.f,m.is2D].join(',');})()") == "1,0,0,1,0,0,true");
    assert(S("(function(){var m=new DOMMatrix([1,2,3,4,5,6]);"
             "return [m.a,m.b,m.c,m.d,m.e,m.f].join(',');})()") == "1,2,3,4,5,6");
    assert(S("(function(){var m=DOMMatrix.fromMatrix({a:2,b:0,c:0,d:2,e:5,f:6});"
             "return [m.a,m.b,m.c,m.d,m.e,m.f,m instanceof DOMMatrix].join(',');})()")
           == "2,0,0,2,5,6,true");
    // The shared operations answer the class they were called on.
    assert(S("(function(){var m=new DOMMatrix([1,0,0,1,0,0]).translate(1,2);"
             "return [m.a,m.b,m.c,m.d,m.e,m.f,m.is2D,m instanceof DOMMatrix].join(',');})()")
           == "1,0,0,1,1,2,true,true");
    // A sixteen-number sequence is row-major m11..m44 whose 2D members
    // are m11, m12, m21, m22, m41, m42 -- and which Chromium 158 answers
    // as not 2D. Other lengths are the TypeError WebIDL names, and so is
    // calling the interface without `new`.
    assert(S("(function(){var m=new DOMMatrix([1,0,0,0,0,1,0,0,0,0,1,0,5,6,0,1]);"
             "return [m.a,m.b,m.c,m.d,m.e,m.f,m.is2D].join(',');})()") == "1,0,0,1,5,6,false");
    assert(S("(function(){try{new DOMMatrix([1,2,3]);return 'no';}"
             "catch(e){return e.name;}})()") == "TypeError");
    assert(S("(function(){try{DOMMatrix([1,0,0,1,0,0]);return 'no';}"
             "catch(e){return e.name;}})()") == "TypeError");

    // --- getBoundingClientRect (the table's fourth line). ---
    // The outer `<svg>` is layout: the div puts it at (10,20) and it is
    // 200x100, as the browser answers.
    auto box = [&](const char* id) {
        return Se("([document.getElementById('" + std::string(id) +
                  "').getBoundingClientRect()].map(function(r)"
                  "{return [r.x,r.y,r.width,r.height].map(function(v)"
                  "{return Math.round(v*100)/100;}).join(',');})[0])");
    };
    assert(box("po") == "10,20,200,100");
    // The rect's drawn box: the outer's (10,20), the nested's (30,40),
    // the rect's own (1,2) -- the task table's `41 62 10 10`.
    assert(box("pr") == "41,62,10,10");
    // The nested `<svg>` answers the union of what is drawn in it: the
    // rect, the same rect turned a quarter of a turn about the origin
    // (x from -7.778 to 11), and the `g`'s rect at (5,6).
    assert(box("pi") == "32.22,62,18.78,14.26");
    assert(box("prr") == "32.22,62.12,14.14,14.14");
    assert(box("pg") == "45,66,4,4");
    // An empty nested `<svg>` answers its viewport's origin with no
    // size: (10+120, 20+10), not an empty box at the page's corner.
    assert(box("pe") == "130,30,0,0");

    // --- What is not rendered has no box (the landing session's trial). ---
    // The trial of this pull request sent it back for two elements that
    // gained a box where Chromium 158 and main answer `0 0 0 0`: a rect
    // with `display: none`, and a rect in `<defs>`. The rule the browser
    // answers is wider than the two — `display` in the attribute as in
    // the style, an ancestor's `display` counting for its children, the
    // containers nothing draws from (`defs`, `symbol`, `clipPath`,
    // `mask`, `pattern`, `marker`) — and `visibility: hidden` keeps its
    // box, all measured against the pinned reference on this page. The
    // second svg sits at the same (10, 20) the trial's page put its
    // svg at, so the numbers are the trial's.
    assert(box("r7") == "0,0,0,0");
    assert(box("r7b") == "0,0,0,0");
    assert(box("r7c") == "0,0,0,0");
    assert(box("r10") == "0,0,0,0");
    assert(box("r11") == "0,0,0,0");
    assert(box("r12") == "0,0,0,0");
    assert(box("r13") == "0,0,0,0");
    assert(box("r14") == "0,0,0,0");
    assert(box("r15") == "0,0,0,0");
    assert(box("rok") == "20,30,10,10");
    assert(box("u1") == "66,76,5,5");

    // --- No argument is a TypeError, not an absent slot (send-back #2). ---
    // The landing session's second trial of this pull request called the
    // matrix methods with no argument and this engine ended on the spot
    // (exit 139): `multiply` read `args[0]` past an empty list, undefined
    // behaviour where Chromium 158 throws TypeError. Every method under no
    // argument throws there, a wrong kind of argument throws, and too many
    // arguments are ignored.
    auto throws = [&](const std::string& expr) {
        return Se("(function(){try{" + expr + ";return 'no';}catch(e){return e.name;}})()");
    };
    const std::string M = "document.getElementById('po').createSVGMatrix()";
    assert(throws(M + ".multiply()") == "TypeError");
    assert(throws(M + ".multiply('x')") == "TypeError");
    assert(throws(M + ".multiply(null)") == "TypeError");
    assert(throws(M + ".multiply(undefined)") == "TypeError");
    assert(throws(M + ".translate()") == "TypeError");
    assert(throws(M + ".scale()") == "TypeError");
    assert(throws(M + ".rotate()") == "TypeError");
    assert(throws(M + ".skewX()") == "TypeError");
    assert(throws(M + ".rotateFromVector()") == "TypeError");
    assert(throws(M + ".scaleNonUniform()") == "TypeError");
    assert(throws("document.getElementById('po').createSVGPoint().matrixTransform()") == "TypeError");
    assert(throws("document.getElementById('po').createSVGPoint().matrixTransform(null)") == "TypeError");
    assert(throws("document.getElementById('po').createSVGPoint().matrixTransform(5)") == "TypeError");
    assert(call("inverse", "1,2") == call("inverse", ""));
    assert(call("scaleNonUniform", "2,3,9") == call("scaleNonUniform", "2,3"));
    // The members take a finite double: 'x', NaN and Infinity are the
    // TypeError, '5' converts and null is 0. DOMMatrix, whose members are
    // unrestricted, stores the NaN instead.
    assert(throws(M + ".a='x'") == "TypeError");
    assert(throws(M + ".a=NaN") == "TypeError");
    assert(throws(M + ".a=Infinity") == "TypeError");
    assert(Se("(function(){var m=" + M + ";m.a='5';return String(m.a);})()") == "5");
    assert(Se("(function(){var m=" + M + ";m.a=null;return String(m.a);})()") == "0");
    assert(throws("var p=document.getElementById('po').createSVGPoint();p.x='a'") == "TypeError");
    assert(Se("(function(){var p=document.getElementById('po').createSVGPoint();"
              "p.x='5';return String(p.x);})()") == "5");
    assert(Se("(function(){var m=new DOMMatrix();m.a=NaN;return String(m.a);})()") == "NaN");

    // The third send-back: the methods read the same one place — a value
    // that is not a finite number after conversion is the TypeError the
    // browser names, and DOMMatrix, unrestricted, keeps the NaN.
    assert(throws(M + ".scale('x')") == "TypeError");
    assert(throws(M + ".scale(NaN)") == "TypeError");
    assert(throws(M + ".scale(Infinity)") == "TypeError");
    assert(throws(M + ".scale({})") == "TypeError");
    assert(throws(M + ".rotate(undefined)") == "TypeError");
    assert(throws(M + ".rotate('x')") == "TypeError");
    assert(throws(M + ".skewX({})") == "TypeError");
    assert(throws(M + ".skewY(Infinity)") == "TypeError");
    assert(throws(M + ".translate(" + M + "," + M + ")") == "TypeError");
    assert(throws(M + ".scaleNonUniform(" + M + "," + M + ")") == "TypeError");
    assert(throws(M + ".rotateFromVector(" + M + "," + M + ")") == "TypeError");
    // The fourth send-back: an argument is a float, and the check is on
    // the float after the narrowing — 1e39 is a finite double that is no
    // finite float, and Chromium 158 throws for it in every method and
    // in the point's members, while what fits still converts.
    assert(throws(M + ".translate(1e39,1)") == "TypeError");
    assert(throws(M + ".translate(1,1e39)") == "TypeError");
    assert(throws(M + ".scale(1e39)") == "TypeError");
    assert(throws(M + ".scaleNonUniform(1e39,1)") == "TypeError");
    assert(throws(M + ".rotate(1e39)") == "TypeError");
    assert(throws(M + ".rotateFromVector(1e39,1)") == "TypeError");
    assert(throws(M + ".skewX(1e39)") == "TypeError");
    assert(throws(M + ".skewY(1e39)") == "TypeError");
    assert(throws("var p=document.getElementById('po').createSVGPoint();p.x=1e39") == "TypeError");
    assert(throws("var p=document.getElementById('po').createSVGPoint();p.y=1e39") == "TypeError");
    assert(Se("(function(){var m=" + M + ".scale(3e38);return isFinite(m.a);})()") == "true");
    assert(Se("(function(){var m=" + M + ".scale(1e-50);return [m.a,m.d].join(',');})()") == "0,0");
    // The fifth send-back: the test is on the double before the
    // narrowing — whatever is larger in size than the largest float
    // throws, also where rounding would bring it down to that float,
    // while the largest float itself is taken.
    assert(throws(M + ".scale(3.4028235e38)") == "TypeError");
    assert(throws(M + ".scale('3.4028235e38')") == "TypeError");
    assert(throws(M + ".scale(3.4028235677973362e38)") == "TypeError");
    assert(throws(M + ".scale(-3.4028235677973362e38)") == "TypeError");
    assert(throws(M + ".scale(3.4028235677973366e38)") == "TypeError");
    assert(throws(M + ".translate(3.4028235e38,1)") == "TypeError");
    assert(throws(M + ".skewY(3.4028235e38)") == "TypeError");
    assert(throws("var p=document.getElementById('po').createSVGPoint();p.x=3.4028235e38") == "TypeError");
    assert(throws("var p=document.getElementById('po').createSVGPoint();p.y=3.4028235e38") == "TypeError");
    assert(Se("(function(){var m=" + M + ".scale(3.4028234663852886e38);return String(m.a);})()")
           == "3.4028234663852886e+38");
    assert(Se("(function(){var n=0;var vo={valueOf:function(){n++;return 1;}};"
              "try{" + M + ".translate(3.4028235e38,vo);}catch(e){}return String(n);})()") == "0");

    // A matrix's own members are doubles in the browser and take 1e39
    // without a throw; the float storage behind that is the gap the
    // phase records, so only the throw side is pinned here.
    assert(Se("(function(){var m=" + M + ";m.a=1e39;return 'took';})()") == "took");

    // What converts still converts: a numeric string, null and true.
    assert(six(call("scale", "'5'")) == "100,0,0,100,50,50");
    assert(six(call("scale", "null")) == "0,0,0,0,50,50");
    assert(six(call("rotate", "'90'")) == "0,20,-20,0,50,50");

    // --- What getBBox answers, next to what getBoundingClientRect does. ---
    auto bbox = [&](const char* id) {
        return Se("([document.getElementById('" + std::string(id) +
                  "').getBBox()].map(function(r)"
                  "{return [r.x,r.y,r.width,r.height].map(function(v)"
                  "{return Math.round(v*100)/100;}).join(',');})[0])");
    };
    // display: none empties the box -- in the attribute as in the style --
    // while visibility: hidden keeps it, and a rect inside a hidden <g>
    // still measures: Chromium 158 answers the content there, because a
    // <g>'s own display never counts in getBBox (the trial's page showed
    // this engine zeroing it).
    assert(bbox("r7") == "0,0,0,0");
    assert(bbox("r7b") == "0,0,0,0");
    assert(bbox("r7c") == "120,50,10,10");
    assert(bbox("rvis") == "200,10,10,10");
    // The containers answer their content when asked directly -- a rect
    // standing in one answers its own geometry either way.
    assert(bbox("d1") == "1,1,5,5");
    assert(bbox("r10") == "1,1,5,5");
    assert(bbox("r11") == "2,2,5,5");
    assert(bbox("sy") == "6,6,5,5");
    assert(bbox("r15") == "6,6,5,5");
    assert(bbox("sw") == "345,40,6,7");
    assert(bbox("im") == "330,40,8,9");
    // Degenerate geometry keeps its place: a r=0 circle its centre, a
    // one-point polygon its point; an empty <g> has no box at all.
    assert(bbox("cr0") == "300,40,0,0");
    assert(bbox("po1") == "320,40,0,0");
    assert(bbox("ge") == "0,0,0,0");
    // getBoundingClientRect of the same set: empty geometry is the
    // viewport's origin on the page -- (10,20), not the document's corner
    // -- degenerate geometry maps its point, and what is never drawn
    // answers 0,0,0,0.
    assert(box("ge") == "10,20,0,0");
    assert(box("cr0") == "310,60,0,0");
    assert(box("po1") == "330,60,0,0");
    assert(box("im") == "340,60,8,9");
    assert(box("sw") == "355,60,6,7");
    assert(box("d1") == "0,0,0,0");
    assert(box("sy") == "0,0,0,0");
    assert(box("g7") == "0,0,0,0");
}
