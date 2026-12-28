function OUT(s) { console.log(s); }
var p=document.createElement('div');p.style.cssText='position:relative;width:100px;height:80px;overflow:hidden';
p.innerHTML='<div style="position:relative;width:400px;height:380px"><div id="t" style="position:absolute;left:20px;top:20px;width:30px;height:20px;transform:translateY(-20px)"></div></div>';
document.body.appendChild(p);var t=p.querySelector('#t');
OUT('existing bounding rect => '+t.getBoundingClientRect().top);
t.scrollIntoView();OUT('new operation offset => '+p.scrollTop);
