# Phase 1393: DOM attribute dump fields stay on one line

Human DOM dumps print page-controlled attributes. The terminal control filter
preserved newlines and tabs, allowing an attribute to impersonate another dump
line. Attribute names and values now use the single-line filter from Phase 1370;
the DOM data and the separate web-platform dump are unchanged. The regression
suite checks a newline, tab, escape, UTF-8, and the original attribute value.
Other dump fields remain open.
