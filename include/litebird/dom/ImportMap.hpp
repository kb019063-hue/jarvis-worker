#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace litebird::dom {

/// HTML §6.5's import map: the parsed `<script type="importmap">` JSON,
/// every address already resolved against the document's base URL. Keys
/// of `imports` are the raw specifier strings a page writes; a key ending
/// in `/` is a prefix key whose address takes the rest of the specifier.
/// A scope is its own table of the same shape under a resolved URL
/// prefix; scopes are held longest first.
///
/// What Chromium 158 answers for each shape is recorded in
/// `tools/importmap/probe.py`: a map that does not parse to an object,
/// or whose `imports`/`scopes` value is not an object, is not a map at
/// all; a single bad entry (a non-string address, a prefix key whose
/// address does not end in `/`, an address that is no URL) is skipped
/// and the rest of the map stands; the first map that parses is the
/// document's, whatever comes after it.
struct ImportMap {
    using Entries = std::map<std::string, std::string>;
    Entries imports;
    std::vector<std::pair<std::string, Entries>> scopes;

    bool empty() const { return imports.empty() && scopes.empty(); }
};

/// Parses `json_text` as an import map against `base_url`. Returns
/// false when the text is not a map JSON at all — broken JSON, a
/// top-level array, string or number, `imports` or `scopes` that is not
/// an object — and leaves `out` alone. A map with entries that were
/// individually refused still returns true with the entries that stood.
bool parse_import_map(std::string_view json_text, std::string_view base_url,
                      ImportMap& out);

/// Resolves `specifier` through `map` for the module at `referrer_url`:
/// the longest scope prefix that contains the referrer first — falling
/// through to shorter scopes, then to the imports table, when the scope
/// it matched has no key for the specifier — an exact key, else the
/// longest prefix key, whose address takes the rest of the specifier.
/// True with `resolved_out` set on a hit; false means fall through to
/// plain URL resolution.
bool import_map_resolve(const ImportMap& map, std::string_view specifier,
                        std::string_view referrer_url, std::string& resolved_out);

}  // namespace litebird::dom
