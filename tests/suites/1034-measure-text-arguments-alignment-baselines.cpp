// Phase 1034, finding 1034: measureText requires a DOMString and reports
// boxes and baseline distances relative to the context's alignment and baseline.
TEST(canvas_measure_text_arguments_alignment_and_baseline_metrics) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto native_context = std::make_shared<CanvasRenderingContext2D>(16, 16);
    js.global_env()->define_script_global("nativeMeasureContext", native_context->to_js_value(native_context));
    js.eval(R"JS(
        var htmlContext = document.createElement('canvas').getContext('2d');
        var offscreenContext = new OffscreenCanvas(16,16).getContext('2d');
        function throwsTypeError(f) {
            try { f(); return false; } catch (e) { return e.name === 'TypeError'; }
        }
    )JS");

    // The WebIDL argument is required, and DOMString's ToString rejects a
    // Symbol rather than using the descriptive spelling JsValue::to_string
    // uses for diagnostics. Check both real canvas interfaces and the native
    // context object that the DOM binding decorates.
    for (const char* context : {"htmlContext", "offscreenContext", "nativeMeasureContext"}) {
        assert(js.eval(std::string("throwsTypeError(function(){ ") + context + ".measureText(); })").is_truthy());
        assert(js.eval(std::string("throwsTypeError(function(){ ") + context + ".measureText(Symbol()); })").is_truthy());
    }
    assert(js.eval("htmlContext.measureText(undefined).width === htmlContext.measureText('undefined').width && "
                   "offscreenContext.measureText(null).width === offscreenContext.measureText('null').width").is_truthy());
    assert(js.eval("htmlContext.measureText({toString:function(){return 'x';}}).width === "
                   "htmlContext.measureText('x').width").is_truthy());

    js.eval(R"JS(
        htmlContext.font = '20px monospace';
        htmlContext.direction = 'ltr';
        htmlContext.textAlign = 'left';
        htmlContext.textBaseline = 'alphabetic';
        var alphabetic = htmlContext.measureText('xxxx');
        htmlContext.textBaseline = 'top';
        var top = htmlContext.measureText('xxxx');
        htmlContext.textBaseline = 'hanging';
        var hanging = htmlContext.measureText('xxxx');
        htmlContext.textBaseline = 'middle';
        var middle = htmlContext.measureText('xxxx');
        htmlContext.textBaseline = 'ideographic';
        var ideographic = htmlContext.measureText('xxxx');
        htmlContext.textBaseline = 'bottom';
        var bottom = htmlContext.measureText('xxxx');
    )JS");
    assert(js.eval("top.alphabeticBaseline !== 0").is_truthy());
    assert(js.eval("top.actualBoundingBoxAscent < alphabetic.actualBoundingBoxAscent").is_truthy());
    assert(js.eval("top.actualBoundingBoxDescent > alphabetic.actualBoundingBoxDescent").is_truthy());
    assert(js.eval("top.fontBoundingBoxAscent < alphabetic.fontBoundingBoxAscent").is_truthy());
    assert(js.eval("top.width === alphabetic.width && hanging.width === alphabetic.width && "
                   "middle.width === alphabetic.width && ideographic.width === alphabetic.width && "
                   "bottom.width === alphabetic.width").is_truthy());
    assert(js.eval("alphabetic.alphabeticBaseline === 0 && hanging.alphabeticBaseline < 0 && "
                   "Math.abs(hanging.hangingBaseline) < 0.00001 && middle.alphabeticBaseline < 0 && "
                   "ideographic.alphabeticBaseline > 0 && ideographic.ideographicBaseline === 0 && "
                   "bottom.alphabeticBaseline > 0").is_truthy());

    js.eval(R"JS(
        htmlContext.textBaseline = 'alphabetic';
        htmlContext.textAlign = 'left';
        var left = htmlContext.measureText('xxxx');
        htmlContext.textAlign = 'right';
        var right = htmlContext.measureText('xxxx');
        htmlContext.textAlign = 'center';
        var center = htmlContext.measureText('xxxx');
        htmlContext.direction = 'ltr';
        htmlContext.textAlign = 'start';
        var ltrStart = htmlContext.measureText('xxxx');
        htmlContext.textAlign = 'end';
        var ltrEnd = htmlContext.measureText('xxxx');
        htmlContext.direction = 'rtl';
        htmlContext.textAlign = 'start';
        var rtlStart = htmlContext.measureText('xxxx');
        htmlContext.textAlign = 'end';
        var rtlEnd = htmlContext.measureText('xxxx');
    )JS");
    assert(js.eval("right.actualBoundingBoxLeft > right.actualBoundingBoxRight").is_truthy());
    assert(js.eval("Math.abs(center.actualBoundingBoxLeft - center.actualBoundingBoxRight) <= 3").is_truthy());
    assert(js.eval("left.width === right.width && right.width === center.width && "
                   "center.width === ltrStart.width && rtlStart.width === rtlEnd.width").is_truthy());
    assert(js.eval("ltrStart.actualBoundingBoxLeft === left.actualBoundingBoxLeft && "
                   "ltrStart.actualBoundingBoxRight === left.actualBoundingBoxRight && "
                   "ltrEnd.actualBoundingBoxLeft === right.actualBoundingBoxLeft && "
                   "rtlStart.actualBoundingBoxLeft === right.actualBoundingBoxLeft && "
                   "rtlEnd.actualBoundingBoxLeft === left.actualBoundingBoxLeft").is_truthy());

    // The Offscreen binding and the underlying renderer snapshot use the same
    // state-aware calculation as the HTMLCanvasElement binding.
    js.eval(R"JS(
        offscreenContext.font = '20px monospace';
        offscreenContext.textAlign = 'right';
        offscreenContext.textBaseline = 'top';
        var offscreenMetrics = offscreenContext.measureText('xxxx');
        nativeMeasureContext.font = '20px monospace';
        nativeMeasureContext.textAlign = 'right';
        nativeMeasureContext.textBaseline = 'top';
        var nativeMetrics = nativeMeasureContext.measureText('xxxx');
    )JS");
    assert(js.eval("offscreenMetrics.alphabeticBaseline !== 0 && "
                   "offscreenMetrics.actualBoundingBoxLeft > offscreenMetrics.actualBoundingBoxRight && "
                   "offscreenMetrics.width === alphabetic.width").is_truthy());
    assert(js.eval("nativeMetrics.alphabeticBaseline !== 0 && "
                   "nativeMetrics.actualBoundingBoxLeft > nativeMetrics.actualBoundingBoxRight && "
                   "nativeMetrics.width === alphabetic.width").is_truthy());
}
