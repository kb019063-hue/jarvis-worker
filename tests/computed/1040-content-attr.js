function OUT(s) { console.log(s); }
var x=document.getElementById('x'), rule=document.getElementById('rules');
var names=['title','missing','data-empty','data-value','TITLE','DATA-VALUE','data-unknown'];
var fallbacks=['',' , "fallback"',', ""',", 'single'",', "a\\22 b"',', "two" "strings"',', "a,b)c"',',',', 12px',', "a" counter(n)',', var(--f)', ' type(<string>), "fallback"', ' raw-string, "fallback"'];
for(var i=0;i<names.length;i++)for(var j=0;j<fallbacks.length;j++){
 var val='attr('+names[i]+fallbacks[j]+')';
 x.style.cssText=''; x.style.setProperty('content',val); rule.textContent='#x::before{content:'+val+'}';
 OUT('case '+i+' '+j+' declared => '+JSON.stringify(x.style.getPropertyValue('content')));
 OUT('case '+i+' '+j+' computed => '+JSON.stringify(getComputedStyle(x).getPropertyValue('content')));
 OUT('case '+i+' '+j+' before => '+JSON.stringify(getComputedStyle(x,'::before').getPropertyValue('content')));
}
