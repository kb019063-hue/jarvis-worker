function OUT(s) { console.log(s); }
var x=document.getElementById('x'),v=['"a" "b"','attr(title)','none','normal'];for(var i=0;i<v.length;i++){x.style.setProperty('content',v[i]);OUT('case '+i+' own => '+JSON.stringify(getComputedStyle(x).content));OUT('case '+i+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));}
