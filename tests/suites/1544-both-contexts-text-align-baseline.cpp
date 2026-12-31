// Phase 1544, finding 1544: textAlign and textBaseline are shared
// receiver-checked prototype accessors with DOMString conversion on
// both interfaces, taking only their exact enum strings.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_text_align_baseline) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function attemptP(x,prop,sentinel,v){x[prop]=sentinel;try{x[prop]=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x[prop];}return String(x[prop]);}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    struct Prop { const char* name; const char* sentinel; const char* other; const char* values[6]; int count; };
    const Prop props[] = {
        {"textAlign", "center", "right", {"start","end","left","right","center"}, 5},
        {"textBaseline", "middle", "top", {"top","hanging","middle","alphabetic","ideographic","bottom"}, 6},
    };
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string cross=std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,cross="+cross+";");
        for(const Prop& prop : props) {
            const std::string name=prop.name;
            const std::string prefix="Failed to set the '"+name+"' property on '"+iface+"': ";
            js.eval("var desc=Object.getOwnPropertyDescriptor(p,'"+name+"'),dget=desc.get,dset=desc.set;");
            // Shape: one shared prototype accessor, no own shadow.
            assert(js.eval("!x.hasOwnProperty('"+name+"')&&Object.getOwnPropertyNames(x).indexOf('"+name+"')<0").is_truthy());
            assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
            assert(js.eval("dget.length===0&&dget.name==='get "+name+"'&&dset.length===1&&dset.name==='set "+name+"'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
                +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'"+name+"').get===dget").is_truthy());
            assert(js.eval(std::string("Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'")+name+"').get!==dget").is_truthy());
            // Brand first, for both halves, with no conversion attempted.
            for(const char* receiver : {"undefined","null","{}","[]","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
                assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
                assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{toString:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
            }
            assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            assert(js.eval(std::string("throwsMsg(function(){dset.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            // Exact enum strings taken; anything else retained.
            for(int vi=0;vi<prop.count;++vi) { const char* v=prop.values[vi];
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"','"+v+"')==='"+v+"'").is_truthy()); }
            for(const char* bad : {"CENTER"," center","","auto","TOP"})
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"','"+bad+"')==='"+prop.sentinel+"'").is_truthy());
            for(const char* bad : {"4","null","undefined","true","1n","['left','x']","{}"})
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"',"+bad+")==='"+prop.sentinel+"'").is_truthy());
            // Conversion errors keep the prefix and the sentinel.
            for(const auto& [input,sentence] : {std::pair{"{[Symbol.toPrimitive]:5,toString:function(){return 'left';}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Object]' is not a function"},
                    {"{[Symbol.toPrimitive]:function(){return {};}}","Cannot convert object to primitive value"},
                    {"{[Symbol.toPrimitive]:function(){return Symbol();}}","Cannot convert a Symbol value to a string"},
                    {"{toString:function(){return Symbol();}}","Cannot convert a Symbol value to a string"},
                    {"Symbol()","Cannot convert a Symbol value to a string"},
                    {"Object(Symbol())","Cannot convert a Symbol value to a string"}}) {
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"',"+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | "+prop.sentinel)).is_truthy());
            }
            assert(js.eval(std::string("var calls=0,hint='';attemptP(x,'")+name+"','"+prop.sentinel+"',{[Symbol.toPrimitive](h){calls++;hint=h;return '"+prop.other+"';}})==='"+prop.other+"'&&calls===1&&hint==='string'").is_truthy());
            assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"',{toString:function(){return '"+prop.other+"';}})==='"+prop.other+"'").is_truthy());
            assert(js.eval(std::string("var marker={},caught='none';x['")+name+"']='"+prop.sentinel+"';try{x['"+name+"']={toString:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&x['"+name+"']==='"+prop.sentinel+"'").is_truthy());
            assert(js.eval(std::string("dget.call(x)===x['")+name+"']&&dset.call(x)==='undefined'||dset.call(x)===undefined").is_truthy());
        }
        // State participation: save/restore round trip, reset and resize
        // defaults, and start/end stored verbatim under either direction.
        assert(js.eval("x.textAlign='right';x.textBaseline='bottom';x.save();x.textAlign='left';x.textBaseline='top';x.restore();x.textAlign==='right'&&x.textBaseline==='bottom'").is_truthy());
        assert(js.eval("x.save();x.textAlign='center';x.textBaseline='middle';x.reset();x.restore();x.textAlign==='start'&&x.textBaseline==='alphabetic'").is_truthy());
        assert(js.eval("x.textAlign='right';x.textBaseline='bottom';x.canvas.width=10;x.textAlign==='start'&&x.textBaseline==='alphabetic'").is_truthy());
        assert(js.eval("x.direction='rtl';x.textAlign='start';var a=x.textAlign;x.direction='ltr';a==='start'&&x.textAlign==='start'").is_truthy());
        // Prototype doors: shadows win, replacement and deletion reach
        // instances, saved accessors keep operating.
        assert(js.eval("(function(){var od=Object.getOwnPropertyDescriptor(p,'textAlign');x.textAlign='center';"
            "Object.defineProperty(x,'textAlign',{value:'left',writable:true,configurable:true});var a=x.textAlign==='left';"
            "x.textAlign='right';var b=x.textAlign==='right';delete x.textAlign;var c=x.textAlign==='center';"
            "var seen='none';Object.defineProperty(p,'textAlign',{get:od.get,set:function(v){seen=v;},enumerable:true,configurable:true});"
            "x.textAlign='end';var d=seen==='end'&&x.textAlign==='center';Object.defineProperty(p,'textAlign',od);"
            "delete p.textAlign;var e=String(x.textAlign)==='undefined';x.textAlign='center';var f=x.textAlign==='center'&&x.hasOwnProperty('textAlign');"
            "delete x.textAlign;Object.defineProperty(p,'textAlign',od);var g=x.textAlign==='center';return a&&b&&c&&d&&e&&f&&g;})()").is_truthy());
    }
    // Foreign realms: saved accessors operate cross-realm, errors keep the
    // accessor's realm.
    js.eval(R"JS(
        var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
        var bh=W.document.createElement('canvas').getContext('2d');
        var bo=new W.OffscreenCanvas(8,8).getContext('2d');
        var hsetA=Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'textAlign').set;
        var hgetA=Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'textAlign').get;
        var osetB=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bo),'textBaseline').set;
    )JS");
    assert(js.eval("hsetA.call(bh,'right')===undefined&&bh.textAlign==='right'&&hgetA.call(bh)==='right'").is_truthy());
    assert(js.eval("osetB.call(off,'bottom')===undefined&&off.textBaseline==='bottom'").is_truthy());
    assert(js.eval("(function(){try{hsetA.call({});return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{osetB.call({});return false;}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{hsetA.call(bh,Symbol());return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype&&e.message===\"Failed to set the 'textAlign' property on 'CanvasRenderingContext2D': Cannot convert a Symbol value to a string\";}})()").is_truthy());
    // A removed frame's retained HTML context still takes both properties
    // (sets and conversions land, like direction); offscreen is unaffected.
    js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var rh=f.contentDocument.createElement('canvas').getContext('2d');
        var ro=new w.OffscreenCanvas(8,8).getContext('2d');
        f.remove();gc();
    )JS");
    assert(js.eval("rh.textAlign='right';rh.textAlign==='right'&&rh.textBaseline==='alphabetic'").is_truthy());
    assert(js.eval("rh.textBaseline='top';rh.textBaseline='bogus';rh.textBaseline==='top'").is_truthy());
    assert(js.eval("(function(){try{rh.textAlign=Symbol();return false;}catch(e){return e.name==='TypeError'&&Object.getPrototypeOf(e)===w.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("rh.textAlign={toString:function(){return 'end';}};rh.textAlign==='end'").is_truthy());
    assert(js.eval("ro.textAlign='center';ro.textBaseline='middle';ro.textAlign==='center'&&ro.textBaseline==='middle'").is_truthy());
    // GC reachability mirrors the browser trial.
    assert(js.eval("(function(){var r;{var c=document.createElement('canvas').getContext('2d');r=new WeakRef(c);c.textAlign='center';}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
    assert(js.eval("(function(){var r;{var c=new OffscreenCanvas(8,8).getContext('2d');r=new WeakRef(c);c.textBaseline='top';}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
}
