function OUT(s) { console.log(s); }
document.getElementById("pre").getBoundingClientRect();
var modes=['normal','small-caps','all-small-caps','petite-caps','all-petite-caps','unicase','titling-caps'];
var words=['abfAB','cdCD','eE','Ff','xyz','ab\u200bfAB','ab\u05d0AB'];
function fixed(n) { return (Math.round(n*100)/100).toFixed(2); }
for(var kind=0;kind<2;kind++) {
 var c=kind?new OffscreenCanvas(240,70):document.createElement('canvas'); c.width=240;c.height=70;
 var ctx=c.getContext('2d');ctx.font='20px Caps1392';
 for(var i=0;i<modes.length;i++) {
  ctx.fontVariantCaps=modes[i]; var k=(kind?'off':'html')+'/'+modes[i];
  OUT(k+'/value => '+ctx.fontVariantCaps);
  for(var j=0;j<words.length;j++) OUT(k+'/'+j+' => '+fixed(ctx.measureText(words[j]).width));
 }
 ctx.fontVariantCaps='small-caps';ctx.save();ctx.fontVariantCaps='normal';ctx.restore();
 OUT((kind?'off':'html')+'/restore => '+ctx.fontVariantCaps+'/'+fixed(ctx.measureText('ab').width));
 ctx.fontVariantCaps='invalid';OUT((kind?'off':'html')+'/invalid => '+ctx.fontVariantCaps);
}
function inkRight(kind,stroke,mode) {
 var c=kind?new OffscreenCanvas(140,60):document.createElement('canvas');c.width=140;c.height=60;
 var x=c.getContext('2d');x.font='20px Caps1392';x.fontVariantCaps=mode;
 if(stroke) x.strokeText('ab',10,35); else x.fillText('ab',10,35);
 var d=x.getImageData(0,0,140,60).data;var right=-1;
 for(var i=0;i<140;i++)for(var j=0;j<60;j++)if(d[(j*140+i)*4+3])right=i;
 return right;
}
for(var z=0;z<2;z++)for(var st=0;st<2;st++) {
 var r0=inkRight(z,st,'normal'),r1=inkRight(z,st,'small-caps');
 OUT((z?'off':'html')+'/'+(st?'stroke':'fill')+'/ink => '+(r0>0)+'/'+(r1>0)+'/'+(r1<r0));
}
