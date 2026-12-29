// Chromium 158 answers for shadow and source composition, Phase 1550.
TEST(shadow_composite_covers_the_clip) {
    TestPage page;
    page.js.eval(R"JS(
var answers1550={}; function OUT(s) { var i=s.indexOf(' => '); answers1550[s.slice(0,i)]=s.slice(i+4); }
(function () {
  var ops = ['copy', 'source-in', 'source-out', 'destination-in', 'destination-atop', 'source-over', 'destination-out'];
  var modes = ['offset', 'overlap', 'zero', 'transparent', 'clip', 'alpha', 'blur', 'offscreen', 'global-alpha', 'translucent-destination', 'outside', 'fractional-clip', 'filter', 'transparent-source', 'shadow-off-canvas', 'fractional-no-shadow'];
  function rgba(d, x, y) { var i=(y*8+x)*4; return [d[i],d[i+1],d[i+2],d[i+3]].join(','); }
  ops.forEach(function(op) { modes.forEach(function(mode) {
    var canvas = mode === 'offscreen' ? new OffscreenCanvas(8,8) : document.createElement('canvas');
    canvas.width=8; canvas.height=8;
    var c=canvas.getContext('2d');
    c.fillStyle=mode==='translucent-destination' ? 'rgba(255,0,0,0.5)' : 'rgb(255,0,0)'; c.fillRect(0,0,8,8);
    if (mode === 'clip' || mode === 'fractional-clip' || mode === 'fractional-no-shadow') { c.beginPath(); c.rect(mode==='clip' ? 1 : 1.5,1,5,5); c.clip(); }
    c.globalCompositeOperation=op; c.fillStyle=mode==='alpha' ? 'rgba(0,0,255,0.5)' : 'rgb(0,0,255)';
    if (mode==='global-alpha') c.globalAlpha=0.5;
    if (mode==='filter') c.filter='opacity(50%)';
    if (mode==='transparent-source') c.fillStyle='transparent';
    c.shadowColor=(mode==='transparent' || mode==='fractional-no-shadow') ? 'transparent' : 'rgba(0,255,0,0.5)';
    c.shadowOffsetX=mode==='zero' ? 0 : mode==='overlap' ? 1 : 3;
    c.shadowBlur=mode==='blur' ? 2 : 0;
    if (mode==='shadow-off-canvas') c.shadowOffsetX=50;
    c.fillRect(mode==='outside' ? 20 : 2,2,2,2);
    var d=c.getImageData(0,0,8,8).data, a=[];
    [[0,0],[1,1],[2,2],[3,2],[4,2],[5,2],[6,2],[7,7]].forEach(function(p){ a.push(rgba(d,p[0],p[1])); });
    OUT(op+' '+mode+' => '+a.join(' | '));
  }); });
})();

)JS");
    assert(page.js.eval("answers1550[\"copy offset\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy overlap\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy zero\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy clip\"] === \"255,0,0,255 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy offscreen\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy global-alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy translucent-destination\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy outside\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy transparent-source\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"copy shadow-off-canvas\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in offset\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in overlap\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in zero\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in clip\"] === \"255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in offscreen\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in global-alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in translucent-destination\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in outside\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in transparent-source\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-in shadow-off-canvas\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out offset\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out overlap\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out zero\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out clip\"] === \"255,0,0,255 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out offscreen\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out global-alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out translucent-destination\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out outside\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out transparent-source\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-out shadow-off-canvas\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in offset\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in overlap\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 255,0,0,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in zero\"] === \"0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in clip\"] === \"255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in offscreen\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in global-alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in translucent-destination\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in outside\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in transparent-source\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-in shadow-off-canvas\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop offset\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop overlap\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 128,0,127,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop zero\"] === \"0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop clip\"] === \"255,0,0,255 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop offscreen\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop global-alpha\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,128 | 0,0,255,128 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop translucent-destination\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop outside\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop transparent-source\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-atop shadow-off-canvas\"] === \"0,0,0,0 | 0,0,0,0 | 0,0,255,255 | 0,0,255,255 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,0,0,0\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over offset\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 255,0,0,255 | 127,128,0,255 | 127,128,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over overlap\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 127,128,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over zero\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over clip\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 255,0,0,255 | 127,128,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over alpha\"] === \"255,0,0,255 | 255,0,0,255 | 127,0,128,255 | 127,0,128,255 | 255,0,0,255 | 191,64,0,255 | 191,64,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over offscreen\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 255,0,0,255 | 127,128,0,255 | 127,128,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over global-alpha\"] === \"255,0,0,255 | 255,0,0,255 | 127,0,128,255 | 127,0,128,255 | 255,0,0,255 | 191,64,0,255 | 191,64,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over translucent-destination\"] === \"255,0,0,128 | 255,0,0,128 | 0,0,255,255 | 0,0,255,255 | 255,0,0,128 | 85,170,0,192 | 85,170,0,192 | 255,0,0,128\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over outside\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over transparent-source\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"source-over shadow-off-canvas\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,255,255 | 0,0,255,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out offset\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,127 | 255,0,0,127 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out overlap\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,127 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out zero\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out clip\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,127 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out alpha\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,127 | 255,0,0,127 | 255,0,0,255 | 255,0,0,191 | 255,0,0,191 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out offscreen\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,127 | 255,0,0,127 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out global-alpha\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,127 | 255,0,0,127 | 255,0,0,255 | 255,0,0,191 | 255,0,0,191 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out translucent-destination\"] === \"255,0,0,128 | 255,0,0,128 | 0,0,0,0 | 0,0,0,0 | 255,0,0,128 | 255,0,0,64 | 255,0,0,64 | 255,0,0,128\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out outside\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out transparent-source\"] === \"255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
    assert(page.js.eval("answers1550[\"destination-out shadow-off-canvas\"] === \"255,0,0,255 | 255,0,0,255 | 0,0,0,0 | 0,0,0,0 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255 | 255,0,0,255\"").is_truthy());
}
