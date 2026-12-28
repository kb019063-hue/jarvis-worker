// Common pre-existing operations: no branch asks main to implement ctx.canvas.
var canvas = document.createElement('canvas'); canvas.width=4; canvas.height=4;
var context = canvas.getContext('2d');
var check = 0;
for (var batch=0;batch<8;batch++) {
    gc();
    for (var i=0;i<3000;i++) {
        check += canvas.getContext('2d') === context;
        check += context.lineWidth;
        context.fillRect(0,0,1,1);
    }
}
console.log('cached/draw checksum=' + check);
