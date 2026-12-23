// Phase 1345, finding 1345: setLineDash is a shared receiver-checked
// operation with Blink sequence conversion, on both context prototypes.
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_set_line_dashes) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function throwsMsg(f){try{f();return 'none';}catch(e){return e.name+'::'+e.message;}}
        function dashOf(x){return x.getLineDash().join(',');}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        const std::string iface=std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        const std::string prefix="Failed to execute 'setLineDash' on '"+iface+"': ";
        js.eval(std::string("var x=")+kind+",C="+iface+",p=C.prototype,fn=x.setLineDash;");
        assert(js.eval("!x.hasOwnProperty('setLineDash')&&fn===p.setLineDash").is_truthy());
        assert(js.eval("var descriptor=Object.getOwnPropertyDescriptor(p,'setLineDash');descriptor.writable&&descriptor.enumerable&&descriptor.configurable&&fn.length===1&&fn.name==='setLineDash'&&!fn.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new fn([1]);})==='TypeError'").is_truthy());
        assert(js.eval("String(fn.call(x,[1,2]))==='undefined'&&dashOf(x)==='1,2'").is_truthy());
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","C===CanvasRenderingContext2D?off:html","x.canvas","42","'x'","new Number(1)"}) {
            assert(js.eval(std::string("var calls=0;failure(function(){fn.call(")+receiver+",[{valueOf:function(){calls++;throw 1;}}]);})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval("throwsMsg(function(){fn.call({},[1]);})==='TypeError::Illegal invocation'").is_truthy());
        assert(js.eval("throwsMsg(function(){fn.call({},);})==='TypeError::Illegal invocation'").is_truthy());
        assert(js.eval(std::string("x.setLineDash([7,8]);throwsMsg(function(){fn.call(x);})===")+js_quoted("TypeError::"+prefix+"1 argument required, but only 0 present.")+"&&dashOf(x)==='7,8'").is_truthy());
        assert(js.eval("var calls=0;fn.call(x,[9],{valueOf:function(){calls++;return 1;}},Symbol());dashOf(x)==='9,9'&&calls===0").is_truthy());
        assert(js.eval("var other=C===CanvasRenderingContext2D?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');other.setLineDash([3,4,5]);fn.call(other,[13,14]);dashOf(other)==='13,14'&&dashOf(x)==='9,9'").is_truthy());
        assert(js.eval("var savedGetter=x.getLineDash;Object.setPrototypeOf(x,null);fn.call(x,[15,16]);var ok=savedGetter.call(x).join(',')==='15,16';Object.setPrototypeOf(x,p);ok").is_truthy());
        // Sequence-argument refusals, in the browser's own sentences.
        for(const auto& [input, sentence] : std::vector<std::pair<std::string,std::string>>{
                {"null","The provided value cannot be converted to a sequence."},
                {"undefined","The provided value cannot be converted to a sequence."},
                {"5","The provided value cannot be converted to a sequence."},
                {"'34'","The provided value cannot be converted to a sequence."},
                {"true","The provided value cannot be converted to a sequence."},
                {"1n","The provided value cannot be converted to a sequence."},
                {"Symbol()","The provided value cannot be converted to a sequence."},
                {"function(){}","The object must have a callable @@iterator property."},
                {"{}","The object must have a callable @@iterator property."},
                {"{0:3,1:4,length:2}","The object must have a callable @@iterator property."},
                {"new DataView(new ArrayBuffer(8))","The object must have a callable @@iterator property."},
                {"{[Symbol.iterator]:5}","@@iterator must be a callable."},
                {"{[Symbol.iterator]:null}","The object must have a callable @@iterator property."},
                {"{[Symbol.iterator](){return 5;}}","Iterator object must be an object."},
                {"{[Symbol.iterator](){return {};}}","Expected next() function on iterator."},
                {"{[Symbol.iterator](){return {next:5};}}","Expected next() function on iterator."},
                {"{[Symbol.iterator](){return {next(){return 5;}};}}","Expected iterator.next() to return an Object."},
                {"[1,10n,3]","Cannot convert a BigInt value to a number"},
                {"[1,Symbol(),3]","Cannot convert a Symbol value to a number"},
                {"[1,Object(Symbol()),3]","Cannot convert a Symbol value to a number"},
                {"[1,Object(10n),3]","Cannot convert a BigInt value to a number"},
                {"[{valueOf:function(){return {};},toString:function(){return {};}},2]","Cannot convert object to primitive value"},
                {"[{[Symbol.toPrimitive](){return {};} },2]","Cannot convert object to primitive value"},
                {"[{[Symbol.toPrimitive]:5,valueOf:function(){return 3;}},2]","'5' returned for property 'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function"}}) {
            std::string code="x.setLineDash([7,8]);throwsMsg(function(){x.setLineDash("+std::string(input);
            code+=");})==="+js_quoted("TypeError::"+prefix+sentence)+"&&dashOf(x)==='7,8'";
            assert(js.eval(code).is_truthy());
        }
        // Convertible sequences and items.
        assert(js.eval("x.setLineDash(new Set([5,6]));dashOf(x)==='5,6'").is_truthy());
        assert(js.eval("x.setLineDash(new Uint8Array([7,8]));dashOf(x)==='7,8'").is_truthy());
        assert(js.eval("x.setLineDash(new Float64Array([0.5,1.5]));dashOf(x)==='0.5,1.5'").is_truthy());
        assert(js.eval("function* gen(){yield 9;yield 10;}x.setLineDash(gen());dashOf(x)==='9,10'").is_truthy());
        assert(js.eval("(function(){x.setLineDash(arguments);})(11,12);dashOf(x)==='11,12'").is_truthy());
        assert(js.eval("x.setLineDash(new String('34'));dashOf(x)==='3,4'").is_truthy());
        assert(js.eval("x.setLineDash(['3',true,null]);dashOf(x)==='3,1,0,3,1,0'").is_truthy());
        assert(js.eval("x.setLineDash([new Number(6),new String('8')]);dashOf(x)==='6,8'").is_truthy());
        assert(js.eval("x.setLineDash([[5],[]]);dashOf(x)==='5,0'").is_truthy());
        assert(js.eval("x.setLineDash([new Date(6),2]);dashOf(x)==='6,2'").is_truthy());
        assert(js.eval("var hint='';x.setLineDash([{ [Symbol.toPrimitive](h){hint=h;return 7;} },2]);hint==='number'&&dashOf(x)==='7,2'").is_truthy());
        assert(js.eval("x.setLineDash([7,8]);var seen='';x.setLineDash([{valueOf:function(){seen+='a';return 'x';}},{valueOf:function(){seen+='b';return 2;}}]);seen==='ab'&&dashOf(x)==='7,8'").is_truthy());
        assert(js.eval("var marker={};x.setLineDash([7,8]);var caught='none';try{x.setLineDash([-1,{valueOf:function(){throw marker;}}]);}catch(e){caught=e;}caught===marker&&dashOf(x)==='7,8'").is_truthy());
        // The iterator is pulled and converted one item at a time, and no
        // error path calls its return method.
        assert(js.eval(R"JS(
            var seen='',vals=[{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';return 2;}}];var i=0;
            var it={[Symbol.iterator](){return {next(){seen+='n';return i<2?{value:vals[i++],done:false}:{done:true};},return(){seen+='r';return {};}};}};
            x.setLineDash(it);seen==='nxnyn'&&dashOf(x)==='1,2'
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var seen='',marker={},it={[Symbol.iterator](){return {next(){return {value:{valueOf:function(){seen+='x';throw marker;}},done:false};},return(){seen+='r';return {};}};}};
            x.setLineDash([7,8]);var caught='none';try{x.setLineDash(it);}catch(e){caught=e;}
            caught===marker&&seen==='x'&&dashOf(x)==='7,8'
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var seen='';function* gf(){try{yield {valueOf:function(){seen+='x';throw {};}};}finally{seen+='f';}}
            x.setLineDash([7,8]);try{x.setLineDash(gf());}catch(e){}
            seen==='x'&&dashOf(x)==='7,8'
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var marker={},caught='none';x.setLineDash([7,8]);
            try{x.setLineDash({[Symbol.iterator](){return {next(){throw marker;}};}});}catch(e){caught=e;}
            caught===marker&&dashOf(x)==='7,8'
        )JS").is_truthy());
        assert(js.eval(R"JS(
            var marker={},caught='none';x.setLineDash([7,8]);
            try{x.setLineDash({get [Symbol.iterator](){throw marker;}});}catch(e){caught=e;}
            caught===marker&&dashOf(x)==='7,8'
        )JS").is_truthy());
        assert(js.eval("x.setLineDash({[Symbol.iterator](){var i=0;return {next(){return i++<1?{value:3,done:0}:{value:9,done:'yes'};}};}});dashOf(x)==='3,3'").is_truthy());
        assert(js.eval("var longIt={[Symbol.iterator](){var i=0;return {next(){return i++<5000?{value:1,done:false}:{done:true};}};}};x.setLineDash(longIt);x.getLineDash().length===5000").is_truthy());
        // True arrays bypass @@iterator and re-read length for every item.
        assert(js.eval("var a=[4,5];a[Symbol.iterator]=function*(){yield 6;};x.setLineDash(a);dashOf(x)==='4,5'").is_truthy());
        assert(js.eval("var a=[4,5];a[Symbol.iterator]=5;x.setLineDash(a);dashOf(x)==='4,5'").is_truthy());
        assert(js.eval("var a=[4,5];Object.defineProperty(a,Symbol.iterator,{get(){throw {};}});x.setLineDash(a);dashOf(x)==='4,5'").is_truthy());
        assert(js.eval("var a=Reflect.construct(Array,[6,7],function My(){});a[Symbol.iterator]=function*(){yield 8;};x.setLineDash(a);dashOf(x)==='6,7'").is_truthy());
        assert(js.eval("var a=[3,4];Object.setPrototypeOf(a,null);x.setLineDash(a);dashOf(x)==='3,4'").is_truthy());
        assert(js.eval("var a=[{valueOf:function(){a.push(99);return 1;}},2];x.setLineDash(a);dashOf(x)==='1,2,99,1,2,99'").is_truthy());
        assert(js.eval("var a=[{valueOf:function(){a.pop();return 1;}},2,3];x.setLineDash(a);dashOf(x)==='1,2'").is_truthy());
        assert(js.eval("var a=[{valueOf:function(){a[1]=77;return 1;}},2];x.setLineDash(a);dashOf(x)==='1,77'").is_truthy());
        assert(js.eval("var a=[{valueOf:function(){a.length=1;return 1;}},2,3];x.setLineDash(a);dashOf(x)==='1,1'").is_truthy());
        assert(js.eval("var a=[0,0],seen='';Object.defineProperty(a,'0',{get(){seen+='g';return 5;}});Object.defineProperty(a,'1',{get(){seen+='h';return 6;}});x.setLineDash(a);seen==='gh'&&dashOf(x)==='5,6'").is_truthy());
        assert(js.eval("x.setLineDash([7,8]);x.setLineDash(new Array(3));dashOf(x)==='7,8'").is_truthy());
        assert(js.eval("var a=new Uint8Array([3,4]);a[Symbol.iterator]=function*(){yield 9;};x.setLineDash(a);dashOf(x)==='9,9'").is_truthy());
        // Doubles are judged as written; storage is float, saturating.
        for(const char* input : {"[]","[1]","[1,2,3]","[0,0]","[0,2,0]","[-0,2]","[0.5,1.25]","[0.1,0.2]","[1e-40,2e-40]","[1e-300,2]","[5e-324,2]","[1e30,2]","[3e38,2]"}) {
            js.eval(std::string("x.setLineDash(")+input+");");
            const auto expected=js.eval("x").canvas_context()->get_line_dash();
            const auto actual=js.eval("x.getLineDash()").array_elements();
            assert(actual.size()==expected.size());
            for(size_t i=0;i<actual.size();++i) {
                assert(actual[i].to_number()==expected[i]);
                assert(std::signbit(actual[i].to_number())==std::signbit(expected[i]));
            }
        }
        assert(js.eval("x.setLineDash([-0,2]);Object.is(x.getLineDash()[0],-0)").is_truthy());
        assert(js.eval("x.setLineDash([1e40,2]);x.getLineDash()[0]===3.4028234663852886e+38&&x.getLineDash()[1]===2").is_truthy());
        assert(js.eval("x.setLineDash([Number.MAX_VALUE,2]);x.getLineDash()[0]===3.4028234663852886e+38").is_truthy());
        assert(js.eval("x.setLineDash([3.4028236e38,2]);x.getLineDash()[0]===3.4028234663852886e+38").is_truthy());
        for(const char* input : {"[-1e-300,2]","[-5e-324,2]","[-1,2]","[2,-1]","[NaN,2]","[Infinity,2]","[1e309,2]","[-1e40,2]","[1,,3]","[3,undefined]"}) {
            assert(js.eval(std::string("x.setLineDash([7,8]);x.setLineDash(")+input+");dashOf(x)==='7,8'").is_truthy());
        }
        // Prototype doors and the state around the setter.
        assert(js.eval("fn.call(x,[1,2]);x.setLineDash=function(){return 7;};var first=x.setLineDash();delete x.setLineDash;first===7&&dashOf(x)==='1,2'&&x.setLineDash===fn").is_truthy());
        assert(js.eval("var replaced='none';try{Object.defineProperty(p,'setLineDash',{value:function(){return 123;},writable:true,enumerable:true,configurable:true});replaced=String(x.setLineDash([1]));}finally{Object.defineProperty(p,'setLineDash',descriptor);}replaced==='123'").is_truthy());
        assert(js.eval("delete p.setLineDash;fn.call(x,[15,16]);var ok=dashOf(x)==='15,16';Object.defineProperty(p,'setLineDash',descriptor);ok").is_truthy());
        assert(js.eval("x.setLineDash([2,3]);x.lineDashOffset=4;x.save();x.setLineDash([4,5,6]);x.lineDashOffset=7;dashOf(x)==='4,5,6,4,5,6'&&x.lineDashOffset===7").is_truthy());
        assert(js.eval("x.restore();dashOf(x)==='2,3'&&x.lineDashOffset===4").is_truthy());
        assert(js.eval("x.lineDashOffset=11;x.setLineDash([1,2]);x.lineDashOffset===11").is_truthy());
        assert(js.eval("x.canvas.width=9;dashOf(x)===''&&x.lineDashOffset===0").is_truthy());
        if(std::string(kind)=="html")
            assert(js.eval("x.setLineDash([6,7]);x.reset();dashOf(x)===''").is_truthy());
        // A removed frame's retained contexts still take a dash, saved and
        // local operations alike, also when removal happens mid-conversion.
        assert(js.eval(R"JS(
            function frameTrial(offscreen){
              var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
              var c=offscreen?new w.OffscreenCanvas(8,8).getContext('2d'):w.document.createElement('canvas').getContext('2d');
              c.setLineDash([1,2]);
              var vals=[{valueOf:function(){f.remove();return 9;}},{valueOf:function(){return 10;}}];var i=0;
              var it={[Symbol.iterator](){return {next(){return i<2?{value:vals[i++],done:false}:{done:true};}};}};
              c.setLineDash(it);return c.getLineDash().join(',');
            }
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
            var hx=w.document.createElement('canvas').getContext('2d'),hy=w.document.createElement('canvas').getContext('2d'),oc=new w.OffscreenCanvas(8,8).getContext('2d');
            var saved=hx.setLineDash;
            hx.setLineDash([1,2]);hy.setLineDash([1,2]);oc.setLineDash([1,2]);f.remove();
            saved.call(hx,[3,4]);CanvasRenderingContext2D.prototype.setLineDash.call(hy,[5,6]);oc.setLineDash([7,8]);
            hx.getLineDash().join(',')==='3,4'&&hy.getLineDash().join(',')==='5,6'&&oc.getLineDash().join(',')==='7,8'&&frameTrial(false)==='9,10'&&frameTrial(true)==='9,10'
        )JS").is_truthy());
    }
    // Cross-realm borrowing in both directions, and a saved operation whose
    // realm has ended: the setter needs no Realm, only its receiver.
    {
        JsValue foreign,foreign_fn,foreign_error_proto;
        {
            TestPage second;
            foreign=second.js.eval("var fx=document.createElement('canvas').getContext('2d');fx.setLineDash([3,7]);fx");
            foreign_fn=second.js.eval("CanvasRenderingContext2D.prototype.setLineDash");
            foreign_error_proto=second.js.eval("TypeError.prototype");
            JsValue local=js.eval("document.createElement('canvas').getContext('2d')");
            JsValue reverse=js_call(foreign_fn,local,{js.eval("[17,18]")});
            assert(local.canvas_context()->get_line_dash().size()==2&&local.canvas_context()->get_line_dash()[0]==17.0f);
            assert(reverse.is_undefined());
        }
        Heap::default_heap().collect_garbage();
        JsValue local_fn=js.eval("CanvasRenderingContext2D.prototype.setLineDash");
        js_call(local_fn,foreign,{js.eval("[9,10]")});
        assert(foreign.canvas_context()->get_line_dash().size()==2&&foreign.canvas_context()->get_line_dash()[1]==10.0f);
        js_call(foreign_fn,foreign,{js.eval("[11,12]")});
        assert(foreign.canvas_context()->get_line_dash().size()==2&&foreign.canvas_context()->get_line_dash()[0]==11.0f);
        try{js_call(foreign_fn,js.eval("{}"),{js.eval("[1]")});assert(false);}
        catch(const JsThrow& error){assert(error.value.property_cell()->prototype==foreign_error_proto.property_cell());assert(error.value.get_property("message").to_string()=="Illegal invocation");}
        try{js_call(foreign_fn,foreign,{js.eval("[Symbol()]")});assert(false);}
        catch(const JsThrow& error){assert(error.value.property_cell()->prototype==foreign_error_proto.property_cell());assert(error.value.get_property("message").to_string()=="Failed to execute 'setLineDash' on 'CanvasRenderingContext2D': Cannot convert a Symbol value to a number");}
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("html.setLineDash([3,7]);var retained=html.setLineDash,kept=html.getLineDash();html=null;canvas=null;x=null;other=null;fn=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    assert(js.eval("kept.join(',')==='3,7'").is_truthy());
    const auto settled=Heap::default_heap().stats().alive_cells;
    js.eval("for(var i=0;i<200;i++)off.setLineDash([1,2]);");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells<=settled+8);
    {
        JsInterpreter documentless;
        assert(documentless.eval("var x=new OffscreenCanvas(2,2).getContext('2d');x.setLineDash(new Set([1,2]));!x.hasOwnProperty('setLineDash')&&x.setLineDash===OffscreenCanvasRenderingContext2D.prototype.setLineDash&&x.getLineDash().join(',')==='1,2'").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        wjs.eval(R"JS(
            var source="var x=new OffscreenCanvas(2,2).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;function* g(){yield 3;yield 4;}x.setLineDash(g());var ok=!x.hasOwnProperty('setLineDash')&&x.setLineDash===p.setLineDash&&x.getLineDash().join(',')==='3,4';x.setLineDash([1e40,2]);ok=ok&&x.getLineDash()[0]===3.4028234663852886e+38;try{p.setLineDash.call({});ok=false;}catch(e){ok=ok&&e.name==='TypeError';}postMessage(String(ok));";
        )JS");
        for(const char* options : {"",",{type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(source)")+options+");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(std::chrono::steady_clock::now()<deadline&&wjs.eval("reply===''&&error===''" ).is_truthy()) {
                EventLoop::default_loop().tick();EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());
            assert(wjs.eval("reply").to_string()=="true");
            wjs.eval("worker.terminate();worker=null;");
            WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::join_agent(previous_agent);
}
