// Phase 930, finding 930: a local Canvas SVG filter may contain one bounded
// feFlood, which paints the whole filter region in one colour and never reads
// its input; unsupported flood forms reject the whole assignment.
//
// Every constant here was measured against Chromium 158 rather than taken from
// the spec's prose, because "ignores its input" could have meant "paints only
// where the source was opaque": with `feFlood` in force a `fillRect(2,2,4,4)`
// answers the flood colour at the rect *and* at the far corner, so the source
// is not read at all. The semi-transparent case is a measured rule too -- see
// the comment on the premultiplied round trip in src/render/Canvas2D.cpp.
TEST(canvas_filter_svg_flood_fills_the_region_and_rejects_unsupported_forms) {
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
        makeFilter('green', 'feFlood', { 'flood-color': '#00ff00' });
        makeFilter('half', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': '0.5' });
        makeFilter('default', 'feFlood', {});
        makeFilter('named', 'feFlood', { 'flood-color': 'rebeccapurple' });
        makeFilter('alphaColour', 'feFlood', { 'flood-color': '#11223344' });
        makeFilter('rgbColour', 'feFlood', { 'flood-color': 'rgb(10,20,30)' });
        makeFilter('zeroOpacity', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': '0' });
        makeFilter('fullOpacity', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': '1' });
        makeFilter('sourceIn', 'feFlood', { 'flood-color': '#00ff00', 'in': 'SourceGraphic' });
        makeFilter('badColour', 'feFlood', { 'flood-color': 'notacolour' });
        makeFilter('opacityHigh', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': '2' });
        makeFilter('opacityNegative', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': '-1' });
        makeFilter('opacityWord', 'feFlood', { 'flood-color': '#00ff00', 'flood-opacity': 'abc' });
        makeFilter('badInput', 'feFlood', { 'flood-color': '#00ff00', 'in': 'BackgroundImage' });
        makeFilter('badOutput', 'feFlood', { 'flood-color': '#00ff00', 'result': 'painted' });
        var badFilterAttribute = document.createElementNS(svgNS, 'filter');
        badFilterAttribute.setAttribute('id', 'badFilterAttribute');
        badFilterAttribute.setAttribute('x', '0');
        badFilterAttribute.appendChild(document.createElementNS(svgNS, 'feFlood'));
        svg.appendChild(badFilterAttribute);
        var chain = document.createElementNS(svgNS, 'filter');
        chain.setAttribute('id', 'chain');
        chain.appendChild(document.createElementNS(svgNS, 'feFlood'));
        chain.appendChild(document.createElementNS(svgNS, 'feFlood'));
        svg.appendChild(chain);
        document.body.appendChild(svg);

        var canvas = document.createElement('canvas');
        canvas.width = 10;
        canvas.height = 10;
        document.body.appendChild(canvas);
        var ctx = canvas.getContext('2d');
        // Red, so that a pixel the flood did not paint cannot be mistaken for
        // one it did: green is never in the source.
        ctx.fillStyle = '#ff0000';
    )JS");

    // A flood paints the whole region: the middle of the source rectangle and
    // the far corner, which the source never covered, answer the same colour.
    js.eval("ctx.filter = 'url(#green)';");
    assert(js.eval("ctx.filter").to_string() == "url(#green)");
    js.eval("ctx.fillRect(2, 2, 4, 4);");
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[0]").to_string() == "0");
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[1]").to_string() == "255");
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[3]").to_string() == "255");
    assert(js.eval("ctx.getImageData(9, 9, 1, 1).data[0]").to_string() == "0");
    assert(js.eval("ctx.getImageData(9, 9, 1, 1).data[1]").to_string() == "255");
    assert(js.eval("ctx.getImageData(9, 9, 1, 1).data[3]").to_string() == "255");
    // Not the red source anywhere: the input is discarded, not blended.
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[0]").to_string() == "0");

    // Half opacity: the flood's alpha is 128, and the red source does not show
    // through it, which is what "discards its input" means for a translucent
    // flood.
    js.eval("ctx.filter = 'url(#half)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(2, 2, 4, 4);");
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[3]").to_string() == "128");
    assert(js.eval("ctx.getImageData(4, 4, 1, 1).data[0]").to_string() == "0");
    assert(js.eval("ctx.getImageData(9, 9, 1, 1).data[3]").to_string() == "128");

    // No flood-color at all: the initial black, fully opaque.
    js.eval("ctx.filter = 'url(#default)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[0]").to_string() == "0");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[1]").to_string() == "0");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[2]").to_string() == "0");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[3]").to_string() == "255");

    // The full CSS <color> grammar reaches flood-color, named colours included.
    js.eval("ctx.filter = 'url(#named)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[0]").to_string() == "102");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[1]").to_string() == "51");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[2]").to_string() == "153");
    js.eval("ctx.filter = 'url(#rgbColour)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[0]").to_string() == "10");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[1]").to_string() == "20");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[2]").to_string() == "30");

    // A colour that carries its own alpha does not survive the filter graph
    // unchanged, and this is the most interesting number in the phase: Chromium
    // answers #11223344 as [19,34,*], never [17,34,51]. Twenty colours across
    // four alphas were measured, and the rule that reproduces all 60 channels
    // is the premultiplied round trip in src/render/Canvas2D.cpp:
    // `round(round(c*a/255)*255/a)`, which gives 17->19, 34->34, 51->53.
    //
    // The blue channel is deliberately *not* asserted as Chromium's, because
    // Chromium does not answer one number for it: the same flood is 52 at
    // (0,0) and 53 at (5,5) in the same image, which is its own dithering and
    // not a rule a deterministic engine can follow. What this asserts is that
    // the channel moved off its source value by the rule fitted to 60 points,
    // not that it matches one dithered pixel.
    js.eval("ctx.filter = 'url(#alphaColour)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(0, 0, 1, 1).data[0]").to_string() == "19");
    assert(js.eval("ctx.getImageData(0, 0, 1, 1).data[1]").to_string() == "34");
    assert(js.eval("ctx.getImageData(0, 0, 1, 1).data[2]").to_string() == "53");
    assert(js.eval("ctx.getImageData(0, 0, 1, 1).data[3]").to_string() == "68");

    // Zero opacity is a fully transparent flood, not a missing one.
    js.eval("ctx.filter = 'url(#zeroOpacity)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[3]").to_string() == "0");
    js.eval("ctx.filter = 'url(#fullOpacity)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[3]").to_string() == "255");

    // `in="SourceGraphic"` is the one input the subset names; the flood ignores
    // it either way, which is why it is accepted.
    js.eval("ctx.filter = 'url(#sourceIn)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(5, 5, 1, 1).data[1]").to_string() == "255");

    // A malformed or unsupported flood is rejected as a whole value and does
    // not replace the active flood.
    js.eval("ctx.filter = 'url(#green)';");
    for (const char* bad : {"badColour", "opacityHigh", "opacityNegative", "opacityWord",
                            "badInput", "badOutput", "badFilterAttribute", "chain", "missing"}) {
        js.eval(std::string("ctx.filter = 'url(#") + bad + ")';");
        assert(js.eval("ctx.filter").to_string() == "url(#green)");
    }
    // The rejection left the working filter in place: it still paints green.
    js.eval("ctx.clearRect(0, 0, 10, 10); ctx.fillRect(0, 0, 1, 1);");
    assert(js.eval("ctx.getImageData(7, 7, 1, 1).data[1]").to_string() == "255");
    assert(js.eval("ctx.getImageData(7, 7, 1, 1).data[0]").to_string() == "0");

    // A flood really is not a blur and not an offset: a flood over a shape that
    // would blur has no soft edge, because there is no shape left to soften.
    js.eval("ctx.filter = 'url(#green)'; ctx.clearRect(0, 0, 10, 10); ctx.fillRect(4, 4, 2, 2);");
    assert(js.eval("ctx.getImageData(3, 4, 1, 1).data[1]").to_string() == "255");
    assert(js.eval("ctx.getImageData(6, 4, 1, 1).data[1]").to_string() == "255");
}
