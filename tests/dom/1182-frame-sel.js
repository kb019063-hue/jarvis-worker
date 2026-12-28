function OUT(s) { console.log(s); }
var f = document.createElement('iframe');
document.body.appendChild(f);
var fw = f.contentWindow;
var fd = f.contentDocument;
OUT('attached fd.getSelection() !== null => ' + (fd.getSelection() !== null));
OUT('attached fw.getSelection() !== null => ' + (fw.getSelection() !== null));
f.remove();
OUT('removed fd.getSelection() => ' + fd.getSelection());
OUT('removed fw.getSelection() => ' + fw.getSelection());
