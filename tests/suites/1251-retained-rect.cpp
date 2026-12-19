// Phase 1251: rect uses the receiver's drawing lifetime and ordered IDL conversion.
TEST(retained_rect_lifetime) {
    TestPage page;
    auto& js = page.js;
    assert(js.eval(R"JS(
        function fail(f){try{f();return 'none';}catch(e){return e.name;}}
        function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
        var html=make(false),off=make(true),ok=true;
        [false,true].forEach(function(isOff){
            var x=isOff?off:html,other=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.rect,d=Object.getOwnPropertyDescriptor(p,'rect');
            ok=ok&&!x.hasOwnProperty('rect')&&r===p.rect&&r===other.rect&&d.writable&&d.enumerable&&d.configurable&&r.name==='rect'&&r.length===4&&!r.hasOwnProperty('prototype');
            ok=ok&&fail(function(){new r(1,2,3,4);})==='TypeError';
            [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,2,new Path2D()].forEach(function(receiver){
                var calls=0;ok=ok&&fail(function(){r.call(receiver,{valueOf:function(){calls++;return 2;}},2,8,8);})==='TypeError'&&calls===0;
            });
            var calls=0;ok=ok&&fail(function(){r.call(x,{valueOf:function(){calls++;return 2;}},2,8);})==='TypeError'&&calls===0;
            var seen='';r.call(x,{valueOf:function(){seen+='x';return NaN;}},{valueOf:function(){seen+='y';return 2;}},{valueOf:function(){seen+='w';return 8;}},{valueOf:function(){seen+='h';return 8;}});
            ok=ok&&seen==='xywh'&&!x.isPointInStroke(6,2);
            var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='w';return 8;}},8);ok=false;}catch(e){ok=ok&&e===marker&&seen==='xy';}
            ok=ok&&fail(function(){r.call(x,2,2,Symbol(),8);})==='TypeError';
            r.call(other,2,2,8,8,{valueOf:function(){throw marker;}});
            ok=ok&&!x.isPointInStroke(6,2)&&other.isPointInStroke(6,2);
            Object.setPrototypeOf(x,null);ok=ok&&r.call(x,2,2,8,8)===undefined;Object.setPrototypeOf(x,p);
            x.beginPath();r.call(x,2,2,8,8);x.strokeStyle='#0000ff';x.lineWidth=2;x.stroke();ok=ok&&x.getImageData(6,2,1,1).data[2]===255;
        });
        ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var life=true;
        ['html','off'].forEach(function(kind){
            ['kept','removed'].forEach(function(state){
                var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError;
                var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
                var r=x.rect,probe=x.isPointInStroke,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
                if(state==='removed')f.remove();gc();
                [r,p.rect].forEach(function(fn){
                    var seen='';fn.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';return 2;}},{valueOf:function(){seen+='w';return 8;}},{valueOf:function(){seen+='h';return 8;}});
                    life=life&&seen==='xywh'&&(probe.call(x,6,2)===(kind==='off'||state==='kept'));
                    var n=0;life=life&&fail(function(){fn.call({}, {valueOf:function(){n++;return 2;}},2,8,8);})==='TypeError'&&n===0;
                    life=life&&fail(function(){fn.call(x,{valueOf:function(){n++;return 2;}},2,8);})==='TypeError'&&n===0;
                    var marker={};try{fn.call(x,2,{valueOf:function(){throw marker;}},8,8);life=false;}catch(e){life=life&&e===marker;}
                    try{fn.call(x,Symbol(),2,8,8);life=false;}catch(e){life=life&&(e instanceof E)===(fn===r)&&(e instanceof TypeError)===(fn!==r);}
                });
            });
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d'),seen='';
            x.rect({valueOf:function(){seen+='x';f.remove();return 2;}},{valueOf:function(){seen+='y';return 2;}},{valueOf:function(){seen+='w';return 8;}},{valueOf:function(){seen+='h';return 8;}});
            life=life&&seen==='xywh'&&(x.isPointInStroke(6,2)===(kind==='off'));
        });
        ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),r=x.rect,probe=x.isPointInStroke;
            if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);r.call(x,2,2,8,8);life=life&&(probe.call(x,6,2)===(when==='before'));
        });
        life
    )JS").is_truthy());
    assert(js.eval(R"JS(
        var curveOK=true;
        ['html','off'].forEach(function(kind){
            var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
            ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
                var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError;
                var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
                var saved=x.bezierCurveTo,fn=door==='saved'?saved:p.bezierCurveTo,probe=x.isPointInStroke,d=Object.getOwnPropertyDescriptor(w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,'bezierCurveTo');
                curveOK=curveOK&&!x.hasOwnProperty('bezierCurveTo')&&d.value===saved&&d.writable&&d.enumerable&&d.configurable&&saved.length===6&&saved.name==='bezierCurveTo';
                x.moveTo(2,2);if(state==='removed')f.remove();gc();
                var seen='',args=[];for(var i=0;i<6;i++)(function(n){args.push({valueOf:function(){seen+=n;return n<2?2:14;}});})(i);fn.apply(x,args);
                curveOK=curveOK&&seen==='012345'&&(probe.call(x,8,8)===(kind==='off'||state==='kept'));
                var n=0;curveOK=curveOK&&fail(function(){fn.call({}, {valueOf:function(){n++;return 2;}},2,2,2,2,2);})==='TypeError'&&n===0;
                curveOK=curveOK&&fail(function(){fn.call(x,{valueOf:function(){n++;return 2;}},2,2,2,2);})==='TypeError'&&n===0;
                var marker={};try{fn.call(x,2,{valueOf:function(){throw marker;}},2,2,2,2);curveOK=false;}catch(e){curveOK=curveOK&&e===marker;}
                try{fn.call(x,Symbol(),2,2,2,2,2);curveOK=false;}catch(e){curveOK=curveOK&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}
            });});
            var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');x.moveTo(2,2);var args=[],seen='';
            for(var i=0;i<6;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return n<2?2:14;}});})(i);
            x.bezierCurveTo.apply(x,args);curveOK=curveOK&&seen==='012345'&&(x.isPointInStroke(8,8)===(kind==='off'));
        });
        ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.bezierCurveTo,probe=x.isPointInStroke;x.moveTo(2,2);
            if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,2,2,14,14,14,14);curveOK=curveOK&&(probe.call(x,8,8)===(when==='before'));
        });
        curveOK
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("rect");
        JsValue curve=retained.get_property("bezierCurveTo");
        navigated.js.navigate_document(std::make_shared<Document>());
        Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(2),JsValue::make_number(2),JsValue::make_number(8),JsValue::make_number(8)};
        js_call(saved,retained,args);
        assert(retained.canvas_context()->is_point_in_stroke(6,2)==offscreen);
        retained.canvas_context()->begin_path();
        js_call(js.eval(offscreen?"OffscreenCanvasRenderingContext2D.prototype.rect":"CanvasRenderingContext2D.prototype.rect"),retained,args);
        assert(retained.canvas_context()->is_point_in_stroke(6,2)==offscreen);
        retained.canvas_context()->begin_path();
        retained.canvas_context()->move_to(2,2);
        auto bezier_args=std::vector<JsValue>{JsValue::make_number(2),JsValue::make_number(2),JsValue::make_number(14),JsValue::make_number(14),JsValue::make_number(14),JsValue::make_number(14)};
        js_call(curve,retained,bezier_args);
        assert(retained.canvas_context()->is_point_in_stroke(8,8)==offscreen);
        retained.canvas_context()->begin_path();
        retained.canvas_context()->move_to(2,2);
        js_call(js.eval(offscreen?"OffscreenCanvasRenderingContext2D.prototype.bezierCurveTo":"CanvasRenderingContext2D.prototype.bezierCurveTo"),retained,bezier_args);
        assert(retained.canvas_context()->is_point_in_stroke(8,8)==offscreen);
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedRect=html.rect,savedCurve=html.bezierCurveTo;html=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');OffscreenCanvasRenderingContext2D.prototype.rect.call(x,2,2,8,8);x.isPointInStroke(6,2)").is_truthy());
}
