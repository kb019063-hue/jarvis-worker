function OUT(s) { console.log(s); }
function probe(key, code) {
    var answer;
    try { answer = String(eval(code)); } catch(e) { answer = 'throws ' + e.name; }
    OUT(key + ' => ' + answer);
}
function runOwnerTrial(kind, attached) {
    var label = kind + (attached ? '-attached' : '-detached');
    var owner = kind === 'html' ? document.createElement('canvas') : new OffscreenCanvas(7,9);
    owner.width = 7; owner.height = 9;
    if (attached) document.body.appendChild(owner);
    var ctx = owner.getContext('2d');
    var other = document.createElement('canvas');
    var protoName = kind === 'html' ? 'CanvasRenderingContext2D' : 'OffscreenCanvasRenderingContext2D';
    var specs = [
        ['identity','ctx.canvas === owner'],
        ['cached','ctx.canvas === ctx.canvas'],
        ['width','ctx.canvas.width'], ['height','ctx.canvas.height'],
        ['back','ctx.canvas.getContext("2d") === ctx'],
        ['own','Object.prototype.hasOwnProperty.call(ctx,"canvas")'],
        ['proto','Object.getPrototypeOf(ctx) === eval(protoName).prototype'],
        ['constructor','ctx.constructor === eval(protoName)'],
        ['instance','ctx instanceof eval(protoName)'],
        ['tag','Object.prototype.toString.call(ctx)'],
        ['enumerable','Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").enumerable'],
        ['configurable','Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").configurable'],
        ['setter','typeof Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").set'],
        ['getter','typeof Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").get'],
        ['borrow','Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").get.call(ctx) === owner'],
        ['plain','Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").get.call({})'],
        ['inherited','Object.getOwnPropertyDescriptor(eval(protoName).prototype,"canvas").get.call(Object.create(ctx))'],
        ['sloppy','ctx.canvas = other; ctx.canvas === owner'],
        ['strict','(function(){"use strict"; ctx.canvas = other; })()'],
        ['lock','owner.getContext("webgl") === null'],
        ['cached-control','owner.getContext("2d") === ctx'],
        ['reset','ctx.canvas.width = 7; ctx.canvas === owner && owner.getContext("2d") === ctx'],
        ['resize','ctx.canvas.height = 11; owner.height'],
        ['live','owner.width = 13; ctx.canvas.width'],
        ['roundtrip','ctx.fillStyle = "#00cc66"; ctx.fillRect(0,0,2,2); Array.from(ctx.getImageData(0,0,1,1).data).join(",")']
    ];
    if (kind === 'html') {
        specs.push(['png','ctx.canvas.toDataURL().indexOf("data:image/png;base64,") === 0']);
        specs.push(['copy','other.getContext("2d").drawImage(ctx.canvas,0,0); Array.from(other.getContext("2d").getImageData(0,0,1,1).data).join(",")']);
        specs.push(['reset-method','ctx.reset(); ctx.canvas === owner']);
    }
    for (var i=0;i<specs.length;i++) {
        var result;
        try { result = String(eval(specs[i][1])); } catch(e) { result = 'throws ' + e.name; }
        OUT(label + ' / ' + specs[i][0] + ' => ' + result);
    }
    if (attached) owner.remove();
    OUT(label + ' / after-removal => ' + (ctx.canvas === owner));
}
runOwnerTrial('html', false);
runOwnerTrial('html', true);
runOwnerTrial('offscreen', false);
probe('cross-brand html', '(function(){var h=document.createElement("canvas").getContext("2d"),o=new OffscreenCanvas(2,2).getContext("2d");return Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,"canvas").get.call(o)})()');
probe('cross-brand offscreen', '(function(){var h=document.createElement("canvas").getContext("2d");return Object.getOwnPropertyDescriptor(OffscreenCanvasRenderingContext2D.prototype,"canvas").get.call(h)})()');
for (var size=1;size<=24;size++) {
    probe('html dimensions ' + size, '(function(){var c=document.createElement("canvas");c.width='+size+';c.height='+(size+1)+';var x=c.getContext("2d");return x.canvas.width+","+x.canvas.height+","+(x.canvas===c)})()');
    probe('offscreen dimensions ' + size, '(function(){var c=new OffscreenCanvas('+size+','+(size+1)+');var x=c.getContext("2d");return x.canvas.width+","+x.canvas.height+","+(x.canvas===c)})()');
}
