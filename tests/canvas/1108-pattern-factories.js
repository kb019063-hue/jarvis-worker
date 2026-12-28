function OUT(s) { console.log(s); }
function answer(q,f){try{OUT(q+' => '+String(f()));}catch(e){OUT(q+' => '+e.name);}}
function result(f){try{var p=f();return p===null?'null':p instanceof CanvasPattern?'pattern':String(p);}catch(e){return e.name;}}
var source=document.createElement('canvas');source.width=2;source.height=2;
source.getContext('2d').fillStyle='#ff0000';source.getContext('2d').fillRect(0,0,2,2);
var offsource=new OffscreenCanvas(2,2);offsource.getContext('2d').fillStyle='#00ff00';offsource.getContext('2d').fillRect(0,0,2,2);
var empty=document.createElement('canvas');empty.width=0;
var emptyOff=new OffscreenCanvas(0,2);
var image=document.createElement('img');
var bitcanvas=new OffscreenCanvas(2,2);bitcanvas.getContext('2d');
var closed=bitcanvas.transferToImageBitmap();closed.close();
var bitmap=bitcanvas.transferToImageBitmap();
var canvas=document.createElement('canvas'), html=canvas.getContext('2d');
var off=new OffscreenCanvas(8,8).getContext('2d');
[['html',html,CanvasRenderingContext2D],['offscreen',off,OffscreenCanvasRenderingContext2D]].forEach(function(row){
 var label=row[0],ctx=row[1],C=row[2];
 answer(label+' own',function(){return ctx.hasOwnProperty('createPattern');});
 answer(label+' prototype',function(){var d=Object.getOwnPropertyDescriptor(C.prototype,'createPattern');return d&&[d.value.name,d.value.length,d.writable,d.enumerable,d.configurable].join(',');});
 answer(label+' shared',function(){var other=label==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(2,2).getContext('2d');return ctx.createPattern===other.createPattern;});
 var reps=[undefined,null,'','repeat','repeat-x','repeat-y','no-repeat','Repeat','bogus',0,false,Symbol('x')];
 reps.forEach(function(rep,i){answer(label+' repetition '+i,function(){return result(function(){return ctx.createPattern(source,rep);});});});
 [['html',source],['offscreen',offsource],['bitmap',bitmap],['closed',closed],['zero',empty],['zero-off',emptyOff],['image',image],['object',{}],['null',null],['number',1],['proto',Object.create(source)]].forEach(function(s){
  answer(label+' source '+s[0],function(){return result(function(){return ctx.createPattern(s[1],'repeat');});});
 });
 answer(label+' no args',function(){return result(function(){return ctx.createPattern();});});
 answer(label+' one arg',function(){return result(function(){return ctx.createPattern(source);});});
 ['html','offscreen','bad','prototype','inherited'].forEach(function(name){
  var receiver=name==='html'?html:name==='offscreen'?off:name==='bad'?{}:name==='prototype'?C.prototype:Object.create(ctx);
  answer(label+' receiver '+name,function(){return result(function(){return C.prototype.createPattern.call(receiver,source,'repeat');});});
 });
 [['valid',source],['invalid',{}],['zero',empty],['closed',closed],['image',image]].forEach(function(s){
  ['repeat','bogus','throw'].forEach(function(repetition){
   answer(label+' order '+s[0]+' '+repetition,function(){var log='';var value={toString:function(){log+='string';if(repetition==='throw')throw new RangeError();return repetition;}};
    var r=result(function(){return ctx.createPattern(s[1],value);});return r+':'+log;});
  });
 });
 answer(label+' conversion resize source',function(){var c=document.createElement('canvas');return result(function(){return ctx.createPattern(c,{toString:function(){c.width=0;return 'repeat';}});});});
 answer(label+' conversion close bitmap',function(){var c=new OffscreenCanvas(2,2);c.getContext('2d');var b=c.transferToImageBitmap();return result(function(){return ctx.createPattern(b,{toString:function(){b.close();return 'repeat';}});});});
 answer(label+' conversion resize offscreen',function(){var c=new OffscreenCanvas(2,2);return result(function(){return ctx.createPattern(c,{toString:function(){c.width=0;return 'repeat';}});});});
 answer(label+' blank source keeps context choice',function(){var c=document.createElement('canvas');ctx.createPattern(c,'repeat');return c.getContext('webgl')!==null;});
 answer(label+' blank offscreen keeps context choice',function(){var c=new OffscreenCanvas(2,2);ctx.createPattern(c,'repeat');return c.getContext('webgl')!==null;});
 answer(label+' snapshot',function(){var tile=document.createElement('canvas');tile.width=2;tile.height=2;var t=tile.getContext('2d');t.fillStyle='#ff0000';t.fillRect(0,0,2,2);var p=ctx.createPattern(tile,'repeat');t.fillStyle='#0000ff';t.fillRect(0,0,2,2);ctx.fillStyle=p;ctx.fillRect(0,0,2,2);return Array.prototype.join.call(ctx.getImageData(0,0,1,1).data,',');});
 answer(label+' offscreen pixel',function(){ctx.fillStyle=ctx.createPattern(offsource,'repeat');ctx.fillRect(0,0,2,2);return Array.prototype.join.call(ctx.getImageData(0,0,1,1).data,',');});
});
