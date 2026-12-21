// Phase 1272: arc validates arguments in the operation's realm and respects drawing lifetime.
TEST(retained_arc_lifetime) {
    TestPage page;
    auto& js=page.js;
    assert(js.eval(R"JS(
        function fail(f){try{f();return 'none';}catch(e){return e.name;}}
        function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
        var html=make(false),off=make(true),ok=true;
        [false,true].forEach(function(isOff){
            var x=isOff?off:html,other=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.arc,d=Object.getOwnPropertyDescriptor(p,'arc');
            ok=ok&&!x.hasOwnProperty('arc')&&r===p.arc&&r===other.arc&&d.writable&&d.enumerable&&d.configurable&&r.name==='arc'&&r.length===5&&!r.hasOwnProperty('prototype');
            ok=ok&&fail(function(){new r(1,2,3,4,5);})==='TypeError';
            [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,2,new Path2D()].forEach(function(receiver){
                var calls=0;ok=ok&&fail(function(){r.call(receiver,{valueOf:function(){calls++;return 8;}},8,6,0,1);})==='TypeError'&&calls===0;
            });
            var calls=0;ok=ok&&fail(function(){r.call(x,{valueOf:function(){calls++;return 8;}},8,6,0);})==='TypeError'&&calls===0;
            var seen='',args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;return n===0?NaN:2;}});})(i);r.apply(x,args);ok=ok&&seen==='01234'&&!x.isPointInStroke(14,8);
            var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 8;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='r';return 6;}},0,1);ok=false;}catch(e){ok=ok&&e===marker&&seen==='xy';}
            ok=ok&&fail(function(){r.call(x,8,8,Symbol(),0,1);})==='TypeError';
            var hint='',v={};v[Symbol.toPrimitive]=function(h){hint=h;return '8';};r.call(other,v,'8','6','0',String(Math.PI*2),false,{valueOf:function(){throw marker;}});
            ok=ok&&hint==='number'&&!x.isPointInStroke(14,8)&&other.isPointInStroke(14,8);
            var dir={valueOf:function(){throw marker;}};x.beginPath();r.call(x,10,10,6,0,Math.PI,dir);ok=ok&&x.isPointInStroke(10,4)&&!x.isPointInStroke(10,16);
            x.beginPath();r.call(x,10,10,6,0,Math.PI,Symbol());ok=ok&&x.isPointInStroke(10,4)&&!x.isPointInStroke(10,16);
            x.beginPath();r.call(x,10,10,6,0,Math.PI,undefined);ok=ok&&!x.isPointInStroke(10,4)&&x.isPointInStroke(10,16);
            ok=ok&&fail(function(){r.call(x,8,8,-1,0,1);})==='IndexSizeError'&&fail(function(){r.call(x,8,8,-1e-45,0,1);})==='IndexSizeError';
            ok=ok&&r.call(x,8,8,-1e-300,0,1)===undefined&&r.call(x,1e40,8,-1,0,1)===undefined;
            ok=ok&&r.call(x,NaN,8,-1,0,1)===undefined&&r.call(x,8,8,-Infinity,0,1)===undefined&&r.call(x,8,8,-0,0,1)===undefined;
            Object.setPrototypeOf(x,null);ok=ok&&r.call(x,8,8,6,0,1)===undefined;Object.setPrototypeOf(x,p);
            x.beginPath();r.call(x,8,8,6,0,Math.PI*2);x.strokeStyle='#0000ff';x.lineWidth=2;x.stroke();ok=ok&&x.getImageData(14,8,1,1).data[2]>0;
            var old=d;p.arc=function(){return 7;};ok=ok&&x.arc()===7&&other.arc()===7;Object.defineProperty(p,'arc',old);
            delete p.arc;ok=ok&&!('arc' in x)&&r.call(x,8,8,6,0,1)===undefined;Object.defineProperty(p,'arc',old);
        });
        ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var life=true;
        ['html','off'].forEach(function(kind){
            var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
            ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
                var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError,D=w.DOMException;
                var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
                var saved=x.arc,fn=door==='saved'?saved:p.arc,probe=x.isPointInStroke,d=Object.getOwnPropertyDescriptor(w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,'arc');
                life=life&&!x.hasOwnProperty('arc')&&d.value===saved&&d.writable&&d.enumerable&&d.configurable&&saved.length===5&&saved.name==='arc';
                if(state==='removed')f.remove();gc();
                var seen='',args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;return [8,8,6,0,Math.PI*2][n];}});})(i);fn.apply(x,args);
                life=life&&seen==='01234'&&(probe.call(x,14,8)===(kind==='off'||state==='kept'));
                var n=0;life=life&&fail(function(){fn.call({}, {valueOf:function(){n++;return 8;}},8,6,0,1);})==='TypeError'&&n===0;
                life=life&&fail(function(){fn.call(x,{valueOf:function(){n++;return 8;}},8,6,0);})==='TypeError'&&n===0;
                var marker={};try{fn.call(x,8,{valueOf:function(){throw marker;}},6,0,1);life=false;}catch(e){life=life&&e===marker;}
                [function(){fn.call({});},function(){fn.call(x,8,8,6,0);},function(){fn.call(x,Symbol(),8,6,0,1);}].forEach(function(call){try{call();life=false;}catch(e){life=life&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}});
                seen='';args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;return n===2?-1:n;}});})(i);
                try{fn.apply(x,args);life=false;}catch(e){life=life&&seen==='01234'&&e.name==='IndexSizeError'&&e.code===1&&(e instanceof D)===(door==='saved')&&(e instanceof DOMException)===(door==='local');}
                life=life&&fn.call(x,NaN,8,-1,0,1)===undefined;
            });});
            var foreign=document.createElement('iframe');document.body.appendChild(foreign);var fw=foreign.contentWindow,D=fw.DOMException,fx=kind==='html'?fw.document.createElement('canvas').getContext('2d'):new fw.OffscreenCanvas(32,32).getContext('2d'),borrow=fx.arc,live=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');
            foreign.remove();gc();borrow.call(live,8,8,6,0,Math.PI*2);life=life&&live.isPointInStroke(14,8);
            try{borrow.call(live,8,8,-1,0,1);life=false;}catch(e){life=life&&e instanceof D&&!(e instanceof DOMException)&&e.name==='IndexSizeError';}
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');var args=[],seen='';
            for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return [8,8,6,0,Math.PI*2][n];}});})(i);
            x.arc.apply(x,args);life=life&&seen==='01234'&&(x.isPointInStroke(14,8)===(kind==='off'));
        });
        ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.arc,probe=x.isPointInStroke;
            if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,8,8,6,0,Math.PI*2);life=life&&(probe.call(x,14,8)===(when==='before'));
        });
        var into=document.createElement('iframe');document.body.appendChild(into);var c=document.createElement('canvas'),q=c.getContext('2d'),fn=q.arc,probe=q.isPointInStroke;into.contentDocument.adoptNode(c);into.remove();fn.call(q,8,8,6,0,Math.PI*2);life=life&&!probe.call(q,14,8);
        life
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("arc");
        JsValue dom_proto=navigated.js.eval("DOMException.prototype");
        navigated.js.navigate_document(std::make_shared<Document>());Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(8),JsValue::make_number(8),JsValue::make_number(6),JsValue::make_number(0),JsValue::make_number(6.283185307179586)};
        js_call(saved,retained,args);assert(retained.canvas_context()->is_point_in_stroke(14,8)==offscreen);
        retained.canvas_context()->begin_path();
        js_call(js.eval(offscreen?"OffscreenCanvasRenderingContext2D.prototype.arc":"CanvasRenderingContext2D.prototype.arc"),retained,args);
        assert(retained.canvas_context()->is_point_in_stroke(14,8)==offscreen);
        args[2]=JsValue::make_number(-1);
        try { js_call(saved,retained,args);assert(false); }
        catch (const JsThrow& error) { assert(error.value.get_property("name").to_string()=="IndexSizeError");assert(error.value.get_property("code").to_number()==1);assert(error.value.property_cell()->prototype==dom_proto.property_cell()); }
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedArc=html.arc;html=null;");Heap::default_heap().collect_garbage();assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');OffscreenCanvasRenderingContext2D.prototype.arc.call(x,8,8,6,0,Math.PI*2);x.isPointInStroke(14,8)").is_truthy());
}
