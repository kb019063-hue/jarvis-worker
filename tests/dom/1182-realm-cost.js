function OUT(s) { console.log(s); }
// The cost of the work a page does on the objects it kept from frames it
// removed: element, document and window doors, the parent's computed style,
// and a message posted to the kept window. Every door is called in a
// try/catch and the answer is a pure count, the same on every build; the
// engines differ in what the doors answer, and that difference is the mend
// being priced.
var N = 600;
var touched = 0;
for (var i = 0; i < N; i++) {
  var f = document.createElement('iframe');
  document.body.appendChild(f);
  var w = f.contentWindow;
  var d = f.contentDocument;
  var el = d.createElement('div');
  el.setAttribute('data-i', String(i));
  d.body.appendChild(el);
  f.remove();
  try { el.tagName; } catch (e) {}
  try { el.ownerDocument && el.ownerDocument.createElement('span'); } catch (e) {}
  try { d.body.tagName; } catch (e) {}
  try { d.getElementById('nowhere'); } catch (e) {}
  try { d.querySelector('div'); } catch (e) {}
  try { getComputedStyle(el).color; } catch (e) {}
  try { w.closed; } catch (e) {}
  try { w.postMessage('x', '*'); } catch (e) {}
  try { w.history.state; } catch (e) {}
  touched++;
}
OUT('realm checksum=' + touched);
