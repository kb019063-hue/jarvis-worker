function OUT(s) { console.log(s); }
function pos(id, parentId) {
    var child = document.getElementById(id).getBoundingClientRect();
    var parent = document.getElementById(parentId).getBoundingClientRect();
    return Math.round(child.x - parent.x) + "," + Math.round(child.y - parent.y);
}
OUT("static => " + pos("static", "line"));
OUT("offset => " + pos("offset", "outer"));
OUT("nested => " + pos("nested", "nested-line"));
OUT("wrapped => " + pos("wrapped", "wrapped-line"));
OUT("float => " + pos("float-static", "float-line"));
OUT("rtl => " + pos("rtl-static", "rtl-line"));
