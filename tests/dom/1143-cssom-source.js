function OUT(s) { console.log(s); }
var owner=document.getElementById('s'),a=document.querySelector('.a'),sheet=owner.sheet;
sheet.insertRule('.a{width:20px;display:block}',1);OUT('inserted => '+a.offsetWidth);
owner.textContent='.a{width:30px;display:block}';OUT('new text before cssom => '+a.offsetWidth);
OUT('source sheet same => '+(sheet===owner.sheet));OUT('new sheet count => '+owner.sheet.cssRules.length);OUT('new text after cssom => '+a.offsetWidth);
sheet.insertRule('.a{width:40px}',sheet.cssRules.length);OUT('old sheet after rewrite => '+a.offsetWidth);OUT('end => reached');
