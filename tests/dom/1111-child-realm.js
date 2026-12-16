function OUT(s) { console.log(s); }
function show(label,s) {
  OUT(label+' color => '+JSON.stringify(s.color));
  OUT(label+' display => '+JSON.stringify(s.display));
  OUT(label+' margin => '+JSON.stringify(s.marginLeft));
  OUT(label+' lengthZero => '+(s.length===0));
  OUT(label+' getPropertyValue => '+JSON.stringify(s.getPropertyValue('color')));
}
var f=document.createElement('iframe'); document.body.appendChild(f);
var fd=f.contentDocument, fw=f.contentWindow;
var el=fd.createElement('div'); el.style.color='rgb(11,22,33)'; el.style.marginLeft='13px'; fd.body.appendChild(el);
var child=fw.getComputedStyle(el), parent=getComputedStyle(el);
show('child attached', child); show('parent attached', parent);
f.remove(); show('child removed', child); show('parent removed', parent);
document.body.appendChild(el); show('child adopted', child); show('parent adopted', parent);
OUT('end => reached');
