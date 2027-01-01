#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace litebird {

/// The OpenType language-system tags a BCP-47 language subtag asks for, in
/// priority order (Phase 1350): `sr` answers `SRB `, `ro-md` answers `MOL `
/// then `ROM `, `zh-hant` answers `ZHT `. The mapping is the registry's
/// common half — a language with no entry answers the empty list, which
/// selects the script's `defaultLangSys`, the fallback the standard asks for.
/// Locale and script subtags are matched longest-prefix, case-insensitively.
std::vector<uint32_t> ot_language_tags(std::string_view bcp47);


struct GlyphBitmap {
    int width{0};
    int height{0};
    int bearing_x{0};   ///< Offset from pen X to left edge of bitmap
    int bearing_y{0};   ///< Offset from baseline Y to top edge of bitmap (positive = above baseline)
    float advance{0.0f};
    std::vector<uint8_t> coverage; ///< width * height alpha [0..255]
};

/// Pure-C++20 TrueType (.ttf) vector font parser and 4x supersampled scanline
/// anti-aliased UTF-8 glyph rasterizer with automatic system font discovery
/// and embedded bitmap fallback when no `.ttf` files exist on disk.
class TrueTypeFont {
public:
    bool load_file(const std::string& path);
    bool load_memory(std::vector<uint8_t> data);

    bool is_loaded() const { return m_loaded; }
    uint16_t units_per_em() const { return m_units_per_em; }
    int16_t ascent() const { return m_ascent; }
    int16_t descent() const { return m_descent; }
    int16_t line_gap() const { return m_line_gap; }

    uint16_t glyph_index(uint32_t codepoint) const;

    /// A supported cmap14 Unicode variation sequence in this face. Default
    /// UVS entries return the ordinary cmap glyph; non-default entries return
    /// the variant. Zero means unsupported (not permission to change family).
    uint16_t variation_glyph_index(uint32_t codepoint, uint32_t selector) const;
    float glyph_advance(uint32_t codepoint, float font_size_px) const;

    /// The top of the glyph's outline above the baseline, in px at
    /// `font_size_px`: the unhinted outline's highest point, quantised to
    /// 1/64px the way FreeType reports a glyph's bearings — the measurement
    /// CSS's `ex` and `cap` units are defined by (`x` and `H` of the first
    /// available font). Zero when the glyph has no outline (or this face is
    /// not loaded), so a caller can fall back to a fraction of the em.
    float glyph_ink_top(uint32_t codepoint, float font_size_px) const;

    /// The `kern` table's adjustment between two codepoints, in font units:
    /// negative when the pair wants to be drawn closer.
    ///
    /// Read from the format-0 subtable of a version-0 `kern` table, which is
    /// what every TrueType font shipped before `GPOS` has and most still carry.
    /// Zero for every pair the table does not name — including every pair in a
    /// font with no `kern` table at all, which is the honest answer and not a
    /// failure.
    int16_t kerning_units(uint32_t left, uint32_t right) const;

    /// True when this face has a `kern` table or `GPOS` `kern` feature this
    /// can read, so that a caller can skip the question for the thousands of
    /// pairs it will not find.
    bool has_kerning() const { return m_has_gpos_kern || m_kern_pairs > 0; }

    /// The `kern` adjustment between two glyph *ids*, in font units. Checks
    /// `GPOS` `kern` when the face defines one (which is authoritative on
    /// modern fonts), otherwise falls back to the legacy `kern` table.
    int16_t kerning_units_for_glyphs(uint16_t left, uint16_t right) const;

    /// The advance of one glyph addressed by id, in px at `font_size_px`.
    /// A ligature has no codepoint, so this is the only way to ask.
    float glyph_advance_by_index(uint16_t glyph, float font_size_px) const;

    /// True when this face's `GSUB` defines any lookups across any script.
    bool has_gsub() const { return !m_gsub_lookups.empty() || !m_ligature_sets.empty(); }

    /// Which of CSS Fonts 4 §6.2's caps features this face's `GSUB` actually
    /// applies, as `CapsFlags` bits. A face that names `smcp` in its feature
    /// list but gives it no lookup draws nothing for it, and a caller that
    /// asked for small capitals then has to synthesise them: this answers what
    /// the face can do, not what it says it does.
    uint8_t caps_feature_mask() const;

    /// True when this face's `GSUB` has a common- or required-ligature
    /// substitution for Latin, so a caller can skip the question entirely for
    /// the faces that have none (which is most of them on this host).
    bool has_ligatures() const { return !m_ligature_sets.empty(); }

    /// True when this face's `GPOS` table provides positioning lookups (`kern`,
    /// `curs`, `mark`, `mkmk`, `calt`, or single adjustments).
    bool has_gpos() const { return !m_gpos_lookups.empty(); }

    /// True when this face's `GPOS` defines mark positioning (`mark` / `mkmk`).
    bool has_mark_positioning() const { return m_has_gpos_marks; }

    /// True when this face's `GPOS` defines `CursiveAttachment` (Type 3).
    bool has_cursive_positioning() const { return m_has_gpos_cursive; }

    /// True when this face defines contextual or chaining-contextual rules
    /// (`GSUB` Type 5/6 or `GPOS` Type 7/8).
    bool has_contextual_shaping() const { return m_has_contextual_gsub || m_has_contextual_gpos; }

    /// Replaces common ligatures in a run of glyph ids, in place: `f i` becomes
    /// the `fi` glyph, `f f i` the `ffi` one. Longest match first, left to
    /// right, which is what `liga` asks for.
    void apply_ligatures(std::vector<uint16_t>& glyphs) const;

    /// One glyph after OpenType shaping (`GSUB` + Arabic joining + `GPOS` or
    /// legacy `kern` positioning) for a single-face run, in font units.
    struct PositionedGlyph {
        uint16_t glyph{0};
        int32_t x_advance{0};
        int32_t y_advance{0};
        int32_t x_offset{0};
        int32_t y_offset{0};
        uint32_t cluster{0};
        bool is_mark{false};
    };

    /// Shapes a run of Unicode codepoints mapped to this face: itemizes by
    /// OpenType script (`latn`, `arab`, `hebr`, `thai`, `lao`, `nko `, `cyrl`,
    /// `grek`, `DFLT`), runs Unicode Arabic joining (`isol`/`init`/`medi`/`fina`),
    /// applies active `GSUB` lookups (`Type 1..7`, including contextual/chaining
    /// `Type 5/6` and component-tracking ligatures), then applies `GPOS`
    /// (`Type 1..9`, including `CursiveAttachment` `Type 3`, `ContextPos`
    /// `Type 7`, `ChainContextPos` `Type 8`, `MarkToBase`, `MarkToLig`, and
    /// `MarkToMark`), falling back to legacy `kern` when the script has no
    /// `GPOS` `kern`. `visual_rtl = true` reverses RTL script clusters visually
    /// left-to-right while keeping each base followed by its attached marks.
    enum LigatureFlags : uint8_t {
        kLigNone = 0u,
        kLigCommon = 1u << 0,
        kLigContextual = 1u << 1,
        kLigDiscretionary = 1u << 2,
        kLigHistorical = 1u << 3,
        kLigNormal = kLigCommon | kLigContextual,
    };

    /// The features CSS `font-variant-caps` asks for, one bit each (CSS Fonts 4
    /// §6.2). The bits are `CapsFeature`'s in `StyleResolver.hpp`, which is
    /// where the property's own value maps to them; the two must agree, and
    /// `static_assert`s beside this enum check that they do.
    enum CapsFlags : uint8_t {
        kCapsNone = 0u,
        kCapsSmallCaps = 1u << 0,         // `smcp`
        kCapsCapsToSmallCaps = 1u << 1,   // `c2sc`
        kCapsPetiteCaps = 1u << 2,        // `pcap`
        kCapsCapsToPetiteCaps = 1u << 3,  // `c2pc`
        kCapsUnicase = 1u << 4,           // `unic`
        kCapsTitlingCaps = 1u << 5,       // `titl`
    };

    std::vector<PositionedGlyph> shape_glyphs(const std::vector<uint32_t>& codepoints,
                                              bool kerning = true,
                                              bool visual_rtl = false,
                                              uint8_t ligature_flags = kLigNormal,
                                              std::span<const uint32_t> pre_itemized_scripts = {},
                                              uint8_t caps_flags = kCapsNone,
                                              std::span<const uint32_t> language_tags = {}) const;

    GlyphBitmap rasterize_glyph(uint32_t codepoint, int pixel_size) const;

    /// Rasterises one glyph addressed by id rather than by codepoint: a glyph
    /// a ligature produced is not in the `cmap` and has no codepoint at all.
    GlyphBitmap rasterize_glyph_index(uint16_t glyph, int pixel_size) const;

    /// Fractional-size rasterization (Phase 1774): the size and the subpixel
    /// pen offset in 26.6 units, the way Skia's FreeType scaler receives them
    /// (FT_Set_Char_Size height, FT_Vector translation). The glyf path
    /// rasterizes exactly there; CFF faces keep the edge rasterizer at the
    /// rounded size and ignore the offset.
    GlyphBitmap rasterize_glyph26(uint32_t codepoint, int64_t pixel_size26, int phase_x26) const;
    GlyphBitmap rasterize_glyph_index26(uint16_t glyph, int64_t pixel_size26, int phase_x26) const;

