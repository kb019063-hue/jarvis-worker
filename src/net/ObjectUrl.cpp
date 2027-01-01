#include "litebird/net/ObjectUrl.hpp"

#include <array>
#include <cstdio>
#include <cstdint>
#include <fcntl.h>
#include <mutex>
#include <unordered_map>
#include <unistd.h>

namespace litebird {

namespace {

// A random version-4 UUID, lower case, hyphenated — the form Chromium 158
// gives object URLs (`blob:https://a.test/3f9b1a85-ca1b-4cd4-ba0e-3628cfd8d438`).
// `/dev/urandom` is what `crypto.randomUUID` in DomCryptoBindings.cpp reads,
// and the same two masks make it a version 4, variant 1 UUID.
std::array<uint8_t, 16> random_uuid_bytes() {
    std::array<uint8_t, 16> b{};
    int fd = ::open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        std::size_t off = 0;
        while (off < b.size()) {
            const ssize_t n = ::read(fd, b.data() + off, b.size() - off);
            if (n <= 0) break;
            off += static_cast<std::size_t>(n);
        }
        ::close(fd);
    }
    if (b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0 && b[4] == 0 && b[5] == 0 && b[6] == 0 &&
        b[7] == 0 && b[8] == 0 && b[9] == 0 && b[10] == 0 && b[11] == 0 && b[12] == 0 &&
        b[13] == 0 && b[14] == 0 && b[15] == 0) {
        // /dev/urandom was not readable: fall back to a clock-seeded sequence
        // so a URL is still unique within the process, never all-zero.
        static std::mutex fallback_mutex;
        static uint64_t counter = 0;
        std::lock_guard<std::mutex> lock(fallback_mutex);
        const uint64_t x = ++counter * 0x9e3779b97f4a7c15ull + 0x123456789abcdefull;
        for (int i = 0; i < 16; ++i) b[static_cast<std::size_t>(i)] = static_cast<uint8_t>(x >> ((i % 8) * 8));
    }
    b[6] = static_cast<uint8_t>((b[6] & 0x0fu) | 0x40u);
    b[8] = static_cast<uint8_t>((b[8] & 0x3fu) | 0x80u);
    return b;
}

std::string uuid_text(const std::array<uint8_t, 16>& b) {
    char buf[37];
    std::snprintf(buf, sizeof(buf),
                  "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11],
                  b[12], b[13], b[14], b[15]);
    return std::string(buf);
}

// The UUID part of an object URL `blob:<origin>/<uuid>`: what follows the
// first `/` after the scheme's opaque path begins. Chromium makes the URL
// `blob:` + serialised origin + `/` + UUID; the store keys on that UUID, so
// a lookup reads the text the same way for every origin shape (`blob:null/u`,
// `blob:https://a.test/u`, `blob:file:///u`).
std::string uuid_of(std::string_view url) {
    if (url.rfind("blob:", 0) != 0) return {};
    const std::size_t slash = url.rfind('/');
    if (slash == std::string_view::npos) return {};
    return std::string(url.substr(slash + 1));
}

}  // namespace

struct ObjectUrlStore::Impl {
    mutable std::mutex mutex;
    std::unordered_map<std::string, ObjectUrlEntry> entries;
};

ObjectUrlStore::ObjectUrlStore() : impl_(std::make_unique<Impl>()) {}
ObjectUrlStore::~ObjectUrlStore() = default;

ObjectUrlStore& ObjectUrlStore::instance() {
    // A function-local static: the store is made on first use and lives until
    // the process ends, which is what an object URL that a page has not
    // revoked is owed, and it is one table for the loader and the binding.
    static ObjectUrlStore store;
    return store;
}

std::string ObjectUrlStore::create(const std::string& bytes, const std::string& type,
                                   const std::string& origin) {
    const std::string uuid = uuid_text(random_uuid_bytes());
    const std::string url = "blob:" + origin + "/" + uuid;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->entries[uuid] = ObjectUrlEntry{bytes, type};
    return url;
}

bool ObjectUrlStore::revoke(std::string_view url) {
    const std::string uuid = uuid_of(url);
    if (uuid.empty()) return false;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->entries.erase(uuid) != 0;
}

bool ObjectUrlStore::lookup(std::string_view url, ObjectUrlEntry& out) const {
    const std::string uuid = uuid_of(url);
    if (uuid.empty()) return false;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    const auto it = impl_->entries.find(uuid);
    if (it == impl_->entries.end()) return false;
    out = it->second;
    return true;
}

void ObjectUrlStore::clear() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->entries.clear();
}

}  // namespace litebird
