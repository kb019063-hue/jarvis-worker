function OUT(s) { console.log(s); }
function emitAll() {
  var recorded = window.__webrtc_ice_lines || ["MISSING"];
  for (var i = 0; i < recorded.length; i++) {
    OUT(recorded[i]);
  }
}
if (window.__webrtc_ice_done) {
  emitAll();
} else {
  window.__on_webrtc_ice_done = emitAll;
}
