function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function tri(x){x.beginPath();x.moveTo(2,2);x.lineTo(14,2);x.lineTo(14,14);}
var kinds=[['html','CanvasRenderingContext2D',function(){var c=document.createElement('canvas');c.width=20;c.height=20;return c.getContext('2d');}],['off','OffscreenCanvasRenderingContext2D',function(){return new OffscreenCanvas(20,20).getContext('2d');}]];
kinds.forEach(function(k,ki){
 var tag=k[0],C=globalThis[k[1]],p=C.prototype,make=k[2],x=make(),other=make();
 function q(s,f){ask(tag+' '+s,f);}
 ['beginPath','closePath'].forEach(function(name){
  var fn=x[name],desc=Object.getOwnPropertyDescriptor(p,name);
  q(name+' own',function(){return x.hasOwnProperty(name);});
  q(name+' prototype type',function(){return typeof p[name];});
  q(name+' shared',function(){return fn===p[name]&&fn===other[name];});
  q(name+' name',function(){return fn.name;});q(name+' length',function(){return fn.length;});
  q(name+' descriptor',function(){return desc.writable+','+desc.enumerable+','+desc.configurable;});
  q(name+' prototype own',function(){return fn.hasOwnProperty('prototype');});
  q(name+' construction',function(){return new fn();});
  var receivers=[['undefined',undefined],['null',null],['plain',{}],['prototype',p],['inheriting',Object.create(x)],['other interface',kinds[1-ki][2]()],['canvas',x.canvas],['number',3],['string','x'],['path',new Path2D()]];
  receivers.forEach(function(r){q(name+' receiver '+r[0],function(){return fn.call(r[1]);});});
  q(name+' extras ignored',function(){var calls=0,r=fn.call(x,{valueOf:function(){calls++;throw 1;},toString:function(){calls++;throw 1;}},Symbol());return typeof r+','+calls;});
  q(name+' null prototype',function(){Object.setPrototypeOf(x,null);try{return fn.call(x);}finally{Object.setPrototypeOf(x,p);}});
  q(name+' prototype patch',function(){p[name]=function(){return 'patch';};try{return x[name]()+','+other[name]();}finally{if(desc)Object.defineProperty(p,name,desc);else delete p[name];}});
  q(name+' delete prototype',function(){delete p[name];try{return (name in x)+','+(name in other);}finally{if(desc)Object.defineProperty(p,name,desc);}});
  q(name+' own override delete',function(){var own=Object.getOwnPropertyDescriptor(x,name);x[name]=function(){return 'own';};var a=x[name]();delete x[name];var result=a+','+(x[name]===p[name]);if(own)Object.defineProperty(x,name,own);return result;});
 });
 // Ordinary instance calls are unchanged controls, including save/restore,
 // clipping, transforms, fill rules, multiple subpaths and Path2D independence.
 q('native begin empty',function(){x.beginPath();return x.isPointInPath(4,4)+','+x.isPointInStroke(4,4);});
 q('native close empty',function(){return x.closePath()+','+x.isPointInPath(4,4);});
 q('native begin clears only receiver',function(){tri(x);tri(other);x.beginPath();return x.isPointInPath(12,4)+','+other.isPointInPath(12,4);});
 q('borrowed begin clears only receiver',function(){tri(x);tri(other);x.beginPath.call(other);return x.isPointInPath(12,4)+','+other.isPointInPath(12,4);});
 q('native close adds diagonal',function(){tri(x);var a=x.isPointInStroke(8,8);x.closePath();return a+','+x.isPointInStroke(8,8);});
 q('borrowed close affects only receiver',function(){tri(x);tri(other);x.closePath.call(other);return x.isPointInStroke(8,8)+','+other.isPointInStroke(8,8);});
 q('native repeated close',function(){tri(x);x.closePath();x.closePath();return x.isPointInStroke(8,8);});
 q('native single point close',function(){x.beginPath();x.moveTo(4,4);x.closePath();return x.isPointInPath(4,4)+','+x.isPointInStroke(4,4);});
 q('native restore keeps current path',function(){tri(x);x.save();x.closePath();x.restore();return x.isPointInStroke(8,8);});
 q('native restore never restores old path',function(){tri(x);x.save();x.beginPath();x.restore();return x.isPointInPath(12,4);});
 q('native drawing state unchanged',function(){x.lineWidth=3;x.setLineDash([2,3]);x.lineDashOffset=4;x.fillStyle='#ff0000';x.globalAlpha=0.5;x.beginPath();x.closePath();var a=[x.lineWidth,x.getLineDash().join(':'),x.lineDashOffset,x.fillStyle,x.globalAlpha].join(',');x.canvas.width=20;return a;});
 q('native transform survives begin',function(){x.translate(3,0);x.beginPath();x.rect(0,0,2,2);var a=x.isPointInPath(4,1)+','+x.isPointInPath(1,1);x.canvas.width=20;return a;});
 q('native two subpaths',function(){x.beginPath();x.rect(1,1,3,3);x.moveTo(8,8);x.lineTo(14,8);x.lineTo(14,14);x.closePath();return x.isPointInPath(2,2)+','+x.isPointInPath(13,9);});
 q('native fill implicit closure',function(){tri(x);var a=x.isPointInPath(12,4);x.closePath();return a+','+x.isPointInPath(12,4);});
 q('native Path2D independent',function(){var a=new Path2D();a.rect(1,1,4,4);x.beginPath();x.closePath();return x.isPointInPath(a,2,2);});
 q('native begin preserves pixels',function(){x.fillStyle='#00ff00';x.fillRect(0,0,20,20);x.beginPath();x.closePath();return Array.from(x.getImageData(5,5,1,1).data).join(',');});
 q('native clip survives begin',function(){x.canvas.width=20;x.beginPath();x.rect(0,0,10,20);x.clip();x.beginPath();x.rect(0,0,20,20);x.fillStyle='#00ff00';x.fill();return x.getImageData(5,5,1,1).data[1]+','+x.getImageData(15,5,1,1).data[3];});
 // Live cross-realm calls: the method's realm owns TypeError, not receiver.
 var frame=document.createElement('iframe');document.body.appendChild(frame);var w=frame.contentWindow;
 var foreign=ki===0?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(20,20).getContext('2d');
 ['beginPath','closePath'].forEach(function(name){
  q(name+' cross realm distinct',function(){return p[name]!==w[k[1]].prototype[name];});
  q(name+' local on foreign',function(){return p[name].call(foreign);});
  q(name+' foreign on local',function(){return w[k[1]].prototype[name].call(x);});
  q(name+' operation error realm',function(){try{w[k[1]].prototype[name].call({});return false;}catch(e){return Object.getPrototypeOf(e)===w.TypeError.prototype;}});
 });
 frame.remove();
});
ask('path boundaries the end',function(){return 'reached';});
