function OUT(s) { console.log(s); }
// The cost of the detach itself: frames made, held and removed in a row.
// The answer is a pure count, the same on every build, so the three runs
// are comparable; what differs is the work behind it (`main` shuts the child
// realm down, the candidate keeps it as a detached realm).
var N = 300;
var made = 0;
for (var i = 0; i < N; i++) {
  var f = document.createElement('iframe');
  document.body.appendChild(f);
  var w = f.contentWindow;
  var d = f.contentDocument;
  var el = d.createElement('div');
  d.body.appendChild(el);
  f.remove();
  if (w && d && el) made++;
}
OUT('detach checksum=' + made);
