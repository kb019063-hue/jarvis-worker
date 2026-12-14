function OUT(s) { console.log(s); }
var i=document.getElementById("i"),r=i.getBoundingClientRect();
OUT("img "+r.width+" "+r.height);
OUT("computed "+getComputedStyle(i).width+" "+getComputedStyle(i).height);
