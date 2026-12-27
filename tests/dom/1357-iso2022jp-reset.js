function OUT(s) { console.log(s); }
function cps(s) {
  return Array.from(s).map(function (c) {
    var h = c.codePointAt(0).toString(16).toUpperCase();
    while (h.length < 4) h = '0' + h;
    return 'U+' + h;
  }).join(' ');
}
// A decoder, a first call in ASCII, one `{stream: true}` chunk carrying an
// escape and a byte that makes it throw under `fatal`, then the byte that
// says which state the next call starts in. §7.2 resets the decoder on the
// throw (18 November 2026), so the answer is ASCII every time; Chromium 158
// keeps the mode and answers the Roman or katakana reading.
function case_(label, first, chunk, after) {
  var d = new TextDecoder('iso-2022-jp', { fatal: true });
  var before = cps(d.decode(Uint8Array.of(first)));
  var threw = '';
  try { d.decode(chunk, { stream: true }); } catch (e) { threw = e.name; }
  OUT('ISO-2022-JP, ' + label + ' => ' + before + '|' + threw + '|' + cps(d.decode(after)));
}
case_('\u0060ESC ( J\u0060 and 0xFF in one \u0060{stream: true}\u0060 chunk, then 0x7E',
      0x7e, Uint8Array.of(0x1b, 0x28, 0x4a, 0xff), Uint8Array.of(0x7e));
case_('\u0060ESC ( I\u0060 and 0xFF in one \u0060{stream: true}\u0060 chunk, then 0x42',
      0x42, Uint8Array.of(0x1b, 0x28, 0x49, 0xff), Uint8Array.of(0x42));
// Controls, the same on both builds: the modes themselves map as they always
// did, and EUC-JP no longer carries its restored byte out of a throw.
OUT('ISO-2022-JP Roman, 0x7E => ' + cps(new TextDecoder('iso-2022-jp').decode(Uint8Array.of(0x1b, 0x28, 0x4a, 0x7e))));
OUT('ISO-2022-JP Katakana, 0x42 => ' + cps(new TextDecoder('iso-2022-jp').decode(Uint8Array.of(0x1b, 0x28, 0x49, 0x42))));
(function () {
  var d = new TextDecoder('euc-jp', { fatal: true });
  var threw = '';
  try { d.decode(Uint8Array.of(0x8f, 0xa2, 0x20), { stream: true }); } catch (e) { threw = e.name; }
  OUT('EUC-JP, JIS0212 state after a fatal streaming error => ' + threw + '|' + cps(d.decode(Uint8Array.of(0xa1, 0xa1))));
})();
