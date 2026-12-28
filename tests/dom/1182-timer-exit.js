function OUT(s) { console.log(s); }
var f = document.createElement('iframe');
document.body.appendChild(f);
var fw = f.contentWindow;
fw.setTimeout(function () { OUT('detached timer fired => true'); }, 3000);
fw.setInterval(function () {}, 5000);
fw.requestAnimationFrame(function () {});
f.remove();
OUT('script end');
OUT('probe done => true');
