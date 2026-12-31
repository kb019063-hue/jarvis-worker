// Phase 1484, finding 1484: font is a shared receiver-checked prototype
// accessor with DOMString conversion on both interfaces, parsing and
// serialising the CSS font shorthand the way Chromium does.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_font) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function attempt(x,v){x.font='20px serif';try{x.font=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x.font;}return x.font;}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string prefix="Failed to set the 'font' property on '"+iface+"': ";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,desc=Object.getOwnPropertyDescriptor(p,'font'),dget=desc.get,dset=desc.set;");
        // Shape: one shared prototype accessor, no own shadow.
        assert(js.eval("!x.hasOwnProperty('font')&&Object.getOwnPropertyNames(x).indexOf('font')<0").is_truthy());
        assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
        assert(js.eval("dget.length===0&&dget.name==='get font'&&dset.length===1&&dset.name==='set font'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
        assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'font').get===dget").is_truthy());
        assert(js.eval(std::string("var cross=")+(std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')")
            +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'font').get!==dget").is_truthy());
        // Brand first, for both halves, with no conversion attempted.
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{toString:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
        assert(js.eval("x.font='22px serif';dget.call(x)===x.font").is_truthy());
        assert(js.eval("x.font='22px serif';dset.call(x);x.font==='22px serif'").is_truthy());
        assert(js.eval("dset.call(x,'33px serif',Symbol());x.font==='33px serif'").is_truthy());
        // Conversion errors keep the operation prefix and the sentinel.
        for(const auto& [input,sentence] : {std::pair{"Symbol()","Cannot convert a Symbol value to a string"},
                {"Object(Symbol())","Cannot convert a Symbol value to a string"},
                {"{toString:function(){return Symbol();}}","Cannot convert a Symbol value to a string"},
                {"{[Symbol.toPrimitive]:5,toString:function(){return '22px serif';}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Object]' is not a function"},
                {"{[Symbol.toPrimitive]:5}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"},
                {"{toString:function(){return {};},valueOf:function(){return {};}}","Cannot convert object to primitive value"},
                {"{[Symbol.toPrimitive](){return {};}}","Cannot convert object to primitive value"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | 20px serif")).is_truthy());
        }
        assert(js.eval("var o=[];o[Symbol.toPrimitive]=5;attempt(x,o)==="+js_quoted("throw TypeError :: "+prefix+"'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Array]' is not a function | 20px serif")).is_truthy());
        assert(js.eval("var calls=0;var hint='';attempt(x,{[Symbol.toPrimitive](h){calls++;hint=h;return '22px serif';}})==='22px serif'&&calls===1&&hint==='string'").is_truthy());
        assert(js.eval("attempt(x,{[Symbol.toPrimitive]:null,toString:function(){return '22px serif';}})==='22px serif'").is_truthy());
        assert(js.eval("attempt(x,{toString:function(){return '22px serif';}})==='22px serif'").is_truthy());
        assert(js.eval("attempt(x,{valueOf:function(){return '22px serif';}})==='20px serif'").is_truthy());
        assert(js.eval("attempt(x,10n)==='20px serif'&&attempt(x,null)==='20px serif'&&attempt(x,undefined)==='20px serif'&&attempt(x,12)==='20px serif'").is_truthy());
        assert(js.eval("var marker={},caught='none';x.font='20px serif';try{x.font={toString:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&x.font==='20px serif'").is_truthy());
        assert(js.eval("var marker={},caught='none';x.font='20px serif';try{x.font={[Symbol.toPrimitive](){throw marker;}};}catch(e){caught=e;}caught===marker&&x.font==='20px serif'").is_truthy());
        // Serialisation: components normalised, sizes in px, families
        // re-serialised; invalid values retain the sentinel. x here is a
        // detached/offscreen context: em and % references are 10px for
        // html-detached and (for %) 0px offscreen, rem is the document
        // root's 16px for html-detached and 10px offscreen.
        const bool is_off = std::string(kind)=="off";
        const std::string pct_ref = is_off ? "0" : "150% serif";
        (void)pct_ref;
        for(const auto& [input,expected] : {std::pair{"'ITALIC BOLD 12PX SERIF'","italic bold 12px serif"},
                {"'italic bold 12px/30px Georgia, serif'","italic bold 12px Georgia, serif"},
                {"'normal normal normal 12px serif'","12px serif"},
                {"'small-caps 12px serif'","small-caps 12px serif"},
                {"'oblique 12px serif'","italic 12px serif"},
                {"'oblique 10deg 12px serif'","12px serif"},
                {"'oblique 14deg 12px serif'","italic 12px serif"},
                {"'700 12px serif'","bold 12px serif"},
                {"'450 12px serif'","450 12px serif"},
                {"'bolder 12px serif'","bold 12px serif"},
                {"'lighter 12px serif'","100 12px serif"},
                {"'12pt serif'","16px serif"},
                {"'12px/1.5 serif'","12px serif"},
                {"'12px/normal serif'","12px serif"},
                {"'0 serif'","0px serif"},
                {"'.5px serif'","0.5px serif"},
                {"'12.5px serif'","12.5px serif"},
                {"'12.0px serif'","12px serif"},
                {"'1e2px serif'","100px serif"},
                {"'100000px serif'","10000px serif"},
                {"'10pt serif'","13.3333px serif"},
                {"'33.333333px serif'","33.3333px serif"},
                {"'12.3456789px serif'","12.3457px serif"},
                {"'0.000001px serif'","0.000001px serif"},
                {"'xx-small serif'","9px serif"},
                {"'small serif'","13px serif"},
                {"'medium serif'","16px serif"},
                {"'xxx-large serif'","48px serif"},
                {"'condensed 12px serif'","12px serif"},
                {"'bold italic 12px serif'","italic bold 12px serif"},
                {"'italic small-caps bold condensed 12px/1.2 serif'","italic bold small-caps 12px serif"},
                {"'12px SANS-SERIF'","12px sans-serif"},
                {"'12px Times New Roman'","12px \"Times New Roman\""},
                {"\"12px 'Times New Roman'\"","12px \"Times New Roman\""},
                {"'12px \"a\",\"b\"'","12px a, b"},
                {"'12px \"serif\"'","12px \"serif\""},
                {"'12px \"bold\"'","12px bold"},
                {"'12px foo serif'","12px \"foo serif\""},
                {"'12px serif, monospace'","12px serif, monospace"},
                {"'caption'","16px Arial"},
                {"'12px  serif'","12px serif"},
                {"'\\t12px\\tserif\\n'","12px serif"},
                {"'12.5.5px serif'","12 0.5px serif"},
                {"'12px serif\\0x'","12px serif\xef\xbf\xbdx"},
                {"'12'","20px serif"},
                {"'12px'","20px serif"},
                {"'serif'","20px serif"},
                {"''","20px serif"},
                {"'-12px serif'","20px serif"},
                {"'1001 12px serif'","20px serif"},
                {"'0 12px serif'","20px serif"},
                {"'12px serif,'","20px serif"},
                {"'12px ,serif'","20px serif"},
                {"'12px serif bold'","20px serif"},
                {"'12px serif serif'","20px serif"},
                {"'12px 123abc'","20px serif"},
                {"'12px serif !important'","20px serif"},
                {"'italic italic 12px serif'","20px serif"},
                {"'bold 700 12px serif'","20px serif"},
                {"'inherit'","20px serif"},
                {"'12px inherit'","20px serif"},
                {"'12px/serif'","20px serif"},
                {"'12px/-1 serif'","20px serif"},
                {"'oblique 360deg 12px serif'","20px serif"},
                {"'italic 10deg 12px serif'","20px serif"},
                {"'50% 12px serif'","20px serif"},
                {"'-700 12px serif'","20px serif"}}) {
            assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
        }
        // Relative references for this context kind.
        if (is_off) {
            for(const auto& [input,expected] : {std::pair{"'2em serif'","20px serif"},{"'200% serif'","0px serif"},{"'larger serif'","0px serif"},{"'smaller serif'","0px serif"},{"'1rem serif'","10px serif"}}) {
                assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
            }
        } else {
            for(const auto& [input,expected] : {std::pair{"'2em serif'","20px serif"},{"'150% serif'","15px serif"},{"'larger serif'","12px serif"},{"'smaller serif'","8.33333px serif"},{"'1rem serif'","16px serif"},{"'2rem serif'","32px serif"}}) {
                assert(js.eval(std::string("attempt(x,")+input+")==="+js_quoted(expected)).is_truthy());
            }
        }
        // Stored form is the serialised shorthand.
        js.eval("x.font='italic bold 12px/30px Georgia, serif';");
        assert(js.eval("x").canvas_context()->font=="italic bold 12px Georgia, serif");
        js.eval("x.font='garbage';");
        assert(js.eval("x").canvas_context()->font=="italic bold 12px Georgia, serif");
        assert(js.eval("x.font==='italic bold 12px Georgia, serif'").is_truthy());
        // Prototype doors and the state around the accessor.
        assert(js.eval("x.font='22px serif';Object.defineProperty(x,'font',{value:'33px serif',configurable:true});var a=x.font;delete x.font;a==='33px serif'&&x.font==='22px serif'").is_truthy());
        assert(js.eval("delete p.font;var a=typeof x.font;Object.defineProperty(p,'font',desc);a==='undefined'&&x.font==='22px serif'").is_truthy());
        assert(js.eval("Object.defineProperty(p,'font',{get:function(){return '44px serif';},set:function(v){this._o=v;},enumerable:true,configurable:true});x.font='inherit';var a=x.font;dset.call(x,'55px serif');Object.defineProperty(p,'font',desc);a==='44px serif'&&x._o==='inherit'&&x.font==='55px serif'").is_truthy());
        // Connections and the state stack.
        assert(js.eval("x.font='22px serif';x.save();x.font='33px serif';var a=x.font;x.restore();a==='33px serif'&&x.font==='22px serif'").is_truthy());
        assert(js.eval("x.font='22px serif';x.canvas.width=9;x.font==='10px sans-serif'").is_truthy());
        assert(js.eval("x.font='22px serif';x.reset();x.font==='10px sans-serif'").is_truthy());
        assert(js.eval("x.font='20px serif';var a=x.measureText('abc').width;x.font='40px serif';x.measureText('abc').width>a&&x.font==='40px serif'").is_truthy());
        assert(js.eval("x.font='20px serif';x.font='garbage';x.font==='20px serif'").is_truthy());
        // Foreign realms: receivers cross, error prototypes stay home.
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'font');
            dset.call(foreign,'22px serif');var ok=foreign.font==='22px serif';
            fdesc.set.call(x,'33px serif');ok=ok&&x.font==='33px serif';
            ok=ok&&fdesc.get.call(x)==='33px serif';
            try{fdesc.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{dget.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{dset.call(foreign,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{fdesc.set.call(x,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            ok
        )JS").is_truthy());
        // A removed frame's retained HTML context loses its font (reads
        // the default, sets ignored, conversion still throws); offscreen
        // contexts are unaffected; removing just the canvas element from
        // a live document changes nothing.
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?f.contentDocument.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fo=new w.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'font');
            fx.font='33px serif';fo.font='33px serif';
            var beforeFx=fx.font;
            f.remove();gc();
            var afterGet=fd.get.call(fx);
            fd.set.call(fx,'22px serif');
            var afterSet=fd.get.call(fx);
            var sym='none';try{fd.set.call(fx,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
            fo.font='44px serif';
            C===CanvasRenderingContext2D
              ? (beforeFx==='33px serif'&&afterGet==='10px sans-serif'&&afterSet==='10px sans-serif'&&sym==='TypeError,true'&&fo.font==='44px serif')
              : (beforeFx==='33px serif'&&afterGet==='33px serif'&&afterSet==='22px serif'&&sym==='TypeError,true'&&fo.font==='44px serif')
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var fx=C===CanvasRenderingContext2D?f.contentDocument.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'font');
            fx.font='33px serif';
            fd.set.call(fx,{[Symbol.toPrimitive]:function(){f.remove();gc();return '22px serif';}});
            C===CanvasRenderingContext2D ? fd.get.call(fx)==='10px sans-serif' : fd.get.call(fx)==='22px serif'
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var cv=w.document.createElement('canvas');w.document.body.appendChild(cv);
            var fx=cv.getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx),'font');
            fx.font='33px serif';cv.remove();fd.set.call(fx,'22px serif');
            fd.get.call(fx)==='22px serif'
        )JS").is_truthy());
        // An attached, styled canvas resolves em against its own size.
        assert(js.eval(R"JS(
            var cv=document.createElement('canvas');cv.style.fontSize='40px';document.body.appendChild(cv);
            var cx=cv.getContext('2d');
            var r1=attempt(cx,'2em serif');var r2=attempt(cx,'larger serif');var r3=attempt(cx,'1rem serif');
            cv.remove();
            r1==='80px serif'&&r2==='48px serif'&&r3==='16px serif'
        )JS").is_truthy());
        assert(js.eval("x.font='22px serif';gc();dget.call(x)==='22px serif'").is_truthy());
        assert(js.eval("x").canvas_context()->font=="22px serif");
    }
}
