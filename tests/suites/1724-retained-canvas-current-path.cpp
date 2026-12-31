// Chromium 158: retained canvas path state and boundary operations.
TEST(retained_canvas_discards_its_current_path) {
    TestPage page;
    page.js.eval(R"JS(
var answers1724={}; function OUT(s) { var i=s.indexOf(' => '); answers1724[s.slice(0,i)]=s.slice(i+4); }
function ask(k,f) { try { OUT(k+' => '+String(f())); } catch (e) { OUT(k+' => throw '+e.name+':'+e.message); } }
function make(kind) {
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);
 return {f:f,w:w,c:c,x:c.getContext('2d')};
}
function initPath(x) {x.beginPath();x.moveTo(2,2);x.lineTo(12,2);x.lineTo(12,12);}
function probe(x) {return x.isPointInStroke(7,2)+','+x.isPointInStroke(7,7)+','+x.isPointInStroke(12,7);}
['html','off'].forEach(function(kind){
 var name=kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D';
 var local=window[name].prototype;
 ['beginPath','closePath'].forEach(function(op){
  var d=make(kind), fn=d.x[op], p=d.w[name].prototype, desc=Object.getOwnPropertyDescriptor(p,op);
  ask(kind+' '+op+' descriptor',function(){return !d.x.hasOwnProperty(op)&&fn===p[op]&&fn!==local[op]&&desc.writable&&desc.enumerable&&desc.configurable&&fn.name===op&&fn.length===0&&!fn.hasOwnProperty('prototype');});
  ask(kind+' '+op+' brand',function(){try{fn.call({});return 'none';}catch(e){return e.name+','+(e instanceof d.w.TypeError)+','+(e instanceof TypeError);}});
  ask(kind+' '+op+' constructor',function(){try{new fn();return 'none';}catch(e){return e.name;}});
  ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
   var a=make(kind),x=a.x,method=door==='saved'?x[op]:local[op];initPath(x);
   if(state==='removed')a.f.remove();
   ask(kind+' '+op+' '+state+' '+door+' path',function(){var value=method.call(x);return String(value)+','+probe(x);});
   ask(kind+' '+op+' '+state+' '+door+' bad receiver',function(){try{method.call({});return 'none';}catch(e){return e.name;}});
  });});
  ask(kind+' '+op+' saved foreign on live receiver',function(){var a=make(kind),method=a.x[op];a.f.remove();var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');initPath(x);method.call(x);return probe(x);});
  ask(kind+' '+op+' receiver isolation',function(){var a=make(kind),b=make(kind);initPath(a.x);initPath(b.x);a.x[op].call(b.x);return probe(a.x)+';'+probe(b.x);});
 });
});
['html','off'].forEach(function(kind){var a=make(kind),x=a.x;initPath(x);ask(kind+' before removal existing path',function(){return probe(x);});a.f.remove();ask(kind+' after removal existing path',function(){return probe(x);});});
['html','off'].forEach(function(kind){['kept','removed','adopt-before','adopt-after'].forEach(function(state){
 var a=make(kind),x=a.x;x.beginPath();x.rect(2,2,12,12);x.save();var path=new Path2D();path.rect(2,2,12,12);
 if(state==='adopt-before'&&kind==='html')document.adoptNode(a.c);if(state!=='kept')a.f.remove();if(state==='adopt-after'&&kind==='html')document.adoptNode(a.c);
 ask(kind+' '+state+' existing fill/stroke',function(){return x.isPointInPath(6,6)+','+x.isPointInStroke(8,2);});
 ask(kind+' '+state+' supplied Path2D',function(){return x.isPointInPath(path,6,6);});
 ask(kind+' '+state+' restore existing path',function(){x.restore();return x.isPointInPath(6,6)+','+x.isPointInStroke(8,2);});
});});
['before','after'].forEach(function(when){['beginPath','closePath'].forEach(function(op){var a=make('html'),x=a.x,method=x[op];initPath(x);if(when==='before')document.adoptNode(a.c);a.f.remove();if(when==='after')document.adoptNode(a.c);ask(when+' adoption '+op,function(){method.call(x);return probe(x);});});});
ask('end',function(){return 'reached';});


)JS");
    assert(page.js.eval("answers1724[\"html beginPath descriptor\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath brand\"] === \"TypeError,true,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath constructor\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath kept saved path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath kept saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath kept local path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath kept local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath removed saved path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath removed saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath removed local path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath removed local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath saved foreign on live receiver\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html beginPath receiver isolation\"] === \"true,false,true;false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath descriptor\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath brand\"] === \"TypeError,true,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath constructor\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath kept saved path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath kept saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath kept local path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath kept local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath removed saved path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath removed saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath removed local path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath removed local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath saved foreign on live receiver\"] === \"true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html closePath receiver isolation\"] === \"true,false,true;true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath descriptor\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath brand\"] === \"TypeError,true,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath constructor\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath kept saved path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath kept saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath kept local path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath kept local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath removed saved path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath removed saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath removed local path\"] === \"undefined,false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath removed local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath saved foreign on live receiver\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off beginPath receiver isolation\"] === \"true,false,true;false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath descriptor\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath brand\"] === \"TypeError,true,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath constructor\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath kept saved path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath kept saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath kept local path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath kept local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath removed saved path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath removed saved bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath removed local path\"] === \"undefined,true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath removed local bad receiver\"] === \"TypeError\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath saved foreign on live receiver\"] === \"true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off closePath receiver isolation\"] === \"true,false,true;true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html before removal existing path\"] === \"true,false,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html after removal existing path\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off before removal existing path\"] === \"true,false,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off after removal existing path\"] === \"true,false,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html kept existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html kept supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html kept restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html removed existing fill/stroke\"] === \"false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html removed restore existing path\"] === \"false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html adopt-before existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html adopt-before supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html adopt-before restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"html adopt-after existing fill/stroke\"] === \"false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"html adopt-after restore existing path\"] === \"false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"off kept existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off kept supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off kept restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off removed existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off removed supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off removed restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-before existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-before supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-before restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-after existing fill/stroke\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-after supplied Path2D\"] === \"true\"").is_truthy());
    assert(page.js.eval("answers1724[\"off adopt-after restore existing path\"] === \"true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"before adoption beginPath\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"before adoption closePath\"] === \"true,true,true\"").is_truthy());
    assert(page.js.eval("answers1724[\"after adoption beginPath\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"after adoption closePath\"] === \"false,false,false\"").is_truthy());
    assert(page.js.eval("answers1724[\"end\"] === \"reached\"").is_truthy());
    for (bool offscreen : {false, true}) {
        TestPage navigated;
        JsValue retained = navigated.js.eval(offscreen ?
            "var x=new OffscreenCanvas(32,32).getContext('2d');x.rect(2,2,12,12);x" :
            "var x=document.createElement('canvas').getContext('2d');x.rect(2,2,12,12);x");
        assert(retained.canvas_context()->is_point_in_stroke(8,2));
        navigated.js.navigate_document(std::make_shared<Document>());
        Heap::default_heap().collect_garbage();
        assert(retained.canvas_context()->is_point_in_stroke(8,2) == offscreen);
    }
}
