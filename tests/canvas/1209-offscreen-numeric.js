function OUT(s) { console.log(s); }
function make(){return new OffscreenCanvas(8,8).getContext('2d');}
var widths=[0.1,1.1,1.234567890123,0.00001,100000,1,'3','bad',0,-1,Infinity,NaN,null,true];
for(var i=0;i<widths.length;i++)for(var j=0;j<widths.length;j++){
 var x=make();x.lineWidth=widths[i];x.save();x.lineWidth=widths[j];x.restore();OUT('width/'+i+'/'+j+' => '+String(x.lineWidth));
}
var colors=['#000000','#ff0000','#00000080','transparent','rgba(0, 0, 0, 0.12)','rgba(255, 0, 0, 0.5)','rgb(1, 2, 3)','rebeccapurple','hsl(120, 100%, 50%)','color(display-p3 1 0 0)','currentColor','invalid'];
for(var i=0;i<colors.length;i++)for(var j=0;j<colors.length;j++){
 var x=make();x.fillStyle=colors[i];x.save();x.fillStyle=colors[j];x.restore();OUT('color/'+i+'/'+j+' => '+String(x.fillStyle));
}
var ops=['source-over','copy','multiply','lighter','invalid','COPY',' xor '];
for(var i=0;i<ops.length;i++)for(var j=0;j<ops.length;j++){
 var x=make();x.globalCompositeOperation=ops[i];x.save();x.globalCompositeOperation=ops[j];x.restore();OUT('op/'+i+'/'+j+' => '+String(x.globalCompositeOperation));
}
OUT('end => reached');
