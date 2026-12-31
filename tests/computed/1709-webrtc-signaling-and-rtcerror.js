function OUT(s) { console.log(s); }
(function () {
  var items = window.__webrtc_lines || [];
  for (var i = 0; i < items.length; i++) {
    OUT(items[i]);
  }
})();
