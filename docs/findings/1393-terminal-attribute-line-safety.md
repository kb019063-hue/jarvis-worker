# Finding 1393: an attribute could forge a terminal dump line

The human DOM dump passed attributes through a filter that kept newlines and
tabs. A page could add a line that looked like part of the dump. Phase 1393
escapes those characters in attribute fields; it does not change the data.