    /// True when this face has a glyph for `codepoint` that is not `.notdef`.
    ///
    /// Per-glyph fallback turns on this question. Before it existed the one
    /// loaded face was asked for every codepoint, and a codepoint outside its
    /// `cmap` rasterized to an empty bitmap — the glyph was not drawn wrong, it
    /// was not drawn at all. Asking first is what lets another face answer.
    bool has_glyph(uint32_t codepoint) const { return glyph_index(codepoint) != 0; }

    /// The family and subfamily a font file says it is.
    ///
    /// `font-family` turns on this question: to decide whether to load
    /// DejaVuSerif.ttf for `font-family: serif`, something has to know that
    /// that file *is* DejaVu Serif, and it has to know it before loading it —
    /// a host can have hundreds of faces and a page asks for two. So this is
    /// static and reads the `name` table out of the file without parsing the
    /// outlines: the table directory and one table, not the whole font.
    struct Names {
        std::string family;     ///< name id 16 (typographic family) when present, else 1
        std::string subfamily;  ///< name id 17 (typographic subfamily) when present, else 2

        /// `OS/2.usWeightClass`, or 0 when the file has no `OS/2` table that
        /// says. It is the same 1..1000 scale CSS uses, which is the point:
        /// 400 means 400 on both sides, and no word has to be translated.
        ///
        /// The subfamily name is the fallback, not the source. A foundry
        /// writes whatever it likes there — "Halbfett", "Gras", "Bold
        /// Condensed Headline" — and matching those words is a guess that
        /// happens to be right for the fonts on this machine and wrong for
        /// somebody else's.
        int weight{0};

        /// `OS/2.usWidthClass`, on the CSS `font-stretch` scale 1..9:
        /// 1 is ultra-condensed, 5 normal, 9 ultra-expanded. Zero means the
        /// table was absent, too short, or outside that range.
        int width_class{0};

        /// The file says it is slanted: `OS/2.fsSelection` bit 0 or
        /// `head.macStyle` bit 1. Either will do — fonts disagree about which,
        /// and a face that sets one of them is italic.
        bool italic{false};
    };

    /// Reads `out` from the `name` table of `path`. False when the file is not
    /// a font, has no `name` table, or has no record this can decode — a font
    /// nobody can name is a font nobody can ask for by name, and falls back.
    static bool read_names(const std::string& path, Names& out);

private:
    struct Vec2 {
        float x{0.0f};
        float y{0.0f};
    };
    struct Edge {
        float x0{0.0f}, y0{0.0f};
        float x1{0.0f}, y1{0.0f};
    };

    bool find_table(const char tag[4], uint32_t& offset_out, uint32_t& length_out) const;
    bool glyph_data_range(uint16_t glyph_id, uint32_t& start_out, uint32_t& end_out) const;
    void append_glyph_edges(
        uint16_t glyph_id,
        float scale,
        float baseline_y,
        float a, float b, float c, float d,
        float tx_units, float ty_units,
        int depth,
        std::vector<Edge>& edges_out
    ) const;

    // 26.6 device-space outline points for the FreeType-exact rasterizer
    // (Phase 1773). Real points only: implied midpoints are computed while
    // walking, as FT_Outline_Decompose does.
    struct GlyphPt26 {
        int64_t x{0};
        int64_t y{0};
        bool on_curve{false};
    };
    using GlyphContour26 = std::vector<GlyphPt26>;
    bool append_glyph_contours26(
        uint16_t glyph_id,
        int64_t scale16,
        int depth,
        std::vector<GlyphContour26>& contours_out,
        std::vector<GlyphPt26>& flat_points_out
    ) const;

    std::vector<uint8_t> m_data;
    bool m_loaded{false};
    uint16_t m_units_per_em{2048};
    int16_t m_ascent{1638};
    int16_t m_descent{-410};
    int16_t m_line_gap{0};
    int16_t m_loc_format{0};
    uint16_t m_num_glyphs{0};
    uint16_t m_num_hmetrics{0};

    bool load_variation_cmap(uint32_t offset, uint32_t available);
    uint32_t m_variation_cmap{0}; ///< validated optional format 14, relative to m_data
    uint32_t m_cmap_subtable{0};
    uint16_t m_cmap_format{0};
    uint32_t m_loca_offset{0};
    uint32_t m_loca_length{0};
    uint32_t m_glyf_offset{0};
    uint32_t m_glyf_length{0};

    /// CFF outlines (an `OTTO` face carries a `CFF ` table where a TrueType
    /// face carries `glyf`/`loca`). One parsed CFF 1: an INDEX is stored as
    /// its absolute per-entry offsets, so a lookup is two array reads and
    /// every byte the font names has already been bounds-checked.
    struct CffIndex {
        uint32_t count{0};
        std::vector<uint32_t> offsets; ///< count+1 absolute offsets into m_data
        uint32_t start(uint32_t i) const { return offsets[i]; }
        uint32_t end(uint32_t i) const { return offsets[i + 1]; }
    };
    bool read_cff_index(uint32_t pos, uint32_t limit, CffIndex& out) const;
    /// The CFF2 INDEX (TN 5177): the count is a 32-bit field, so large
    /// variable fonts can carry their CharStrings without the 16-bit cap.
    bool read_cff_index2(uint32_t pos, uint32_t limit, CffIndex& out) const;
    bool parse_cff(uint32_t offset, uint32_t length);
    /// Read a name-keyed CFF 1 charset as SIDs for seac lookup. A bad or
    /// unsupported charset leaves seac unavailable; it does not invalidate
    /// the ordinary outlines, which did not need the charset before this.
    void parse_cff_charset(uint32_t table_offset, uint32_t table_length,
                           uint32_t charset_offset);
    /// StandardEncoding code -> the glyph named by that code in this font's
    /// charset. The operands of endchar's seac form are codes, not glyph IDs.
    bool cff_standard_glyph(uint8_t code, uint16_t& glyph_id) const;
    /// A CFF2 table (Phase 1097): 5-byte header, one Top DICT of whitelisted
    /// operators, the Global Subr INDEX right after it, FDSelect/FDArray
    /// per-glyph state, and an ItemVariationStore whose region counts give
    /// the blend operators their arity. The default master renders through
    /// the same charstring interpreter as CFF 1.
    bool parse_cff2(uint32_t offset, uint32_t length);
    /// The CFF2 ItemVariationStore: format 1, its region list bounds-checked,
    /// and one region-index count pushed per ItemVariationData -- the arity
    /// table the charstrings' blend operators index by vsindex.
    bool cff2_parse_variation_store(uint32_t pos, uint32_t limit);
    struct CffState;
    bool cff_exec(uint32_t start, uint32_t end, CffState& state, int depth) const;
    /// Load-time validation: every glyph's charstring must run to its end
    /// (endchar, a return, or an unsupported seac's draw-nothing), or the
    /// face refuses -- what the browser's webfont sanitizer does before a
    /// face is usable at all.
    bool cff_charstrings_run_to_end() const;
    void append_cff_glyph_edges(
        uint16_t glyph_id,
        float scale,
        float baseline_y,
        float a, float b, float c, float d,
        float tx_units, float ty_units,
        int depth,
        std::vector<Edge>& edges_out
    ) const;

    bool m_cff_loaded{false};
    CffIndex m_cff_charstrings;
    CffIndex m_cff_gsubrs;
    CffIndex m_cff_lsubrs;
    int m_cff_gsubr_bias{107};
    int m_cff_lsubr_bias{107};
    /// The Top DICT FontMatrix, scaled by units-per-em so a charstring
    /// coordinate maps straight into the same font units `glyf` uses.
    /// The default (no operator) is 0.001 with a 1000-upem head: identity.
    float m_cff_matrix[6]{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};

    /// Name-keyed CFF 1 charset as SIDs, indexed by glyph ID. The StandardEncoding
    /// code -> SID table is independent of this font; this vector supplies the
    /// font-specific SID -> glyph-ID half of a seac lookup. Empty/invalid means
    /// that no seac component can be resolved, not that the face is invalid.
    std::vector<uint16_t> m_cff_charset_sids;
    bool m_cff_charset_valid{false};

    /// One Font DICT of a CID-keyed face's FDArray: the Private DICT state
    /// that lives per FD rather than in the Top DICT -- local subroutines,
    /// and a FontMatrix override when the Font DICT carries one, scaled by
    /// units-per-em like the Top DICT's matrix is.
    struct CffFd {
        CffIndex lsubrs;
        int lsubr_bias{107};
        bool have_matrix{false};
        float matrix[6]{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
        /// The Private DICT's vsindex: the item of the ItemVariationStore
        /// this FD's charstring blends start from (CFF2 only).
        int vsindex{0};
    };
    /// CID-keyed face (Phase 1042): a Top DICT with ROS has no Private DICT
    /// of its own; FDSelect maps each glyph to its FD of the FDArray.
    bool m_cff_cid{false};
    std::vector<CffFd> m_cff_fds;
    std::vector<uint8_t> m_cff_fdselect;

