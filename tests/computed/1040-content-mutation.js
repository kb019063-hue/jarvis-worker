function OUT(s) { console.log(s); }
var x=document.getElementById('x');
function snap(k){OUT(k+' own => '+JSON.stringify(getComputedStyle(x).content)); OUT(k+' before => '+JSON.stringify(getComputedStyle(x,'::before').content)); OUT(k+' after => '+JSON.stringify(getComputedStyle(x,'::after').content)); OUT(k+' declared => '+JSON.stringify(x.style.content));}
x.style.content='"+" attr(title, "backup")';snap('first');
x.removeAttribute('title');snap('removed');
x.setAttribute('title','');snap('empty');
x.setAttribute('title','a"b\\c');snap('escaped');
x.removeAttribute('data-x');snap('other missing');
x.setAttribute('data-x','abc');snap('other set');
x.style.content='normal';snap('normal');
