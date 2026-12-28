// Phase 883, finding 883: a local Canvas SVG filter may contain one bounded
// feOffset, while unsupported offset forms reject the whole assignment.
TEST(canvas_filter_svg_offset_shifts_pixels_and_rejects_unsupported_forms) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var svgNS = 'http://www.w3.org/2000/svg';
        var svg = document.createElementNS(svgNS, 'svg');
        function makeFilter(id, tag, attrs) {
            var filter = document.createElementNS(svgNS, 'filter');
            filter.setAttribute('id', id);
            var primitive = document.createElementNS(svgNS, tag);
            for (var name in attrs) primitive.setAttribute(name, attrs[name]);
            filter.appendChild(primitive);
            svg.appendChild(filter);
        }
        makeFilter('positive', 'feOffset', {dx: '3', dy: '2', in: 'SourceGraphic'});
        makeFilter('longShift', 'feOffset', {dx: '1048575', dy: '2'});
        makeFilter('negative', 'feOffset', {dx: '-2', dy: '-1'});
        makeFilter('zero', 'feOffset', {});
        makeFilter('fractional', 'feOffset', {dx: '1.5'});
        makeFilter('outOfRange', 'feOffset', {dx: '2147483648'});
        makeFilter('badInput', 'feOffset', {dx: '1', in: 'BackgroundImage'});
        makeFilter('badOutput', 'feOffset', {dx: '1', result: 'moved'});
        var badFilterAttribute = document.createElementNS(svgNS, 'filter');
        badFilterAttribute.setAttribute('id', 'badFilterAttribute');
        badFilterAttribute.setAttribute('x', '0');
        badFilterAttribute.appendChild(document.createElementNS(svgNS, 'feOffset'));
        svg.appendChild(badFilterAttribute);
        var chain = document.createElementNS(svgNS, 'filter');
        chain.setAttribute('id', 'chain');
        chain.appendChild(document.createElementNS(svgNS, 'feOffset'));
        chain.appendChild(document.createElementNS(svgNS, 'feOffset'));
        svg.appendChild(chain);
        document.body.appendChild(svg);

        var canvas = document.createElement('canvas');
        canvas.width = 20;
        canvas.height = 16;
        document.body.appendChild(canvas);
        var ctx = canvas.getContext('2d');
        ctx.fillStyle = '#ff0000';
    )JS");

    js.eval("ctx.filter = 'url(#positive)';");
    assert(js.eval("ctx.filter").to_string() == "url(#positive)");
    js.eval("ctx.fillRect(2, 3, 3, 2);");
    assert(js.eval("ctx.getImageData(2, 3, 1, 1).data[3]").to_string() == "0");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[3]").to_string() == "255");
    assert(js.eval("ctx.getImageData(7, 6, 1, 1).data[3]").to_string() == "255");
    assert(js.eval("ctx.getImageData(8, 6, 1, 1).data[3]").to_string() == "0");

    // A source more than a million pixels off-canvas still lands exactly,
    // without allocating a million-pixel-wide intermediate plane.
    js.eval("ctx.filter = 'url(#longShift)'; ctx.clearRect(0, 0, 20, 16); "
            "ctx.fillRect(-1048575, 1, 1, 1);");
    assert(js.eval("ctx.getImageData(0, 3, 1, 1).data[3]").to_string() == "255");

    js.eval("ctx.filter = 'url(#negative)'; ctx.clearRect(0, 0, 20, 16); "
            "ctx.fillRect(5, 5, 2, 2);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[3]").to_string() == "0");
    assert(js.eval("ctx.getImageData(3, 4, 1, 1).data[3]").to_string() == "255");
    assert(js.eval("ctx.getImageData(4, 5, 1, 1).data[3]").to_string() == "255");

    js.eval("ctx.filter = 'url(#zero)'; ctx.clearRect(0, 0, 20, 16); "
            "ctx.fillRect(1, 2, 1, 1);");
    assert(js.eval("ctx.getImageData(1, 2, 1, 1).data[3]").to_string() == "255");

    // A malformed or unsupported filter is rejected as a whole value and does
    // not replace the active offset filter.
    js.eval("ctx.filter = 'url(#positive)';");
    for (const char* bad : {"fractional", "outOfRange", "badInput", "badOutput", "badFilterAttribute",
                            "chain", "missing"}) {
        js.eval(std::string("ctx.filter = 'url(#") + bad + ")';");
        assert(js.eval("ctx.filter").to_string() == "url(#positive)");
    }
    js.eval("ctx.clearRect(0, 0, 20, 16); ctx.fillRect(6, 5, 1, 1);");
    assert(js.eval("ctx.getImageData(6, 5, 1, 1).data[3]").to_string() == "0");
    assert(js.eval("ctx.getImageData(9, 7, 1, 1).data[3]").to_string() == "255");
}