    /// CFF2 face (Phase 1097): the FDSelect/FDArray machinery is shared with
    /// the CID-keyed CFF 1, the region-index counts are CFF2's own -- one
    /// per ItemVariationData of the ItemVariationStore, indexed by the
    /// charstrings' vsindex to give each blend its delta count.
    bool m_cff2{false};
    std::vector<uint16_t> m_cff_region_counts;


    std::vector<uint16_t> m_advance_widths;
    std::vector<int16_t> m_left_side_bearings;
    uint16_t m_ascii_glyphs[128]{};

    /// One ligature a lookup can make: the glyph it produces, and the glyphs
    /// it consumes after the first (the first is the set's key).
    struct Ligature {
        uint16_t glyph{0};
        std::vector<uint16_t> rest;
        bool ignore_marks{false};
    };
    /// The ligatures that start with one glyph, longest first, which is the
    /// order a left-to-right longest match wants and the order the table
    /// happens to use.
    struct LigatureSet {
        uint16_t first{0};
        std::vector<Ligature> ligatures;
    };
    /// Every `liga`/`rlig` substitution this face has for Latin, from every
    /// lookup those features name, merged into one sorted table.
    std::vector<LigatureSet> m_ligature_sets;

    /// OpenType `Coverage` table (format 1 array or format 2 range list).
    struct OtfCoverage {
        uint16_t format{0};
        bool sorted{true};
        std::vector<uint16_t> glyphs;
        struct Range {
            uint16_t start{0};
            uint16_t end{0};
            uint16_t start_index{0};
        };
        std::vector<Range> ranges;
        int index(uint16_t glyph) const;
        bool empty() const { return glyphs.empty() && ranges.empty(); }
    };

    /// OpenType `ClassDef` table (format 1 array or format 2 range list).
    struct OtfClassDef {
        uint16_t format{0};
        uint16_t start_glyph{0};
        bool sorted{true};
        std::vector<uint16_t> classes;
        struct Range {
            uint16_t start{0};
            uint16_t end{0};
            uint16_t cls{0};
        };
        std::vector<Range> ranges;
        uint16_t class_of(uint16_t glyph) const;
        bool empty() const { return classes.empty() && ranges.empty(); }
    };

    struct GposValue {
        int16_t x_placement{0};
        int16_t y_placement{0};
        int16_t x_advance{0};
        int16_t y_advance{0};
    };

    struct GposAnchor {
        bool present{false};
        int16_t x{0};
        int16_t y{0};
    };

    struct GposMarkRecord {
        uint16_t mark_class{0};
        GposAnchor anchor;
    };

    struct GposSingleSubtable {
        uint16_t format{0};
        OtfCoverage cov;
        GposValue single_val;
        std::vector<GposValue> vals;
    };

    struct GposPairEntry {
        uint16_t second{0};
        GposValue v1;
        GposValue v2;
    };

    struct GposPairFmt1Subtable {
        OtfCoverage cov;
        bool has_v2{false};
        std::vector<std::vector<GposPairEntry>> pair_sets;
    };

    struct GposPairFmt2Subtable {
        OtfCoverage cov;
        OtfClassDef class1;
        OtfClassDef class2;
        uint16_t c1_count{0};
        uint16_t c2_count{0};
        uint16_t vf1{0};
        uint16_t vf2{0};
        uint32_t matrix_offset{0};
    };

    struct GposMarkBaseSubtable {
        OtfCoverage mark_cov;
        OtfCoverage base_cov;
        uint16_t class_count{0};
        std::vector<GposMarkRecord> marks;
        std::vector<GposAnchor> base_anchors;
    };

    struct GposMarkLigSubtable {
        OtfCoverage mark_cov;
        OtfCoverage lig_cov;
        uint16_t class_count{0};
        std::vector<GposMarkRecord> marks;
        struct LigAttach {
            uint16_t component_count{0};
            std::vector<GposAnchor> anchors; // [component * class_count + mark_class]
        };
        std::vector<LigAttach> lig_attaches;
    };

    struct GposMarkMarkSubtable {
        OtfCoverage mark1_cov;
        OtfCoverage mark2_cov;
        uint16_t class_count{0};
        std::vector<GposMarkRecord> mark1s;
        std::vector<GposAnchor> mark2_anchors;
    };

    struct GposCursiveSubtable {
        OtfCoverage cov;
        struct EntryExit {
            GposAnchor entry;
            GposAnchor exit;
        };
        std::vector<EntryExit> records;
    };

    struct OtfLookupRecord {
        uint16_t sequence_index{0};
        uint16_t lookup_index{0};
    };

    struct OtfContextRule {
        std::vector<uint16_t> backtrack;
        std::vector<uint16_t> input;
        std::vector<uint16_t> lookahead;
        std::vector<OtfLookupRecord> actions;
    };

    struct OtfContextSubtable {
        bool is_chain{false};
        uint16_t format{0};
        OtfCoverage cov;
        OtfClassDef back_cd;
        OtfClassDef in_cd;
        OtfClassDef look_cd;
        std::vector<std::vector<OtfContextRule>> sets;
        std::vector<OtfCoverage> back_covs;
        std::vector<OtfCoverage> in_covs;
        std::vector<OtfCoverage> look_covs;
        std::vector<OtfLookupRecord> fmt3_actions;
    };

    struct GsubSingleSubtable {
        uint16_t format{0};
        OtfCoverage cov;
        int16_t delta{0};
        std::vector<uint16_t> substitutes;
    };

    struct GsubMultipleSubtable {
        OtfCoverage cov;
        std::vector<std::vector<uint16_t>> sequences;
    };

    struct GsubAlternateSubtable {
        OtfCoverage cov;
        std::vector<std::vector<uint16_t>> alternates;
    };

    struct GsubLigatureSubtable {
        OtfCoverage cov;
        std::vector<std::vector<Ligature>> sets;
    };

    struct GsubSubRef {
        enum class Kind : uint8_t { Single, Multiple, Alternate, Ligature, Context };
        Kind kind{Kind::Single};
        uint32_t index{0};
    };

    enum GsubFeatureMask : uint32_t {
        kGsubFeatNone = 0u,
        kGsubFeatGlobal = 1u << 0,
        kGsubFeatIsol = 1u << 1,
        kGsubFeatInit = 1u << 2,
        kGsubFeatMedi = 1u << 3,
        kGsubFeatFina = 1u << 4,
        kGsubFeatLjmo = 1u << 5,
        kGsubFeatVjmo = 1u << 6,
        kGsubFeatTjmo = 1u << 7,
        kGsubFeatCalt = 1u << 8,
        kGsubFeatLiga = 1u << 9,
        kGsubFeatClig = 1u << 10,
        kGsubFeatDlig = 1u << 11,
        kGsubFeatHlig = 1u << 12,
        // CSS Fonts 4 §6.2's caps features, on when `font-variant-caps` asks
        // for them. They are per-glyph bits for the same reason the ligature
        // ones are: one run may hold a face boundary, and a lookup may only
        // apply on the side of it that asked.
        kGsubFeatSmcp = 1u << 13,
        kGsubFeatC2sc = 1u << 14,
        kGsubFeatPcap = 1u << 15,
        kGsubFeatC2pc = 1u << 16,
        kGsubFeatUnic = 1u << 17,
        kGsubFeatTitl = 1u << 18,
    };

    struct GsubLookup {
        uint16_t type{0};   // 1..6 after extension unwrap
        uint16_t flag{0};
        uint16_t mark_filtering_set{0};
        std::vector<GsubSubRef> subtables;
    };

    struct GsubScriptPlan {
        /// One named language system's resolved feature lookups (`LangSys`
        /// record, Phase 1350): the run's language selects among these, and a
        /// language with no record falls back to `lookups` below.
        struct LangLookups {
            uint32_t lang_tag{0};
            std::vector<std::pair<uint16_t, uint32_t>> lookups;
            // `rlig` lookups that HarfBuzz applies after the final Indic
            // reorder. A lookup shared with an earlier feature stays early.
            std::vector<uint16_t> post_reorder_lookups;
        };
        uint32_t script_tag{0};
        /// `defaultLangSys`'s feature lookups.
        std::vector<std::pair<uint16_t, uint32_t>> lookups;
        std::vector<uint16_t> post_reorder_lookups;
        std::vector<LangLookups> langs;
        /// The first `langs` entry whose tag is in `language_tags`, else
        /// `lookups` (the script's default language system).
        const std::vector<std::pair<uint16_t, uint32_t>>*
        lookups_for(std::span<const uint32_t> language_tags) const;
        const std::vector<uint16_t>*
        post_reorder_lookups_for(std::span<const uint32_t> language_tags) const;
    };

    struct GposSubRef {
        enum class Kind : uint8_t { Single, PairFmt1, PairFmt2, Cursive, MarkBase, MarkLig, MarkMark, Context };
        Kind kind{Kind::Single};
        uint32_t index{0};
    };

    struct GposLookup {
        enum class Feature : uint8_t { Kern, Cursive, Mark, Mkmk, Other };
        uint16_t type{0};   // 1..8 after extension unwrap
        uint16_t flag{0};
        uint16_t mark_filtering_set{0};
        Feature feature{Feature::Other};
        std::vector<GposSubRef> subtables;
    };

