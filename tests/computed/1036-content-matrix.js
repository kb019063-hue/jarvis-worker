function OUT(s) { console.log(s); }
var x=document.getElementById('subject'), sheet=document.getElementById('rules');
var attrs=['','one','quote"slash\\end','\n\t\u007f','é🙂','a;b } c'];
var values=['attr(title)','"a" attr(title) "b"','attr(title) attr(title)','"a" "b"','"a\\1 " "b"','"\\22 x" "\\5c y"','none','normal','"a" counter(c) "b"','"a" / "alt"','attr(missing)','attr(title, "fallback")','url("https://example.test/a")','""'];
for(var i=0;i<attrs.length;i++) {
 x.setAttribute('title',attrs[i]);
 for(var j=0;j<values.length;j++) {
  x.style.cssText=''; x.style.setProperty('content',values[j]);
  sheet.textContent='#subject::before {content:'+values[j]+'} #subject::after {content:'+values[j]+'}';
  OUT('case '+i+' '+j+' declared => '+JSON.stringify(x.style.getPropertyValue('content')));
  OUT('case '+i+' '+j+' element => '+JSON.stringify(getComputedStyle(x).getPropertyValue('content')));
  OUT('case '+i+' '+j+' before => '+JSON.stringify(getComputedStyle(x,'::before').getPropertyValue('content')));
  OUT('case '+i+' '+j+' after => '+JSON.stringify(getComputedStyle(x,'::after').getPropertyValue('content')));
 }
}
