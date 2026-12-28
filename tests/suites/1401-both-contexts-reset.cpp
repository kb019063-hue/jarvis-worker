// Phase 1401, finding 1401: reset is a shared receiver-checked operation on
// both context prototypes, clearing bitmap, path, stack and drawing state.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_reset) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(16,16).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,fn=x.reset;");
        // Shape: one shared prototype method, no own shadow.
        assert(js.eval("!x.hasOwnProperty('reset')&&typeof fn==='function'&&fn===p.reset").is_truthy());
        assert(js.eval("var descriptor=Object.getOwnPropertyDescriptor(p,'reset');descriptor.writable&&descriptor.enumerable&&descriptor.configurable&&typeof descriptor.value==='function'&&descriptor.value.length===0&&descriptor.value.name==='reset'&&!descriptor.value.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new fn();})==='TypeError'").is_truthy());
        assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
            +";other.reset===fn").is_truthy());
        assert(js.eval(std::string("var cross=")+(std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')")
            +";cross.reset!==fn").is_truthy());
        assert(js.eval("String(fn.call(x))==='undefined'").is_truthy());
        // Brand first; a bad receiver's state is untouched.
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){fn.call(")+receiver+");})==='TypeError'").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){fn.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval("cross.globalAlpha=0.5;failure(function(){fn.call(cross);})==='TypeError'&&cross.globalAlpha===0.5").is_truthy());
        // Resetting a dirty context: bitmap, path, stack and state defaults.
        js.eval(R"JS(
            function dirty(){x.setLineDash([2,3]);x.lineDashOffset=4;x.globalAlpha=0.5;x.lineWidth=5;
                x.strokeStyle='#ff0000';x.fillStyle='#00ff00';x.lineCap='round';x.font='bold 20px serif';
                x.shadowBlur=7;x.shadowOffsetX=2;x.direction='rtl';x.globalCompositeOperation='multiply';
                x.beginPath();x.rect(1,1,4,4);x.fillStyle='#ff0000';x.fillRect(0,0,4,4);}
        )JS");
        assert(js.eval("dirty();x.reset();x.getLineDash().length===0&&x.lineDashOffset===0&&x.globalAlpha===1&&x.lineWidth===1").is_truthy());
        assert(js.eval("dirty();x.reset();x.strokeStyle==='#000000'&&x.fillStyle==='#000000'&&x.lineCap==='butt'&&x.font==='10px sans-serif'&&x.direction==='inherit'&&x.globalCompositeOperation==='source-over'").is_truthy());
        assert(js.eval("dirty();x.reset();x.shadowBlur===0&&x.shadowOffsetX===0&&x.shadowOffsetY===0&&!x.isPointInPath(2,2)").is_truthy());
        assert(js.eval("dirty();x.reset();var d=x.getImageData(1,1,1,1).data;d[0]===0&&d[1]===0&&d[2]===0&&d[3]===0").is_truthy());
        assert(js.eval("x.reset();x.fillStyle='#00ff00';x.fillRect(0,0,4,4);x.getImageData(1,1,1,1).data[1]===255").is_truthy());
        assert(js.eval("x.save();x.rect(0,0,2,2);x.clip();x.translate(3,3);x.reset();x.fillStyle='#0000ff';x.fillRect(0,0,4,4);x.getImageData(0,0,1,1).data[2]===255&&x.getImageData(3,3,1,1).data[2]===255").is_truthy());
        assert(js.eval("x.globalAlpha=0.3;x.save();x.globalAlpha=0.9;x.save();x.globalAlpha=0.5;x.reset();x.restore();x.restore();x.globalAlpha===1").is_truthy());
        assert(js.eval("var g=x.createLinearGradient(0,0,1,1);g.addColorStop(0,'#ff0000');x.fillStyle=g;x.reset();String(x.fillStyle)==='#000000'").is_truthy());
        assert(js.eval("x.fillStyle=x.createPattern(document.createElement('canvas'),'repeat');x.reset();String(x.fillStyle)==='#000000'").is_truthy());
        assert(js.eval("x.reset();x.reset();x.setLineDash([1]);x.lineDashOffset=2;x.getLineDash().join(',')==='1,1'&&x.lineDashOffset===2").is_truthy());
        // Native state agrees with the JS reads.
        js.eval("dirty();x.reset();");
        const auto* native = js.eval("x").canvas_context().get();
        assert(native->line_dash_offset==0.0f);
        assert(native->global_alpha==1.0f);
        assert(native->get_line_dash().empty());
        assert(native->line_width==1.0f);
        // Prototype doors.
        assert(js.eval("x.reset=function(){};var a=x.reset!==fn;delete x.reset;a&&x.reset===fn").is_truthy());
        assert(js.eval("var descriptor=Object.getOwnPropertyDescriptor(p,'reset');Object.defineProperty(p,'reset',{value:function(){this._n=(this._n||0)+1;return 123;},writable:true,enumerable:true,configurable:true});var a=x.reset();x.globalAlpha=0.4;fn.call(x);Object.defineProperty(p,'reset',descriptor);a===123&&x._n===1&&x.globalAlpha===1").is_truthy());
        assert(js.eval("var descriptor=Object.getOwnPropertyDescriptor(p,'reset');delete p.reset;var a=typeof x.reset;Object.defineProperty(p,'reset',descriptor);a==='undefined'&&x.reset===fn").is_truthy());
        // Foreign realms: receivers cross, error prototypes stay home.
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var foreignFn=foreign.reset;
            foreign.globalAlpha=0.4;foreign.fillStyle='#ff0000';foreign.fillRect(0,0,4,4);
            fn.call(foreign);
            var ok=foreign.globalAlpha===1&&foreign.getImageData(1,1,1,1).data[3]===0;
            x.globalAlpha=0.4;foreignFn.call(x);ok=ok&&x.globalAlpha===1;
            try{foreignFn.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{fn.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            ok
        )JS").is_truthy());
        // A removed frame's retained contexts still reset.
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fy=C===CanvasRenderingContext2D?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fo=new w.OffscreenCanvas(8,8).getContext('2d');
            var saved=fx.reset;
            fx.fillStyle='#ff0000';fx.fillRect(0,0,4,4);fx.globalAlpha=0.5;
            fy.fillStyle='#ff0000';fy.fillRect(0,0,4,4);fy.globalAlpha=0.5;
            fo.fillStyle='#ff0000';fo.fillRect(0,0,4,4);fo.globalAlpha=0.5;
            f.remove();
            saved.call(fx);p.reset.call(fy);fo.reset();
            fx.globalAlpha===1&&fx.getImageData(1,1,1,1).data[3]===0&&fy.globalAlpha===1&&fo.globalAlpha===1&&fo.getImageData(1,1,1,1).data[3]===0
        )JS").is_truthy());
        // Collection does not strand the saved operation or its capture.
        assert(js.eval("x.globalAlpha=0.4;gc();fn.call(x);x.globalAlpha===1").is_truthy());
        (void)iface;
    }
}
