function OUT(s) { console.log(s); }
var texts=['a','', 'space here','x\\"y','x\\\\y','\\41 Z','\\000041Z','\\22 x','\\27 x','\\5c x','\\1 x','\\1f x','\\7f x','\\9 x','\\a x','\\0 x','\\d800 x','\\110000 x','\\1f642 x','a\\!b','a\\ b','a\\\nb','a\\\r\nb','a\\\fb','a;b','a}b'];
var el=document.getElementById('el');
for(var q=0;q<2;q++) for(var i=0;i<texts.length;i++) {
 var qt=q?'"':"'", x=qt+texts[i]+qt;
 for(var mode=0;mode<3;mode++){
  el.style.cssText='';
  if(mode===0)el.setAttribute('style','content: '+x);
  else if(mode===1)el.style.setProperty('content',x);
  else el.style.cssText='content: '+x;
  OUT('q'+q+' i'+i+' mode'+mode+' => '+JSON.stringify(el.style.getPropertyValue('content')));
 }
}
var unchanged=['normal','none','inherit','var(--x, "X")','url("x")','"a" attr(title)','"a" counter(n)','"a" / "b"','counter(item, lower-roman)'];
for(var i=0;i<unchanged.length;i++){el.style.cssText='';el.style.setProperty('content',unchanged[i]);OUT('other '+i+' => '+JSON.stringify(el.style.getPropertyValue('content')));}
