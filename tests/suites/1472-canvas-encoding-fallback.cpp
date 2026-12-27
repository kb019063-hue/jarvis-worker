// Phase 1472: every canvas serialization door falls back to PNG when its
// requested encoder is unavailable, without changing real failure paths.
TEST(canvas_serialization_falls_back_to_png) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var c1472 = document.createElement('canvas');
        c1472.width = 3; c1472.height = 2;
        var g1472 = c1472.getContext('2d');
        g1472.fillStyle = '#12ab34'; g1472.fillRect(0, 0, 2, 1);
        var ref1472 = c1472.toDataURL();
    )JS");
    for (const char* type : {"image/gif", "image/x-no-such-encoder", "bad mime", "",
                             "image/png;foo=bar", "IMAGE/PNG", "image/jpeg", "image/webp"}) {
        assert(js.eval(std::string("c1472.toDataURL('") + type + "') === ref1472").is_truthy());
    }
    auto image = canvas_test_decode_data_url(js.eval("c1472.toDataURL('image/gif')").to_string(),
                                             "data:image/png;base64,");
    assert(image && image->width == 3 && image->height == 2);
    assert(image->get_pixel(0, 0) == 0xff12ab34u);
    assert(image->get_pixel(2, 1) == 0u);
    assert(js.eval("c1472.toDataURL(null) === ref1472").is_truthy());
    assert(js.eval("c1472.toDataURL('image/gif', 0.1) === ref1472").is_truthy());
    assert(js.eval("(function(){var z=document.createElement('canvas'); z.width=0; return z.toDataURL('image/gif')})() === 'data:,'").is_truthy());
    assert(js.eval("(function(){var n=0; var x={toString:function(){n++;return 'image/gif'}}; c1472.toDataURL(x); return n === 1})()").is_truthy());
    assert(js.eval("(function(){try{c1472.toDataURL({toString:function(){throw new Error('type')}});return false}catch(e){return e.message==='type'}})()").is_truthy());
    js.eval(R"JS(
        var callbacks1472 = [], off1472 = [], errors1472 = [];
        c1472.toBlob(function(b) { callbacks1472.push(b); }, 'image/gif');
        c1472.toBlob(function(b) { callbacks1472.push(b); }, 'image/png;foo=bar');
        var oc1472 = new OffscreenCanvas(3, 2);
        var og1472 = oc1472.getContext('2d');
        og1472.fillStyle = '#12ab34'; og1472.fillRect(0, 0, 2, 1);
        oc1472.convertToBlob({type:'image/gif'}).then(function(b) { off1472.push(b); });
        oc1472.convertToBlob({type:'image/png;foo=bar'}).then(function(b) { off1472.push(b); });
        var zero1472 = new OffscreenCanvas(0,2); zero1472.getContext('2d');
        zero1472.convertToBlob({type:'image/gif'}).catch(function(e) { errors1472.push(e.name); });
    )JS");
    assert(js.eval("callbacks1472.length === 0").is_truthy());
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    assert(js.eval("callbacks1472.length === 2 && callbacks1472.every(function(b){return b instanceof Blob && b.type==='image/png' && b.size>24})").is_truthy());
    assert(js.eval("off1472.length === 2 && off1472.every(function(b){return b instanceof Blob && b.type==='image/png' && b.size>24})").is_truthy());
    assert(js.eval("errors1472.join() === 'IndexSizeError'").is_truthy());
    js.eval(R"JS(
        var sig1472 = [];
        callbacks1472[0].arrayBuffer().then(function(a){sig1472.push(Array.from(new Uint8Array(a).slice(0,8)).join(','));});
        off1472[0].arrayBuffer().then(function(a){sig1472.push(Array.from(new Uint8Array(a).slice(0,8)).join(','));});
    )JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    assert(js.eval("sig1472.length === 2 && sig1472.every(function(s){return s==='137,80,78,71,13,10,26,10'})").is_truthy());
}
