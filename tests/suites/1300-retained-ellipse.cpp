// Phase 1300: ellipse validation and retained canvas lifetime.
TEST(retained_ellipse_lifetime) {
    TestPage page;
    auto& js = page.js;
    assert(js.eval(R"JS(
      function fail(f){try{f();return 'none';}catch(e){return e.name;}}
      function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
      var html=make(false),off=make(true),ok=true;
      [false,true].forEach(function(isOff){
        var x=isOff?off:html,y=make(isOff),p=(isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D).prototype,r=x.ellipse,d=Object.getOwnPropertyDescriptor(p,'ellipse');
        ok=ok&&!x.hasOwnProperty('ellipse')&&r===p.ellipse&&r===y.ellipse&&r.name==='ellipse'&&r.length===7&&d.writable&&d.enumerable&&d.configurable&&!r.hasOwnProperty('prototype');
        ok=ok&&fail(function(){new r(1,2,3,4,5,6,7);})==='TypeError';
        [undefined,null,{},p,Object.create(x),isOff?html:off,x.canvas,new Path2D()].forEach(function(receiver){var n=0;ok=ok&&fail(function(){r.call(receiver,{valueOf:function(){n++;return 1;}},2,3,4,5,6,7);})==='TypeError'&&n===0;});
        var n=0;ok=ok&&fail(function(){r.call(x,{valueOf:function(){n++;return 1;}},2,3,4,5,6);})==='TypeError'&&n===0;
        var seen='',v=[];for(var i=0;i<7;i++)(function(k){v.push({valueOf:function(){seen+=k;return k===0?NaN:k;}});})(i);r.apply(x,v);ok=ok&&seen==='0123456';
        var marker={};seen='';try{r.call(x,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5,6,7);ok=false;}catch(e){ok=ok&&e===marker&&seen==='xy';}
        ok=ok&&fail(function(){r.call(x,1,2,3,4,5,6,Symbol());})==='TypeError';
        [[-1,6],[6,-1],[-1e-45,6],[6,-1e-45]].forEach(function(pair){ok=ok&&fail(function(){r.call(x,8,8,pair[0],pair[1],0,0,1);})==='IndexSizeError';});
        [[-1e-300,6],[6,-1e-300],[NaN,-1],[-1,NaN],[-Infinity,6],[6,-Infinity]].forEach(function(pair){ok=ok&&r.call(x,8,8,pair[0],pair[1],0,0,1)===undefined;});
        ok=ok&&r.call(x,1e40,8,-1,6,0,0,1)===undefined&&r.call(x,NaN,8,-1,6,0,0,1)===undefined;
        x.beginPath();r.call(y,8,8,6,6,0,0,Math.PI*2);ok=ok&&y.isPointInStroke(14,8)&&!x.isPointInStroke(14,8);
        var dir={valueOf:function(){throw marker;}};x.beginPath();r.call(x,10,10,6,6,0,0,Math.PI,dir);ok=ok&&x.isPointInStroke(10,4)&&!x.isPointInStroke(10,16);
        x.beginPath();r.call(x,10,10,6,6,0,0,Math.PI,Symbol());ok=ok&&x.isPointInStroke(10,4)&&!x.isPointInStroke(10,16);
        x.beginPath();r.call(x,10,10,6,6,0,0,Math.PI,undefined);ok=ok&&!x.isPointInStroke(10,4)&&x.isPointInStroke(10,16);
        Object.setPrototypeOf(x,null);ok=ok&&r.call(x,8,8,6,6,0,0,1)===undefined;Object.setPrototypeOf(x,p);
      });ok
    )JS").is_truthy());
    assert(js.eval(R"JS(
      var life=true;
      ['html','off'].forEach(function(kind){
        var p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
        ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
          var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError,D=w.DOMException;
          var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d'),fn=door==='saved'?x.ellipse:p.ellipse;
          if(state==='removed')f.remove();gc();var seen='',args=[];for(var i=0;i<7;i++)(function(n){args.push({valueOf:function(){seen+=n;return [8,8,6,6,0,0,Math.PI*2][n];}});})(i);fn.apply(x,args);
          life=life&&seen==='0123456'&&(x.isPointInStroke(14,8)===(kind==='off'||state==='kept'));
          [function(){fn.call({});},function(){fn.call(x,1,2,3,4,5,6);},function(){fn.call(x,Symbol(),2,3,4,5,6,7);}].forEach(function(call){try{call();life=false;}catch(e){life=life&&(e instanceof E)===(door==='saved')&&(e instanceof TypeError)===(door==='local');}});
          [-1,1].forEach(function(which){var rx=which<0?-1:6,ry=which<0?-2:-1;try{fn.call(x,8,8,rx,ry,0,0,1);life=false;}catch(e){life=life&&e.name==='IndexSizeError'&&e.code===1&&(e instanceof D)===(door==='saved')&&(e instanceof DOMException)===(door==='local')&&e.message.indexOf(which<0?'major-axis':'minor-axis')>=0;}});
          life=life&&fn.call(x,NaN,8,-1,6,0,0,1)===undefined;
        });});
        var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');var args=[],seen='';
        for(var i=0;i<7;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)f.remove();return [8,8,6,6,0,0,Math.PI*2][n];}});})(i);x.ellipse.apply(x,args);life=life&&seen==='0123456'&&(x.isPointInStroke(14,8)===(kind==='off'));
        var foreign=document.createElement('iframe');document.body.appendChild(foreign);var fw=foreign.contentWindow,D=fw.DOMException,fx=kind==='html'?fw.document.createElement('canvas').getContext('2d'):new fw.OffscreenCanvas(32,32).getContext('2d'),borrow=fx.ellipse,live=make(kind==='off');foreign.remove();gc();borrow.call(live,8,8,6,6,0,0,Math.PI*2);life=life&&live.isPointInStroke(14,8);try{borrow.call(live,8,8,6,-1,0,0,1);life=false;}catch(e){life=life&&e instanceof D&&!(e instanceof DOMException);}
      });
      ['before','after'].forEach(function(when){var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),fn=x.ellipse;if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);fn.call(x,8,8,6,6,0,0,Math.PI*2);life=life&&(x.isPointInStroke(14,8)===(when==='before'));});
      var f=document.createElement('iframe');document.body.appendChild(f);var c=document.createElement('canvas'),x=c.getContext('2d'),fn=x.ellipse;f.contentDocument.adoptNode(c);f.remove();fn.call(x,8,8,6,6,0,0,Math.PI*2);life=life&&!x.isPointInStroke(14,8);life
    )JS").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained=navigated.js.eval(offscreen?"new OffscreenCanvas(32,32).getContext('2d')":"document.createElement('canvas').getContext('2d')");
        JsValue saved=retained.get_property("ellipse"),dom_proto=navigated.js.eval("DOMException.prototype");
        navigated.js.navigate_document(std::make_shared<Document>());Heap::default_heap().collect_garbage();
        auto args=std::vector<JsValue>{JsValue::make_number(8),JsValue::make_number(8),JsValue::make_number(6),JsValue::make_number(6),JsValue::make_number(0),JsValue::make_number(0),JsValue::make_number(6.283185307179586)};
        js_call(saved,retained,args);assert(retained.canvas_context()->is_point_in_stroke(14,8)==offscreen);
        args[3]=JsValue::make_number(-1);
        try {js_call(saved,retained,args);assert(false);}catch(const JsThrow& error){assert(error.value.get_property("name").to_string()=="IndexSizeError");assert(error.value.property_cell()->prototype==dom_proto.property_cell());}
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var savedEllipse=html.ellipse;html=null;");Heap::default_heap().collect_garbage();assert(weak.expired());
    JsInterpreter documentless;
    assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d');OffscreenCanvasRenderingContext2D.prototype.ellipse.call(x,8,8,6,6,0,0,Math.PI*2);x.isPointInStroke(14,8)").is_truthy());
}
