function OUT(s) { console.log(s); }
function make(){return new OffscreenCanvas(2,2).getContext('2d');}
var colors=['#123456','#abcdef','#ff00ff','#000000','transparent','currentColor','color(display-p3 1 0 0)','color(srgb 1 0 0)','lab(50% 20 30)','rebeccapurple'];
var alpha=['0','0.01','0.1','0.12','0.2','0.25','0.33','0.5','0.67','0.75','0.9','0.99','1'];
for(var a=0;a<alpha.length;a++)colors.push('rgba(10, 20, 30, '+alpha[a]+')');
for(var i=0;i<colors.length;i++)for(var j=0;j<colors.length;j++){
 var x=make();x.fillStyle=colors[i];x.save();x.fillStyle=colors[j];x.restore();OUT('c/'+i+'/'+j+' => '+String(x.fillStyle));
}
OUT('end => reached');