    struct GposScriptPlan {
        struct Entry {
            uint16_t lookup{0};
            GposLookup::Feature feature{GposLookup::Feature::Other};
            uint32_t feature_mask{kGsubFeatGlobal};
        };
        /// One named language system's resolved entries, as in `GsubScriptPlan`.
        struct LangLookups {
            uint32_t lang_tag{0};
            std::vector<Entry> lookups;
        };
        uint32_t script_tag{0};
        /// `defaultLangSys`'s feature entries.
        std::vector<Entry> lookups;
        std::vector<LangLookups> langs;
        const std::vector<Entry>*
        lookups_for(std::span<const uint32_t> language_tags) const;
    };

    struct ShapingGlyph {
        uint16_t glyph{0};
        uint32_t cluster{0};
        uint32_t feature_mask{kGsubFeatGlobal | kGsubFeatCalt};
        uint16_t lig_id{0};
        uint16_t lig_comp{0};
        int32_t x_advance{0};
        int32_t y_advance{0};
        int32_t x_offset{0};
        int32_t y_offset{0};
        int32_t cursive_chain{-1};
        int32_t cursive_dx{0};
        int32_t cursive_dy{0};
        int32_t mark_base{-1};
        // Private Indic reordering metadata.  GSUB copies these with the
        // first component, just as HarfBuzz retains the glyph-info vars.
        // Zero syllable means that this glyph was not in an active Dev2
        // pre-base-matra syllable; 0xFF means an inactive visual position.
        uint32_t indic_prop_cp{0};
        uint8_t indic_position{0xFF};
        uint32_t indic_syllable{0};
    };

    /// Reads `GSUB`'s script, feature, and lookup lists (`Type 1..7`) across all
    /// scripts while keeping `m_ligature_sets` populated for `latn`/`DFLT`.
    bool load_ligatures(uint32_t gsub_offset, uint32_t gsub_length);
    bool load_gdef(uint32_t gdef_offset, uint32_t gdef_length);
    bool load_gpos(uint32_t gpos_offset, uint32_t gpos_length);
    bool parse_coverage(std::size_t cov_off, std::size_t table_end, OtfCoverage& out) const;
    bool parse_classdef(std::size_t cd_off, std::size_t table_end, OtfClassDef& out) const;
    bool parse_context_subtable(std::size_t sub_off, std::size_t table_end, bool is_chain,
                                uint16_t expected_type, OtfContextSubtable& out) const;
    bool read_gpos_value(std::size_t pos, std::size_t table_end, uint16_t vf, GposValue& out) const;
    bool read_gpos_anchor(std::size_t pos, std::size_t table_end, GposAnchor& out) const;
    bool is_mark_glyph(uint16_t gid) const;
    bool is_ignored_by_lookup(uint16_t gid, uint16_t flag, uint16_t mark_filtering_set) const;
    int32_t next_unignored(const std::vector<ShapingGlyph>& run, std::size_t idx,
                           uint16_t flag, uint16_t mark_filtering_set) const;
    int32_t prev_unignored(const std::vector<ShapingGlyph>& run, std::size_t idx,
                           uint16_t flag, uint16_t mark_filtering_set) const;
    bool match_context_subtable(const OtfContextSubtable& ctx,
                                const std::vector<ShapingGlyph>& run,
                                std::size_t pos,
                                uint16_t flag,
                                uint16_t mark_filtering_set,
                                std::vector<std::size_t>& match_positions,
                                const std::vector<OtfLookupRecord>*& out_actions) const;
    bool apply_gsub_lookup_at(uint16_t lookup_index,
                              std::vector<ShapingGlyph>& run,
                              std::size_t pos,
                              uint16_t& next_lig_id,
                              bool check_feat_mask,
                              uint32_t feat_mask,
                              int depth,
                              std::size_t max_glyphs,
                              std::size_t& out_next_pos) const;
    void apply_gsub_plan(const std::vector<std::pair<uint16_t, uint32_t>>* lookups,
                         std::vector<ShapingGlyph>& run,
                         uint16_t& next_lig_id) const;
    bool apply_gpos_lookup_at(uint16_t lookup_index,
                              std::vector<ShapingGlyph>& run,
                              std::size_t pos,
                              bool is_rtl,
                              bool kerning,
                              bool check_feat_mask,
                              uint32_t feat_mask,
                              int depth,
                              std::size_t& out_next_pos) const;
    bool match_pair_subtable(const GposSubRef& ref, uint16_t left, uint16_t right,
                             GposValue& v1, GposValue& v2, bool& advance_two) const;
    const GsubScriptPlan* find_gsub_script(uint32_t script_tag) const;
    const GposScriptPlan* find_gpos_script(uint32_t script_tag) const;

    bool m_has_gdef_glyph_class{false};
    OtfClassDef m_gdef_glyph_class;
    OtfClassDef m_gdef_mark_attach_class;
    std::vector<OtfCoverage> m_gdef_mark_sets;

    bool m_has_contextual_gsub{false};
    std::vector<GsubSingleSubtable> m_gsub_singles;
    std::vector<GsubMultipleSubtable> m_gsub_multiples;
    std::vector<GsubAlternateSubtable> m_gsub_alternates;
    std::vector<GsubLigatureSubtable> m_gsub_ligatures;
    std::vector<OtfContextSubtable> m_gsub_contexts;
    std::vector<GsubLookup> m_gsub_lookups;
    std::vector<GsubScriptPlan> m_gsub_scripts;
    mutable int m_caps_feature_cache{-1};  ///< -1 until `caps_feature_mask()` is asked

    bool m_has_gpos_kern{false};
    bool m_has_gpos_cursive{false};
    bool m_has_gpos_marks{false};
    bool m_has_contextual_gpos{false};
    std::vector<uint16_t> m_gpos_known_marks;
    std::vector<GposSingleSubtable> m_gpos_singles;
    std::vector<GposPairFmt1Subtable> m_gpos_pair_fmt1;
    std::vector<GposPairFmt2Subtable> m_gpos_pair_fmt2;
    std::vector<GposCursiveSubtable> m_gpos_cursives;
    std::vector<GposMarkBaseSubtable> m_gpos_mark_base;
    std::vector<GposMarkLigSubtable> m_gpos_mark_lig;
    std::vector<GposMarkMarkSubtable> m_gpos_mark_mark;
    std::vector<OtfContextSubtable> m_gpos_contexts;
    std::vector<GposLookup> m_gpos_lookups;
    std::vector<GposScriptPlan> m_gpos_scripts;

    /// Where the pairs of the `kern` subtable start, and how many there are.
    /// They are sorted by `(left << 16) | right`, so a pair is found by binary
    /// search over the file's own bytes rather than by building a hash of
    /// thousands of entries the page will mostly not use.
    uint32_t m_kern_pairs_offset{0};
    uint16_t m_kern_pairs{0};
};

/// The faces a host holds, in the one order every host gives them: by path,
/// lexicographically, once each (the search roots nest, so one file is walked
/// twice), and cut to `limit` **after** the sort. The walk that
/// feeds it hands paths in the host's `readdir` order, which differs between
/// two machines with the same fonts and decides which faces a host holding
/// more than `limit` keeps; `sans-serif` is the first registered family whose
/// name contains `sans`, so that order is not a detail (finding 1208).
std::vector<std::string> ordered_face_paths(std::vector<std::string> paths, std::size_t limit);

/// How far a synthesised oblique leans when the style names no angle: 0.25 px
/// of horizontal run per px of height above the baseline, which is
/// tan(14 degrees) -- the angle CSS Fonts 4 gives an `oblique` that names none,
/// and the one Chrome skews by. A `font-style: oblique 10deg` carries its own
/// skew (`tan(10deg)` is 0.176) and the glyph cache keys on it (Phase 1329).
inline constexpr float kSyntheticObliqueSkew = 0.25f;

class FontRenderer {
public:
    /// How many faces fallback will load at most, however many the host has.
    /// Loading is lazy — a face is parsed when a codepoint needs it — so this
    /// caps the worst case of a page that asks for a face nobody has.
    static constexpr std::size_t kMaxFallbackFaces = 24;

    static FontRenderer& instance();

    /// True if at least the regular system TrueType font was loaded.
    bool has_truetype_font() const { return m_regular.is_loaded(); }

    /// The faces tried, in order, for a codepoint the primary face does not
    /// cover. Discovery fills this with the system's `.ttf` files at
    /// construction; `set_fallbacks` replaces it. The faces themselves are
    /// loaded as they are needed and not up front, because a host can have
    /// hundreds of fonts and a page usually needs none of them.
    void set_fallbacks(std::vector<std::string> paths);
    const std::vector<std::string>& fallback_paths() const { return m_fallback_paths; }

