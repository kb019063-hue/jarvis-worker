// Phase 1424, finding 1424: globalAlpha is a shared receiver-checked
// prototype accessor with unrestricted-double conversion on both interfaces.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_expose_global_alpha) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function alphaOf(x){return Object.is(x.globalAlpha,-0)?'-0':String(x.globalAlpha);}
        function attempt(x,v){x.globalAlpha=0.25;try{x.globalAlpha=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+alphaOf(x);}return alphaOf(x);}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string prefix="Failed to set the 'globalAlpha' property on '"+iface+"': ";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,desc=Object.getOwnPropertyDescriptor(p,'globalAlpha'),dget=desc.get,dset=desc.set;");
        // Shape: one shared prototype accessor, no own shadow.
        assert(js.eval("!x.hasOwnProperty('globalAlpha')&&Object.getOwnPropertyNames(x).indexOf('globalAlpha')<0").is_truthy());
        assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
        assert(js.eval("dget.length===0&&dget.name==='get globalAlpha'&&dset.length===1&&dset.name==='set globalAlpha'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
        assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'globalAlpha').get===dget").is_truthy());
        assert(js.eval(std::string("var cross=")+(std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'globalAlpha').get!==dget").is_truthy());
        // Brand first, for both halves, with no conversion attempted.
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{valueOf:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval("x.globalAlpha=0.3;var calls=0;dget.call(x,{valueOf:function(){calls++;throw 1;}})===0.3&&calls===0").is_truthy());
        assert(js.eval("x.globalAlpha=0.25;dset.call(x);x.globalAlpha===0.25").is_truthy());
        assert(js.eval("dset.call(x,0.4,Symbol());x.globalAlpha===0.4").is_truthy());
        // Convertible values, seen against the sentinel 0.25.
        for(const auto& [input,expected] : {std::pair{"0.75","0.75"},{"'0.35'","0.35"},{"true","1"},{"false","0"},{"null","0"},
                {"undefined","0.25"},{"{valueOf:function(){return 0.7;}}","0.7"},{"{toString:function(){return '0.7';}}","0.7"},
                {"{valueOf:function(){return {};},toString:function(){return '0.6';}}","0.6"},
                {"{valueOf:5,toString:function(){return '0.8';}}","0.8"},{"new Number(0.8)","0.8"},{"new String('0.85')","0.85"},
                {"[0.5]","0.5"},{"[]","0"},{"new Date(1234)","0.25"},{"2.5","0.25"},{"'3.5'","0.25"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
        }
        assert(js.eval("var calls=0;var hint='';attempt(x,{[Symbol.toPrimitive](h){calls++;hint=h;return 0.4;}})==='0.4'&&calls===1&&hint==='number'").is_truthy());
        assert(js.eval("attempt(x,{[Symbol.toPrimitive]:null,valueOf:function(){return 0.5;}})==='0.5'").is_truthy());
        // Conversion errors keep the operation prefix and the sentinel.
        for(const auto& [input,sentence] : {std::pair{"Symbol()","Cannot convert a Symbol value to a number"},
                {"Object(Symbol())","Cannot convert a Symbol value to a number"},
                {"1n","Cannot convert a BigInt value to a number"},
                {"Object(0n)","Cannot convert a BigInt value to a number"},
                {"{[Symbol.toPrimitive]:5,valueOf:function(){return 0.3;}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"},
                {"{valueOf:function(){return {};},toString:function(){return {};}}","Cannot convert object to primitive value"},
                {"{[Symbol.toPrimitive](){return {};}}","Cannot convert object to primitive value"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | 0.25")).is_truthy());
        }
        assert(js.eval("var marker={},caught='none';x.globalAlpha=0.25;try{x.globalAlpha={valueOf:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&alphaOf(x)==='0.25'").is_truthy());
        assert(js.eval("var marker={},caught='none';x.globalAlpha=0.25;try{x.globalAlpha={[Symbol.toPrimitive](){throw marker;}};}catch(e){caught=e;}caught===marker&&alphaOf(x)==='0.25'").is_truthy());
        // Non-finite and out-of-range results are converted, then ignored;
        // accepted values are stored as exact doubles.
        assert(js.eval("x.globalAlpha=0.3;x.globalAlpha=NaN;var a=x.globalAlpha;x.globalAlpha=Infinity;x.globalAlpha=-Infinity;x.globalAlpha===0.3&&a===0.3").is_truthy());
        for(const char* input : {"2","-1","1.5","-0.5","1.0000000000000002","-5e-324"}) {
            assert(js.eval(std::string("x.globalAlpha=0.3;x.globalAlpha=")+input+";x.globalAlpha===0.3").is_truthy());
        }
        for(const char* input : {"0","1","0.5","0.9999999999999999","5e-324","0.1","1/3","0.30000000000000004","1e-320","2.2250738585072014e-308"}) {
            js.eval(std::string("x.globalAlpha=")+input+";");
            const double expected=js.eval(input).to_number();
            assert(js.eval("x.globalAlpha").to_number()==expected);
            assert(js.eval("x").canvas_context()->global_alpha==expected);
        }
        assert(js.eval("x.globalAlpha=0.5;x.globalAlpha=-0;Object.is(x.globalAlpha,-0)&&Object.is(dget.call(x),-0)").is_truthy());
        assert(std::signbit(js.eval("x").canvas_context()->global_alpha));
        // An equal assignment is skipped: the sign of zero survives a
        // 0 <-> -0 assignment either way round.
        assert(js.eval("x.globalAlpha=0.5;x.globalAlpha=0;x.globalAlpha=-0;x.globalAlpha===0&&!Object.is(x.globalAlpha,-0)").is_truthy());
        assert(!std::signbit(js.eval("x").canvas_context()->global_alpha));
        assert(js.eval("x.globalAlpha=0.5;x.globalAlpha=-0;x.globalAlpha=0;Object.is(x.globalAlpha,-0)").is_truthy());
        assert(std::signbit(js.eval("x").canvas_context()->global_alpha));
        // Prototype doors and the state around the accessor.
        assert(js.eval("x.globalAlpha=0.3;Object.defineProperty(x,'globalAlpha',{value:0.42,configurable:true});var a=x.globalAlpha;delete x.globalAlpha;a===0.42&&x.globalAlpha===0.3").is_truthy());
        assert(js.eval("delete p.globalAlpha;var a=typeof x.globalAlpha;Object.defineProperty(p,'globalAlpha',desc);a==='undefined'&&x.globalAlpha===0.3").is_truthy());
        assert(js.eval("Object.defineProperty(p,'globalAlpha',{get:function(){return 0.123;},set:function(v){this._o=v;},enumerable:true,configurable:true});x.globalAlpha=0.5;var a=x.globalAlpha;dset.call(x,0.11);Object.defineProperty(p,'globalAlpha',desc);a===0.123&&x._o===0.5&&x.globalAlpha===0.11").is_truthy());
        assert(js.eval("x.globalAlpha=0.1;x.save();x.globalAlpha=0.9;var a=x.globalAlpha;x.restore();a===0.9&&x.globalAlpha===0.1").is_truthy());
        assert(js.eval("x.globalAlpha=0.4;x.canvas.width=9;x.globalAlpha===1").is_truthy());
        assert(js.eval("x.globalAlpha=0.2;x.reset();x.globalAlpha===1").is_truthy());
        // Foreign realms: receivers cross, error prototypes stay home.
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'globalAlpha');
            dset.call(foreign,0.6);var ok=foreign.globalAlpha===0.6;
            fdesc.set.call(x,0.7);ok=ok&&x.globalAlpha===0.7;
            ok=ok&&fdesc.get.call(x)===0.7;
            try{fdesc.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{dget.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{dset.call(foreign,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{fdesc.set.call(x,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            ok
        )JS").is_truthy());
        // A removed frame's retained contexts still take an alpha.
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fo=new w.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'globalAlpha');
            fx.globalAlpha=0.1;fo.globalAlpha=0.1;f.remove();
            fd.set.call(fx,0.3);fo.globalAlpha=0.7;
            var sym='none';try{fd.set.call(fx,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
            fd.get.call(fx)===0.3&&fo.globalAlpha===0.7&&sym==='TypeError,true'
        )JS").is_truthy());
        // Collection does not strand the saved accessors or their captures.
        assert(js.eval("x.globalAlpha=0.6;gc();dget.call(x)===0.6").is_truthy());
        assert(js.eval("x").canvas_context()->global_alpha==0.6);
    }
}
