function OUT(s) { console.log(s); }
// Phase 1246: what an invalid canvas state assignment does. Every line is
// `question => answer`, and the same file runs in the reference browser
// (tools/watch/chrome.sh) and in this engine:
//
//   tools/watch/try.sh tests/canvas/1246-invalid-state
//
// The invalid assignment is the one the attribute does not take: a string that
// is no colour, a width that is zero, negative, NaN or infinite, a compositing
// name that is not a mode. Canvas 2D §4.12.5.1 says the assignment is ignored
// and the attribute keeps what it had; the page asks the readback, the pixels,
// and a save/restore across it, on an HTML context and an offscreen one.
function h(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
function o(){return new OffscreenCanvas(8,8).getContext('2d');}
function q(label,f){try{OUT(label+' => '+String(f()))}catch(e){OUT(label+' => threw '+e.name+': '+e.message)}}
function px(x){return Array.prototype.join.call(x.getImageData(2,2,1,1).data,',');}

q('html fill bogus keeps', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle='bogus';return x.fillStyle});
q('html fill bogus pixel', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle='bogus';x.fillRect(0,0,8,8);return px(x)});
q('html fill number keeps', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle=5;return x.fillStyle});
q('html fill empty keeps', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle='';return x.fillStyle});
q('html fill null keeps', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle=null;return x.fillStyle});
q('html fill red then bogus pixel', function(){var x=h();x.fillStyle='red';x.fillStyle='not a colour';x.fillRect(0,0,8,8);return px(x)});
q('html stroke bogus keeps', function(){var x=h();x.strokeStyle='#00ff00';x.strokeStyle='bogus';return x.strokeStyle});
q('html gradient survives bogus', function(){var x=h();var g=x.createLinearGradient(0,0,8,0);g.addColorStop(0,'red');g.addColorStop(1,'red');x.fillStyle=g;x.fillStyle='bogus';return x.fillStyle===g});
q('html save restore invalid inner', function(){var x=h();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.fillStyle='bogus';x.restore();return x.fillStyle});
q('html save restore invalid before save', function(){var x=h();x.fillStyle='#ff0000';x.fillStyle='bogus';x.save();x.fillStyle='#00ff00';x.restore();return x.fillStyle});
q('html lineWidth zero', function(){var x=h();x.lineWidth=4;x.lineWidth=0;return x.lineWidth});
q('html lineWidth negative', function(){var x=h();x.lineWidth=4;x.lineWidth=-2;return x.lineWidth});
q('html lineWidth NaN', function(){var x=h();x.lineWidth=4;x.lineWidth=NaN;return x.lineWidth});
q('html lineWidth Infinity', function(){var x=h();x.lineWidth=4;x.lineWidth=Infinity;return x.lineWidth});
q('html lineWidth string', function(){var x=h();x.lineWidth=4;x.lineWidth='7';return x.lineWidth});
q('html lineWidth restore', function(){var x=h();x.lineWidth=4;x.save();x.lineWidth=0;x.lineWidth=9;x.restore();return x.lineWidth});
q('html composite bogus', function(){var x=h();x.globalCompositeOperation='multiply';x.globalCompositeOperation='bogus';return x.globalCompositeOperation});
q('html composite plus-lighter', function(){var x=h();x.globalCompositeOperation='plus-lighter';return x.globalCompositeOperation});
q('html composite clear', function(){var x=h();x.globalCompositeOperation='clear';return x.globalCompositeOperation});
q('html composite restore', function(){var x=h();x.globalCompositeOperation='multiply';x.save();x.globalCompositeOperation='bogus';x.restore();return x.globalCompositeOperation});
q('html translucent paint', function(){var x=h();x.fillStyle='rgba(255, 0, 0, 0.5)';x.fillRect(0,0,8,8);return px(x)});
q('offscreen fill bogus keeps', function(){var x=o();x.fillStyle='#ff0000';x.fillStyle='bogus';return x.fillStyle});
q('offscreen save restore', function(){var x=o();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.fillStyle='bogus';x.restore();return x.fillStyle});
q('offscreen lineWidth zero', function(){var x=o();x.lineWidth=4;x.lineWidth=0;return x.lineWidth});
q('offscreen composite bogus', function(){var x=o();x.globalCompositeOperation='multiply';x.globalCompositeOperation='bogus';return x.globalCompositeOperation});
q('offscreen stroke bogus', function(){var x=o();x.strokeStyle='#00ff00';x.strokeStyle='bogus';return x.strokeStyle});
q('offscreen gradient survives', function(){var x=o();var g=x.createLinearGradient(0,0,8,0);x.fillStyle=g;x.fillStyle='bogus';return x.fillStyle===g});
q('fill currentColor', function(){var x=h();x.fillStyle='currentColor';return x.fillStyle});
q('fill transparent', function(){var x=h();x.fillStyle='transparent';return x.fillStyle});
OUT('end');
