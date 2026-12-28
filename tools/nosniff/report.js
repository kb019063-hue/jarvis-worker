// The engine's half of the nosniff matrix: run with `--run-script` it
// prints the page's answers as one MATRIX line. It prints once in the
// deferred position and once on load, so whichever moment the run is at
// when the scripts and stylesheets have settled, one line has them all.
function __nosniff_matrix(tag) {
  var ids = window.__IDS || [];
  var out = {};
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i];
    if (id.charAt(0) === 's') {
      var el = document.getElementById(id);
      out[id] = (el && getComputedStyle(el).color === 'rgb(1, 2, 3)') ? 1 : 0;
    } else {
      out[id] = (window.__R && window.__R[id]) ? 1 : 0;
    }
  }
  console.log(tag + ' MATRIX ' + JSON.stringify(out));
}
__nosniff_matrix('early');
window.addEventListener('load', function () { __nosniff_matrix('load'); });
