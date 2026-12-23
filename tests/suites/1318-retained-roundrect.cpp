// Phase 1318: roundRect validation and retained canvas lifetime.
TEST(retained_roundrect_lifetime) {
    TestPage page;
    auto& js = page.js;
    assert(js.eval(R"JS(
      function fail(f){try{f();return 'none';}catch(e){return e.name;}}
      function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
      var html=make(false),off=make(true),ok=true;
      [false,true].forEach(function(isOff){
        var x=isOff?off:html,y=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.roundRect,d=Object.getOwnPropertyDescriptor(p,'roundRect');
        ok=ok&&!x.hasOwnProperty('roundRect')&&r===p.roundRect&&r===y.roundRect&&r.name==='roundRect'&&r.length===4&&d.writable&&d.enumerable&&d.configurable&&!r.hasOwnProperty('prototype');
        ok=ok&&fail(function(){new r(1,2,3,4);})==='TypeError';
        [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,new Path2D()].forEach(function(receiver){var n=0;ok=ok&&fail(function(){r.call(receiver,{valueOf:function(){n++;return 1;}},2,3,4,5);})==='TypeError'&&n===0;});
        var n=0;ok=ok&&fail(function(){r.call(x,{valueOf:function(){n++;return 1;}},2,3);})==='TypeError'&&n===0;
        var seen='',v=[];for(var i=0;i<4;i++)(function(k){v.push({valueOf:function(){seen+=k;return k===0?NaN:[2,12,12][k-1];}});})(i);v.push({get x(){seen+='x';return 2;},get y(){seen+='y';return 2;}});r.apply(x,v);ok=ok&&seen==='0123xy';
        var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5);}catch(e){ok=ok&&e===marker&&seen==='xy';}
        ok=ok&&fail(function(){r.call(x,Symbol(),2,3,4,5);})==='TypeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,Symbol());})==='TypeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,-1);})==='RangeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,[1,-1,3]);})==='RangeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,[]);})==='RangeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,[1,2,3,4,5]);})==='RangeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,{x:-1,y:2});})==='RangeError';
        ok=ok&&fail(function(){r.call(x,2,2,12,12,{x:1,y:-2});})==='RangeError';
        ok=ok&&fail(function(){r.call(x,NaN,2,12,12,[]);})==='RangeError';
        ok=ok&&r.call(x,2,2,12,12,-1e-300)===undefined;
        ok=ok&&r.call(x,2,2,12,12,NaN)===undefined&&r.call(x,2,2,12,12,Infinity)===undefined&&r.call(x,2,2,12,12,-Infinity)===undefined;
        ok=ok&&r.call(x,2,2,12,12,[NaN,-1])===undefined&&r.call(x,2,2,12,12,[1e40,-1])===undefined&&r.call(x,2,2,12,12,{x:-1,y:NaN})===undefined;
        ok=ok&&fail(function(){r.call(x,2,2,12,12,[-1,NaN]);})==='RangeError';
        ok=ok&&r.call(x,NaN,2,12,12,-1)===undefined;
        var dictSeen='',dict={};['x','y','z','w'].forEach(function(k){Object.defineProperty(dict,k,{get:function(){dictSeen+=k;return {valueOf:function(){dictSeen+=k.toUpperCase();return 1;}};}});});r.call(x,2,2,12,12,dict);ok=ok&&dictSeen==='wWxXyYzZ';
        var bad={};bad[Symbol.iterator]=3;ok=ok&&fail(function(){r.call(x,2,2,12,12,bad);})==='TypeError';
        var nullIter={x:2,y:2};nullIter[Symbol.iterator]=null;x.beginPath();r.call(x,2,2,12,12,nullIter);ok=ok&&x.isPointInStroke(8,2);
        var custom={},customSeen='';custom[Symbol.iterator]=function(){customSeen+='i';var n=0;return {next:function(){customSeen+='n';return n++<2?{value:{get x(){customSeen+='x';return 2;},get y(){customSeen+='y';return 3;}}}:{done:true};},return:function(){customSeen+='r';return {};}};};r.call(x,2,2,12,12,custom);ok=ok&&customSeen==='inxynxyn';
        var many={},manySeen='';many[Symbol.iterator]=function(){manySeen+='i';var n=0;return {next:function(){manySeen+='n';return n++<5?{value:{get x(){manySeen+='x';return 2;},get y(){manySeen+='y';return 3;}}}:{done:true};},return:function(){manySeen+='r';return {};}};};ok=ok&&fail(function(){r.call(x,2,2,12,12,many);})==='RangeError'&&manySeen==='inxynxynxynxynxyn';
        var closeSeen='',closing={};closing[Symbol.iterator]=function(){return {next:function(){closeSeen+='n';return {value:Symbol()};},return:function(){closeSeen+='r';return {};}};};ok=ok&&fail(function(){r.call(x,2,2,12,12,closing);})==='TypeError'&&closeSeen==='n';
        x.beginPath();r.call(y,2,2,12,12,2);ok=ok&&!x.isPointInStroke(8,2)&&y.isPointInStroke(8,2);
        x.beginPath();r.call(x,2,2,12,12,[2,4]);ok=ok&&x.isPointInStroke(8,2)&&x.isPointInStroke(2,8);
        Object.setPrototypeOf(x,null);ok=ok&&r.call(x,2,2,12,12,2)===undefined;Object.setPrototypeOf(x,p);
      });ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
      var life=true;
      ['html','off'].forEach(function(kind){
        var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
        ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
          var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError,R=w.RangeError;
          var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d'),fn=door==='saved'?x.roundRect:p.roundRect;
          if(state==='removed')f.remove();gc();var seen='',args=[];for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;return [2,2,12,12][n];}});})(i);args.push({get x(){seen+='x';return 2;},get y(){seen+='y';return 2;}});fn.apply(x,args);
          life=life&&seen==='0123xy'&&(x.isPointInStroke(8,2)===(kind==='off'||state==='kept'));
          [function(){fn.call({});},function(){fn.call(x,1,2,3);},function(){fn.call(x,Symbol(),2,3,4,5);},function(){fn.call(x,2,2,12,12,Symbol());}].forEach(function(call){try{call();life=false;}catch(e){life=life&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}});
          [function(){fn.call(x,2,2,12,12,-1);},function(){fn.call(x,2,2,12,12,[]);},function(){fn.call(x,2,2,12,12,{x:-1,y:2});}].forEach(function(call){try{call();life=false;}catch(e){life=life&&e.name==='RangeError'&&(e instanceof R)===(door==='saved')&&(e instanceof RangeError)===(door==='local');}});
          life=life&&fn.call(x,NaN,2,12,12,-1)===undefined;
        });});
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');var args=[],seen='';
        for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return [2,2,12,12][n];}});})(i);args.push(2);x.roundRect.apply(x,args);life=life&&seen==='0123'&&(x.isPointInStroke(8,2)===(kind==='off'));
        var f2=document.createElement('iframe');document.body.appendChild(f2);var w2=f2.contentWindow,y=kind==='html'?w2.document.createElement('canvas').getContext('2d'):new w2.OffscreenCanvas(32,32).getContext('2d'),fn2=y.roundRect,radSeen='',rad={get x(){radSeen+='x';f2.remove();return 2;},get y(){radSeen+='y';return 2;}};fn2.call(y,2,2,12,12,rad);life=life&&radSeen==='xy'&&(y.isPointInStroke(8,2)===(kind==='off'));
        var foreign=document.createElement('iframe');document.body.appendChild(foreign);var fw=foreign.contentWindow,R=fw.RangeError,fx=kind==='html'?fw.document.createElement('canvas').getContext('2d'):new fw.OffscreenCanvas(32,32).getContext('2d'),borrow=fx.roundRect,live=make(kind==='off');foreign.remove();gc();borrow.call(live,2,2,12,12,2);life=life&&live.isPointInStroke(8,2);try{borrow.call(live,2,2,12,12,-1);life=false;}catch(e){life=life&&e instanceof R&&!(e instanceof RangeError);}
      });
      ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.roundRect;if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,2,2,12,12,2);life=life&&(x.isPointInStroke(8,2)===(when==='before'));});
      var f=document.createElement('iframe');document.body.appendChild(f);var c=document.createElement('canvas'),x=c.getContext('2d'),fn=x.roundRect;f.contentDocument.adoptNode(c);f.remove();fn.call(x,2,2,12,12,2);life=life&&!x.isPointInStroke(8,2);life
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("roundRect"),range_proto=navigated.js.eval("RangeError.prototype");
        navigated.js.navigate_document(std::make_shared<Document>());Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(2),JsValue::make_number(2),JsValue::make_number(12),JsValue::make_number(12),JsValue::make_number(2)};
        js_call(saved,retained,args);assert(retained.canvas_context()->is_point_in_stroke(8,2)==offscreen);
        args[4]=JsValue::make_number(-1);
        try {js_call(saved,retained,args);assert(false);}catch(const JsThrow& error){assert(error.value.get_property("name").to_string()=="RangeError");assert(error.value.property_cell()->prototype==range_proto.property_cell());}
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedRoundRect=html.roundRect;html=null;");Heap::default_heap().collect_garbage();assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');OffscreenCanvasRenderingContext2D.prototype.roundRect.call(x,2,2,12,12,2);x.isPointInStroke(8,2)").is_truthy());
}
