// Phase 1359, finding 1359: lineDashOffset is a shared receiver-checked
// prototype accessor with unrestricted-double conversion on both interfaces.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_line_dash_offsets) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function offOf(x){return Object.is(x.lineDashOffset,-0)?'-0':String(x.lineDashOffset);}
        function attempt(x,v){x.lineDashOffset=9;try{x.lineDashOffset=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+offOf(x);}return offOf(x);}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string prefix="Failed to set the 'lineDashOffset' property on '"+iface+"': ";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,desc=Object.getOwnPropertyDescriptor(p,'lineDashOffset'),dget=desc.get,dset=desc.set;");
        // Shape: one shared prototype accessor, no own shadow.
        assert(js.eval("!x.hasOwnProperty('lineDashOffset')&&Object.getOwnPropertyNames(x).indexOf('lineDashOffset')<0").is_truthy());
        assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
        assert(js.eval("dget.length===0&&dget.name==='get lineDashOffset'&&dset.length===1&&dset.name==='set lineDashOffset'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
        assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'lineDashOffset').get===dget").is_truthy());
        assert(js.eval(std::string("var cross=")+(std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'lineDashOffset').get!==dget").is_truthy());
        // Brand first, for both halves, with no conversion attempted.
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{valueOf:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval("x.lineDashOffset=3;var calls=0;dget.call(x,{valueOf:function(){calls++;throw 1;}})===3&&calls===0").is_truthy());
        assert(js.eval("x.lineDashOffset=9;dset.call(x);x.lineDashOffset===9").is_truthy());
        assert(js.eval("dset.call(x,4,Symbol());x.lineDashOffset===4").is_truthy());
        // Convertible values, seen against the sentinel 9.
        for(const auto& [input,expected] : {std::pair{"2.5","2.5"},{"'3.5'","3.5"},{"true","1"},{"false","0"},{"null","0"},
                {"undefined","9"},{"{valueOf:function(){return 7;}}","7"},{"{toString:function(){return '7';}}","7"},
                {"{valueOf:function(){return {};},toString:function(){return '6';}}","6"},
                {"{valueOf:5,toString:function(){return '8';}}","8"},{"new Number(8)","8"},{"new String('8.5')","8.5"},
                {"[5]","5"},{"[]","0"},{"new Date(1234)","1234"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
        }
        assert(js.eval("var calls=0;var hint='';attempt(x,{[Symbol.toPrimitive](h){calls++;hint=h;return 4;}})==='4'&&calls===1&&hint==='number'").is_truthy());
        assert(js.eval("attempt(x,{[Symbol.toPrimitive]:null,valueOf:function(){return 5;}})==='5'").is_truthy());
        // Conversion errors keep the operation prefix and the sentinel.
        for(const auto& [input,sentence] : {std::pair{"Symbol()","Cannot convert a Symbol value to a number"},
                {"Object(Symbol())","Cannot convert a Symbol value to a number"},
                {"10n","Cannot convert a BigInt value to a number"},
                {"Object(10n)","Cannot convert a BigInt value to a number"},
                {"{[Symbol.toPrimitive]:5,valueOf:function(){return 3;}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"},
                {"{valueOf:function(){return {};},toString:function(){return {};}}","Cannot convert object to primitive value"},
                {"{[Symbol.toPrimitive](){return {};}}","Cannot convert object to primitive value"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | 9")).is_truthy());
        }
        assert(js.eval("var marker={},caught='none';x.lineDashOffset=9;try{x.lineDashOffset={valueOf:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&offOf(x)==='9'").is_truthy());
        assert(js.eval("var marker={},caught='none';x.lineDashOffset=9;try{x.lineDashOffset={[Symbol.toPrimitive](){throw marker;}};}catch(e){caught=e;}caught===marker&&offOf(x)==='9'").is_truthy());
        // Non-finite doubles are converted, then ignored; storage is float.
        assert(js.eval("x.lineDashOffset=3;x.lineDashOffset=NaN;var a=x.lineDashOffset;x.lineDashOffset=Infinity;x.lineDashOffset=-Infinity;x.lineDashOffset===3&&a===3").is_truthy());
        for(const char* input : {"0.1","1e300","Number.MAX_VALUE","5e-324","1e-40","3.4028236e38","-1e40","2.5","123456789","1e30"}) {
            js.eval(std::string("x.lineDashOffset=")+input+";");
            const float expected=js.eval("x").canvas_context()->line_dash_offset;
            assert(js.eval("x.lineDashOffset").to_number()==static_cast<double>(expected));
            assert(std::isfinite(expected));
        }
        assert(js.eval("x.lineDashOffset=1e40;x.lineDashOffset===3.4028234663852886e+38").is_truthy());
        assert(js.eval("x.lineDashOffset=-1e40;x.lineDashOffset===-3.4028234663852886e+38").is_truthy());
        assert(js.eval("x.lineDashOffset=5;x.lineDashOffset=-0;Object.is(x.lineDashOffset,-0)&&Object.is(dget.call(x),-0)").is_truthy());
        assert(std::signbit(js.eval("x").canvas_context()->line_dash_offset));
        // Prototype doors and the state around the accessor.
        assert(js.eval("x.lineDashOffset=3;Object.defineProperty(x,'lineDashOffset',{value:42,configurable:true});var a=x.lineDashOffset;delete x.lineDashOffset;a===42&&x.lineDashOffset===3").is_truthy());
        assert(js.eval("delete p.lineDashOffset;var a=typeof x.lineDashOffset;Object.defineProperty(p,'lineDashOffset',desc);a==='undefined'&&x.lineDashOffset===3").is_truthy());
        assert(js.eval("Object.defineProperty(p,'lineDashOffset',{get:function(){return 123;},set:function(v){this._o=v;},enumerable:true,configurable:true});x.lineDashOffset=5;var a=x.lineDashOffset;dset.call(x,11);Object.defineProperty(p,'lineDashOffset',desc);a===123&&x._o===5&&x.lineDashOffset===11").is_truthy());
        assert(js.eval("x.lineDashOffset=3;x.save();x.lineDashOffset=8;var a=x.lineDashOffset;x.restore();a===8&&x.lineDashOffset===3").is_truthy());
        assert(js.eval("x.lineDashOffset=4;x.canvas.width=9;x.lineDashOffset===0").is_truthy());
        if(std::string(kind)=="html")
            assert(js.eval("x.setLineDash([2,3]);x.lineDashOffset=5;x.reset();x.getLineDash().length===0&&x.lineDashOffset===0").is_truthy());
        // Foreign realms: receivers cross, error prototypes stay home.
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'lineDashOffset');
            dset.call(foreign,6);var ok=foreign.lineDashOffset===6;
            fdesc.set.call(x,7);ok=ok&&x.lineDashOffset===7;
            ok=ok&&fdesc.get.call(x)===7;
            try{fdesc.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{dget.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{dset.call(foreign,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{fdesc.set.call(x,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            ok
        )JS").is_truthy());
        // A removed frame's retained contexts still take an offset.
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fo=new w.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'lineDashOffset');
            fx.lineDashOffset=1;fo.lineDashOffset=1;f.remove();
            fd.set.call(fx,3);fo.lineDashOffset=7;
            var sym='none';try{fd.set.call(fx,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
            fd.get.call(fx)===3&&fo.lineDashOffset===7&&sym==='TypeError,true'
        )JS").is_truthy());
        // Collection does not strand the saved accessors or their captures.
        assert(js.eval("x.lineDashOffset=6;gc();dget.call(x)===6").is_truthy());
        assert(js.eval("x").canvas_context()->line_dash_offset==6.0f);
    }
}
