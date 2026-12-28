function OUT(s) { console.log(s); }
var f=document.getElementById('f'),d=f.contentDocument,w=f.contentWindow;
var style=d.createElement('style');style.textContent='.a {display:block; width:41px; color:rgb(1,2,3)}';d.head.appendChild(style);
var a=d.createElement('div');a.className='a';d.body.appendChild(a);var s=style.sheet;
OUT('before => '+a.offsetWidth);OUT('computed before => '+w.getComputedStyle(a).width);
s.cssRules[0].style.width='43px';s.cssRules[0].style.color='rgb(7,8,9)';OUT('computed color changed => '+w.getComputedStyle(a).color);OUT('declaration after change => '+s.cssRules[0].style.width);OUT('changed => '+a.offsetWidth);OUT('computed changed => '+w.getComputedStyle(a).width);
s.insertRule('.a {width:45px}',1);OUT('inserted => '+a.offsetWidth);OUT('computed inserted => '+w.getComputedStyle(a).width);
s.disabled=true;OUT('disabled => '+a.offsetWidth);OUT('end => reached');
