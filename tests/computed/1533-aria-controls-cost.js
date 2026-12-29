function OUT(s) { console.log(s); }
// Before is an expando, not equivalent work. Three short, collected batches.
var box1533=document.createElement('div');document.body.appendChild(box1533);
var s1533=document.createElement('div'),a1533=document.createElement('div'),b1533=document.createElement('div');
box1533.appendChild(s1533);box1533.appendChild(a1533);box1533.appendChild(b1533);a1533.id='cost-a';b1533.id='cost-b';
for(var batch1533=0;batch1533<3;++batch1533){
  var t1533=performance.now();
  for(var i1533=0;i1533<2000;++i1533){s1533.ariaControlsElements=[a1533,b1533];s1533.ariaControlsElements;}
  OUT('explicit write/read '+batch1533+' => '+(performance.now()-t1533));
  s1533.ariaControlsElements=null;s1533.setAttribute('aria-controls','cost-b cost-a');t1533=performance.now();
  for(var j1533=0;j1533<2000;++j1533)s1533.ariaControlsElements;
  OUT('IDREFS read '+batch1533+' => '+(performance.now()-t1533));
  t1533=performance.now();for(var k1533=0;k1533<2000;++k1533){s1533.ariaLabel='label';s1533.ariaLabel;}
  OUT('unchanged string '+batch1533+' => '+(performance.now()-t1533));
  t1533=performance.now();for(var n1533=0;n1533<2000;++n1533){s1533.ariaActiveDescendantElement=a1533;s1533.ariaActiveDescendantElement;}
  OUT('unchanged single ref '+batch1533+' => '+(performance.now()-t1533));
  if(typeof gc==='function')gc();
}
