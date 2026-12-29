// Phase 1580, finding 1580: lineCap, lineJoin and miterLimit are shared
// receiver-checked prototype accessors on both interfaces: DOMString
// conversion with exact enum assignment for the two strings, and
// unrestricted-double conversion with finite-positive float assignment
// (saturating at FLT_MAX) for miterLimit.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_line_cap_join_miter) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function attemptP(x,prop,sentinel,v){x[prop]=sentinel;try{x[prop]=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x[prop];}return String(x[prop]);}
        function doorOK(x,p,prop,before,shadow,shadowWrite,replaced){
          var od=Object.getOwnPropertyDescriptor(p,prop);
          x[prop]=before;
          Object.defineProperty(x,prop,{value:shadow,writable:true,configurable:true});
          var a=String(x[prop])===String(shadow);
          x[prop]=shadowWrite;var b=String(x[prop])===String(shadowWrite);
          delete x[prop];var c=String(x[prop])===String(before);
          var seen='none';
          Object.defineProperty(p,prop,{get:od.get,set:function(v){seen=v;},enumerable:true,configurable:true});
          x[prop]=replaced;var d=String(seen)===String(replaced)&&String(x[prop])===String(before);
          Object.defineProperty(p,prop,od);delete p[prop];var e=String(x[prop])==='undefined';
          x[prop]=shadowWrite;var f=String(x[prop])===String(shadowWrite)&&x.hasOwnProperty(prop);
          delete x[prop];Object.defineProperty(p,prop,od);var g=String(x[prop])===String(before);
          return a&&b&&c&&d&&e&&f&&g;
        }
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    struct StringProp { const char* name; const char* sentinel; const char* other; const char* values[3]; };
    const StringProp string_props[] = {
        {"lineCap", "round", "square", {"butt", "round", "square"}},
        {"lineJoin", "bevel", "round", {"miter", "round", "bevel"}},
    };
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string cross=std::string(kind)=="html"?"new OffscreenCanvas(8,8).getContext('2d')":"document.createElement('canvas').getContext('2d')";
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")
            +",p=C.prototype,cross="+cross+";");
        for(const StringProp& prop : string_props) {
            const std::string name=prop.name;
            const std::string prefix="Failed to set the '"+name+"' property on '"+iface+"': ";
            js.eval("var desc=Object.getOwnPropertyDescriptor(p,'"+name+"'),dget=desc.get,dset=desc.set;");
            assert(js.eval("!x.hasOwnProperty('"+name+"')&&Object.getOwnPropertyNames(x).indexOf('"+name+"')<0").is_truthy());
            assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
            assert(js.eval("dget.length===0&&dget.name==='get "+name+"'&&dset.length===1&&dset.name==='set "+name+"'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
                +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'"+name+"').get===dget").is_truthy());
            assert(js.eval(std::string("Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'")+name+"').get!==dget").is_truthy());
            for(const char* receiver : {"undefined","null","{}","[]","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
                assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
                assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{toString:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
            }
            assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            assert(js.eval(std::string("throwsMsg(function(){dset.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            for(const char* v : prop.values)
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"','"+v+"')==='"+v+"'").is_truthy());
            for(const char* bad : {"ROUND"," round","","auto","mitre","TOP"})
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"','"+bad+"')==='"+prop.sentinel+"'").is_truthy());
            for(const char* bad : {"4","null","undefined","true","1n","['left','x']","{}"})
                assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"',"+bad+")==='"+prop.sentinel+"'").is_truthy());
            assert(js.eval(std::string("attemptP(x,'")+name+"','"+prop.sentinel+"',Object('"+prop.other+"'))==='"+prop.other+"'").is_truthy());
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
        }
        {
            const std::string name="miterLimit";
            const std::string prefix="Failed to set the '"+name+"' property on '"+iface+"': ";
            js.eval("var desc=Object.getOwnPropertyDescriptor(p,'miterLimit'),dget=desc.get,dset=desc.set;");
            assert(js.eval("!x.hasOwnProperty('miterLimit')&&Object.getOwnPropertyNames(x).indexOf('miterLimit')<0").is_truthy());
            assert(js.eval("typeof desc.get==='function'&&typeof desc.set==='function'&&desc.enumerable&&desc.configurable").is_truthy());
            assert(js.eval("dget.length===0&&dget.name==='get miterLimit'&&dset.length===1&&dset.name==='set miterLimit'&&!dget.hasOwnProperty('prototype')&&!dset.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new dget();})==='TypeError'&&failure(function(){new dset();})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var other=")+(std::string(kind)=="html"?"document.createElement('canvas').getContext('2d')":"new OffscreenCanvas(8,8).getContext('2d')")
                +";Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'miterLimit').get===dget").is_truthy());
            assert(js.eval(std::string("Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'miterLimit').get!==dget")).is_truthy());
            for(const char* receiver : {"undefined","null","{}","[]","p","Object.create(x)","cross","x.canvas","42","'x'","new Number(1)"}) {
                assert(js.eval(std::string("failure(function(){dget.call(")+receiver+");})==='TypeError'").is_truthy());
                assert(js.eval(std::string("var calls=0;failure(function(){dset.call(")+receiver+",{[Symbol.toPrimitive]:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
            }
            assert(js.eval(std::string("throwsMsg(function(){dget.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            assert(js.eval(std::string("throwsMsg(function(){dset.call({});})===")+js_quoted("TypeError::Illegal invocation")).is_truthy());
            const std::pair<const char*,const char*> numeric_cases[] = {
                {"1","1"}, {"0","3"}, {"-0","3"}, {"-2","3"}, {"5e-324","0"},
                {"0.1","0.10000000149011612"}, {"1/3","0.3333333432674408"}, {"16777217","16777216"},
                {"3.4028234663852886e38","3.4028234663852886e+38"}, {"1e39","3.4028234663852886e+38"},
                {"1e308","3.4028234663852886e+38"}, {"Infinity","3"}, {"-Infinity","3"}, {"NaN","3"},
                {"null","3"}, {"undefined","3"}, {"''","3"}, {"'2.5'","2.5"}, {"' 3.25 '","3.25"},
                {"'3px'","3"}, {"'0x10'","16"}, {"'1e2'","100"}, {"'+.5'","0.5"},
                {"'Infinity'","3"}, {"'NaN'","3"}, {"true","1"}, {"false","3"}, {"[]","3"},
                {"[2.5]","2.5"}, {"[2,3]","3"}, {"{}","3"}, {"Object(2.5)","2.5"},
                {"new Date(0)","3"}, {"new Date(2000)","2000"},
            };
            for(const auto& [input,expected] : numeric_cases)
                assert(js.eval(std::string("attemptP(x,'miterLimit',3,")+input+")==="+js_quoted(expected)).is_truthy());
            for(const auto& [input,sentence] : {std::pair{"1n","Cannot convert a BigInt value to a number"},
                    {"{[Symbol.toPrimitive]:5,valueOf:function(){return 2.5;}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"},
                    {"{[Symbol.toPrimitive]:function(){return {};}}","Cannot convert object to primitive value"},
                    {"{[Symbol.toPrimitive]:function(){return Symbol();}}","Cannot convert a Symbol value to a number"},
                    {"{valueOf:function(){return Symbol();},toString:function(){return '2.5';}}","Cannot convert a Symbol value to a number"},
                    {"{valueOf:function(){return 1n;}}","Cannot convert a BigInt value to a number"},
                    {"Symbol()","Cannot convert a Symbol value to a number"},
                    {"Object(Symbol())","Cannot convert a Symbol value to a number"}}) {
                assert(js.eval(std::string("attemptP(x,'miterLimit',3,")+input+")==="+js_quoted("throw TypeError :: "+prefix+sentence+" | 3")).is_truthy());
            }
            assert(js.eval("var calls=0,hint='';attemptP(x,'miterLimit',3,{[Symbol.toPrimitive](h){calls++;hint=h;return h==='number'?2.5:9;}})==='2.5'&&calls===1&&hint==='number'").is_truthy());
            assert(js.eval("attemptP(x,'miterLimit',3,{[Symbol.toPrimitive](h){return h==='string'?'2.5':9;}})==='9'").is_truthy());
            assert(js.eval("attemptP(x,'miterLimit',3,{valueOf:function(){return 9;},toString:function(){return '2.5';}})==='9'").is_truthy());
            assert(js.eval("attemptP(x,'miterLimit',3,{valueOf:function(){return {};},toString:function(){return '2.5';}})==='2.5'").is_truthy());
            assert(js.eval("var marker={},caught='none';x.miterLimit=3;try{x.miterLimit={valueOf:function(){throw marker;}};}catch(e){caught=e;}caught===marker&&x.miterLimit===3").is_truthy());
        }
        assert(js.eval("x.lineCap='round';x.lineJoin='bevel';x.miterLimit=4;x.save();x.lineCap='square';x.lineJoin='round';x.miterLimit=7;x.restore();x.lineCap==='round'&&x.lineJoin==='bevel'&&x.miterLimit===4").is_truthy());
        assert(js.eval("x.save();x.lineCap='square';x.lineJoin='round';x.miterLimit=7;x.reset();x.restore();x.lineCap==='butt'&&x.lineJoin==='miter'&&x.miterLimit===10").is_truthy());
        assert(js.eval("x.lineCap='round';x.lineJoin='bevel';x.miterLimit=4;x.canvas.width=10;x.lineCap==='butt'&&x.lineJoin==='miter'&&x.miterLimit===10").is_truthy());
        assert(js.eval("doorOK(x,p,'lineCap','round','butt','square','round')").is_truthy());
        assert(js.eval("doorOK(x,p,'lineJoin','bevel','miter','round','bevel')").is_truthy());
        assert(js.eval("doorOK(x,p,'miterLimit',3,4,5,6)").is_truthy());
    }
    js.eval(R"JS(
        var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
        var bh=W.document.createElement('canvas').getContext('2d');
        var bo=new W.OffscreenCanvas(8,8).getContext('2d');
        var hdescCap=Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'lineCap');
        var hsetCap=hdescCap.set,hgetCap=hdescCap.get;
        var hsetJoin=Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'lineJoin').set;
        var odescMiter=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bo),'miterLimit');
        var osetMiter=odescMiter.set,ogetMiter=odescMiter.get;
    )JS");
    assert(js.eval("hsetCap.call(bh,'square')===undefined&&bh.lineCap==='square'&&hgetCap.call(bh)==='square'").is_truthy());
    assert(js.eval("hsetJoin.call(bh,'bevel')===undefined&&bh.lineJoin==='bevel'").is_truthy());
    assert(js.eval("osetMiter.call(off,6)===undefined&&off.miterLimit===6&&ogetMiter.call(off)===6").is_truthy());
    assert(js.eval("(function(){try{hsetCap.call({});return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{hsetJoin.call({});return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{osetMiter.call({});return false;}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{hsetCap.call(bh,Symbol());return false;}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype&&e.message===\"Failed to set the 'lineCap' property on 'CanvasRenderingContext2D': Cannot convert a Symbol value to a string\";}})()").is_truthy());
    assert(js.eval("(function(){try{osetMiter.call(off,Symbol());return false;}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype&&e.message===\"Failed to set the 'miterLimit' property on 'OffscreenCanvasRenderingContext2D': Cannot convert a Symbol value to a number\";}})()").is_truthy());
    js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var rh=f.contentDocument.createElement('canvas').getContext('2d');
        var ro=new w.OffscreenCanvas(8,8).getContext('2d');
        rh.lineCap='round';rh.lineJoin='bevel';rh.miterLimit=4;
        ro.lineCap='round';ro.lineJoin='bevel';ro.miterLimit=4;
        f.remove();gc();
    )JS");
    assert(js.eval("rh.lineCap='square';rh.lineCap==='square'&&rh.lineJoin==='bevel'").is_truthy());
    assert(js.eval("rh.lineJoin='round';rh.miterLimit=7;rh.lineJoin==='round'&&rh.miterLimit===7").is_truthy());
    assert(js.eval("rh.lineCap='bogus';rh.lineJoin='bogus';rh.miterLimit=-1;rh.lineCap==='square'&&rh.lineJoin==='round'&&rh.miterLimit===7").is_truthy());
    assert(js.eval("(function(){try{rh.lineCap=Symbol();return false;}catch(e){return e.name==='TypeError'&&Object.getPrototypeOf(e)===w.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("(function(){try{rh.miterLimit=Symbol();return false;}catch(e){return e.name==='TypeError'&&Object.getPrototypeOf(e)===w.TypeError.prototype;}})()").is_truthy());
    assert(js.eval("rh.lineCap={toString:function(){return 'butt';}};rh.lineJoin={toString:function(){return 'miter';}};rh.miterLimit={valueOf:function(){return 8;}};rh.lineCap==='butt'&&rh.lineJoin==='miter'&&rh.miterLimit===8").is_truthy());
    assert(js.eval("ro.lineCap='square';ro.lineJoin='round';ro.miterLimit=9;ro.lineCap==='square'&&ro.lineJoin==='round'&&ro.miterLimit===9").is_truthy());
    assert(js.eval("(function(){var r;{var c=document.createElement('canvas').getContext('2d');r=new WeakRef(c);c.lineCap='round';c.lineJoin='bevel';c.miterLimit=4;}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
    assert(js.eval("(function(){var r;{var c=new OffscreenCanvas(8,8).getContext('2d');r=new WeakRef(c);c.lineCap='round';c.lineJoin='bevel';c.miterLimit=4;}if(typeof gc==='function')gc();return r.deref()!==undefined;})()").is_truthy());
}
