function OUT(s) { console.log(s); }
// Sized boxes only. No dependence on host fonts or scrollbar width.
function makeCase(config) {
 var host = document.createElement('div'); host.style.cssText = 'width:500px;height:450px;overflow:hidden';
 host.innerHTML = '<div id="port" style="position:relative;width:100px;height:80px;overflow:hidden;'+(config.port || '')+'"><div style="width:400px;height:380px;position:relative"><div id="target" style="position:absolute;left:'+(config.x === undefined ? 160 : config.x)+'px;top:'+(config.y === undefined ? 150 : config.y)+'px;width:'+(config.w || 30)+'px;height:'+(config.h || 20)+'px;'+(config.target || '')+'"></div></div></div>';
 document.body.appendChild(host);
 var port = host.querySelector('#port'), target = host.querySelector('#target');
 port.scrollLeft = config.sx || 0; port.scrollTop = config.sy || 0;
 return {host:host,port:port,target:target};
}
var modes = [undefined,true,false,null,0,1,'', 'false', {},
 {block:'start'}, {block:'end'}, {block:'center'}, {block:'nearest'},
 {inline:'start'}, {inline:'end'}, {inline:'center'}, {inline:'nearest'},
 {block:'center',inline:'center'}, {block:'nearest',inline:'nearest'},
 {behavior:'instant'}, {container:'nearest'}, {container:'all'}];
var positions = [
 {label:'below-right'},
 {label:'above-left',x:10,y:10,sx:90,sy:80},
 {label:'visible',x:20,y:20},
 {label:'straddles',x:10,y:10,w:160,h:130,sx:30,sy:25},
 {label:'large-after',x:160,y:150,w:160,h:130},
 {label:'large-before',x:10,y:10,w:160,h:130,sx:200,sy:180},
 {label:'border-padding',port:'border:3px solid;padding:5px'},
 {label:'margins',target:'scroll-margin:7px 11px 13px 17px'},
 {label:'scroll-padding',port:'scroll-padding:7px 11px 13px 17px'},
 {label:'percent-padding',port:'scroll-padding:10%'},
 {label:'zoom',port:'zoom:2'},
 {label:'visible-overflow',port:'overflow:visible'},
 {label:'clip',port:'overflow:clip'},
 {label:'hidden-target',target:'display:none'},
 {label:'visibility-hidden',target:'visibility:hidden'},
 {label:'equal-outside',w:100,h:80},
 {label:'partial-before',x:10,y:10,sx:20,sy:20},
 {label:'partial-after',x:90,y:70},
 {label:'at-edge',x:70,y:60},
 {label:'negative-margin',target:'scroll-margin:-7px -11px -13px -17px'},
 {label:'calc-padding',port:'scroll-padding:calc(10% + 3px)'},
 {label:'zoom-target',target:'zoom:2'},
 {label:'fixed',target:'position:fixed'},
 {label:'translated',target:'transform:translate(10px, 20px)'},
 {label:'smooth',port:'scroll-behavior:smooth'}
];
for (var pi = 0; pi < positions.length; pi++) {
 for (var mi = 0; mi < modes.length; mi++) {
  var sample = makeCase(positions[pi]), result;
  try { result = sample.target.scrollIntoView(modes[mi]); }
  catch(e) { result = e.name; }
  OUT(positions[pi].label + ':' + mi + ' => ' + [sample.port.scrollLeft,sample.port.scrollTop].join('/'));
  sample.host.remove();
 }
}
// An inner move changes the target's position for the next enclosing port.
for (var ni = 0; ni < 3; ni++) {
 var nested = document.createElement('div');
 nested.innerHTML = '<div id="outer" style="position:relative;width:200px;height:160px;overflow:hidden"><div style="width:600px;height:600px;position:relative"><div id="inner" style="position:absolute;left:260px;top:240px;width:100px;height:80px;overflow:hidden"><div style="width:400px;height:380px;position:relative"><div id="item" style="position:absolute;left:160px;top:150px;width:30px;height:20px"></div></div></div></div></div>';
 document.body.appendChild(nested);
 var outer = nested.querySelector('#outer'), inner = nested.querySelector('#inner'), item = nested.querySelector('#item');
 item.scrollIntoView(ni === 0 ? {} : ni === 1 ? {container:'nearest'} : {block:'end',inline:'end'});
 OUT('nested:' + ni + ' => ' + [inner.scrollLeft,inner.scrollTop,outer.scrollLeft,outer.scrollTop].join('/'));
 nested.remove();
}
var enumCases = [{block:'BAD'},{inline:'BAD'},{behavior:'BAD'},{container:'BAD'},{block:null},{inline:1}];
for (var ei = 0; ei < enumCases.length; ei++) {
 var detached = document.createElement('div'), er = 'no throw';
 try { var rejected = detached.scrollIntoView(enumCases[ei]); if (rejected) rejected.catch(function(){}); } catch(e) { er=e.name; }
 OUT('enum:' + ei + ' => ' + er);
}
var order=[], opts={};
['inline','container','block','behavior'].forEach(function(k) { Object.defineProperty(opts,k,{get:function(){order.push(k);return undefined;}}); });
document.createElement('div').scrollIntoView(opts);
OUT('dictionary-order => ' + order.join(','));
OUT('interface-length => ' + Element.prototype.scrollIntoView.length);

OUT('interface-return => ' + String(document.createElement('div').scrollIntoView()));

// Lifecycle and scroll-container traversal doors.
for (var door = 0; door < 4; door++) {
 var lifecycle = makeCase({});
 if (door === 0) lifecycle.host.remove();
 if (door === 1) lifecycle.port.style.display='none';
 if (door === 2) lifecycle.target.style.display='contents';
 if (door === 3) lifecycle.target.remove();
 lifecycle.target.scrollIntoView();
 OUT('lifecycle:'+door+' => '+lifecycle.port.scrollTop);
 lifecycle.host.remove();
}
var sp = makeCase({});
var shadow = sp.target.attachShadow({mode:'open'});
shadow.innerHTML = '<div id="inside" style="width:10px;height:10px"></div>';
shadow.querySelector('#inside').scrollIntoView();
OUT('shadow => '+sp.port.scrollLeft+'/'+sp.port.scrollTop);
sp.host.remove();
// The viewport is the outermost port. Ask edge relations instead of assuming
// a particular viewport size in either engine's command-line shell.
for (var vi = 0; vi < 3; vi++) {
 document.body.style.cssText = 'margin:0;width:2600px;height:2600px;position:relative';
 var vt = document.createElement('div');
 vt.style.cssText = 'position:absolute;left:1100px;top:1200px;width:30px;height:20px';
 document.body.appendChild(vt);
 document.documentElement.scrollTop = 0; document.documentElement.scrollLeft = 0;
 vt.scrollIntoView({block:['start','end','center'][vi],inline:'start'});
 var vr = vt.getBoundingClientRect();
 var vy = vi === 0 ? vr.top === 0 : vi === 1 ? vr.bottom === innerHeight : (vr.top+vr.bottom) / 2 === innerHeight / 2;
 OUT('viewport:'+vi+' => '+[vr.left === 0,vy,window.scrollY > 0].join('/'));
 document.documentElement.scrollTop = 0; document.documentElement.scrollLeft = 0;
 vt.remove(); document.body.style.cssText = 'margin:0';
}