    /// Which face would draw `codepoint`: the primary when it covers it, else
    /// the first fallback that does, else the primary — so that a codepoint no
    /// face covers still draws one `.notdef` box, from a predictable face,
    /// rather than nothing. Null when no face is loaded at all.
    ///
    /// The line box is *not* taken from this face: `em_ascent_descent` stays on
    /// the primary, which is what CSS asks for — one line box per line, from
    /// the element's own font, not from whichever face happened to supply a
    /// rare codepoint inside it.
    ///
    /// `family_id` is a family resolved by `family_id_for`; `kDefaultFamily`
    /// means "the element asked for nothing in particular", which is every
    /// call site that has not been taught about `font-family` yet.
    /// `synthetic_oblique`, when given, is set when the face returned is
    /// upright but a slant was asked for and none could be had: see
    /// `family_face`. A fallback face that supplies a rare codepoint is upright
    /// however the line was set, but only the named family's slant is the
    /// element's business.
    ///
    /// `font_weight` is the CSS weight, 1..1000 — not "whether it is bold". A
    /// bool here would mean the registry is only ever asked two questions, and
    /// it was: every request collapsed to 400 or 700 before a face was chosen,
    /// so a family with a 300 face could not be asked for it and a page's
    /// `font-weight: 300` silently got the 400. `width_class` is the requested
    /// `OS/2.usWidthClass`, 1..9, with 5 (`normal`) as the default.
    const TrueTypeFont* face_for(uint32_t codepoint, int font_weight, int family_id = kDefaultFamily,
                                 bool italic = false, bool* synthetic_oblique = nullptr,
                                 int width_class = 5) const;

    // --- families -----------------------------------------------------------
    //
    // `font-family` was parsed and kept and never read. It is read now: a face
    // is chosen for the family an element names.

    /// "No family was named", which is not the same as "family number 0".
    ///
    /// It is negative so that it cannot collide with a real id. It was `0`
    /// once, and `family_face` rejected `family_id <= kDefaultFamily`, which
    /// meant the first family the registry ever saw — on a host with no system
    /// fonts, the one a test registers by hand — could not be selected by
    /// name at all: `font-family: Ahem` drew the default face, silently. The
    /// third time this sentinel has been the bug, in three different places.
    static constexpr int kDefaultFamily = -1;

    /// "This generic family has no face on this host", which is not the same
    /// as "it resolved to the default one". Public because `generic_family_id`
    /// returns it and a caller has to be able to compare against it.
    ///
    /// And not `kDefaultFamily`: a generic is perfectly entitled to name the
    /// default family, and using a real id as the "not chosen yet" marker is
    /// how `sans-serif` came out as DejaVu Sans Mono, because DejaVu Sans —
    /// the right answer — looked unchosen forever.
    static constexpr int kNoFamily = -2;

    /// The id of the family a CSS `font-family` list asks for.
    ///
    /// The list is tried left to right: the first entry that names a family on
    /// this host, or a generic family this host has a face for, wins. This
    /// introspection API returns that stable family id, not a list id.
    /// String-based rendering/measurement retains the complete list and tries
    /// its remaining families on a character miss before installed fallback.
    /// `kDefaultFamily` when nothing in the list can be had — which is what CSS
    /// asks for, and why this cannot fail.
    ///
    /// Quotes, case and repeated spaces are all irrelevant to matching, as CSS
    /// says they are. Resolution is cached: an element asks about its own list
    /// once per word of text, and the answer does not change.
    int family_id_for(std::string_view css_family_list) const;

    /// The family a generic name — `serif`, `sans-serif`, `monospace` — means
    /// on this host, or `kNoFamily` when nothing here fits it.
    ///
    /// This is the question `family_id_for` cannot answer: when a generic has
    /// no face it returns `kDefaultFamily`, which is also what it returns for a
    /// family that resolved to the default one. A test has to be able to tell
    /// "this host has no serif" from "this host's serif *is* the default", or
    /// it ends up asserting a fact about the machine it was written on.
    int generic_family_id(std::string_view generic) const;

    /// The family `kDefaultFamily` stands for: whichever one the primary
    /// regular face belongs to. `kNoFamily` when there is no primary face.
    int default_family_id() const { return m_default_family; }

    /// Adds a font file to the registry, under the family name it declares, and
    /// returns the id of the family it joined. For tests, which have to say
    /// which font they mean rather than depend on what a host happens to have;
    /// and for a host that keeps its fonts somewhere the search does not look.
    ///
    /// `kNoFamily` when the file is not a font or declares no name. The id is
    /// returned rather than left for the caller to look up, because looking it
    /// up by name is what a caller cannot do when the answer is `0`: `0` used
    /// to read as "no family" and such a family was unselectable.
    int register_font_file(const std::string& path);

    /// The families known, by id. `family_names()[id]` is family `id`; empty
    /// when no face has one, which is a host with no `.ttf` files at all.
    const std::vector<std::string>& family_names() const { return m_family_names; }

    /// Registers a face the page brought with it, under the family name the
    /// page gave it, and returns the id of the family it joined.
    ///
    /// `fetch` is called the first time something wants to draw in this face
    /// and not before, because a page that declares twenty families usually
    /// uses one, and a webfont is a network fetch. It returns the bytes, or
    /// empty when they could not be had — a face that will not load is skipped
    /// in favour of the next one, which is what a browser does and what keeps
    /// a page legible when its font server is down.
    ///
    /// The family is the one the rule names and not the one inside the file:
    /// a page may call a font anything it likes, and several rules may serve
    /// several weights of one family from several files. A webfont also takes
    /// precedence over a family of the same name already on the host, which is
    /// the CSS rule — the page's font is the answer, and the system's is what
    /// it falls back to when the page's does not load.
    ///
    /// `fetch` takes no arguments and returns `std::vector<std::uint8_t>`, so
    /// that this class never has to know what a network is: the caller that
    /// parsed the rule knows the URL, the origin and the CORS mode, and
    /// captures them.
    /// The bytes of a webfont, produced on demand. Empty when they could not
    /// be had, which is the answer that makes the next source in the list be
    /// tried.
    using WebfontFetcher = std::function<std::vector<std::uint8_t>()>;

    /// `sources` is one `@font-face` rule's `src` list, in order: a fetcher per
    /// source, each returning that source's bytes or nothing. They are called
    /// only when the face is first wanted, and only until one parses. If all
    /// fail, that entry stays failed until removed by `clear_webfonts`; a
    /// fresh registration starts independently. Successful faces can still
    /// be fetched again after eviction from the bounded loaded-face cache.
    /// `width_min_class`/`width_max_class` are the face's `font-stretch`
    /// descriptor as `OS/2.usWidthClass` rungs (1..9, 5 normal), a range when
    /// the rule gave one. They are what the *page* says the file is; the file
    /// need not agree, and for a webfont the descriptor wins — a page serving
    /// one three-width family from three files has no other way to say which
    /// is which (Phase 1322).
    int register_webfont(std::string family, std::vector<WebfontFetcher> sources,
                         int weight_min = 400, int weight_max = 400,
                         bool italic = false,
                         std::vector<std::pair<uint32_t, uint32_t>> unicode_ranges = {{0, 0x10ffff}},
                         int width_min_class = 5, int width_max_class = 5);

    /// The path of the face a `font-family` list resolves to, for a caller
    /// that needs the file itself.
    ///
    /// `local()` in a `@font-face` `src` names a font already on the host, so
    /// resolving one means reading a file the registry knows about rather than
    /// fetching a URL. Empty when the list names nothing here -- which is the
    /// signal to move on to the next source.
    std::string face_path(std::string_view css_family_list) const;

    /// What a face of a family is, as the registry described it: the weight
    /// range it answers for, and whether it is slanted.
    ///
    /// This is the question `pick_face` asks internally, asked out loud. Two
    /// callers need it: one deciding whether to synthesise a bold or a slant --
    /// which it cannot decide from the family's name, because a name does not
    /// say what the family offers -- and a test that has to see which face the
    /// registry believes a file is.
    struct FaceFacts {
        int weight_min{400};
        int weight_max{400};
        bool italic{false};
        bool webfont{false};
        /// The `font-stretch` width rungs the face answers for, from its
        /// descriptor (a webfont) or its `OS/2` table (a host face).
        int width_min_class{5};
        int width_max_class{5};
    };

    /// The faces of `css_family_list`, in the order they are considered. Empty
    /// when the list names no family here.
    std::vector<FaceFacts> family_face_facts(std::string_view css_family_list) const;

    /// Forgets every face registered by `register_webfont`, and releases any of
    /// them already loaded.
    ///
    /// A webfont belongs to the document that declared it. The registry is a
    /// process-wide singleton because the rasterizer is, so without this a
    /// second page could ask for a family by name and be given the first
    /// page's font — and worse, a name both pages use would silently resolve
    /// to whichever page was laid out first.
    void clear_webfonts();

    /// One glyph as the font asks to be drawn: not one codepoint, necessarily,
    /// because `f` and `i` are two characters and one `fi` glyph once `GSUB`
    /// has been asked. Public because the canvas paints glyph by glyph -- it
    /// needs each bitmap's ink extents -- and a second painter that walked the
    /// codepoints instead would measure one width and draw another.
    struct ShapedGlyph {
        uint16_t glyph{0};
        const TrueTypeFont* face{nullptr};
        // Keep subset faces alive if the bounded registry cache evicts them.
        std::shared_ptr<const TrueTypeFont> face_owner;
        float advance{0.0f};
        float x_offset{0.0f};
        float y_offset{0.0f};
        uint32_t cluster{0};
        bool shear{false};
        bool is_mark{false};
        /// The pixel size this glyph is rasterized at when it is not the run's
        /// own: Chromium draws a face's missing small capitals by taking the
        /// uppercase glyph at 7/10 of the size, and `advance` above is already
        /// the advance at *this* size. Zero means the run's size, which is
        /// every glyph of a face that has the feature it was asked for.
        int16_t synth_px{0};
    };

