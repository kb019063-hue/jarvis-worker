function OUT(s) { console.log(s); }
function pos(id, parentId) {
    var child = document.getElementById(id).getBoundingClientRect();
    var parent = document.getElementById(parentId).getBoundingClientRect();
    return Math.round(child.x - parent.x) + "," + Math.round(child.y - parent.y);
}
OUT("plain => " + pos("plain-box", "plain"));
OUT("same-block-float => " + pos("same-block-box", "same-block-float"));
OUT("shared-context => " + pos("after-float-box", "after-float"));
OUT("nested-float-context => " + pos("after-nested-float-box", "after-nested-float"));
OUT("explicit-control => " + pos("explicit-box", "explicit-control"));
