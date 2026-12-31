// Phase 1602, finding 1602: smoothing accessors are shared and receiver-checked
// on both canvas context prototypes, with Chromium's boolean/DOMString behavior.
static std::string quoted(const std::string& text) {
    std::string out = "'";
    for (char c : text) { if (c == '\\' || c == '\'') out += '\\'; out += c; }
    return out + "'";
}

TEST(both_contexts_canvas_smoothing) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function message(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function read(x){return String(x.imageSmoothingEnabled)+'/'+x.imageSmoothingQuality;}
        function attempt(x,name,v){x[name]=name==='imageSmoothingEnabled'?false:'medium';try{x[name]=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x[name];}return String(x[name]);}
        var html=document.createElement('canvas').getContext('2d'),off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for (const char* kind : {"html", "off"}) {
        const std::string interface = std::string(kind) == "html" ? "CanvasRenderingContext2D" : "OffscreenCanvasRenderingContext2D";
        const std::string cross = std::string(kind) == "html" ? "new OffscreenCanvas(8,8).getContext('2d')" : "document.createElement('canvas').getContext('2d')";
        js.eval(std::string("var x=") + kind + ",C=" + interface + ",p=C.prototype,cross=" + cross + ";");
        assert(js.eval("read(x)==='true/low'").is_truthy());
        for (const char* name : {"imageSmoothingEnabled", "imageSmoothingQuality"}) {
            const std::string prop = name;
            js.eval("var d=Object.getOwnPropertyDescriptor(p,'" + prop + "'),get=d.get,set=d.set;");
            assert(js.eval("!x.hasOwnProperty('" + prop + "')&&Object.getOwnPropertyNames(x).indexOf('" + prop + "')<0").is_truthy());
            assert(js.eval("typeof get==='function'&&typeof set==='function'&&d.enumerable&&d.configurable").is_truthy());
            assert(js.eval("get.length===0&&set.length===1&&get.name==='get " + prop + "'&&set.name==='set " + prop + "'&&!get.hasOwnProperty('prototype')&&!set.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new get();})==='TypeError'&&failure(function(){new set();})==='TypeError'").is_truthy());
            assert(js.eval(std::string("var other=") + (std::string(kind) == "html" ? "document.createElement('canvas').getContext('2d')" : "new OffscreenCanvas(8,8).getContext('2d')") + ";var od=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'" + prop + "'),cd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross),'" + prop + "');od.get===get&&od.set===set&&cd.get!==get&&cd.set!==set").is_truthy());
            for (const char* receiver : {"undefined", "null", "{}", "[]", "p", "Object.create(x)", "cross", "x.canvas", "42", "'x'", "new Number(1)"}) {
                assert(js.eval(std::string("failure(function(){get.call(") + receiver + ");})==='TypeError'").is_truthy());
                assert(js.eval(std::string("var n=0;failure(function(){set.call(") + receiver + ",{toString:function(){n++;throw 1;}});})==='TypeError'&&n===0").is_truthy());
            }
            assert(js.eval("message(function(){get.call({});})==='TypeError::Illegal invocation'&&message(function(){set.call({},Symbol());})==='TypeError::Illegal invocation'").is_truthy());
            assert(js.eval(std::string("var n=0;x['") + prop + "']=" + (prop == "imageSmoothingEnabled" ? "true" : "'high'") + ";var v=get.call(x,{toString:function(){n++;throw 1;}});v===" + (prop == "imageSmoothingEnabled" ? "true" : "'high'") + "&&n===0").is_truthy());
            assert(js.eval(std::string("set.call(x);String(x['") + prop + "'])===" + (prop == "imageSmoothingEnabled" ? "'false'" : "'high'")).is_truthy());
            assert(js.eval(std::string("var n=0;set.call(x,") + (prop == "imageSmoothingEnabled" ? "false" : "'medium'") + ",{toString:function(){n++;throw 1;}})===undefined&&n===0").is_truthy());
        }
        for (const auto& [value, expected] : {std::pair{"false","false"},{"true","true"},{"0","false"},{"1","true"},{"-1","true"},{"''","false"},{"'false'","true"},{"null","false"},{"undefined","false"},{"NaN","false"},{"Infinity","true"},{"0n","false"},{"1n","true"},{"Symbol()","true"},{"Object(Symbol())","true"},{"[]","true"},{"[0]","true"},{"{}","true"},{"new Boolean(false)","true"}}) {
            assert(js.eval(std::string("attempt(x,'imageSmoothingEnabled',") + value + ")===" + quoted(expected)).is_truthy());
        }
        assert(js.eval("var n=0;var o={toString:function(){n++;throw 1;},valueOf:function(){n++;throw 2;}};o[Symbol.toPrimitive]=function(){n++;throw 3;};attempt(x,'imageSmoothingEnabled',o)==='true'&&n===0").is_truthy());
        for (const auto& [value, expected] : {std::pair{"'low'","low"},{"'medium'","medium"},{"'high'","high"},{"'HIGH'","medium"},{"' high '","medium"},{"''","medium"},{"'auto'","medium"},{"'high\\0'","medium"},{"0","medium"},{"null","medium"},{"undefined","medium"},{"true","medium"},{"1n","medium"},{"['high']","high"},{"['h','igh']","medium"},{"new String('low')","low"},{"new Number(1)","medium"}}) {
            assert(js.eval(std::string("attempt(x,'imageSmoothingQuality',") + value + ")===" + quoted(expected)).is_truthy());
        }
        assert(js.eval("var h='';var o={};o[Symbol.toPrimitive]=function(v){h=v;return 'high';};attempt(x,'imageSmoothingQuality',o)==='high'&&h==='string'").is_truthy());
        assert(js.eval("var n=0;attempt(x,'imageSmoothingQuality',{toString:function(){n++;return 'high';},valueOf:function(){n++;return 'low';}})==='high'&&n===1").is_truthy());
        assert(js.eval("var n=0;attempt(x,'imageSmoothingQuality',{toString:function(){n++;return {};},valueOf:function(){n++;return 'low';}})==='low'&&n===2").is_truthy());
        assert(js.eval("attempt(x,'imageSmoothingQuality',{toString:5,valueOf:function(){return 'high';}})==='high'").is_truthy());
        assert(js.eval("attempt(x,'imageSmoothingQuality',{[Symbol.toPrimitive]:null,toString:function(){return 'high';}})==='high'").is_truthy());
        const std::string prefix = "Failed to set the 'imageSmoothingQuality' property on '" + interface + "': ";
        for (const auto& [value, sentence] : {std::pair{"{[Symbol.toPrimitive]:5,toString:function(){return 'high';}}","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '[object Object]' is not a function"},
                {"{[Symbol.toPrimitive]:function(){return {};}}","Cannot convert object to primitive value"},
                {"{toString:function(){return {};},valueOf:function(){return {};}}","Cannot convert object to primitive value"},
                {"Symbol()","Cannot convert a Symbol value to a string"},{"Object(Symbol())","Cannot convert a Symbol value to a string"},
                {"{toString:function(){return Symbol();}}","Cannot convert a Symbol value to a string"}}) {
            assert(js.eval(std::string("attempt(x,'imageSmoothingQuality',") + value + ")===" + quoted("throw TypeError :: " + prefix + sentence + " | medium")).is_truthy());
        }
        assert(js.eval("var m={};x.imageSmoothingQuality='medium';try{x.imageSmoothingQuality={toString:function(){throw m;}};}catch(e){var caught=e;}caught===m&&x.imageSmoothingQuality==='medium'").is_truthy());
        assert(js.eval("x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';x.save();x.imageSmoothingEnabled=true;x.imageSmoothingQuality='low';var a=read(x);x.restore();a==='true/low'&&read(x)==='false/high'").is_truthy());
        assert(js.eval("x.save();x.imageSmoothingEnabled=false;x.imageSmoothingQuality='medium';x.reset();var a=read(x);x.restore();a==='true/low'&&read(x)==='true/low'").is_truthy());
        assert(js.eval("x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';x.canvas.width=9;read(x)==='true/low'").is_truthy());
        assert(js.eval("x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';other.imageSmoothingEnabled=true;other.imageSmoothingQuality='medium';read(x)==='false/high'&&read(other)==='true/medium'").is_truthy());
        assert(js.eval("x").canvas_context()->image_smoothing_enabled == false);
        assert(js.eval("x").canvas_context()->image_smoothing_quality == "high");
        assert(js.eval("x.imageSmoothingEnabled=false;Object.defineProperty(x,'imageSmoothingEnabled',{value:'shadow',writable:true,configurable:true});var a=x.imageSmoothingEnabled;x.imageSmoothingEnabled='written';var b=x.imageSmoothingEnabled;delete x.imageSmoothingEnabled;a==='shadow'&&b==='written'&&x.imageSmoothingEnabled===false").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(p,'imageSmoothingQuality');x.imageSmoothingQuality='high';delete p.imageSmoothingQuality;var a=String(x.imageSmoothingQuality);x.imageSmoothingQuality='medium';var b=x.imageSmoothingQuality+','+x.hasOwnProperty('imageSmoothingQuality');delete x.imageSmoothingQuality;Object.defineProperty(p,'imageSmoothingQuality',d);a==='undefined'&&b==='medium,true'&&x.imageSmoothingQuality==='high'").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(p,'imageSmoothingEnabled');x.imageSmoothingEnabled=false;var seen='none';Object.defineProperty(p,'imageSmoothingEnabled',{get:d.get,set:function(v){seen=v;},enumerable:true,configurable:true});x.imageSmoothingEnabled=true;var a=seen+','+x.imageSmoothingEnabled;d.set.call(x,true);Object.defineProperty(p,'imageSmoothingEnabled',d);a==='true,false'&&x.imageSmoothingEnabled===true").is_truthy());
        assert(js.eval(R"JS(
            var wf=document.createElement('iframe');document.body.appendChild(wf);var W=wf.contentWindow;
            var foreign=C===CanvasRenderingContext2D?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
            var fd=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'imageSmoothingQuality'),d=Object.getOwnPropertyDescriptor(p,'imageSmoothingQuality');
            fd.set.call(x,'high');d.set.call(foreign,'low');var ok=x.imageSmoothingQuality==='high'&&foreign.imageSmoothingQuality==='low';
            try{fd.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{d.get.call({});ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            try{fd.set.call(x,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===W.TypeError.prototype;}
            try{d.set.call(foreign,Symbol());ok=false;}catch(e){ok=ok&&Object.getPrototypeOf(e)===TypeError.prototype;}
            ok
        )JS").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(p,'imageSmoothingQuality');gc();d.set.call(x,'low');d.get.call(x)==='low'").is_truthy());
    }
    assert(js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var x=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
        var d=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'imageSmoothingQuality'),e=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'imageSmoothingEnabled');
        x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';o.imageSmoothingEnabled=false;o.imageSmoothingQuality='high';f.remove();
        var before=read(x)+'/'+read(o);d.set.call(x,'medium');e.set.call(x,true);o.imageSmoothingQuality='medium';
        var sym='none';try{d.set.call(x,Symbol());}catch(err){sym=err.name+','+(Object.getPrototypeOf(err)===w.TypeError.prototype);}
        before==='true/low/false/high'&&read(x)==='true/medium'&&read(o)==='false/medium'&&sym==='TypeError,true'
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var x=w.document.createElement('canvas').getContext('2d');x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';
        x.imageSmoothingQuality={toString:function(){f.remove();return 'medium';}};read(x)==='true/medium'
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
        var c=w.document.createElement('canvas'),x=c.getContext('2d');x.imageSmoothingEnabled=false;x.imageSmoothingQuality='high';
        document.body.appendChild(c);f.remove();read(x)==='false/high'
    )JS").is_truthy());
}
