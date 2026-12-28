// Phase 1526, finding 1526: save and restore are shared receiver-checked
// prototype methods on both context interfaces. HTML's already were; the
// offscreen pair move from per-context closures (with their paint-mirror
// stack) to the prototype, and a discarded document's HTML pair goes inert.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_save_restore) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string cross=std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,dsave=Object.getOwnPropertyDescriptor(p,'save'),drestore=Object.getOwnPropertyDescriptor(p,'restore')"
            +",cross="+cross+";");
        // Shape: prototype data methods, no own shadow, neither a constructor.
        for(const char* name : {"save","restore"}) {
            assert(js.eval(std::string("typeof d")+name+"==='object'&&typeof d"+name+".value==='function'").is_truthy());
            assert(js.eval(std::string("d")+name+".writable&&d"+name+".enumerable&&d"+name+".configurable").is_truthy());
            assert(js.eval(std::string("d")+name+".value.length===0&&d"+name+".value.name==='"+name+"'&&!d"+name+".value.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval(std::string("failure(function(){new d")+name+".value();})==='TypeError'").is_truthy());
            assert(js.eval(std::string("!x.hasOwnProperty('")+name+"')&&x."+name+"===p."+name).is_truthy());
        }
        assert(js.eval("Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'save').value!==dsave.value").is_truthy());
        assert(js.eval(std::string("Object.getOwnPropertyDescriptor(Object.getPrototypeOf(")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")+"),'save').value===dsave.value").is_truthy());
        // Brand first on both halves, with the exact message.
        for(const char* receiver : {"undefined","null","{}","[]","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){dsave.value.call(")+receiver+");})==='TypeError'").is_truthy());
            assert(js.eval(std::string("failure(function(){drestore.value.call(")+receiver+");})==='TypeError'").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){dsave.value.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval(std::string("throwsMsg(function(){drestore.value.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        (void)iface;
        // Arguments are never converted (there are none to convert).
        assert(js.eval("var calls=0,bomb={toString:function(){calls++;return '';},valueOf:function(){calls++;return 0;},[Symbol.toPrimitive]:function(){calls++;return '';}};"
            "x.save(bomb)===undefined&&x.restore(bomb)===undefined&&x.save(Symbol())===undefined&&x.restore(Symbol())===undefined&&calls===0").is_truthy());
        // Stack semantics: a full round trip, nesting, underflow.
        assert(js.eval("x.fillStyle='#ff0000';x.strokeStyle='#010203';x.lineWidth=5;x.globalAlpha=0.5;x.font='20px serif';x.direction='rtl';x.globalCompositeOperation='multiply';x.translate(10,20);"
            "x.save();x.fillStyle='#00ff00';x.strokeStyle='#040506';x.lineWidth=9;x.globalAlpha=0.25;x.font='30px monospace';x.direction='ltr';x.globalCompositeOperation='screen';x.translate(1,2);"
            "x.restore();x.fillStyle==='#ff0000'&&x.strokeStyle==='#010203'&&x.lineWidth===5&&x.globalAlpha===0.5&&x.font==='20px serif'&&x.direction==='rtl'&&x.globalCompositeOperation==='multiply'&&x.getTransform().e===10&&x.getTransform().f===20").is_truthy());
        assert(js.eval("x.save();x.fillStyle='#000001';x.save();x.fillStyle='#000002';x.save();x.fillStyle='#000003';"
            "x.restore();var a=x.fillStyle;x.restore();var b=x.fillStyle;x.restore();var c=x.fillStyle;x.restore();a==='#000002'&&b==='#000001'&&c==='#ff0000'&&x.fillStyle==='#ff0000'").is_truthy());
        // Paint identity and translucent exactness across the round trip.
        assert(js.eval("var g=x.createLinearGradient(0,0,1,1);g.addColorStop(0,'#ffffff');x.fillStyle=g;x.save();x.fillStyle='#123456';x.restore();x.fillStyle===g").is_truthy());
        assert(js.eval("x.fillStyle='rgba(255,0,0,0.5)';x.save();x.fillStyle='#00ff00';x.restore();x.fillStyle==='rgba(255, 0, 0, 0.5)'").is_truthy());
        // reset() and resize clear the stack.
        assert(js.eval("x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.reset();x.restore();x.fillStyle==='#000000'&&x.font==='10px sans-serif'").is_truthy());
        assert(js.eval("x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.canvas.width=10;x.fillStyle==='#000000'").is_truthy());
        assert(js.eval("x.restore();x.fillStyle==='#000000'").is_truthy());
        // Prototype doors: replacement reaches instances, shadows survive.
        assert(js.eval("(function(){var calls=0,orig=p.save;p.save=function(){calls++;};x.save();var a=calls===1&&!x.hasOwnProperty('save');p.save=orig;x.save();return a&&calls===1;})()").is_truthy());
        assert(js.eval("(function(){var orig=p.save;x.save=function(){return 'mine';};p.save=function(){return 'stub';};var a=x.save()==='mine';delete p.save;var b=x.save()==='mine';delete x.save;p.save=orig;return a&&b&&x.save===orig;})()").is_truthy());
        assert(js.eval("dsave.value.call(x)===undefined&&x.save===p.save").is_truthy());
    }
    // Offscreen paint mirrors: shadows survive, deleted slots capture the
    // native value, restore never calls an author setter.
    js.eval("var m=new OffscreenCanvas(8,8).getContext('2d');");
    assert(js.eval("Object.defineProperty(m,'fillStyle',{value:'rgb(9, 9, 9)',writable:true,configurable:true});m.save();m.restore();m.fillStyle==='rgb(9, 9, 9)'").is_truthy());
    assert(js.eval("delete m.fillStyle;m.fillStyle='#ff0000';m.save();m.fillStyle='#010203';m.restore();m.fillStyle==='#ff0000'").is_truthy());
    assert(js.eval("var ran=0;Object.defineProperty(m,'lineWidth',{get:function(){return 42;},set:function(v){ran++;},configurable:true});m.save();m.restore();ran===0&&m.lineWidth===42").is_truthy());
    assert(js.eval("delete m.lineWidth;m.lineWidth=6;m.save();m.lineWidth=2;m.restore();m.lineWidth===6").is_truthy());
    // Foreign realms: saved methods operate, errors keep the function's realm.
    js.eval(R"JS(
        var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
        var bh=W.document.createElement('canvas').getContext('2d');
        var bo=new W.OffscreenCanvas(8,8).getContext('2d');
        var fdsave=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bh),'save').value;
        var fdsaveO=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bo),'save').value;
    )JS");
    js.eval("var hsave=Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'save').value;"
            "var osave=Object.getOwnPropertyDescriptor(OffscreenCanvasRenderingContext2D.prototype,'save').value;");
    assert(js.eval("hsave.call(bh)===undefined;bh.fillStyle='#ff0000';bh.restore.call(bh);bh.fillStyle==='#000000'").is_truthy());
    assert(js.eval("osave.call(bo)===undefined;bo.fillStyle='#ff0000';bo.restore.call(bo);bo.fillStyle==='#000000'").is_truthy());
    assert(js.eval("fdsave.call(html)===undefined;html.fillStyle='#ff0000';html.restore.call(html);html.fillStyle==='#000000'").is_truthy());
    assert(js.eval("(function(){try{hsave.call({});return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{fdsave.call({});return false;}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{fdsaveO.call({});return false;}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}})()").is_truthy());
    // A removed frame's retained HTML context: save/restore inert, sets live,
    // brand errors in the function's realm. Offscreen is unaffected.
    js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var rh=f.contentDocument.createElement('canvas').getContext('2d');
        var ro=new w.OffscreenCanvas(8,8).getContext('2d');
        ro.fillStyle='#ff0000';ro.save();ro.fillStyle='#00ff00';
        f.remove();gc();
    )JS");
    assert(js.eval("rh.fillStyle='#0000ff';rh.save()===undefined;rh.fillStyle='#00ff00';rh.restore()===undefined;rh.fillStyle==='#00ff00'").is_truthy());
    assert(js.eval("(function(){try{rh.save.call({});return false;}catch(e){return e.name==='TypeError'&&Object.getPrototypeOf(e)===w.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("ro.restore();ro.fillStyle==='#ff0000'").is_truthy());
    assert(js.eval("ro.save();ro.fillStyle='#00ff00';ro.restore();ro.fillStyle==='#ff0000'").is_truthy());
    // GC reachability mirrors the browser trial: a dropped context that
    // only its WeakRef names is still answered for here.
    assert(js.eval("(function(){var r;{var c=new OffscreenCanvas(8,8).getContext('2d');r=new WeakRef(c);c.fillStyle='#ff0000';c.save();}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
    assert(js.eval("(function(){var r;{var c=document.createElement('canvas').getContext('2d');r=new WeakRef(c);c.fillStyle='#ff0000';c.save();}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
}
