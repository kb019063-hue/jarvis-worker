// Bounded assignment cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0,sym=Symbol();
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   x.globalAlpha=0.5;
   x.globalAlpha='0.25';
   x.globalAlpha={valueOf:function(){return 0.75;}};
   try{x.globalAlpha=sym;}catch(e){}
   x.globalAlpha=2;
   x.globalAlpha=0.1;
   checksum++;
  }
 }
 gc();
}
console.log('alpha checksum='+checksum);
