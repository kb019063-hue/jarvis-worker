// Phase 1489: convertToBlob checks its bitmap dimensions and rendering context.
TEST(offscreen_blob_requires_an_existing_context) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var answers1489 = {}, promise1489 = {};
        function read1489(label, canvas) {
          var p = canvas.convertToBlob({type:'image/gif'});
          promise1489[label] = p instanceof Promise;
          p.then(function(b){answers1489[label] = b.type},
                 function(e){answers1489[label] = e.name});
        }
        var fresh1489 = new OffscreenCanvas(3,2);
        read1489('fresh', fresh1489);
        fresh1489.getContext('2d'); // A later context does not change the result.
        read1489('afterContext', fresh1489);
        read1489('zeroFresh', new OffscreenCanvas(0,2));
        var bad1489 = new OffscreenCanvas(3,2);
        try { bad1489.getContext('not-a-context'); } catch (e) {}
        read1489('unknownContext', bad1489);
        var resize1489 = new OffscreenCanvas(0,2); resize1489.width=3;
        read1489('resizeFresh', resize1489);
        var zero1489 = new OffscreenCanvas(0,2); zero1489.getContext('2d');
        read1489('zeroContext', zero1489);
        zero1489.width=3;
        read1489('resizeContext', zero1489);
    )JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    assert(js.eval("Object.keys(promise1489).length === 7 && Object.values(promise1489).every(function(v){return v})").is_truthy());
    assert(js.eval("answers1489.fresh === 'InvalidStateError'").is_truthy());
    assert(js.eval("answers1489.afterContext === 'image/png'").is_truthy());
    assert(js.eval("answers1489.zeroFresh === 'IndexSizeError'").is_truthy());
    assert(js.eval("answers1489.unknownContext === 'InvalidStateError'").is_truthy());
    assert(js.eval("answers1489.resizeFresh === 'InvalidStateError'").is_truthy());
    assert(js.eval("answers1489.zeroContext === 'IndexSizeError'").is_truthy());
    assert(js.eval("answers1489.resizeContext === 'image/png'").is_truthy());
    assert(js.eval("(function(){var n=0;var c=new OffscreenCanvas(3,2);c.convertToBlob({get type(){++n;return 'image/gif'}}).catch(function(){});return n===1})()").is_truthy());
}