    /// Measures exact horizontal advance of UTF-8 text in pixels.
    ///
    /// `css_family` is the element's `font-family` list, resolved here and the
    /// answer cached, so a caller can hand over the string it already has
    /// rather than keep an id of its own.
    ///
    /// `italic` is the element's `font-style: italic` or `oblique`, which is
    /// *not* only a drawing matter: an italic or oblique face has its own
    /// advances, and they are usually narrower than the upright ones. Measuring
    /// upright and drawing slanted would put the last word of every italic line
    /// past the edge of the box layout gave it. When no slanted face can be
    /// had the advance is the upright face's, which is what a synthesised
    /// oblique is — a shear changes where the ink goes, not how far the pen
    /// travels.
    /// Horizontal extent of `utf8_text` at `font_size` px.
    ///
    /// `kerning` is `font-kerning` reduced to the one thing it decides: whether
    /// the face's pair adjustments are applied. `auto` and `normal` both pass
    /// `true`; `none` passes `false` and the width is the plain sum of the
    /// advances, which for `AV` is 6.4 px wider at 100 px in DejaVu Sans.
    /// Painting takes the same flag, or the box is sized for one width and the
    /// glyphs are drawn at another (finding 84, finding 97).
    /// `width_class` asks for `OS/2.usWidthClass` 1..9 (5 is normal); matching
    /// chooses a face and does not scale one geometrically.
    /// CSS Text 3 §3.1's two spacings, applied to a run the shaper produced:
    /// `letter` after every typographic character unit (a mark continues the
    /// character it follows, so it starts no new one) and `word` more after a
    /// space.
    ///
    /// `after_last` is where the two callers differ, and it is not a detail:
    /// CSS adds the last character's spacing to the run's advance, so
    /// `letter-spacing: 10px` on `abc` measures 30px wider than `abc` in
    /// Chromium 158, with the pen past the last glyph and the ink where it
    /// was. Canvas 2D's `letterSpacing` is the spacing *between* characters
    /// and adds none after the last one.
    static void apply_char_spacing(std::vector<ShapedGlyph>& run, std::string_view text,
                                   float letter_px, float word_px, bool after_last);

    static constexpr uint32_t kDfltScriptTag =
        (static_cast<uint32_t>('D') << 24) | (static_cast<uint32_t>('F') << 16) |
        (static_cast<uint32_t>('L') << 8) | static_cast<uint32_t>('T');
    /// The two script plans the danda context contract names (Phase 1650):
    /// `latn`, the default plan a context-free run answers with, and `dev2`,
    /// the Devanagari plan a Devanagari edge gives a danda. The tags the
    /// itemizer's own tables use are the same four-letter OpenType tags.
    static constexpr uint32_t kTagLatn =
        (static_cast<uint32_t>('l') << 24) | (static_cast<uint32_t>('a') << 16) |
        (static_cast<uint32_t>('t') << 8) | static_cast<uint32_t>('n');
    static constexpr uint32_t kTagDev2 =
        (static_cast<uint32_t>('d') << 24) | (static_cast<uint32_t>('e') << 16) |
        (static_cast<uint32_t>('v') << 8) | static_cast<uint32_t>('2');
    static constexpr uint32_t kZzzzScriptTag =
        (static_cast<uint32_t>('Z') << 24) | (static_cast<uint32_t>('z') << 16) |
        (static_cast<uint32_t>('z') << 8) | static_cast<uint32_t>('z');

    static constexpr bool is_strong_script_tag(uint32_t script_tag) {
        return script_tag != 0u && script_tag != 1u &&
               script_tag != kZzzzScriptTag && script_tag != kDfltScriptTag;
    }

    /// OpenType script tag classification for a single Unicode scalar
    /// (`kTagCommon`/`0` for Common, `kTagInherited`/`1` for Inherited).
    static uint32_t classify_codepoint_script(uint32_t codepoint);

    /// First and last strong (non-Common, non-Inherited, non-Zzzz) OpenType
    /// script tags present in `utf8_text`, or `{0, 0}` when none exist.
    static std::pair<uint32_t, uint32_t> strong_script_endpoints(std::string_view utf8_text);

    /// The script plan a danda (U+0964/U+0965) takes when the shaping run that
    /// holds it has no strong script on either side of it: the paragraph
    /// context contract of Phase 1650. Devanagari wins when either neighbouring
    /// strong script is Devanagari (the browser's own itemization keeps the
    /// supported Devanagari ScriptExtensions plan at a Devanagari edge);
    /// otherwise the shared neighbour script answers, and a paragraph with no
    /// strong script at all answers the default plan. `0` for either argument
    /// means "no strong script on that side".
    static uint32_t danda_context_plan(uint32_t prev_strong, uint32_t next_strong);

    /// `letter_spacing` and `word_spacing` are the element's CSS Text 3 §3.1
    /// word separations, in px (`normal` is 0). They are part of the answer,
    /// so they are part of the cache key: two boxes that differ only in
    /// `letter-spacing` measure to different widths.
    float measure_text(std::string_view utf8_text, float font_size, int font_weight = 400,
                       std::string_view css_family = {}, bool italic = false,
                       bool kerning = true, int width_class = 5,
                       bool visual_rtl = true, bool pre_reversed = false,
                       uint8_t ligature_flags = TrueTypeFont::kLigNormal,
                       uint32_t script_context = 0u,
                       uint32_t script_context_danda = 0u,
                       float letter_spacing = 0.0f, float word_spacing = 0.0f,
                       uint8_t caps_flags = TrueTypeFont::kCapsNone,
                       std::string_view language = {});

    /// Scaled em metrics for `font_size` px: the ascent above the baseline and
    /// the descent below it (positive). Uses the bold font when one is loaded
    /// and `font_weight` asks for bold. Falls back to (0.8em, 0.2em) when no
    /// font is available, matching the embedded 8x8 fallback.
    ///
    /// `css_family` says which font's metrics: a line box is the element's own
    /// font's, and DejaVu Serif and DejaVu Sans do not agree on where a
    /// baseline sits. It stays the *element's* family and not the family of
    /// whichever fallback face happened to supply a rare codepoint inside the
    /// line — CSS asks for one line box per line, from one font. `width_class`
    /// selects that family's width-matched face (1..9; 5 is normal).
    std::pair<float, float> em_ascent_descent(float font_size, int font_weight = 400,
                                              std::string_view css_family = {},
                                              bool italic = false, int width_class = 5) const;

    /// `line-height: normal` for this font: the face's ascent, descent and
    /// line gap, each rounded to a whole pixel and then added — which is what
    /// a browser answers, and the rounding of each part is not the rounding
    /// of the sum (Chromium's SimpleFontData rounds all three with lroundf):
    /// 16px of DejaVu Sans (1901, -483, 0 over 2048) is 15 + 4 + 0 = 19 and
    /// 100px is 93 + 24 = 117, where a flat 1.25em would say 20 and 125
    /// (Phase 1198). Falls back to that flat 1.25em when no face is loaded.
    /// The same face `em_ascent_descent` picks: the element's own family, not
    /// whichever fallback supplied a rare codepoint in the line.
    float normal_line_height(float font_size, int font_weight = 400,
                             std::string_view css_family = {},
                             bool italic = false, int width_class = 5) const;

    /// CSS 2.1 section 10.8.1: where the face's baseline sits below an inline
    /// box's top -- `ascent + (line-height - (ascent + descent)) / 2`, with
    /// negative leading when the content area is taller than the line box.
    /// Layout's strut and the painter's fragment baseline both ask this, so
    /// the two cannot drift apart.
    float css_baseline_offset(float font_size, int font_weight,
                              std::string_view css_family, bool italic,
                              int width_class, float line_height) const;

    /// Where a face wants a `text-decoration` line drawn, as a signed offset
    /// from the baseline in px at `font_size`: negative above it, positive
    /// below. `'x'` is the x-height (the top of the lowercase glyphs, which is
    /// where `line-through` runs) and `'H'` is the cap height (the top of a
    /// capital, where `overline` runs). Both come from the *ink* of the glyphs
    /// this renderer will actually draw, so the lines land on the pixels the
    /// text occupies rather than on a fraction of the line box, and a face
    /// with taller capitals gets its overline higher.
    ///
    /// Falls back to `0.5 * ascent` and `ascent` when there is no outline to
    /// measure: the shapes CSS's own initial `underline-position` uses.
    std::pair<float, float> decoration_lines(float font_size, int font_weight = 400,
                                             std::string_view css_family = {},
                                             bool italic = false, int width_class = 5);

    /// Horizontal advance of one codepoint at `font_size` px (exact size, not
    /// rounded to a whole pixel size). Sums to `measure_text` for a string of
    /// one codepoint; for longer ones `measure_text` adds the kerning between
    /// neighbours, which this cannot know about.
    float glyph_advance_px(uint32_t codepoint, float font_size, int font_weight = 400,
                           std::string_view css_family = {}, bool italic = false,
                           int width_class = 5) const;

