# Finding 886 — the tab stacking was read from an older run

**Severity:** none on the current engine. The holdout README's tab-stacking
report came from an older run (`a76e893`), and the geometry row carried it
forward as an open defect.

**Found by:** re-running holdout-01 on `833da3b` with its own capture, native
driver and runner, against the committed Chromium reference.

**What the measurement shows:**

- H2 (APG automatic tabs): both gates pass. Focus moves to tab-2, the
  selection and panel states are right, and the biography is visible.
- The native click on `#tab-1` lands at (101.903, 300); Chromium's reference
  click is at (101.88, 298.48).
- A layout dump of the captured page with `base.css`, `core.css` and `tabs.css`
  places all four tabs on one row (y 749.6 in the full page).
- `#tablist-1` at 22.5px is the `<h3>` heading. The tab list is the
  `role="tablist"` block beneath it, and it holds the four tabs on one line.

**What it does not show:** that no page stacks. This is one page in one state.
The holdout steps read the tab state after a keypress and do not check the
tabs' geometry directly.

**Consequence:** the row's "still open" wording was stale for this page. The
holdout README is also stale on this point, and it is not edited here.

**How to check it** (from the repository root, on `833da3b` or later; the
capture needs GitHub and npm, and the native driver needs a full build):

```sh
H=tools/real_pages/holdout-01; R=build/h2run
python3 $H/capture.py $R/sites
mkdir -p $R/out && cp $H/results-rerun06/reference.json $R/out/
make -j2 build/litebird
g++ -std=c++20 -Iinclude $H/drive.cpp $(find build -mindepth 2 -name '*.o') -o $R/driver
python3 $H/run.py $R/sites $R/out $R/driver          # H2 should pass
./build/litebird $R/sites/H2/content/patterns/tabs/examples/tabs-automatic.html --dump-layout
```

The layout dump in the last line runs the page without its scripts, so it
shows the static placement; the tab-1 click position comes from `$R/out/H2.log`.
