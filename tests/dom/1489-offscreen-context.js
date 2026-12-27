function OUT(s) { console.log(s); }
var cases1489 = [];
function record1489(label, canvas) {
    var p = canvas.convertToBlob({type:'image/x-unsupported'});
    var isPromise = p instanceof Promise;
    cases1489.push(p.then(function(blob) {
        OUT(label + ' => ' + isPromise + ',resolved,' + blob.type);
    }, function(error) {
        OUT(label + ' => ' + isPromise + ',rejected,' + error.name);
    }));
}
var fresh1489 = new OffscreenCanvas(3,2);
record1489('fresh', fresh1489);
record1489('zero width fresh', new OffscreenCanvas(0,2));
record1489('zero height fresh', new OffscreenCanvas(3,0));
var unknown1489 = new OffscreenCanvas(3,2);
try { unknown1489.getContext('no-such-context'); } catch (ignored) {}
record1489('invalid context', unknown1489);
var resized1489 = new OffscreenCanvas(0,2); resized1489.width = 3;
record1489('resized without context', resized1489);
var paint1489 = new OffscreenCanvas(3,2); paint1489.getContext('2d');
record1489('with 2d', paint1489);
var zero1489 = new OffscreenCanvas(0,2); zero1489.getContext('2d');
record1489('zero width with 2d', zero1489);
var again1489 = new OffscreenCanvas(0,2); again1489.getContext('2d'); again1489.width=3;
record1489('resized with 2d', again1489);
Promise.all(cases1489).then(function(){ OUT('done => yes'); });
