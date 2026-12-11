function OUT(s) { console.log(s); }
var x=document.getElementById('x'),r=document.getElementById('rules'),b=document.getElementById('base');
function snap(k){OUT(k+' own => '+JSON.stringify(getComputedStyle(x).content));OUT(k+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));OUT(k+' declared => '+JSON.stringify(x.style.content));}
x.style.content='"a" url(icon.png) attr(title)';r.textContent='#x::before{content:"a" url(icon.png) attr(title)}';snap('initial');
x.setAttribute('title','New');snap('attribute');
b.setAttribute('href','https://other.test/changed/');snap('base changed');
x.style.content='"a" url(icon.png) attr(title)';r.textContent='#x::before{content:"a" url(icon.png) attr(title)}';snap('rewritten');
b.removeAttribute('href');snap('base removed');
