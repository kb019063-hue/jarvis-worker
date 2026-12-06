// Phase 843, finding 843: Canvas `filter: url(#id)` resolves a bounded SVG
// filter subset in the connected canvas owner's document and fails closed otherwise.
TEST(canvas_filter_local_svg_url_resolves_only_supported_filter_trees) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var svgNS = 'http://www.w3.org/2000/svg';
        var svg = document.createElementNS(svgNS, 'svg');
        var supported = document.createElementNS(svgNS, 'filter');
        supported.setAttribute('id', 'FilterCase');
        var blur = document.createElementNS(svgNS, 'feGaussianBlur');
        blur.setAttribute('stdDeviation', '2');
        supported.appendChild(blur);
        svg.appendChild(supported);

        var unsupported = document.createElementNS(svgNS, 'filter');
        unsupported.setAttribute('id', 'notGaussian');
        var offset = document.createElementNS(svgNS, 'feOffset');
        offset.setAttribute('dx', '2');
        unsupported.appendChild(offset);
        svg.appendChild(unsupported);
        document.body.appendChild(svg);

        var canvas = document.createElement('canvas');
        canvas.width = 24;
        canvas.height = 24;
        document.body.appendChild(canvas);
        var ctx = canvas.getContext('2d');
    )JS");

    // URL fragments are case-sensitive and scoped to the connected owner
    // document. The one supported primitive compiles to the same Gaussian blur
    // used by the CSS filter function pipeline.
    js.eval("ctx.filter = 'url(#FilterCase)';");
    assert(js.eval("ctx.filter").to_string() == "url(#FilterCase)");
    js.eval("ctx.fillStyle = '#ff0000'; ctx.fillRect(2, 4, 10, 8);");
    assert(js.eval("ctx.getImageData(6, 8, 1, 1).data[3]").to_string() == "239");
    assert(js.eval("ctx.getImageData(12, 8, 1, 1).data[3] > 0").to_string() == "true");

    // Unresolved, wrong-case, and unsupported references are ignored as whole
    // assignments: the previously accepted URL remains active.
    js.eval("ctx.filter = 'url(#filtercase)';");
    assert(js.eval("ctx.filter").to_string() == "url(#FilterCase)");
    js.eval("ctx.filter = 'url(#missing)';");
    assert(js.eval("ctx.filter").to_string() == "url(#FilterCase)");
    js.eval("ctx.filter = 'url(#notGaussian)';");
    assert(js.eval("ctx.filter").to_string() == "url(#FilterCase)");

    // A URL set on a detached canvas has no connected owner document from which
    // to resolve it, even if an element with that ID exists elsewhere.
    js.eval("var detached = document.createElement('canvas'); "
            "var detachedCtx = detached.getContext('2d'); "
            "detachedCtx.filter = 'url(#FilterCase)';");
    assert(js.eval("detachedCtx.filter").to_string() == "none");

    // A direct function remains usable alongside URL references.
    js.eval("ctx.filter = 'brightness(0.5)';");
    assert(js.eval("ctx.filter").to_string() == "brightness(0.5)");
}