    /// `glyph_ink_top` for a CSS family list, at `font_size` px: the top of
    /// the codepoint's unhinted outline above the baseline, quantised to
    /// 1/64px (see `TrueTypeFont::glyph_ink_top`). The measure CSS relative
    /// units resolve `ex`/`cap` by where a browser does not hint: a slanted
    /// font, and a family list nothing on this host answers to, whose metrics
    /// come from the default face measured without hinting (Phase 1607).
    float glyph_ink_top_px(uint32_t codepoint, float font_size, int font_weight = 400,
                           std::string_view css_family = {}, bool italic = false,
                           int width_class = 5) const;

    /// Whether any entry of this CSS family list names a family this host
    /// has a face for — a named family on the host, or any generic family
    /// (a platform always has an answer for those, even when the answer is
    /// the default face). An empty list, and a list of names nothing here
    /// fits, answer false: `family_id_for` still hands back the default
    /// family's id for those, but a browser measures such a font's metrics
    /// from that default face without hinting, where a resolved family's
    /// are hinted — the distinction the `ex`/`cap` units turn on (Phase
    /// 1607).
    bool font_family_resolves(std::string_view css_family_list) const;

    /// The `kern` adjustment between two codepoints, in px at `font_size`.
    /// Negative when the pair is drawn closer — `AV` and `To` are the ones
    /// everybody checks.
    ///
    /// Zero when the face has no `kern` table, when the table does not name the
    /// pair, and when the two codepoints are not drawn by the same face: a
    /// glyph from a fallback and a glyph from the family are not a pair the
    /// font ever had an opinion about.
    float kerning_px(uint32_t left, uint32_t right, float font_size, int font_weight = 400,
                     std::string_view css_family = {}, bool italic = false,
                     int width_class = 5) const;

    /// True when the face that would draw this text has a `kern` table this can
    /// read, so that a caller laying out thousands of pairs knows whether there
    /// is anything to ask about.
    bool font_kerning(std::string_view css_family = {}, int font_weight = 400,
                      bool italic = false, int width_class = 5) const;

    /// Turns text into the glyphs the font wants drawn: itemizes face runs and
    /// OpenType scripts (`latn`, `arab`, `hebr`, `thai`, `lao`, `nko `, ...),
    /// applies Arabic joining + `GSUB` (`Type 1..7`) + `GPOS` (`Type 1..9`,
    /// incl. `CursiveAttachment` `Type 3`, `ContextPos`, `MarkToBase`,
    /// `MarkToLig`, `MarkToMark`), or legacy `kern` fallback. When `visual_rtl`
    /// is true (the default for painting/measurement), RTL script runs are
    /// visually ordered left-to-right per cluster. `width_class` selects the
    /// face's width class (1..9; 5 is normal) before shaping.
    std::vector<ShapedGlyph> shape_text(std::string_view utf8_text, float font_size, int font_weight,
                                        int family_id, bool italic, bool kerning = true,
                                        bool visual_rtl = true,
                                        bool pre_reversed = false, int width_class = 5,
                                        uint8_t ligature_flags = TrueTypeFont::kLigNormal,
                                        uint32_t script_context = 0u,
                                        uint32_t script_context_danda = 0u,
                                        float oblique_skew = kSyntheticObliqueSkew,
                                        uint8_t caps_flags = TrueTypeFont::kCapsNone,
                                        std::string_view language = {}) const;

    /// `shape_text` for a caller that has a `font-family` list rather than an
    /// id -- the canvas does, because it parses its own `ctx.font`.
    std::vector<ShapedGlyph> shape_text(std::string_view utf8_text, float font_size, int font_weight,
                                        std::string_view css_family, bool italic,
                                        bool kerning = true, bool visual_rtl = true,
                                        bool pre_reversed = false, int width_class = 5,
                                        uint8_t ligature_flags = TrueTypeFont::kLigNormal,
                                        uint32_t script_context = 0u,
                                        uint32_t script_context_danda = 0u,
                                        float oblique_skew = kSyntheticObliqueSkew,
                                        uint8_t caps_flags = TrueTypeFont::kCapsNone,
                                        std::string_view language = {}) const;

    /// The `kern` adjustment between two shaped glyphs, in px. Zero across a
    /// face boundary: a pair split between two fonts is not a pair.
    float kerning_px_shaped(const ShapedGlyph& left, const ShapedGlyph& right, float font_size) const;

    /// The bitmap for one shaped glyph. The cache key carries the glyph id and
    /// the face it came from rather than a codepoint, because a ligature has
    /// no codepoint and the face that has it need not be the family's own.
    const GlyphBitmap& get_glyph_shaped(const ShapedGlyph& glyph, int64_t pixel_size26, int phase_x26,
                                        int font_weight, float oblique_skew = kSyntheticObliqueSkew);
    /// Integer-size form (Phase 1774): the size in whole pixels, phase 0.
    const GlyphBitmap& get_glyph_shaped(const ShapedGlyph& glyph, int pixel_size, int font_weight,
                                        float oblique_skew = kSyntheticObliqueSkew);

    /// Skia's size conversion (Phase 1774): `(int)(float32(size) * 64)`,
    /// clamped to the rasterizer's 6..160px range, in 26.6 units.
    static int64_t size26_from_px(float font_size);
    /// Split a pen position into its integer cell and its subpixel phase in
    /// 26.6 units, quantized to quarter pixels the way Skia keys subpixel x
    /// (round half up; a phase of 64 wraps to the next cell at phase 0).
    static void pen_cell_phase26(float pos, int64_t& cell, int& phase26);


    /// Draws anti-aliased UTF-8 text whose line-box top is `(top_x, top_y)`.
    /// Calls `emit_pixel(px, py, coverage)` for every covered pixel (`coverage` in 1..255).
    ///
    /// The pen advances by the advance of the face the glyph came from, not by
    /// the primary face's: those are the numbers layout measured with, and a
    /// run of monospace text drawn at proportional advances overlaps itself.
    /// `width_class` is the requested `OS/2.usWidthClass` (1..9; 5 is normal).
    void draw_text(
        float top_x,
        float top_y,
        std::string_view utf8_text,
        float font_size,
        int font_weight,
        const std::function<void(int px, int py, uint8_t coverage)>& emit_pixel,
        std::string_view css_family = {},
        bool italic = false,
        bool kerning = true,
        bool visual_rtl = true,
        bool pre_reversed = false,
        int width_class = 5,
        uint8_t ligature_flags = TrueTypeFont::kLigNormal,
        float baseline_offset = -1.0f,
        uint32_t script_context = 0u,
        uint32_t script_context_danda = 0u,
        float oblique_skew = kSyntheticObliqueSkew,
        float letter_spacing = 0.0f,
        float word_spacing = 0.0f,
        uint8_t caps_flags = TrueTypeFont::kCapsNone,
        std::string_view language = {}
    );

    /// The rasterized glyph, cached by (family, size, weight, width class,
    /// slant, codepoint). Takes a resolved `family_id` and not a list because
    /// it runs once for each glyph in every line.
    ///
    /// `italic` reaches the cache key because a synthesised oblique is a
    /// *different bitmap* of the same glyph: keyed without it, whichever of the
    /// two was rasterized first would answer for both, and half the page would
    /// come out slanted. The weight is in the key for the same reason and one
    /// more: a family with a 300 face and a 500 face draws the glyph
    /// differently at each, so a key that said only "bold" would answer one
    /// with the other.
    const GlyphBitmap& get_glyph(uint32_t codepoint, int pixel_size, int font_weight,
                                 int family_id = kDefaultFamily, bool italic = false,
                                 int width_class = 5);

private:
    FontRenderer();

    TrueTypeFont m_regular;
    TrueTypeFont m_bold;
    std::string m_regular_path;  ///< where `m_regular` came from; not a fallback for itself
    std::string m_bold_path;
    std::vector<std::string> m_fallback_paths;
    // Stable addresses during lazy growth; emitted glyphs retain owners across
    // set_fallbacks as they do for registered webfont/composite faces.
    mutable std::vector<std::shared_ptr<TrueTypeFont>> m_fallbacks;
    mutable std::size_t m_next_fallback{0};
    /// Mutable because const matching/loading can invalidate glyph caches.
    struct GlyphCacheKey {
        const TrueTypeFont* face;
        uint32_t glyph;
        int family, pixels, weight, width_class;
        /// Subpixel pen phase in 26.6 units (0, 16, 32 or 48): the same glyph
        /// at a quarter-pixel offset is a different bitmap (Phase 1774).
        int phase{0};
        /// The skew in thousandths of a px of run per px of height, 0 upright:
        /// a 14deg oblique (250) and a 10deg one (176) are different bitmaps
        /// of the same glyph, so a key that said only "slanted" would answer
        /// one for the other (Phase 1329).
        int skew_milli, shaped;
        bool operator==(const GlyphCacheKey&) const = default;
    };
    struct GlyphCacheHash {
        std::size_t operator()(const GlyphCacheKey& key) const {
            std::size_t h = std::hash<const TrueTypeFont*>{}(key.face);
            const auto mix = [&h](std::size_t v) { h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2); };
            mix(key.glyph); mix(static_cast<uint32_t>(key.family));
            mix(key.pixels); mix(key.weight); mix(key.width_class); mix(key.skew_milli); mix(key.shaped); mix(key.phase);
            return h;
        }
    };
    mutable std::unordered_map<GlyphCacheKey, GlyphBitmap, GlyphCacheHash> m_cache;
    static constexpr std::size_t kMaxCachedGlyphs = 4096;

