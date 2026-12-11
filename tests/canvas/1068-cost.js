var c=document.createElement('canvas');c.width=2;c.height=2;
var x=c.getContext('2d'),checksum=0;
for(var batch=0;batch<80;batch++){
 gc();for(var i=0;i<100;i++){var p=x.createPattern(c,'repeat');checksum+=typeof p.setTransform==='function';}
}
console.log('create checksum='+checksum);
