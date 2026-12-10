// Small canvases, short allocation batches, and collection between batches.
var check = 0;
for (var batch=0;batch<8;batch++) {
    gc();
    for (var i=0;i<60;i++) {
        var a=document.createElement('canvas'); a.width=4; a.height=4;
        var x=a.getContext('2d'); x.save(); x.restore();
        var b=new OffscreenCanvas(4,4), y=b.getContext('2d');
        check += a.getContext('2d') === x;
        check += b.getContext('2d') === y;
    }
    a=null; b=null; x=null; y=null;
}
gc();
console.log('create checksum=' + check);
