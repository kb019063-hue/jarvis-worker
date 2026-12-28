// Bounded conversions on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   var pick=i%5;
   try{
    if(pick===0)x.lineDashOffset=i%7;
    else if(pick===1)x.lineDashOffset='2.5';
    else if(pick===2)x.lineDashOffset={valueOf:function(){return 3;}};
    else if(pick===3)x.lineDashOffset=Symbol();
    else x.lineDashOffset=NaN;
   }catch(e){}
   checksum++;
  }
 }
 gc();
}
console.log('offset checksum='+checksum);
