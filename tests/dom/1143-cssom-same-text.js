function OUT(s) { console.log(s); }
var el=document.querySelector('.a'),owner=document.getElementById('s'),s=owner.sheet,orig=owner.textContent;
s.insertRule('.a{width:20px}',1);OUT('inserted => '+el.offsetWidth);owner.textContent=orig;
OUT('same text resets => '+el.offsetWidth);OUT('same text new sheet => '+(owner.sheet===s));
var s2=owner.sheet;s2.insertRule('.a{width:30px}',1);OUT('second insert => '+el.offsetWidth);
owner.firstChild.data=orig;OUT('same data resets => '+el.offsetWidth);OUT('same data new sheet => '+(owner.sheet===s2));
OUT('end => reached');
