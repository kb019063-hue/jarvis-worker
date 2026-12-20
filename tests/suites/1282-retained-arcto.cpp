// Phase 1282: arcTo conversion, exception realm and retained drawing lifetime.
TEST(retained_arcto_lifetime) {
    TestPage page;
    auto& js = page.js;
    assert(js.eval(R"JS(
      function name(f){try{f();return 'none';}catch(e){return e.name;}}
      function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
      var ok=true, html=make(false), off=make(true);
      [false,true].forEach(function(isOff){
        var x=isOff?off:html, y=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.arcTo,d=Object.getOwnPropertyDescriptor(p,'arcTo');
        ok=ok&&!x.hasOwnProperty('arcTo')&&r===p.arcTo&&r===y.arcTo&&r.name==='arcTo'&&r.length===5&&d.writable&&d.enumerable&&d.configurable&&!r.hasOwnProperty('prototype');
        ok=ok&&name(function(){new r(1,2,3,4,5);})==='TypeError';
        [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,new Path2D()].forEach(function(receiver){var n=0;ok=ok&&name(function(){r.call(receiver,{valueOf:function(){n++;return 1;}},2,3,4,5);})==='TypeError'&&n===0;});
        var n=0;ok=ok&&name(function(){r.call(x,{valueOf:function(){n++;return 1;}},2,3,4);})==='TypeError'&&n===0;
        var seen='',v=[];for(var i=0;i<5;i++)(function(k){v.push({valueOf:function(){seen+=k;return k===0?NaN:k;}});})(i);r.apply(x,v);ok=ok&&seen==='01234';
        var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5);ok=false;}catch(e){ok=ok&&e===marker&&seen==='xy';}
        ok=ok&&name(function(){r.call(x,1,2,3,4,Symbol());})==='TypeError';
        ok=ok&&name(function(){r.call(x,16,2,16,16,-1);})==='IndexSizeError'&&name(function(){r.call(x,16,2,16,16,-1e-45);})==='IndexSizeError';
        ok=ok&&r.call(x,16,2,16,16,-1e-300)===undefined&&r.call(x,1e40,2,16,16,-1)===undefined&&r.call(x,NaN,2,16,16,-1)===undefined&&r.call(x,16,2,16,16,-Infinity)===undefined;
        y.moveTo(2,2);r.call(y,16,2,16,16,5);ok=ok&&y.isPointInStroke(8,2)&&!x.isPointInStroke(8,2);
        Object.setPrototypeOf(x,null);ok=ok&&r.call(x,16,2,16,16,5)===undefined;Object.setPrototypeOf(x,p);
      });
      ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
      var life=true;
      ['html','off'].forEach(function(kind){
        var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
        ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
          var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError,D=w.DOMException;
          var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d'),fn=door==='saved'?x.arcTo:p.arcTo;
          x.moveTo(2,2);if(state==='removed')f.remove();gc();
          var seen='',args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;return [16,2,16,16,5][n];}});})(i);fn.apply(x,args);
          life=life&&seen==='01234'&&(x.isPointInStroke(8,2)===(kind==='off'||state==='kept'));
          [function(){fn.call({});},function(){fn.call(x,1,2,3,4);},function(){fn.call(x,Symbol(),2,3,4,5);}].forEach(function(call){try{call();life=false;}catch(e){life=life&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}});
          seen='';args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;return n===4?-1:n;}});})(i);
          try{fn.apply(x,args);life=false;}catch(e){life=life&&seen==='01234'&&e.name==='IndexSizeError'&&e.code===1&&(e instanceof D)===(door==='saved')&&(e instanceof DOMException)===(door==='local');}
          life=life&&fn.call(x,NaN,2,16,16,-1)===undefined;
        });});
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');x.moveTo(2,2);var args=[],seen='';
        for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return [16,2,16,16,5][n];}});})(i);x.arcTo.apply(x,args);life=life&&seen==='01234'&&(x.isPointInStroke(8,2)===(kind==='off'));
        var foreign=document.createElement('iframe');document.body.appendChild(foreign);var fw=foreign.contentWindow,D=fw.DOMException,fx=kind==='html'?fw.document.createElement('canvas').getContext('2d'):new fw.OffscreenCanvas(32,32).getContext('2d'),borrow=fx.arcTo,live=make(kind==='off');foreign.remove();gc();live.moveTo(2,2);borrow.call(live,16,2,16,16,5);life=life&&live.isPointInStroke(8,2);try{borrow.call(live,16,2,16,16,-1);life=false;}catch(e){life=life&&e instanceof D&&!(e instanceof DOMException);}
      });
      ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.arcTo;x.moveTo(2,2);if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,16,2,16,16,5);life=life&&(x.isPointInStroke(8,2)===(when==='before'));});
      var f=document.createElement('iframe');document.body.appendChild(f);var c=document.createElement('canvas'),x=c.getContext('2d'),fn=x.arcTo;x.moveTo(2,2);f.contentDocument.adoptNode(c);f.remove();fn.call(x,16,2,16,16,5);life=life&&!x.isPointInStroke(8,2);life
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("arcTo"), dom_proto=navigated.js.eval("DOMException.prototype");
        retained.canvas_context()->move_to(2,2);
        navigated.js.navigate_document(std::make_shared<Document>());Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(16),JsValue::make_number(2),JsValue::make_number(16),JsValue::make_number(16),JsValue::make_number(5)};
        js_call(saved,retained,args);assert(retained.canvas_context()->is_point_in_stroke(8,2)==offscreen);
        args[4]=JsValue::make_number(-1);
        try {js_call(saved,retained,args);assert(false);}catch(const JsThrow& error){assert(error.value.get_property("name").to_string()=="IndexSizeError");assert(error.value.property_cell()->prototype==dom_proto.property_cell());}
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedArcTo=html.arcTo;html=null;");Heap::default_heap().collect_garbage();assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');x.moveTo(2,2);OffscreenCanvasRenderingContext2D.prototype.arcTo.call(x,16,2,16,16,5);x.isPointInStroke(8,2)").is_truthy());
}
