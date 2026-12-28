function OUT(s) { console.log(s); }
function ask(k,f){try{var x=f();OUT(k+' => '+typeof x+' '+String(x))}catch(e){OUT(k+' => threw '+e.name)}}
var kinds=['offscreen','html'], props=['fillStyle','strokeStyle'], operations=['single','nested','invalid','gradient-mutate','resize','delete','own-value','own-getter','empty-restore','replace-after','colors','pattern'],colors=['red','rgba(0, 255, 0, 1)'];
function canvas(k){if(k==='offscreen')return new OffscreenCanvas(1,1);var c=document.createElement('canvas');c.width=1;c.height=1;return c}
for(var k=0;k<kinds.length;k++)for(var p=0;p<props.length;p++)for(var o=0;o<operations.length;o++)(function(kind,prop,op){var label=kind+' '+prop+' '+op,c=canvas(kind),x=c.getContext('2d'),g1=x.createLinearGradient(0,0,1,0),g2=x.createLinearGradient(0,0,1,0);g1.addColorStop(0,'red');g1.addColorStop(1,'red');g2.addColorStop(0,'blue');g2.addColorStop(1,'blue');var pattern=null, current=g1;
 if(op==='pattern'){var source=document.createElement('canvas');source.width=1;source.height=1;var q=source.getContext('2d');q.fillStyle='green';q.fillRect(0,0,1,1);pattern=q.createPattern(source,'repeat');current=pattern;}
 if(op==='colors')current=colors[0];x[prop]=current;
 if(op==='own-value')Object.defineProperty(x,prop,{value:g1,writable:true,configurable:true});
 if(op==='own-getter')Object.defineProperty(x,prop,{get:function(){return g1},configurable:true});
 if(op!=='empty-restore')x.save();
 if(op==='nested'){x[prop]=g2;x.save();x[prop]='green';x.restore();}
 else if(op==='delete')delete x[prop];
 else if(op==='invalid')x[prop]='not-a-color';
 else if(op==='gradient-mutate'){g1.addColorStop(.5,'green');x[prop]=g2;}
 else if(op==='resize')c.width=1;
 else if(op==='colors')x[prop]=colors[1];
 else if(op!=='own-getter')x[prop]=g2;
 ask(label+' restore',function(){return x.restore()});
 if(op==='replace-after')x[prop]='black';
 ask(label+' is-saved',function(){return x[prop]===current});ask(label+' is-second',function(){return x[prop]===g2});ask(label+' typeof',function(){return typeof x[prop]});ask(label+' value',function(){return typeof x[prop]==='string'?x[prop]:Object.prototype.toString.call(x[prop])});
 ask(label+' own',function(){return Object.prototype.hasOwnProperty.call(x,prop)});ask(label+' descriptor',function(){var d=Object.getOwnPropertyDescriptor(x,prop);return d?[d.writable,d.enumerable,d.configurable,typeof d.get].join('|'):'none'});
 ask(label+' picture',function(){x.clearRect(0,0,1,1);if(prop==='fillStyle')x.fillRect(0,0,1,1);else{x.lineWidth=2;x.beginPath();x.moveTo(0,0.5);x.lineTo(1,0.5);x.stroke()}return Array.prototype.join.call(x.getImageData(0,0,1,1).data,',')});
})(kinds[k],props[p],operations[o]);

OUT("the end => reached");
