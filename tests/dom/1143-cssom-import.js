function OUT(s) { console.log(s); }
var sheet=document.getElementById('sheet').sheet;var target=document.querySelector('.imported');var edit=document.querySelector('.edit');
OUT('import before => '+target.offsetWidth);OUT('edit before => '+edit.offsetWidth);
var rule=sheet.cssRules[sheet.cssRules.length-1];rule.style.width='21px';
OUT('import after edit => '+target.offsetWidth);OUT('edit after => '+edit.offsetWidth);
sheet.deleteRule(0);OUT('import after delete => '+target.offsetWidth);OUT('edit after import delete => '+edit.offsetWidth);
sheet.insertRule('@import url("data:text/css,.imported%7Bwidth%3A42px%3Bdisplay%3Ablock%7D");',0);
OUT('import after insertion => '+target.offsetWidth);
OUT('end => reached');
