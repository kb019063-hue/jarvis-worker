function OUT(s) { console.log(s); }
function C(w,h){var c=document.createElement('canvas');c.width=w;c.height=h;return c.getContext('2d');}
var s=C(2,2);s.fillStyle='red';s.fillRect(0,0,1,2);s.fillStyle='blue';s.fillRect(1,0,1,2);
// A shear maps these pixel centres exactly onto texel boundaries. Move the
// lookup by +/- one eighth of a pixel to ask each unique nearest neighbour.
for(var offset of [-.125,0,.125]){
 var x=C(8,8),p=x.createPattern(s.canvas,'repeat');p.setTransform({c:1,e:offset});
 x.imageSmoothingEnabled=false;x.fillStyle=p;x.fillRect(0,0,8,8);
 var d=x.getImageData(0,0,8,8).data;
 for(var y=0;y<8;y++)for(var col=0;col<8;col++){
  var i=(y*8+col)*4;
  OUT(offset+'/'+col+'/'+y+' => '+Array.prototype.slice.call(d,i,i+4).join(','));
 }
}
OUT('the end => reached');
