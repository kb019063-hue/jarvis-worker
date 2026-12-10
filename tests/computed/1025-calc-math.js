function OUT(s) { console.log(s); }
var d=document.getElementById('x');var f=['min(10px, 2em)','max(3px, 2em)','clamp(1px, 2em, 100px)','min(10px, 20px)','max(3em, 2em)','min(3px + 7px, 2em)','min(10%, 2em)'];
var forms=['calc(F * 2)','calc(2 * F)','calc(F * 1)','calc(1 * F)','calc(F * 0)','calc(0 * F)','calc(F * -1)','calc(-2 * F)','calc(F / 2)','calc(F / -2)','calc(F * 2 * 3)','calc(3 * (F * 2))','calc(F * 2 + 1px)','calc(1px + F * 2)','calc(F * 2 - 1em)','calc(1px - F * 2)','calc(F * 2 + 3 * F)','calc(F / 0)','calc(F * 0.5)','calc(F * -0.5)'];
for(var i=0;i<f.length;i++)for(var j=0;j<forms.length;j++)for(var k=0;k<2;k++){
 var property=k===0?'width':'margin-left', v=forms[j].replace(/F/g,f[i]);d.style.cssText='';d.style.setProperty(property,v);
 OUT('case '+i+' '+j+' '+k+' declared => '+JSON.stringify(d.style.getPropertyValue(property)));
 OUT('case '+i+' '+j+' '+k+' computed => '+JSON.stringify(getComputedStyle(d).getPropertyValue(property)));
}
