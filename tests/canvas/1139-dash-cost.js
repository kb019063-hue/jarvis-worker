// Snapshot creation and common numeric reads on both interfaces.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')],sum=0;
xs.forEach(function(x){x.setLineDash([1,2,3]);});
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<10000;i++)for(var k=0;k<2;k++){
  var a=xs[k].getLineDash();sum+=a.length+a[0]+a[5];
 }
}
console.log('dash checksum='+sum);
