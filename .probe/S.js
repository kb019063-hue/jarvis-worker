function OUT(s) { console.log(s); }
var i=document.getElementById("i"),r=i.getBoundingClientRect(),R=document.getElementById("r").getBoundingClientRect();
OUT("grid "+R.width+" "+R.height);
OUT("img "+r.width+" "+r.height);
