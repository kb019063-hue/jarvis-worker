function OUT(s) { console.log(s); }
// The new labelled-by API was an expando. Controls is the existing-array control.
var box1577=document.createElement('div');document.body.appendChild(box1577);
var s1577=document.createElement('div'),a1577=document.createElement('div'),b1577=document.createElement('div');
box1577.appendChild(s1577);box1577.appendChild(a1577);box1577.appendChild(b1577);a1577.id='cost-a';b1577.id='cost-b';
for(var batch1577=0;batch1577<3;++batch1577){
  var t1577=performance.now();
  for(var i1577=0;i1577<2000;++i1577){s1577.ariaLabelledByElements=[a1577,b1577];s1577.ariaLabelledByElements;}
  OUT('explicit write/read '+batch1577+' => '+(performance.now()-t1577));
  s1577.ariaLabelledByElements=null;s1577.setAttribute('aria-labelledby','cost-b cost-a');t1577=performance.now();
  for(var j1577=0;j1577<2000;++j1577)s1577.ariaLabelledByElements;
  OUT('IDREFS read '+batch1577+' => '+(performance.now()-t1577));
  t1577=performance.now();for(var k1577=0;k1577<2000;++k1577){s1577.ariaLabel='label';s1577.ariaLabel;}
  OUT('unchanged string '+batch1577+' => '+(performance.now()-t1577));
  t1577=performance.now();for(var n1577=0;n1577<2000;++n1577){s1577.ariaActiveDescendantElement=a1577;s1577.ariaActiveDescendantElement;}
  OUT('unchanged single ref '+batch1577+' => '+(performance.now()-t1577));
  t1577=performance.now();for(var q1577=0;q1577<2000;++q1577){s1577.ariaControlsElements=[a1577,b1577];s1577.ariaControlsElements;}
  OUT('unchanged controls array '+batch1577+' => '+(performance.now()-t1577));
  if(typeof gc==='function')gc();
}
