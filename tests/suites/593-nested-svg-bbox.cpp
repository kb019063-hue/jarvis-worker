// Phase 593: nested viewport boxes use the viewport, not the outer SVG.
TEST(svg_nested_viewport_boxes_use_their_own_coordinate_spaces) {
    TestPage page;
    auto S = [&](const char* code) { return page.js.eval(code).to_string(); };
    S("document.body.innerHTML='<svg id=\"root\" width=\"200\" height=\"100\" viewBox=\"0 0 20 10\">"
      "<g id=\"g\"><svg id=\"s\" x=\"2\" y=\"3\" width=\"20\" height=\"10\" transform=\"translate(100,100)\">"
      "<rect id=\"r\" x=\"10%\" y=\"20%\" width=\"30%\" height=\"40%\"/></svg></g></svg>'");
    auto box = [&](const char* id) {
        return S(("(function(){var b=document.getElementById('" + std::string(id) +
            "').getBBox();return [b.x,b.y,b.width,b.height].join(',')})()").c_str());
    };
    assert(box("r") == "2,2,6,4");
    assert(box("s") == "2,2,6,4");
    assert(box("g") == "4,5,6,4");
    assert(box("root") == "4,5,6,4");
    S("var s=document.getElementById('s');s.setAttribute('width','50%');s.setAttribute('height','50%')");
    assert(box("r") == "1,1,3,2");
    assert(box("s") == "1,1,3,2");
    assert(box("g") == "3,4,3,2");
    S("s.setAttribute('width','20');s.setAttribute('height','10');s.setAttribute('viewBox','0 0 10 10')");
    assert(box("s") == "1,2,3,4");
    assert(box("g") == "8,5,3,4");
    S("s.setAttribute('preserveAspectRatio','none')");
    assert(box("g") == "4,5,6,4");
    S("s.removeAttribute('viewBox');s.setAttribute('width','0')");
    assert(box("r") == "0,2,0,4");
    assert(box("s") == "0,0,0,0");
    assert(box("g") == "0,0,0,0");
    S("s.setAttribute('width','20');var r=document.getElementById('r');r.setAttribute('width','0')");
    assert(box("r") == "2,2,0,4");
    assert(box("s") == "0,0,0,0");
    assert(box("g") == "0,0,0,0");
    S("r.setAttribute('width','30%');r.setAttribute('transform','translate(5,6)')");
    assert(box("r") == "2,2,6,4");
    assert(box("g") == "9,11,6,4");
}
