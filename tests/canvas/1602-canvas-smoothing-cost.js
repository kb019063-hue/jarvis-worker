// Phase 1602: equivalent primitive access and added DOMString conversion work.
var contexts1602=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')];
var primitive1602=0,converted1602=0,primitiveTime1602=0,conversionTime1602=0;
var string1602={toString:function(){return 'high';}};
var exotic1602={toString:function(){return 'low';},[Symbol.toPrimitive]:function(){return 'medium';}};
var symbol1602=Symbol();
for(var batch1602=0;batch1602<8;batch1602++){
  gc();var started1602=performance.now();
  for(var j1602=0;j1602<contexts1602.length;j1602++){
    var x1602=contexts1602[j1602];
    for(var i1602=0;i1602<10000;i1602++){
      x1602.imageSmoothingEnabled=i1602%2===0;x1602.imageSmoothingQuality=i1602%2===0?'high':'low';
      if(x1602.imageSmoothingEnabled)primitive1602++;
      if(x1602.imageSmoothingQuality==='high')primitive1602++;
    }
  }
  primitiveTime1602+=performance.now()-started1602;
  gc();started1602=performance.now();
  for(var k1602=0;k1602<contexts1602.length;k1602++){
    var y1602=contexts1602[k1602];
    for(var n1602=0;n1602<5000;n1602++){
      y1602.imageSmoothingQuality=string1602;y1602.imageSmoothingQuality=exotic1602;
      try{y1602.imageSmoothingQuality=symbol1602;}catch(e){}
      y1602.imageSmoothingEnabled=string1602;
      converted1602++;
    }
  }
  conversionTime1602+=performance.now()-started1602;
}
console.log('primitive checksum='+primitive1602+' ms='+primitiveTime1602);
console.log('conversion checksum='+converted1602+' ms='+conversionTime1602);
