#include "litebird/dom/ImportMap.hpp"

#include "litebird/js/Heap.hpp"
#include "litebird/js/Json.hpp"
#include "litebird/js/JsValue.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <exception>

namespace litebird::dom {

namespace {

// An address is a URL: absolute on its own, else resolved against the
// map's base. Anything else is an entry the browser drops.
bool resolve_address(const std::string& address, const std::string& base_url,
                     std::string& out) {
    Url parsed;
    if (Url::parse(address, nullptr, parsed)) {
        out = parsed.href();
        return true;
    }
    Url base;
    if (base_url.empty() || !Url::parse(base_url, nullptr, base)) return false;
    if (!Url::parse(address, &base, parsed)) return false;
    out = parsed.href();
    return true;
}

// An object's property table: JSON-parsed objects keep theirs in the
// heap cell (`object_val`), script-made ones possibly loose on the
// value — both shapes read the same entries.
const PropertyMap* object_properties(const JsValue& value) {
    const JsObject* cell = value.property_cell();
    return cell ? &cell->properties : value.loose_properties();
}

// One `imports`-shaped object's entries into `entries`: a value that is
// not a string, a prefix key whose address does not end in `/`, and an
// address that is no URL are each one entry skipped, not the map.
void fill_entries(const PropertyMap* props, const std::string& base_url,
                  ImportMap::Entries& entries) {
    if (!props) return;
    for (const auto& [key, value] : *props) {
        if (value.type != JsType::String) continue;
        std::string address = value.to_string();
        const bool prefix_key = !key.empty() && key.back() == '/';
        if (prefix_key && (address.empty() || address.back() != '/')) continue;
        std::string resolved;
        if (!resolve_address(address, base_url, resolved)) continue;
        entries[key] = std::move(resolved);
    }
}

}  // namespace

bool parse_import_map(std::string_view json_text, std::string_view base_url,
                      ImportMap& out) {
    JsValue parsed;
    try {
        parsed = Json::parse(json_text);
    } catch (const std::exception&) {
        return false;  // broken JSON is not a map
    }
    if (!parsed.is_object() || parsed.is_array()) return false;

    const std::string base(base_url);
    ImportMap result;

    if (const PropertyMap* props = object_properties(parsed)) {
        if (auto it = props->find("imports"); it != props->end()) {
            const JsValue& imports = it->second;
            if (!imports.is_object() || imports.is_array()) return false;
            fill_entries(object_properties(imports), base, result.imports);
        }
        if (auto it = props->find("scopes"); it != props->end()) {
            const JsValue& scopes = it->second;
            if (!scopes.is_object() || scopes.is_array()) return false;
            const PropertyMap* scope_props = object_properties(scopes);
            if (scope_props) {
                for (const auto& [scope_key, value] : *scope_props) {
                    if (!value.is_object() || value.is_array()) continue;
                    std::string scope_url;
                    if (!resolve_address(scope_key, base, scope_url)) continue;
                    ImportMap::Entries entries;
                    fill_entries(object_properties(value), base, entries);
                    result.scopes.emplace_back(std::move(scope_url), std::move(entries));
                }
            }
        }
    }

    // The longest scope is asked first; scopes of one length keep their
    // order, which nothing reads.
    std::sort(result.scopes.begin(), result.scopes.end(),
              [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    out = std::move(result);
    return true;
}

bool import_map_resolve(const ImportMap& map, std::string_view specifier,
                        std::string_view referrer_url, std::string& resolved_out) {
    auto try_entries = [&](const ImportMap::Entries& entries) {
        auto exact = entries.find(std::string(specifier));
        if (exact != entries.end()) {
            resolved_out = exact->second;
            return true;
        }
        const std::string* best_key = nullptr;
        const std::string* best_address = nullptr;
        for (const auto& [key, address] : entries) {
            if (key.empty() || key.back() != '/') continue;
            if (specifier.size() < key.size() || specifier.compare(0, key.size(), key) != 0) {
                continue;
            }
            if (!best_key || key.size() > best_key->size()) {
                best_key = &key;
                best_address = &address;
            }
        }
        if (!best_key) return false;
        resolved_out = *best_address + std::string(specifier.substr(best_key->size()));
        return true;
    };

    for (const auto& [scope, entries] : map.scopes) {
        if (referrer_url.size() >= scope.size() &&
            referrer_url.compare(0, scope.size(), scope) == 0) {
            if (try_entries(entries)) return true;
        }
    }
    return try_entries(map.imports);
}

}  // namespace litebird::dom
