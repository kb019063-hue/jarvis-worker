// Phase 1456, finding 1456: direction is a shared receiver-checked
// prototype accessor with DOMString conversion on both interfaces.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_direction) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function dirOf(x){return String(x.direction);}
        function attempt(x,v){x.direction='rtl';try{x.direction=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+dirOf(x);}return dirOf(x);}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string prefix="Failed to set the 'direction' property on '"+iface+"': ";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,desc=Object.getOwnPropertyDescriptor(p,'direction'),dget=desc.get,dset=desc.set;");
        // Shape: one shared prototype accessor, no own shadow.
        assert(js.eval("!x.hasOwnProperty('direction')&&Object.getOwnPropertyNames(x).indexOf('direction')<0").is_truthy());
        assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
        assert(js.eval("dget.length===0&&dget.name==='get direction'&&dset.length===1&&dset.name==='set direction'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
        assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'direction').get===dget").is_truthy());
        assert(js.eval(std::string("var cross=")+(std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'direction').get!==dget").is_truthy());
        // Brand first, for both halves, with no conversion attempted.
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{toString:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval("x.direction='ltr';var calls=0;dget.call(x,{toString:function(){calls++;throw 1;}})==='ltr'&&calls===0").is_truthy());
        assert(js.eval("x.direction='rtl';dset.call(x);x.direction==='rtl'").is_truthy());
        assert(js.eval("dset.call(x,'ltr',Symbol());x.direction==='ltr'").is_truthy());
        // Convertible values, seen against the sentinel 'rtl'. Only the
        // exact enum strings are taken; the rest retain it.
        for(const auto& [input,expected] : {std::pair{"'ltr'","ltr"},{"'inherit'","inherit"},{"'rtl'","rtl"},{"'LTR'","rtl"},{"' ltr '","rtl"},
                {"''","rtl"},{"4","rtl"},{"null","rtl"},{"undefined","rtl"},{"true","rtl"},{"1n","rtl"},{"new Number(1)","rtl"},
                {"new String('ltr')","ltr"},{"{toString:function(){return 'ltr';}}","ltr"},{"{valueOf:function(){return 'ltr';}}","rtl"},
                {"{toString:function(){return {};},valueOf:function(){return 'ltr';}}","ltr"},
                {"{toString:5,valueOf:function(){return 'ltr';}}","ltr"},{"['ltr']","ltr"},{"['l','tr']","rtl"},{"new Date(0)","rtl"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
        }
        assert(js.eval("var calls=0;var hint='';attempt(x,{[Symbol.toPrimitive](h){calls++;hint=h;return 'ltr';}})==='ltr'&&calls===1&&hint==='string'").is_truthy());
        assert(js.eval("attempt(x,{[Symbol.toPrimitive]:null,toString:function(){return 'ltr';}})==='ltr'").is_truthy());
        // Conversion errors keep the operation prefix and the sentinel.
        for(const auto& [input,sentence] : {std::pair{"Symbol()","Cannot convert a Symbol value to a string"},
                {"Object(Symbol())","Cannot convert a Symbol value to a string"},
                {"{toString:function(){return Symbol();}}","Cannot convert a Symbol value to a string"},
                {"{[Symbol.toPrimitive]:5,toString:function(){return 'ltr';}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Object]' is not a function"},
                {"{[Symbol.toPrimitive]:5}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"},
                {"{toString:function(){return {};},valueOf:function(){return {};}}","Cannot convert object to primitive value"},
                {"{[Symbol.toPrimitive](){return {};}}","Cannot convert object to primitive value"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | rtl")).is_truthy());
        }
        assert(js.eval("var o=[];o[Symbol.toPrimitive]=5;attempt(x,o)==="+js_quoted("throw TypeError :: "+prefix+"'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Array]' is not a function | rtl")).is_truthy());
        assert(js.eval("var o=function(){};o[Symbol.toPrimitive]=5;attempt(x,o)==="+js_quoted("throw TypeError :: "+prefix+"'5' returned for property 'Symbol(Symbol.toPrimitive)' of object 'function(){}' is not a function | rtl")).is_truthy());
        assert(js.eval("var marker={},caught='none';x.direction='rtl';try{x.direction={toString:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&dirOf(x)==='rtl'").is_truthy());
        assert(js.eval("var marker={},caught='none';x.direction='rtl';try{x.direction={[Symbol.toPrimitive](){throw marker;}};}catch(e){caught=e;}caught===marker&&dirOf(x)==='rtl'").is_truthy());
        // Only the exact strings are taken; readback is the native field.
        for(const char* input : {"'LTR'","'auto'","''","'ltr '","' ltr'","'ltr\\0'"}) {
            assert(js.eval(std::string("x.direction='ltr';x.direction=")+input+";x.direction==='ltr'").is_truthy());
        }
        for(const char* input : {"'ltr'","'rtl'","'inherit'"}) {
            js.eval(std::string("x.direction=")+input+";");
            assert(js.eval("x").canvas_context()->direction==js.eval("x.direction").to_string());
        }
        // Prototype doors and the state around the accessor.
        assert(js.eval("x.direction='ltr';Object.defineProperty(x,'direction',{value:'rtl',configurable:true});var a=x.direction;delete x.direction;a==='rtl'&&x.direction==='ltr'").is_truthy());
        assert(js.eval("delete p.direction;var a=typeof x.direction;Object.defineProperty(p,'direction',desc);a==='undefined'&&x.direction==='ltr'").is_truthy());
        assert(js.eval("Object.defineProperty(p,'direction',{get:function(){return 'rtl';},set:function(v){this._o=v;},enumerable:true,configurable:true});x.direction='inherit';var a=x.direction;dset.call(x,'ltr');Object.defineProperty(p,'direction',desc);a==='rtl'&&x._o==='inherit'&&x.direction==='ltr'").is_truthy());
        assert(js.eval("x.direction='ltr';x.save();x.direction='rtl';var a=x.direction;x.restore();a==='rtl'&&x.direction==='ltr'").is_truthy());
        assert(js.eval("x.direction='ltr';x.canvas.width=9;x.direction==='inherit'").is_truthy());
        assert(js.eval("x.direction='ltr';x.reset();x.direction==='inherit'").is_truthy());
        // Foreign realms: receivers cross, error prototypes stay home.
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'direction');
            dset.call(foreign,'ltr');var ok=foreign.direction==='ltr';
            fdesc.set.call(x,'rtl');ok=ok&&x.direction==='rtl';
            ok=ok&&fdesc.get.call(x)==='rtl';
            try{fdesc.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{dget.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{dset.call(foreign,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{fdesc.set.call(x,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            ok
        )JS").is_truthy());
        // A removed frame's retained contexts still take a direction.
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fo=new w.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'direction');
            fx.direction='inherit';fo.direction='inherit';f.remove();
            fd.set.call(fx,'ltr');fo.direction='rtl';
            var sym='none';try{fd.set.call(fx,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
            fd.get.call(fx)==='ltr'&&fo.direction==='rtl'&&sym==='TypeError,true'
        )JS").is_truthy());
        // Collection does not strand the saved accessors or their captures.
        assert(js.eval("x.direction='ltr';gc();dget.call(x)==='ltr'").is_truthy());
        assert(js.eval("x").canvas_context()->direction=="ltr");
    }
}
