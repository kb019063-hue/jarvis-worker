var c=document.createElement('canvas');c.width=2;c.height=2;
var x=c.getContext('2d'),p=x.createPattern(c,'repeat'),checksum=0;
for(var batch=0;batch<40;batch++){
 gc();for(var i=0;i<1000;i++){checksum+=p.setTransform({e:1})===undefined;p.setTransform();}
}
console.log('matrix checksum='+checksum);
