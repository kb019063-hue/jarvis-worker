function OUT(s) { console.log(s); }
function pos(id, parentId) {
    var child = document.getElementById(id).getBoundingClientRect();
    var parent = document.getElementById(parentId).getBoundingClientRect();
    return Math.round(child.x - parent.x) + "," + Math.round(child.y - parent.y);
}
OUT("centered-block => " + pos("centered-block", "centered-block-parent"));
OUT("indented-block => " + pos("indented-block", "indented-block-parent"));
OUT("word-block => " + pos("word-block", "word-block-parent"));
OUT("float-block => " + pos("float-block", "float-block-parent"));
OUT("float-word-block => " + pos("float-word-block", "float-word-block-parent"));
OUT("inline-flex-static => " + pos("inline-flex-static", "inline-flex-parent"));
OUT("explicit-block => " + pos("explicit-block", "explicit-block-parent"));
