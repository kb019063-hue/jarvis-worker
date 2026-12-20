function OUT(s) { console.log(s); }
var el=document.querySelector('.a'),owner=document.getElementById('s'),s=owner.sheet,orig=owner.textContent;
s.insertRule('.a{width:20px}',1);OUT('inserted => '+el.offsetWidth);owner.textContent=orig;
OUT('same text resets => '+el.offsetWidth);OUT('same text new sheet => '+(owner.sheet===s));
var s2=owner.sheet;s2.insertRule('.a{width:30px}',1);OUT('second insert => '+el.offsetWidth);
owner.firstChild.data=orig;OUT('same data resets => '+el.offsetWidth);OUT('same data new sheet => '+(owner.sheet===s2));
var s3=owner.sheet;s3.insertRule('.a{width:40px}',1);OUT('third insert => '+el.offsetWidth);
owner.textContent='.a{width:50px;display:block}';owner.textContent=orig;OUT('changed back => '+el.offsetWidth);OUT('changed back same sheet => '+(owner.sheet===s3));
var s4=owner.sheet;s4.insertRule('.a{width:60px}',1);var extra=document.createTextNode(' ');owner.appendChild(extra);owner.removeChild(extra);OUT('child round trip => '+el.offsetWidth);OUT('child round trip same sheet => '+(owner.sheet===s4));
OUT('end => reached');
