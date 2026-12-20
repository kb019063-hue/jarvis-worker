function OUT(s) { console.log(s); }
function make(){return new OffscreenCanvas(16,16).getContext('2d');}
var widths=[1,2,0.1,0.00001,100000,'3','1.25','0.1',' 5 ','5e1','5px','3.5abc','0x10','Infinity','NaN','bad',0,-1,Infinity,NaN,null,true,false];
for(var i=0;i<widths.length;i++)for(var j=0;j<widths.length;j++){
 var x=make();x.lineWidth=widths[i];x.save();x.lineWidth=widths[j];x.restore();
 OUT('width/'+i+'/'+j+' => '+String(x.lineWidth));
}
for(var i=0;i<widths.length;i++){
 var x=make();x.lineWidth=widths[i];OUT('direct/'+i+' => '+String(x.lineWidth));
 OUT('typeof/'+i+' => '+typeof x.lineWidth);
}
var x=make();x.lineWidth='3';x.save();x.lineWidth='7';x.save();x.lineWidth=9;x.restore();OUT('nested/one => '+String(x.lineWidth));x.restore();OUT('nested/two => '+String(x.lineWidth));
x=make();x.lineWidth='3';x.save();x.lineWidth=7;Object.defineProperty(x,'lineWidth',{value:'author',writable:true,configurable:true});x.restore();OUT('own/data => '+x.lineWidth);
x=make();x.lineWidth='3';x.save();x.lineWidth=7;Object.defineProperty(x,'lineWidth',{get:function(){return 'getter'},configurable:true});x.restore();OUT('own/getter => '+x.lineWidth);
x=make();x.lineWidth='3';x.save();x.lineWidth=7;delete x.lineWidth;x.restore();OUT('deleted => '+x.lineWidth);
var a=make(),b=make();a.lineWidth='3';a.save();b.lineWidth='7';b.save();a.lineWidth=9;b.lineWidth=11;a.restore.call(b);OUT('borrowed/a => '+a.lineWidth);OUT('borrowed/b => '+b.lineWidth);
var paintWidths=['4','8','0.5',true];
for(var i=0;i<paintWidths.length;i++){
 var x=make();x.lineWidth=paintWidths[i];x.save();x.lineWidth=12;x.restore();x.beginPath();x.moveTo(8,2);x.lineTo(8,14);x.stroke();
 OUT('pixel/'+i+'/center => '+Array.prototype.join.call(x.getImageData(8,8,1,1).data,','));
 OUT('pixel/'+i+'/outer => '+Array.prototype.join.call(x.getImageData(13,8,1,1).data,','));
}
