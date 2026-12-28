// The engine's half of the import-map probe: run with `--run-script` it
// prints `IMAP <value>` once in the deferred position and once on load,
// so whichever moment the run is at when the module has settled, one line
// has the answer.
function __imap_report(tag) {
  console.log(tag + ' IMAP ' + (window.__R === undefined ? JSON.stringify({ err: 1 })
                                                          : JSON.stringify({ v: window.__R })));
}
__imap_report('early');
window.addEventListener('load', function () { __imap_report('load'); });
setTimeout(function () { __imap_report('late'); }, 100);
