function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
var kinds=[['html','CanvasRenderingContext2D',function(){var c=document.createElement('canvas');c.width=32;c.height=32;return c.getContext('2d');}],['off','OffscreenCanvasRenderingContext2D',function(){return new OffscreenCanvas(32,32).getContext('2d');}]];
kinds.forEach(function(k,ki){
 var tag=k[0],C=globalThis[k[1]],p=C.prototype,make=k[2],x=make(),other=make();
 function q(s,f){ask(tag+' '+s,f);}
 ['moveTo','lineTo'].forEach(function(name){
  var fn=x[name],desc=Object.getOwnPropertyDescriptor(p,name);
  q(name+' own',function(){return x.hasOwnProperty(name);});
  q(name+' prototype type',function(){return typeof p[name];});
  q(name+' shared',function(){return fn===p[name]&&fn===other[name];});
  q(name+' name',function(){return fn.name;});q(name+' length',function(){return fn.length;});
  q(name+' descriptor',function(){return desc.writable+','+desc.enumerable+','+desc.configurable;});
  q(name+' prototype own',function(){return fn.hasOwnProperty('prototype');});
  q(name+' construction',function(){return new fn(1,2);});
  [['undefined',undefined],['null',null],['plain',{}],['prototype',p],['inheriting',Object.create(x)],['other interface',kinds[1-ki][2]()],['canvas',x.canvas],['number',3],['string','x'],['path',new Path2D()]].forEach(function(r){
   q(name+' receiver '+r[0],function(){var seen='',result;try{result=fn.call(r[1],{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';return 3;}});}catch(e){result=e.name;}return result+','+seen;});
  });
  q(name+' missing both',function(){return fn.call(x);});
  q(name+' missing second no conversion',function(){var seen='',result;try{result=fn.call(x,{valueOf:function(){seen+='x';return 2;}});}catch(e){result=e.name;}return result+','+seen;});
  q(name+' explicit undefined',function(){return fn.call(x,undefined,undefined);});
  q(name+' symbol x',function(){return fn.call(x,Symbol(),2);});q(name+' symbol y',function(){return fn.call(x,2,Symbol());});
  q(name+' conversion order',function(){var seen='';fn.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';return 3;}});return seen;});
  q(name+' nonfinite x still converts y',function(){var seen='';fn.call(x,{valueOf:function(){seen+='x';return NaN;}},{valueOf:function(){seen+='y';return Infinity;}});return seen;});
  q(name+' thrown x identity and order',function(){var seen='',marker={};try{fn.call(x,{valueOf:function(){seen+='x';throw marker;}},{valueOf:function(){seen+='y';return 3;}});}catch(e){seen+=(e===marker?'!':'?');}return seen;});
  q(name+' thrown y identity and order',function(){var seen='',marker={};try{fn.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';throw marker;}});}catch(e){seen+=(e===marker?'!':'?');}return seen;});
  q(name+' number hint',function(){var seen='',v={};v[Symbol.toPrimitive]=function(h){seen+=h;return '2';};fn.call(x,v,3);return seen;});
  q(name+' fallback valueOf toString',function(){var seen='';fn.call(x,{valueOf:function(){seen+='v';return {};},toString:function(){seen+='s';return '2';}},3);return seen;});
  q(name+' conversion failure object',function(){return fn.call(x,{valueOf:function(){return {};},toString:function(){return {};}},3);});
  q(name+' extras ignored',function(){var calls=0,result=fn.call(x,2,3,{valueOf:function(){calls++;throw 1;}},Symbol());return result+','+calls;});
  q(name+' null prototype',function(){Object.setPrototypeOf(x,null);try{return fn.call(x,2,3);}finally{Object.setPrototypeOf(x,p);}});
  q(name+' prototype patch',function(){p[name]=function(){return 'patch';};try{return x[name]()+','+other[name]();}finally{if(desc)Object.defineProperty(p,name,desc);else delete p[name];}});
  q(name+' delete prototype',function(){delete p[name];try{return (name in x)+','+(name in other);}finally{if(desc)Object.defineProperty(p,name,desc);}});
  q(name+' own override delete',function(){var own=Object.getOwnPropertyDescriptor(x,name);x[name]=function(){return 'own';};var a=x[name]();delete x[name];var result=a+','+(x[name]===p[name]);if(own)Object.defineProperty(x,name,own);return result;});
  q(name+' conversion mutates path before native call',function(){var v=make(),seen='';v.moveTo(2,2);fn.call(v,{valueOf:function(){seen+='x';v.beginPath();v.moveTo(14,2);return 14;}},{valueOf:function(){seen+='y';return 14;}});if(name==='moveTo')v.lineTo(14,2);return seen+','+v.isPointInStroke(14,8)+','+v.isPointInStroke(8,8);});
  var values=[['integer',2,14],['zero',0,14],['negative',-2,14],['fraction',0.5,14],['small',1e-40,14],['large',1e30,14],['overflow',1e40,14],['max',Number.MAX_VALUE,14],['NaN',NaN,14],['positive infinity',Infinity,14],['negative infinity',-Infinity,14],['negative zero',-0,14],['decimal',0.1,14],['string','2','14'],['null',null,14],['boolean',true,false],['empty string','',''],['undefined',undefined,14],['NaN y',2,NaN],['infinity y',2,Infinity],['both nonfinite',NaN,Infinity],['numeric array',[2],[14]]];
  values.forEach(function(v){q(name+' native vector '+v[0],function(){var a=make();a.moveTo(2,2);a[name](v[1],v[2]);a.lineTo(14,14);return a.isPointInStroke(8,8)+','+a.isPointInStroke(2,8)+','+a.isPointInStroke(8,14);});});
 });
 q('native separate subpaths',function(){var a=make();a.moveTo(2,2);a.lineTo(14,2);a.moveTo(2,14);a.lineTo(14,14);return a.isPointInStroke(8,2)+','+a.isPointInStroke(8,14)+','+a.isPointInStroke(8,8);});
 q('native initial lineTo starts subpath',function(){var a=make();a.lineTo(2,2);a.lineTo(14,14);return a.isPointInStroke(8,8);});
 q('borrowed move then line only receiver',function(){var a=make(),b=make();a.moveTo.call(b,2,2);a.lineTo.call(b,14,14);return a.isPointInStroke(8,8)+','+b.isPointInStroke(8,8);});
 q('borrowed line only receiver',function(){var a=make(),b=make();a.moveTo(2,2);b.moveTo(2,2);a.lineTo.call(b,14,14);return a.isPointInStroke(8,8)+','+b.isPointInStroke(8,8);});
 q('native path is not saved',function(){var a=make();a.moveTo(2,2);a.save();a.lineTo(14,14);a.restore();return a.isPointInStroke(8,8);});
 q('native transformed points',function(){var a=make();a.translate(3,0);a.moveTo(2,2);a.lineTo(14,2);return a.isPointInStroke(10,2)+','+a.isPointInStroke(2,2);});
 q('native close restarts at initial point',function(){var a=make();a.moveTo(2,2);a.lineTo(14,2);a.closePath();a.lineTo(2,14);return a.isPointInStroke(2,8);});
 q('native no pixels before stroke',function(){var a=make();a.moveTo(2,2);a.lineTo(14,14);return a.getImageData(8,8,1,1).data[3];});
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var foreign=ki===0?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
 ['moveTo','lineTo'].forEach(function(name){
  q(name+' cross realm distinct',function(){return p[name]!==w[k[1]].prototype[name];});
  q(name+' local on foreign',function(){return p[name].call(foreign,2,3);});
  q(name+' foreign on local',function(){return w[k[1]].prototype[name].call(x,2,3);});
  q(name+' operation error realm',function(){try{w[k[1]].prototype[name].call({});return false;}catch(e){return Object.getPrototypeOf(e)===w.TypeError.prototype;}});
  q(name+' conversion error realm',function(){try{w[k[1]].prototype[name].call(x,Symbol(),2);return false;}catch(e){return Object.getPrototypeOf(e)===w.TypeError.prototype;}});
 });f.remove();
});
ask('coordinates the end',function(){return 'reached';});