    // Shaped advances of short repeated runs. The key includes every shaping
    // option; registry/fallback changes invalidate the cache. Long text is not
    // retained, and the bound prevents a page with unique words growing it
    // without limit.
    struct MeasureKey {
        std::string text;
        float size;
        int family, weight, width_class;
        uint32_t script;
        /// The danda context plan of the run (Phase 1650): two words of the
        /// same text and context can measure differently when their paragraph
        /// neighbours give their danda a different plan, so it is part of the
        /// key like every other shaping option.
        uint32_t danda_script;
        uint8_t ligatures;
        uint8_t caps;
        bool italic, kerning, visual_rtl, pre_reversed;
        float letter_spacing, word_spacing;
        /// The run's BCP-47 language (Phase 1350): two runs that differ only
        /// in language can measure differently, the `locl` forms being of
        /// different widths in some faces.
        std::string language;
        bool operator==(const MeasureKey&) const = default;
    };
    struct MeasureHash {
        std::size_t operator()(const MeasureKey& key) const {
            std::size_t h = std::hash<std::string>{}(key.text);
            const auto mix = [&h](std::size_t v) { h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2); };
            mix(std::hash<float>{}(key.size)); mix(static_cast<uint32_t>(key.family));
            mix(key.weight); mix(key.width_class); mix(key.script); mix(key.danda_script);
            mix(key.ligatures);
            mix(key.caps);
            mix(key.italic); mix(key.kerning); mix(key.visual_rtl); mix(key.pre_reversed);
            mix(std::hash<float>{}(key.letter_spacing)); mix(std::hash<float>{}(key.word_spacing));
            if (!key.language.empty()) mix(std::hash<std::string>{}(key.language));
            return h;
        }
    };
    std::unordered_map<MeasureKey, float, MeasureHash> m_measure_cache;
    static constexpr std::size_t kMaxCachedMeasures = 8192;

    // --- the family registry ------------------------------------------------
    //
    // What `font-family` is matched against. A face is described before it is
    // loaded, from its `name` table alone: the point of the registry is to
    // decide which file to load, so it cannot load them all first.

    /// One font file, as described by its own `name` table.
    struct FaceEntry {
        std::string path;
        std::string family;      ///< as the font states it
        std::string key;         ///< lower-cased, spaces collapsed: what is matched
        std::string subfamily;   ///< "Book", "Bold", "Bold Italic"...
        /// Weight range this face answers for. A face on disk declares `400`
        /// or `700`; a webfont declares whatever its rule says, which may be a
        /// range -- `font-weight: 100 400` -- and a face is eligible only when
        /// the weight asked for falls inside it.
        int weight_min{400};
        int weight_max{400};
        /// The `OS/2.usWidthClass` rungs this face answers for, both ends
        /// inclusive. A static face reads the same rung twice from
        /// `OS/2.usWidthClass`; a webfont reads them from its rule's
        /// `font-stretch` descriptor, which since Phase 1322 is modeled --
        /// `font-stretch: 50% 200%` is a face a variable font would answer
        /// every width with, and the engine gives it the default instance.
        int width_min_class{5};
        int width_max_class{5};
        bool italic{false};
        /// True for a face a page brought with it. A webfont outranks a family
        /// of the same name that was already on the host: the page's font is
        /// the answer, and the system's is the fallback.
        bool webfont{false};
        /// All sources were tried and none parsed. Kept with the registration,
        /// not the evictable loaded-face cache: a glyph miss must not restart
        /// failed downloads. A new entry (even of the same family) is fresh.
        mutable bool load_failed{false};
        /// Where the bytes come from, for a webfont, in the order the rule
        /// gave them. Each is called in turn the first time the face is
        /// wanted, until one returns bytes that parse: `src` is a fallback
        /// list, and `url(a.woff), url(a.ttf)` means "the second, if the
        /// first is no use". Empty bytes from one is not failure of the face,
        /// it is an instruction to try the next.
        std::vector<WebfontFetcher> sources;
        std::vector<std::pair<uint32_t, uint32_t>> unicode_ranges{{0, 0x10ffff}};
    };

    /// One family: a name and the faces that carry it, at several weights.
    struct Family {
        std::string name;
        std::string key;
        std::vector<std::size_t> faces;   ///< indices into `m_face_entries`
    };

    /// How many faces of named families are held loaded at once. A page uses
    /// two or three; the cap is what stops a hostile page that cycles through
    /// every family on the host from holding all of them parsed at once.
    static constexpr std::size_t kMaxLoadedFamilyFaces = 8;

    static FaceEntry describe(const std::string& path);   ///< empty when the file says no name

    /// Which of a family's faces best answers width (`OS/2.usWidthClass`),
    /// `weight`, `bold` and `italic`. Width follows CSS's directional search:
    /// at or below normal, narrower classes are tried before wider ones; above
    /// normal, wider classes are tried before narrower ones.
    ///
    /// A family with no face at the requested slant still answers: upright
    /// faces can be synthetically slanted, and a family with only slanted faces
    /// is a better match than dropping to another family.
    std::size_t pick_face(const Family&, int weight, bool bold, bool italic,
                          int width_class) const;

    /// The loaded face of `family_id` at `weight`, parsing it if this is the
    /// first time it has been asked for. Null when the family has no face that
    /// could be loaded.
    ///
    /// `synthetic_oblique`, when given, is set to true when the slant was
    /// asked for and the face that answered is upright: the caller is to shear
    /// it. Reported rather than assumed, because "the family had no italic" and
    /// "the family's italic is the one we got" both answer with a face.
    // canonical_match reports that only the range-eligible canonical single
    // character matched; its glyph must be used instead of literal input.
    const TrueTypeFont* family_face(int family_id, int weight, bool bold, bool italic = false,
                                    int width_class = 5, bool* synthetic_oblique = nullptr,
                                    uint32_t codepoint = 0x20, bool require_glyph = false,
                                    uint32_t variation_selector = 0, std::span<const uint32_t> combining_marks = {},
                                    uint32_t canonical_composite = 0,
                                    bool* canonical_match = nullptr) const;
    const TrueTypeFont* load_family_entry(int family_id, std::size_t index) const;
    /// The face a line box's own metrics come from: the family's face at the
    /// weight (and width, and slant), else the loaded bold or regular face.
    /// Null when nothing at all is loaded. Shared by `em_ascent_descent` and
    /// `normal_line_height` so the two cannot pick differently (Phase 1198).
    const TrueTypeFont* line_face(int font_weight, std::string_view css_family,
                                  bool italic, int width_class) const;
    // With a selector or combining marks, null means no installed face
    // supports the matching unit. Nominal calls preserve primary .notdef on a miss.
    const TrueTypeFont* installed_face(uint32_t codepoint, bool bold,
                                       uint32_t variation_selector = 0,
                                       std::span<const uint32_t> combining_marks = {},
                                       uint32_t canonical_composite = 0,
                                       bool* canonical_match = nullptr) const;

    /// `glyph_advance_px` for a family already resolved, so that `measure_text`
    /// resolves once for the whole string and not once per codepoint. Takes the
    /// weight and not a bool for the reason `face_for` does.
    float advance_in_family(uint32_t codepoint, float font_size, int font_weight,
                            int family_id, bool italic, int width_class) const;

    /// `kerning_px` for a family already resolved, next to `advance_in_family`
    /// and for the same reason: `measure_text` resolves once for a whole string
    /// and must not do it again for every pair in it.
    float kerning_in_family(uint32_t left, uint32_t right, float font_size, int font_weight,
                            int family_id, bool italic, int width_class) const;

    std::vector<FaceEntry> m_face_entries;
    std::vector<Family> m_families;
    std::vector<std::string> m_family_names;                    ///< by id, for `family_names()`
    std::unordered_map<std::string, int> m_family_by_key;       ///< "dejavu sans mono" -> id

    /// The family the primary regular face belongs to, which is what
    /// `kDefaultFamily` actually names. `kNoFamily` when the primary did not
    /// load or declares no family.
    ///
    /// Needed because "the default" is not a claim about a font, it is a claim
    /// about whichever file the host had: on a host whose only face is
    /// monospace, the default *is* monospace, and a caller that assumes the
    /// default is proportional is asserting a fact about the machine.
    int m_default_family{kNoFamily};

    int m_generic_serif{kNoFamily};
    int m_generic_sans{kNoFamily};
    int m_generic_mono{kNoFamily};
    // Private negative ids below the public sentinels retain ordered lists.
    // Public family_id_for still returns the first stable family id.
    int text_family_id_for(std::string_view css_family_list) const;
    mutable std::unordered_map<int, std::vector<int>> m_family_chains;
    mutable std::unordered_map<std::string, int> m_resolved;    ///< a whole list -> id
    mutable std::vector<std::shared_ptr<TrueTypeFont>> m_family_faces;           ///< grown lazily
    mutable std::unordered_map<uint64_t, std::size_t> m_family_face_index;
};

} // namespace litebird
