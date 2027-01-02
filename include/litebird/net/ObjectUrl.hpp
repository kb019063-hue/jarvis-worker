#pragma once

// The object-URL store: what `URL.createObjectURL(blob)` creates and
// `URL.revokeObjectURL(url)` takes back (File API §"The object URL store",
// https://w3c.github.io/FileAPI/#object-url-store).
//
// An object URL is the text `blob:` + the origin that made it + `/` + a UUID
// the store hands out; nothing of the blob is in the URL. The bytes live in
// the store's entry until the URL is revoked, and `blob:` resolution —
// `ResourceLoader::load_for_page`'s blob branch — is the only reader. So the
// store is found by the loader by its process-wide instance: a `blob:` URL a
// page puts in an <img>, a fetch, or `new Worker(...)` is resolved against
// the same table that created it, as the File API says an object URL lives
// for the lifetime of the document that made it. The table is guarded by a
// mutex because a worker thread loads `blob:` URLs while the page thread may
// be revoking one.
//
// Measured against Chromium 158 (docs/phases/1797-*.md): an object URL for a
// Blob is `blob:<origin>/<uuid>` where <origin> is the document's origin
// serialised (`https://a.test`) or the four letters `null` for an opaque
// origin; the UUID is lower case, hyphenated, version 4. Two calls on one
// Blob answer two different URLs. A URL a page never made — or one already
// revoked — is a fetch failure, and fetching a revoked URL throws a TypeError
// ("Failed to fetch") exactly as a network error does. `revokeObjectURL`
// given a string that names no entry does nothing and does not throw.

#include <memory>
#include <string>
#include <string_view>

namespace litebird {

/// One entry of the object-URL store: the bytes and media type of the blob
/// the URL was made from. The type is the blob's own `type` (already
/// normalised: lower case, printable ASCII, or empty).
struct ObjectUrlEntry {
    std::string bytes;
    std::string type;
};

class ObjectUrlStore {
public:
    ObjectUrlStore();
    ~ObjectUrlStore();
    ObjectUrlStore(const ObjectUrlStore&) = delete;
    ObjectUrlStore& operator=(const ObjectUrlStore&) = delete;

    /// The image of the store (the one the loader and the URL binding share).
    static ObjectUrlStore& instance();

    /// `URL.createObjectURL(blob)`: registers `bytes` and `type` and answers
    /// the URL text. `origin` is the serialised origin of the document the
    /// call was made from (`https://a.test`), the string `null` for an opaque
    /// origin. A fresh UUID makes every call a new URL.
    std::string create(const std::string& bytes, const std::string& type,
                       const std::string& origin);

    /// `URL.revokeObjectURL(url)`: forgets the entry `url` names, if any.
    /// Answers whether anything was revoked (the File API does not tell a
    /// script this; the answer is for the tests).
    bool revoke(std::string_view url);

    /// The entry a `blob:` URL names, or false. `url` is the full URL text as
    /// parsed; the store matches the UUID path segment exactly.
    bool lookup(std::string_view url, ObjectUrlEntry& out) const;

    /// For a test that wants a clean table between cases; not a script API.
    void clear();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace litebird
