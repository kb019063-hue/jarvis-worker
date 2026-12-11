function OUT(s) { console.log(s); }
var x=document.getElementById('x');function snap(k){OUT(k+' own => '+JSON.stringify(getComputedStyle(x).content));OUT(k+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));}snap('initial');var b=document.createElement('base');b.href='https://other.test/dir/';document.head.appendChild(b);snap('base set');
