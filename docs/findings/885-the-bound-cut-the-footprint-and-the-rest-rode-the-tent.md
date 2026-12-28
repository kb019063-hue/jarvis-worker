# Finding 885 — the bound cut the footprint, and the rest rode the tent

**Severity:** a wrong average on every heavy downscale, and aliasing the
quality could not switch off: a destination pixel whose footprint ran past
the 64-pixel bound was averaged only over a 64-pixel window cut from its
middle — `drawImage`'s walk clamped the window, the pattern sampler clamped
it the same way — so the mean depended on where the cut fell rather than on
the footprint; and a *transformed* `drawImage` past the bound had no filter
at all, every quality on the bilinear tent, which aliases a fine checker
into single cells at any reduction.

**Found by:** the task row itself, which kept the clause open since Phase
701 bounded the walk and Phase 779 left the past-the-bound fallback standing
("deliberately bounded rather than walked unboundedly"); this phase measured
the cut — a 512-pixel probe column drawn into 4 pixels averaged 255 where
the whole-footprint mean is 191, because the cut read only the white half.

**What changed:** a halved-level chain (`ImageMip`: each texel the area
average of the 2x2 block above, odd edges averaging what they have, per
channel, no premultiplication) and a level taken when the footprint overruns
the bound — `drawImage` axis-aligned and transformed sample the whole
footprint on the first level inside the bound; the pattern sampler descends
to a window of two pixels and takes it unclamped, through the repetition
rule on the level's own dimensions. Footprints the bound never worried
about keep the walk bit for bit, and the two suites that had pinned the old
fallback (701's large footprint, 779's bounded case) record the move.

**What this does not fix:**

- A shear's box still over-measures the parallelogram the device pixel
  really covers — the row's other open clause, unchanged here.
- The chain's texels are per-texel rounded, so a fine stripe survives the
  halvings as a chain of means (255, 128, 64, 32, 16, 8 down the edge)
  rather than as one direct block average — a property of every mip pyramid,
  and pinned as such in the suite.
- No browser-equivalence claim is made for filtered values.
