// Run with: build/litebird --run-script tests/canvas/1108-pattern-cost.js tests/canvas/1108-pattern-factories.html
// Compare main, an identical copy of main, and the candidate, exclusively.
var c=document.createElement('canvas'),ctx=c.getContext('2d');c.width=8;c.height=8;
var tile=document.createElement('canvas');tile.width=2;tile.height=2;
var t=tile.getContext('2d');t.fillStyle='#ff0000';t.fillRect(0,0,2,2);
function trial(name,run){if(typeof gc==='function')gc();var start=performance.now();run();console.log(name+' => '+(performance.now()-start));if(typeof gc==='function')gc();}
trial('10000 pattern snapshots',function(){for(var i=0;i<10000;i++){var p=ctx.createPattern(tile,'repeat');}});
trial('2000 pattern fills',function(){var p=ctx.createPattern(tile,'repeat');ctx.fillStyle=p;for(var i=0;i<2000;i++)ctx.fillRect(0,0,8,8);});
trial('2000 ordinary fills',function(){ctx.fillStyle='#ff0000';for(var i=0;i<2000;i++)ctx.fillRect(0,0,8,8);});
