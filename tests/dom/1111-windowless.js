function OUT(s) { console.log(s); }
function read(label, s) {
  OUT(label + ' margin => ' + JSON.stringify(s.marginLeft));
  OUT(label + ' display => ' + JSON.stringify(s.display));
  OUT(label + ' custom => ' + JSON.stringify(s.getPropertyValue('--x')));
  OUT(label + ' lengthZero => ' + (s.length === 0));
  OUT(label + ' item0Empty => ' + (s.item(0) === ''));
  OUT(label + ' cssText => ' + JSON.stringify(s.cssText));
}
function setup(d) {
  var style = d.createElement('style'); style.textContent = 'div { margin-left: 9px; --x: abc } div::before { content: "x"; margin-left: 7px }';
  d.head.appendChild(style);
  var el = d.createElement('div'); el.style.color = 'red'; d.body.appendChild(el); return el;
}
var normal = document.createElement('div'); normal.className = 'page'; document.body.appendChild(normal);
read('page', getComputedStyle(normal));
read('page before', getComputedStyle(normal, '::before'));
var none = document.createElement('div'); none.style.marginLeft = '22px'; read('disconnected', getComputedStyle(none));
var doc = document.implementation.createHTMLDocument('x'); var el = setup(doc);
OUT('created defaultView null => ' + (doc.defaultView === null));
var live = getComputedStyle(el); read('created', live); read('created before', getComputedStyle(el, '::before'));
el.style.marginLeft = '24px'; read('created mutated', live);
document.body.appendChild(el); read('created adopted into page live', live); read('created adopted into page fresh', getComputedStyle(el));
doc.body.appendChild(el); read('created returned live', live);
var parsed = new DOMParser().parseFromString('<html><head></head><body></body></html>', 'text/html'); var pe = setup(parsed);
OUT('parsed defaultView null => ' + (parsed.defaultView === null)); read('parsed', getComputedStyle(pe));
var frame = document.createElement('iframe'); document.body.appendChild(frame);
var fd = frame.contentDocument; var fw = frame.contentWindow;
if (fd && fw) {
  var fe = setup(fd); var fs = getComputedStyle(fe); read('frame attached', fs);
  frame.remove(); OUT('frame removed defaultView null => ' + (fd.defaultView === null));
  OUT('frame removed body available => ' + (fd.body !== undefined && fd.body !== null));
  OUT('frame removed ownerDocument retained => ' + (fe.ownerDocument === fd));
  read('frame removed live', fs); read('frame removed fresh', getComputedStyle(fe));
  document.body.appendChild(fe); read('frame adopted live', fs);
} else OUT('frame unavailable => true');
