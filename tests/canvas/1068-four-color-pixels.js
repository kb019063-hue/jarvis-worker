function OUT(s) { console.log(s); }
function ask(q,f){try{OUT(q+' => '+String(f()));}catch(e){OUT(q+' => throws '+e.name);}}
function C(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
function tile(){var s=document.createElement('canvas');s.width=2;s.height=2;var x=s.getContext('2d');x.fillStyle='#ff0000';x.fillRect(0,0,1,2);x.fillStyle='#0000ff';x.fillRect(1,0,1,2);x.fillStyle='#00ff00';x.fillRect(0,1,1,1);x.fillStyle='white';x.fillRect(1,1,1,1);return s;}
function P(){return C().createPattern(tile(),'repeat');}
function desc(d){return d?('value' in d?'value:'+typeof d.value+':'+d.writable:'get:'+typeof d.get+':set:'+typeof d.set)+':'+d.enumerable+':'+d.configurable:'none';}
function pixels(p){var x=C();x.imageSmoothingEnabled=false;x.fillStyle=p;x.fillRect(0,0,8,8);return Array.prototype.join.call(x.getImageData(0,0,8,1).data,',');}
var inits=[undefined,null,{}, {a:2,d:2}, {m11:2,m22:2}, {e:1}, {m41:1}, {a:0,d:0}, {a:-1,e:2}, {b:1}, {c:1}, {f:1}, {a:2,m11:2}, {a:1,m11:2}, {e:1,m41:2}, {a:NaN}, {a:NaN,m11:NaN}, {a:Infinity}, {a:-Infinity}, {a:'2',d:'2'}, {a:null}, {a:undefined,m11:2}, {is2D:false,m33:2}, [], [1,0,0,1,2,3], function(){}, 2,'2',true,Symbol()];

for(var m of ['b','c','d','e','f'])for(var v of [Infinity,-Infinity,NaN]){var o={};o[m]=v;inits.push(o);}
for(var initial=0;initial<3;initial++)for(var ii=0;ii<inits.length;ii++)(function(initial,i){
 var p=P(),q='matrix/'+initial+'/'+i;
 if(initial===1)p.setTransform({e:1});if(initial===2)p.setTransform({a:2,d:2});
 ask(q+'/call',function(){return p.setTransform(inits[i]);});
 var x=C();x.imageSmoothingEnabled=false;x.fillStyle=p;x.fillRect(0,0,8,8);var data=x.getImageData(0,0,8,8).data;
 for(var y=0;y<2;y++)for(var xx=0;xx<8;xx++)(function(pos){ask(q+'/pixel/'+pos,function(){return Array.prototype.slice.call(data,pos*4,pos*4+4).join(',');});})(y*8+xx);
})(initial,ii);
OUT('the end => reached');
