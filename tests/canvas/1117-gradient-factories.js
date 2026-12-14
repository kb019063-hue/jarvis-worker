function OUT(s) { console.log(s); }
// Independent questions about the operation, not a list of answers to bless.
function answer(f) { try { var v=f(); return typeof v==='object' && v!==null ? Object.prototype.toString.call(v) : String(v); } catch(e) { return 'throw '+e.name; } }
var defs=[['createLinearGradient',[0,0,8,8]],['createRadialGradient',[4,4,0,4,4,8]],['createConicGradient',[0,4,4]]];
function htmlContext(){return document.createElement('canvas').getContext('2d');}
var contexts=[['html',htmlContext(),CanvasRenderingContext2D],['offscreen',new OffscreenCanvas(8,8).getContext('2d'),OffscreenCanvasRenderingContext2D]];
var values=[['undefined',undefined],['null',null],['true',true],['false',false],['empty',''],['space',' '],['number string','2.5'],['hex string','0x10'],['bad string','bad'],['negative',-1],['negative zero',-0],['tiny',-1e-300],['large',1e300],['negative large',-1e300],['NaN',NaN],['Infinity',Infinity],['-Infinity',-Infinity],['array',[]],['array one',[2]],['array two',[1,2]],['plain',{}],['symbol',Symbol('coordinate')]];
contexts.forEach(function(entry,which){
 var label=entry[0],x=entry[1],C=entry[2],y=which===0?htmlContext():new OffscreenCanvas(8,8).getContext('2d');
 defs.forEach(function(def){
  var name=def[0],args=def[1],prefix=label+' '+name;
  OUT(prefix+' own => '+Object.prototype.hasOwnProperty.call(x,name));
  OUT(prefix+' shared => '+(x[name]===y[name]));
  OUT(prefix+' from prototype => '+(x[name]===C.prototype[name]));
  OUT(prefix+' descriptor => '+answer(function(){var d=Object.getOwnPropertyDescriptor(C.prototype,name);return [typeof d.value,d.value.name,d.value.length,d.writable,d.enumerable,d.configurable].join('|');}));
  OUT(prefix+' function parent => '+(Object.getPrototypeOf(x[name])===Function.prototype));
  OUT(prefix+' function prototype own => '+x[name].hasOwnProperty('prototype'));
  OUT(prefix+' construct => '+answer(function(){return new (Function.prototype.bind.apply(x[name],[null].concat(args)))();}));
  for(var n=0;n<=args.length+1;n++) {
   var ar=args.slice(0,n);if(n>args.length)ar.push({valueOf:function(){throw new URIError();}});
   OUT(prefix+' argc '+n+' => '+answer(function(){return x[name].apply(x,ar);}));
  }
  for(var pos=0;pos<args.length;pos++)values.forEach(function(value){
   var ar=args.slice();ar[pos]=value[1];
   OUT(prefix+' value '+pos+' '+value[0]+' => '+answer(function(){return x[name].apply(x,ar);}));
  });
  // Conversion is ordered, stops at the first failing IDL double, and all
  // six radial conversions precede its radius range check.
  ['finite','nonfinite','throw','fallback','symbol','negative'].forEach(function(mode){
   for(var stop=0;stop<args.length;stop++) {
    var trace='',ar=args.map(function(value,index){return {valueOf:function(){trace+='v'+index; if(index!==stop)return value;if(mode==='throw')throw new URIError();if(mode==='nonfinite')return Infinity;if(mode==='fallback')return {};if(mode==='symbol')return Symbol();if(mode==='negative')return -1;return value;},toString:function(){trace+='s'+index;return '2';}};});
    var result=answer(function(){return x[name].apply(x,ar);});
    OUT(prefix+' order '+mode+' '+stop+' => '+result+' | '+trace);
   }
  });
  var receivers=[['undefined',undefined],['null',null],['plain',{}],['number',12],['prototype',C.prototype],['inherited',Object.create(x)],['other kind',contexts[1-which][1]],['self',x],['peer',y]];
  receivers.forEach(function(receiver){
   var trace='',ar=args.map(function(v,i){return {valueOf:function(){trace+=i;return v;}};});
   OUT(prefix+' receiver '+receiver[0]+' => '+answer(function(){return x[name].apply(receiver[1],ar);})+' | '+trace);
  });
  var hint='',primitive={};primitive[Symbol.toPrimitive]=function(h){hint+=h;return 0;};
  var pa=args.slice();pa[0]=primitive;
  OUT(prefix+' primitive hint => '+answer(function(){return x[name].apply(x,pa);})+' | '+hint);
  var saved=x[name],proto=Object.getPrototypeOf(y);Object.setPrototypeOf(y,{});
  OUT(prefix+' changed prototype => '+answer(function(){return saved.apply(y,args);}));Object.setPrototypeOf(y,proto);
  OUT(prefix+' prototype direct => '+answer(function(){return C.prototype[name].apply(x,args);}));
  var g=x[name].apply(x,args),h=x[name].apply(x,args);
  OUT(prefix+' result identity => '+[g!==h,g instanceof CanvasGradient,Object.getPrototypeOf(g)===CanvasGradient.prototype,g.addColorStop===h.addColorStop,Object.getOwnPropertyNames(g).length].join('|'));
  OUT(prefix+' stops => '+answer(function(){g.addColorStop(0,'red');g.addColorStop(1,'blue');return g.addColorStop(.5,'green');}));
  OUT(prefix+' clone => '+answer(function(){return structuredClone(g);}));
  var gp=Object.getPrototypeOf(g);Object.setPrototypeOf(g,null);OUT(prefix+' clone no prototype => '+answer(function(){return structuredClone(g);}));Object.setPrototypeOf(g,gp);
  OUT(prefix+' nested clone => '+answer(function(){return structuredClone({g:g});}));
  // Constant ramps isolate binding wiring from the known interpolation debt.
  var solid=x[name].apply(x,args);solid.addColorStop(0,'#ff0000');solid.addColorStop(1,'#ff0000');
  x.fillStyle=solid;x.fillRect(0,0,4,4);
  OUT(prefix+' constant pixel => '+x.getImageData(1,1,1,1).data.join(','));
 });
});
// Same-interface methods and result prototypes across real realms.
var W=document.getElementById('frame').contentWindow;
defs.forEach(function(def){
 var name=def[0],args=def[1],foreign=W.document.createElement('canvas').getContext('2d');
 OUT('realm '+name+' local on foreign => '+answer(function(){var g=CanvasRenderingContext2D.prototype[name].apply(foreign,args);return Object.getPrototypeOf(g)===CanvasGradient.prototype;}));
 OUT('realm '+name+' foreign on local => '+answer(function(){var g=W.CanvasRenderingContext2D.prototype[name].apply(contexts[0][1],args);return Object.getPrototypeOf(g)===W.CanvasGradient.prototype;}));
});
[[CanvasRenderingContext2D.prototype,W.document.createElement('canvas').getContext('2d'),'local on foreign'],[W.CanvasRenderingContext2D.prototype,contexts[0][1],'foreign on local']].forEach(function(v){
 [[],[0,0,-1,0,0,2],[0,0,Infinity,0,0,2]].forEach(function(a,i){
  OUT('realm '+v[2]+' error '+i+' => '+answer(function(){try{v[0].createRadialGradient.apply(v[1],a);return 'no error';}catch(e){return e.name+' | '+(e instanceof TypeError)+' '+(e instanceof W.TypeError)+' '+(e instanceof DOMException)+' '+(e instanceof W.DOMException);}}));
 });
});
OUT('gradient factories the end => reached');
