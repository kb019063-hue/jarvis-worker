// Bounded allocation batches; the copy control measures ordinary run drift.
var checksum=0;
for(var batch=0;batch<80;batch++) {
 gc();
 for(var i=0;i<100;i++) {
  var x=new OffscreenCanvas(2,2).getContext('2d');
  checksum+=typeof x.restore==='function';
 }
}
console.log('create checksum='+checksum);
