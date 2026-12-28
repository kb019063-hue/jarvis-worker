function OUT(s) { console.log(s); }
// Each case is a box of 200px with 10px padding and a 2px border, holding an
// out-of-flow 24 by 10 box; `left`/`right` are the resolved computed values
// (against the padding box) and `rel` the box's corner against the case's
// border box. A tenth of a pixel is asked, not more: the two engines shape
// the same text 0.008px apart.
function show(id, parentId) {
    var el = document.getElementById(id), box = document.getElementById(parentId).getBoundingClientRect();
    var r = el.getBoundingClientRect();
    var cs = getComputedStyle(el);
    OUT(parentId + " => left=" + parseFloat(cs.left).toFixed(1) + " right=" +
        parseFloat(cs.right).toFixed(1) + " rel=" + Math.round(r.x - box.x) + "," + Math.round(r.y - box.y));
}
["ltr_in_empty","ltr_in_before_ib","ltr_in_after_ib","ltr_in_text","ltr_in_nested","rtl_in_empty","rtl_in_before_ib","rtl_in_after_ib","rtl_in_text","rtl_in_wrap","rtl_in_center","rtl_blk","rtl_he_text","rtl_he_before_ib","rtl_he_first"].forEach(function (id) { show(id + "_abs", id); });
