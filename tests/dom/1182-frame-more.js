function OUT(s) { console.log(s); }
var f = document.createElement('iframe');
document.body.appendChild(f);
var fw = f.contentWindow;
var fd = f.contentDocument;
var sub = fd.createElement('iframe');
f.remove();
fd.body.appendChild(sub);
OUT('sub connected to detached fd: contentWindow => ' + sub.contentWindow);
OUT('sub connected to detached fd: contentDocument => ' + sub.contentDocument);
OUT('fw hasOwn closed => ' + Object.prototype.hasOwnProperty.call(fw, 'closed'));
var closedDesc = Object.getOwnPropertyDescriptor(fw, 'closed') || Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fw), 'closed');
OUT('closed is getter => ' + Boolean(closedDesc && typeof closedDesc.get === 'function'));
try {
  fw.postMessage('x', '*');
  OUT('fw.postMessage after remove => no throw');
} catch (e) {
  OUT('fw.postMessage after remove => THROW ' + e.name);
}
