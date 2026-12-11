function OUT(s) { console.log(s); }
var d=document.getElementById('x'),s=document.getElementById('sheet');
var vals=['normal','none','initial','unset','inherit','"a"','"a" "b"',"'a' 'b'",'"a" "" "b"','"a" attr(title)','attr(title)','attr(data-x)','attr(data-empty)','attr(missing)','"a" attr(missing) "b"','attr(data-x) attr(title)','"a" attr(data-x) "b"','attr(data-x, "fallback")','attr(missing, "fallback")','attr(missing type(<string>), "fallback")','attr(data-x type(<string>))','attr(title) / "alt"','"a" "b" / "c" "d"','counter(n)','"a" counter(n) "b"','open-quote "a" close-quote','url(https://example.test/a.png)','"a" url(https://example.test/a.png)','"a" "b" url(https://example.test/a.png)','"A\\22 B" "x"','"a\\a b" "c"','"a\\\\b" "c"','"a"b','hello','""'];
for(var i=0;i<vals.length;i++){
 d.style.cssText='';d.style.setProperty('content',vals[i]);s.textContent='#x::before { content: '+vals[i]+' }';
 OUT('case '+i+' declared => '+JSON.stringify(d.style.getPropertyValue('content')));
 OUT('case '+i+' computed => '+JSON.stringify(getComputedStyle(d).getPropertyValue('content')));
 OUT('case '+i+' before => '+JSON.stringify(getComputedStyle(d,'::before').getPropertyValue('content')));
}
