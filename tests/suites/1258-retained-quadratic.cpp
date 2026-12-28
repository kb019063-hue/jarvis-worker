// Phase 1258: quadratic curves respect the receiver's drawing lifetime.
TEST(retained_quadratic_lifetime) {
    TestPage page;
    auto& js=page.js;
    assert(js.eval(R"JS(
        function fail(f){try{f();return 'none';}catch(e){return e.name;}}
        function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
        var html=make(false),off=make(true),ok=true;
        [false,true].forEach(function(isOff){
            var x=isOff?off:html,other=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.quadraticCurveTo,d=Object.getOwnPropertyDescriptor(p,'quadraticCurveTo');
            ok=ok&&!x.hasOwnProperty('quadraticCurveTo')&&r===p.quadraticCurveTo&&r===other.quadraticCurveTo&&d.writable&&d.enumerable&&d.configurable&&r.name==='quadraticCurveTo'&&r.length===4&&!r.hasOwnProperty('prototype');
            ok=ok&&fail(function(){new r(1,2,3,4);})==='TypeError';
            [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,2,new Path2D()].forEach(function(receiver){
                var calls=0;ok=ok&&fail(function(){r.call(receiver,{valueOf:function(){calls++;return 2;}},2,14,14);})==='TypeError'&&calls===0;
            });
            var calls=0;ok=ok&&fail(function(){r.call(x,{valueOf:function(){calls++;return 2;}},2,14);})==='TypeError'&&calls===0;
            var seen='',args=[];for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;return n===0?NaN:2;}});})(i);r.apply(x,args);ok=ok&&seen==='0123'&&!x.isPointInStroke(8,8);
            var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='z';return 14;}},14);ok=false;}catch(e){ok=ok&&e===marker&&seen==='xy';}
            ok=ok&&fail(function(){r.call(x,2,2,Symbol(),14);})==='TypeError';
            var hint='',v={};v[Symbol.toPrimitive]=function(h){hint=h;return '2';};other.moveTo(2,2);r.call(other,v,'2','14','14',{valueOf:function(){throw marker;}});
            ok=ok&&hint==='number'&&!x.isPointInStroke(8,8)&&other.isPointInStroke(8,8);
            Object.setPrototypeOf(x,null);ok=ok&&r.call(x,2,2,14,14)===undefined;Object.setPrototypeOf(x,p);
            x.beginPath();x.moveTo(2,2);r.call(x,2,2,14,14);x.strokeStyle='#0000ff';x.lineWidth=2;x.stroke();ok=ok&&x.getImageData(8,8,1,1).data[2]===255;
            var old=d;p.quadraticCurveTo=function(){return 7;};ok=ok&&x.quadraticCurveTo()===7&&other.quadraticCurveTo()===7;Object.defineProperty(p,'quadraticCurveTo',old);
            delete p.quadraticCurveTo;ok=ok&&!('quadraticCurveTo' in x)&&r.call(x,2,2,14,14)===undefined;Object.defineProperty(p,'quadraticCurveTo',old);
        });
        ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var life=true;
        ['html','off'].forEach(function(kind){
            var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
            ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
                var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError;
                var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
                var saved=x.quadraticCurveTo,fn=door==='saved'?saved:p.quadraticCurveTo,probe=x.isPointInStroke,d=Object.getOwnPropertyDescriptor(w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,'quadraticCurveTo');
                life=life&&!x.hasOwnProperty('quadraticCurveTo')&&d.value===saved&&d.writable&&d.enumerable&&d.configurable&&saved.length===4&&saved.name==='quadraticCurveTo';
                x.moveTo(2,2);if(state==='removed')f.remove();gc();
                var seen='',args=[];for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;return n<2?2:14;}});})(i);fn.apply(x,args);
                life=life&&seen==='0123'&&(probe.call(x,8,8)===(kind==='off'||state==='kept'));
                var n=0;life=life&&fail(function(){fn.call({}, {valueOf:function(){n++;return 2;}},2,14,14);})==='TypeError'&&n===0;
                life=life&&fail(function(){fn.call(x,{valueOf:function(){n++;return 2;}},2,14);})==='TypeError'&&n===0;
                var marker={};try{fn.call(x,2,{valueOf:function(){throw marker;}},14,14);life=false;}catch(e){life=life&&e===marker;}
                [function(){fn.call({});},function(){fn.call(x,2,2,14);},function(){fn.call(x,Symbol(),2,14,14);}].forEach(function(call){try{call();life=false;}catch(e){life=life&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}});
            });});
            var foreign=document.createElement('iframe');document.body.appendChild(foreign);var fw=foreign.contentWindow,fx=kind==='html'?fw.document.createElement('canvas').getContext('2d'):new fw.OffscreenCanvas(32,32).getContext('2d'),borrow=fx.quadraticCurveTo,live=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');
            live.moveTo(2,2);foreign.remove();gc();borrow.call(live,2,2,14,14);life=life&&live.isPointInStroke(8,8);
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');x.moveTo(2,2);var args=[],seen='';
            for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return n<2?2:14;}});})(i);
            x.quadraticCurveTo.apply(x,args);life=life&&seen==='0123'&&(x.isPointInStroke(8,8)===(kind==='off'));
        });
        ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.quadraticCurveTo,probe=x.isPointInStroke;x.moveTo(2,2);
            if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,2,2,14,14);life=life&&(probe.call(x,8,8)===(when==='before'));
        });
        var into=document.createElement('iframe');document.body.appendChild(into);var c=document.createElement('canvas'),q=c.getContext('2d'),fn=q.quadraticCurveTo,probe=q.isPointInStroke;q.moveTo(2,2);into.contentDocument.adoptNode(c);into.remove();fn.call(q,2,2,14,14);life=life&&!probe.call(q,8,8);
        life
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("quadraticCurveTo");
        navigated.js.navigate_document(std::make_shared<Document>());
        Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(2),JsValue::make_number(2),JsValue::make_number(14),JsValue::make_number(14)};
        retained.canvas_context()->move_to(2,2);
        js_call(saved,retained,args);
        assert(retained.canvas_context()->is_point_in_stroke(8,8)==offscreen);
        retained.canvas_context()->begin_path();retained.canvas_context()->move_to(2,2);
        js_call(js.eval(offscreen?"OffscreenCanvasRenderingContext2D.prototype.quadraticCurveTo":"CanvasRenderingContext2D.prototype.quadraticCurveTo"),retained,args);
        assert(retained.canvas_context()->is_point_in_stroke(8,8)==offscreen);
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedQuadratic=html.quadraticCurveTo;html=null;");
    Heap::default_heap().collect_garbage();assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');x.moveTo(2,2);OffscreenCanvasRenderingContext2D.prototype.quadraticCurveTo.call(x,2,2,14,14);x.isPointInStroke(8,8)").is_truthy());
}
