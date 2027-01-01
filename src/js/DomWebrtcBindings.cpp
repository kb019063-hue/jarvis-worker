// WebRTC signalling, descriptions, ICE candidates/events, mDNS UDP host
// gathering, RFC 8489 STUN connectivity checks, and error interfaces
// (docs/tasks/1368-webrtc-does-not-exist.md): `RTCPeerConnection`,
// `RTCSessionDescription`, `RTCIceCandidate`, `RTCDataChannel`, `RTCError`,
// `RTCErrorEvent`, `RTCPeerConnectionIceEvent`, and
// `RTCPeerConnectionIceErrorEvent` aligned against RFC 8445 (ICE), RFC 8489
// (STUN), RFC 8829 (JSEP), RFC 8839 (SDP ICE), RFC 8866 (SDP), WebRTC 1.0,
// and Chromium 158.
//
// What remains honest about later transport steps:
//
// - **ICE host + STUN over UDP.** Local host candidates bind a non-blocking
//   loopback UDP socket and advertise an ephemeral `<uuidv4>.local` mDNS name
//   so private IP addresses are never exposed to page script; connectivity
//   checks exchange and verify RFC 8489 STUN Binding Request / Success
//   Response packets (`MESSAGE-INTEGRITY` HMAC-SHA1 + `FINGERPRINT` CRC-32)
//   over UDP, driving `iceGatheringState` (`new` -> `gathering` -> `complete`)
//   and `iceConnectionState` (`new` -> `checking` -> `connected`). External
//   STUN/TURN server (`srflx`/`relay`) gathering is not yet configured.
// - **No DTLS yet.** `a=fingerprint:sha-256` writes 32 random bytes per
//   connection; step 3 brings certificate generation, the OpenSSL DTLS
//   handshake over the connected ICE UDP socket, and `connectionState`
//   advancing from `"connecting"` to `"connected"`.
// - **No SCTP yet.** `a=sctp-port:5000` is written and `createDataChannel`
//   returns an `EventTarget`-backed `RTCDataChannel` in `"connecting"` state;
//   step 4 brings SCTP over DTLS.
// - **No media.** Remote `m=audio` / `m=video` sections are answered as
//   refused (`port 0`, `a=inactive`).

#include "litebird/js/DomWebrtcBindings.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace litebird {

namespace {

// ---------------------------------------------------------------------------
// Small helpers & crypto primitives (FIPS 180-4 SHA-1, RFC 2104 HMAC-SHA1,
// IEEE 802.3 CRC-32 for RFC 8489 STUN MESSAGE-INTEGRITY and FINGERPRINT)
// ---------------------------------------------------------------------------

std::string webrtc_to_str(const JsValue& value) {
    if (value.is_nullish()) return std::string();
    return dom::to_str(value);
}

bool webrtc_is_object_arg(const JsValue& value) {
    return value.is_object_like();
}

JsValue dict_member(const JsValue& dict, const char* name) {
    if (!dict.is_object_like()) return JsValue::make_undefined();
    return dict.get_property(name);
}

bool dict_has(const JsValue& dict, const char* name) {
    if (!dict.is_object_like()) return false;
    JsValue v = dict.get_property(name);
    return !v.is_undefined();
}

uint16_t webrtc_to_uint16(const JsValue& value) {
    return static_cast<uint16_t>(dom::to_ulong(value) & 0xFFFFu);
}

std::string ascii_lower_str(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

std::string random_alnum(size_t length) {
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<size_t> pick(0, sizeof(alphabet) - 2);
    std::string out;
    out.reserve(length);
    for (size_t i = 0; i < length; ++i) out.push_back(alphabet[pick(rng)]);
    return out;
}

std::string random_decimal(size_t digits) {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<uint64_t> pick(0, 9);
    std::string out;
    out.reserve(digits);
    for (size_t i = 0; i < digits; ++i) out.push_back(static_cast<char>('0' + pick(rng)));
    if (!out.empty() && out[0] == '0') out[0] = '1';
    return out;
}

uint64_t random_u64() {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    return rng();
}

std::array<uint8_t, 12> random_stun_txid() {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<int> byte_dist(0, 255);
    std::array<uint8_t, 12> out{};
    for (uint8_t& b : out) b = static_cast<uint8_t>(byte_dist(rng));
    return out;
}

std::string random_uuid_v4_local() {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<int> byte_dist(0, 255);
    std::array<uint8_t, 16> b{};
    for (uint8_t& x : b) x = static_cast<uint8_t>(byte_dist(rng));
    b[6] = static_cast<uint8_t>((b[6] & 0x0Fu) | 0x40u);
    b[8] = static_cast<uint8_t>((b[8] & 0x3Fu) | 0x80u);
    static const char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(42);
    for (size_t i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) out.push_back('-');
        out.push_back(hex[(b[i] >> 4) & 0x0Fu]);
        out.push_back(hex[b[i] & 0x0Fu]);
    }
    out += ".local";
    return out;
}

std::string random_fingerprint() {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<int> byte(0, 255);
    std::string out;
    for (int i = 0; i < 32; ++i) {
        if (i) out.push_back(':');
        int b = byte(rng);
        static const char* hex = "0123456789ABCDEF";
        out.push_back(hex[(b >> 4) & 0xF]);
        out.push_back(hex[b & 0xF]);
    }
    return out;
}

std::array<uint8_t, 20> stun_sha1(const uint8_t* data, size_t len) {
    auto rotl = [](uint32_t x, uint32_t n) { return (x << n) | (x >> (32u - n)); };
    uint32_t h[5] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u};
    std::vector<uint8_t> msg(data, data + len);
    msg.push_back(0x80u);
    while ((msg.size() % 64u) != 56u) msg.push_back(0u);
    const uint64_t bit_len = static_cast<uint64_t>(len) * 8ull;
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<uint8_t>((bit_len >> (i * 8)) & 0xffu));
    }
    for (size_t off = 0; off < msg.size(); off += 64u) {
        uint32_t w[80]{};
        for (int i = 0; i < 16; ++i) {
            const size_t j = off + static_cast<size_t>(i) * 4u;
            w[i] = (static_cast<uint32_t>(msg[j]) << 24) |
                   (static_cast<uint32_t>(msg[j + 1]) << 16) |
                   (static_cast<uint32_t>(msg[j + 2]) << 8) |
                   static_cast<uint32_t>(msg[j + 3]);
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f = 0, k = 0;
            if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5a827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ed9eba1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdcu; }
            else { f = b ^ c ^ d; k = 0xca62c1d6u; }
            uint32_t temp = rotl(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rotl(b, 30); b = a; a = temp;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    std::array<uint8_t, 20> out{};
    for (int i = 0; i < 5; ++i) {
        out[static_cast<size_t>(i) * 4u + 0u] = static_cast<uint8_t>((h[i] >> 24) & 0xffu);
        out[static_cast<size_t>(i) * 4u + 1u] = static_cast<uint8_t>((h[i] >> 16) & 0xffu);
        out[static_cast<size_t>(i) * 4u + 2u] = static_cast<uint8_t>((h[i] >> 8) & 0xffu);
        out[static_cast<size_t>(i) * 4u + 3u] = static_cast<uint8_t>(h[i] & 0xffu);
    }
    return out;
}

std::array<uint8_t, 20> stun_hmac_sha1(std::string_view key, const uint8_t* data, size_t len) {
    std::array<uint8_t, 64> k_block{};
    if (key.size() > 64u) {
        auto hashed = stun_sha1(reinterpret_cast<const uint8_t*>(key.data()), key.size());
        std::copy(hashed.begin(), hashed.end(), k_block.begin());
    } else {
        std::memcpy(k_block.data(), key.data(), key.size());
    }
    std::vector<uint8_t> inner;
    inner.reserve(64u + len);
    for (size_t i = 0; i < 64u; ++i) inner.push_back(static_cast<uint8_t>(k_block[i] ^ 0x36u));
    inner.insert(inner.end(), data, data + len);
    auto inner_digest = stun_sha1(inner.data(), inner.size());

    std::array<uint8_t, 84> outer{};
    for (size_t i = 0; i < 64u; ++i) outer[i] = static_cast<uint8_t>(k_block[i] ^ 0x5cu);
    std::copy(inner_digest.begin(), inner_digest.end(), outer.begin() + 64u);
    return stun_sha1(outer.data(), outer.size());
}

uint32_t stun_crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            if (crc & 1u) crc = (crc >> 1) ^ 0xEDB88320u;
            else crc >>= 1;
        }
    }
    return ~crc;
}

void write_be16(uint8_t* dst, uint16_t v) {
    dst[0] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    dst[1] = static_cast<uint8_t>(v & 0xFFu);
}

void write_be32(uint8_t* dst, uint32_t v) {
    dst[0] = static_cast<uint8_t>((v >> 24) & 0xFFu);
    dst[1] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    dst[2] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    dst[3] = static_cast<uint8_t>(v & 0xFFu);
}

void write_be64(uint8_t* dst, uint64_t v) {
    write_be32(dst, static_cast<uint32_t>((v >> 32) & 0xFFFFFFFFull));
    write_be32(dst + 4, static_cast<uint32_t>(v & 0xFFFFFFFFull));
}

uint16_t read_be16(const uint8_t* src) {
    return static_cast<uint16_t>((static_cast<uint16_t>(src[0]) << 8) | src[1]);
}

uint32_t read_be32(const uint8_t* src) {
    return (static_cast<uint32_t>(src[0]) << 24) |
           (static_cast<uint32_t>(src[1]) << 16) |
           (static_cast<uint32_t>(src[2]) << 8) |
           static_cast<uint32_t>(src[3]);
}

uint64_t read_be64(const uint8_t* src) {
    return (static_cast<uint64_t>(read_be32(src)) << 32) | read_be32(src + 4);
}

void append_stun_attr(std::vector<uint8_t>& buf, uint16_t type, const uint8_t* val, uint16_t len) {
    const size_t pos = buf.size();
    const size_t padded = (static_cast<size_t>(len) + 3u) & ~static_cast<size_t>(3u);
    buf.resize(pos + 4u + padded, 0u);
    write_be16(buf.data() + pos, type);
    write_be16(buf.data() + pos + 2u, len);
    if (len > 0 && val) std::memcpy(buf.data() + pos + 4u, val, len);
}

constexpr uint32_t kStunMagicCookie = 0x2112A442u;
constexpr uint32_t kStunFingerprintXor = 0x5354554Eu;
constexpr uint16_t kStunBindingRequest = 0x0001u;
constexpr uint16_t kStunBindingSuccessResponse = 0x0101u;
constexpr uint16_t kStunAttrUsername = 0x0006u;
constexpr uint16_t kStunAttrMessageIntegrity = 0x0008u;
constexpr uint16_t kStunAttrXorMappedAddress = 0x0020u;
constexpr uint16_t kStunAttrPriority = 0x0024u;
constexpr uint16_t kStunAttrUseCandidate = 0x0025u;
constexpr uint16_t kStunAttrFingerprint = 0x8028u;
constexpr uint16_t kStunAttrIceControlled = 0x8029u;
constexpr uint16_t kStunAttrIceControlling = 0x802Au;

void finish_stun_integrity_and_fingerprint(std::vector<uint8_t>& pkt, std::string_view ice_pwd) {
    // RFC 8489 §14.5: header length covers through MESSAGE-INTEGRITY (24 bytes) when computing HMAC.
    const uint16_t len_for_mi = static_cast<uint16_t>((pkt.size() - 20u) + 24u);
    write_be16(pkt.data() + 2u, len_for_mi);
    auto hmac = stun_hmac_sha1(ice_pwd, pkt.data(), pkt.size());
    append_stun_attr(pkt, kStunAttrMessageIntegrity, hmac.data(), 20u);

    // RFC 8489 §14.7: header length covers through FINGERPRINT (8 bytes) when computing CRC-32.
    const uint16_t len_for_fp = static_cast<uint16_t>((pkt.size() - 20u) + 8u);
    write_be16(pkt.data() + 2u, len_for_fp);
    const uint32_t fp = stun_crc32(pkt.data(), pkt.size()) ^ kStunFingerprintXor;
    uint8_t fp_bytes[4];
    write_be32(fp_bytes, fp);
    append_stun_attr(pkt, kStunAttrFingerprint, fp_bytes, 4u);
}

// ---------------------------------------------------------------------------
// In-process mDNS ephemeral hostname table (`<uuidv4>.local` -> 127.0.0.1)
// ---------------------------------------------------------------------------

std::mutex& mdns_table_mutex() {
    static std::mutex m;
    return m;
}

std::unordered_map<std::string, uint32_t>& mdns_table() {
    static std::unordered_map<std::string, uint32_t> table;
    return table;
}

void register_mdns_ipv4_host(const std::string& name, uint32_t ipv4_host_order) {
    std::lock_guard<std::mutex> lock(mdns_table_mutex());
    auto& tbl = mdns_table();
    if (tbl.size() > 4096u) tbl.clear();
    tbl[ascii_lower_str(name)] = ipv4_host_order;
}

// ---------------------------------------------------------------------------
// Candidate address & token helpers (RFC 8839 §5.1)
// ---------------------------------------------------------------------------

bool parse_u32_decimal(std::string_view s, uint32_t max_val, uint32_t& out) {
    if (s.empty() || s.size() > 10u) return false;
    uint64_t acc = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        acc = acc * 10ull + static_cast<uint64_t>(c - '0');
        if (acc > max_val) return false;
    }
    out = static_cast<uint32_t>(acc);
    return true;
}

bool is_ice_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '+' || c == '/';
}

bool normalize_candidate_address(std::string_view token, std::string& display_out, std::string& raw_out) {
    if (token.empty() || token.size() > 255u) return false;

    // Bracketed or unbracketed IPv6 literal -> Chromium 158 returns "[addr]" on .address / .relatedAddress.
    if (token.front() == '[' || token.find(':') != std::string_view::npos) {
        std::string_view inner = token;
        if (inner.front() == '[') {
            if (inner.size() < 3u || inner.back() != ']') return false;
            inner = inner.substr(1u, inner.size() - 2u);
        }
        std::string inner_str(inner);
        in6_addr addr6{};
        if (::inet_pton(AF_INET6, inner_str.c_str(), &addr6) != 1) return false;
        raw_out = inner_str;
        display_out = "[" + inner_str + "]";
        return true;
    }

    // Dotted-quad IPv4 literal.
    {
        std::string s(token);
        in_addr addr4{};
        if (::inet_pton(AF_INET, s.c_str(), &addr4) == 1) {
            raw_out = s;
            display_out = s;
            return true;
        }
    }

    // RFC 8839 / WebRTC mDNS hostname (`<label>.local`).
    if (token.size() > 6u) {
        std::string lower = ascii_lower_str(token);
        if (lower.size() > 6u && lower.compare(lower.size() - 6u, 6u, ".local") == 0 &&
            token.front() != '.' && token.front() != '-') {
            for (char c : token) {
                const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                                (c >= '0' && c <= '9') || c == '-' || c == '.';
                if (!ok) return false;
            }
            raw_out = std::string(token);
            display_out = std::string(token);
            return true;
        }
    }

    return false;
}

std::optional<uint32_t> resolve_candidate_ipv4_host(std::string_view raw_address) {
    std::string s(raw_address);
    in_addr addr4{};
    if (::inet_pton(AF_INET, s.c_str(), &addr4) == 1) {
        return ntohl(addr4.s_addr);
    }
    return resolve_webrtc_mdns_ipv4_host(raw_address);
}

std::string trim_ows(std::string_view s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return std::string(s.substr(b, e - b));
}

bool is_eol(char c) {
    return c == '\n' || c == '\r';
}

std::vector<std::string> split_ws(std::string_view s) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        if (i >= s.size()) break;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != '\t') ++j;
        out.emplace_back(s.substr(i, j - i));
        i = j;
    }
    return out;
}

bool has_trickle_token(std::string_view val) {
    for (const std::string& tok : split_ws(val)) {
        if (tok == "trickle") return true;
    }
    return false;
}

bool parse_port_token(const std::string& s, int& port_out) {
    if (s.empty()) return false;
    long v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
        if (v > 65535) return false;
    }
    port_out = static_cast<int>(v);
    return true;
}

bool is_valid_rtc_error_detail(const std::string& s) {
    static const char* const kDetails[] = {
        "data-channel-failure",
        "dtls-failure",
        "fingerprint-failure",
        "sctp-failure",
        "sdp-syntax-error",
        "hardware-encoder-not-available",
        "hardware-encoder-error",
        "idp-bad-script-failure",
        "idp-execution-failure",
        "idp-load-failure",
        "idp-need-login",
        "idp-timeout",
        "idp-tls-failure",
        "idp-token-expired",
        "idp-token-invalid",
    };
    for (const char* d : kDetails) {
        if (s == d) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// SDP: RFC 8866 + JSEP syntax & content validation
// ---------------------------------------------------------------------------

struct SdpSection {
    std::string media;
    int port = 0;
    std::string proto;
    std::string fmts;
    std::string mid;
    std::string setup;
    std::string ice_ufrag, ice_pwd;
    std::string fingerprint;
    bool has_trickle = false;
    long sctp_port = -1;
    long max_message_size = -1;
    std::vector<std::string> candidates;
};

struct Sdp {
    bool syntax_ok = false;
    bool content_ok = false;
    int32_t error_line = 1;
    std::string why;
    std::string session_id, session_version;
    std::string bundle;
    bool has_trickle = false;
    std::vector<SdpSection> sections;
};

Sdp parse_sdp(const std::string& text) {
    Sdp sdp;
    if (text.empty()) {
        sdp.error_line = 1;
        sdp.why = "Empty SDP";
        return sdp;
    }

    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = start;
        while (end < text.size() && !is_eol(text[end])) ++end;
        lines.emplace_back(text.substr(start, end - start));
        if (end >= text.size()) break;
        if (text[end] == '\r' && end + 1 < text.size() && text[end + 1] == '\n') {
            start = end + 2;
        } else {
            start = end + 1;
        }
    }

    bool saw_first_line = false;
    bool saw_v = false;
    bool saw_o = false;
    bool saw_t = false;
    std::string session_ufrag, session_pwd, session_fingerprint, session_setup;
    bool session_trickle = false;
    SdpSection* current = nullptr;

    for (size_t idx = 0; idx < lines.size(); ++idx) {
        const int32_t line_no = static_cast<int32_t>(idx + 1);
        std::string line = trim_ows(lines[idx]);
        if (line.empty()) continue;

        if (line.size() < 2 || line[1] != '=') {
            sdp.error_line = line_no;
            sdp.why = "line " + std::to_string(line_no) + " is not <type>=<value>";
            return sdp;
        }
        char type = line[0];
        std::string value = line.substr(2);

        if (!saw_first_line) {
            saw_first_line = true;
            if (type != 'v' || trim_ows(value) != "0") {
                sdp.error_line = line_no;
                sdp.why = "SDP must start with v=0";
                return sdp;
            }
            saw_v = true;
            continue;
        }

        if (type == 'm') {
            if (!saw_o || !saw_t) {
                sdp.error_line = line_no;
                sdp.why = "session header missing required o= or t= before m=";
                return sdp;
            }
            std::vector<std::string> parts = split_ws(value);
            int port = 0;
            if (parts.size() < 4 || !parse_port_token(parts[1], port)) {
                sdp.error_line = line_no;
                sdp.why = "malformed m= line";
                return sdp;
            }
            sdp.sections.emplace_back();
            current = &sdp.sections.back();
            current->media = parts[0];
            current->port = port;
            current->proto = parts[2];
            std::string fmts;
            for (size_t fi = 3; fi < parts.size(); ++fi) {
                if (!fmts.empty()) fmts.push_back(' ');
                fmts += parts[fi];
            }
            current->fmts = std::move(fmts);
            current->ice_ufrag = session_ufrag;
            current->ice_pwd = session_pwd;
            current->fingerprint = session_fingerprint;
            current->setup = session_setup;
            current->has_trickle = session_trickle;
        } else if (type == 'o' && !current) {
            std::vector<std::string> parts = split_ws(value);
            if (parts.size() < 6) {
                sdp.error_line = line_no;
                sdp.why = "malformed o= line";
                return sdp;
            }
            sdp.session_id = parts[1];
            sdp.session_version = parts[2];
            saw_o = true;
        } else if (type == 't' && !current) {
            std::vector<std::string> parts = split_ws(value);
            if (parts.size() < 2) {
                sdp.error_line = line_no;
                sdp.why = "malformed t= line";
                return sdp;
            }
            saw_t = true;
        } else if (type == 'a' && current) {
            size_t colon = value.find(':');
            std::string name = colon == std::string::npos ? value : value.substr(0, colon);
            std::string val = colon == std::string::npos ? std::string() : value.substr(colon + 1);
            if (name == "mid") current->mid = trim_ows(val);
            else if (name == "setup") current->setup = trim_ows(val);
            else if (name == "ice-ufrag") current->ice_ufrag = trim_ows(val);
            else if (name == "ice-pwd") current->ice_pwd = trim_ows(val);
            else if (name == "ice-options") {
                if (has_trickle_token(val)) current->has_trickle = true;
            } else if (name == "fingerprint") {
                size_t space = val.find(' ');
                if (space != std::string::npos) {
                    current->fingerprint = trim_ows(std::string_view(val).substr(space + 1));
                }
            } else if (name == "sctp-port") current->sctp_port = std::atol(val.c_str());
            else if (name == "max-message-size") current->max_message_size = std::atol(val.c_str());
            else if (name == "candidate") current->candidates.push_back(value);
        } else if (type == 'a' && !current) {
            size_t colon = value.find(':');
            std::string name = colon == std::string::npos ? value : value.substr(0, colon);
            std::string val = colon == std::string::npos ? std::string() : value.substr(colon + 1);
            if (name == "group") {
                size_t space = val.find(' ');
                std::string semantics = space == std::string::npos ? val : val.substr(0, space);
                if (semantics == "BUNDLE") {
                    sdp.bundle = space == std::string::npos
                        ? std::string()
                        : trim_ows(std::string_view(val).substr(space + 1));
                }
            } else if (name == "ice-ufrag") session_ufrag = trim_ows(val);
            else if (name == "ice-pwd") session_pwd = trim_ows(val);
            else if (name == "ice-options") {
                if (has_trickle_token(val)) session_trickle = true;
            } else if (name == "fingerprint") {
                size_t space = val.find(' ');
                if (space != std::string::npos) {
                    session_fingerprint = trim_ows(std::string_view(val).substr(space + 1));
                }
            } else if (name == "setup") session_setup = trim_ows(val);
        }
    }

    if (!saw_v || !saw_o || !saw_t) {
        sdp.error_line = static_cast<int32_t>(lines.size() ? lines.size() : 1);
        sdp.why = "SDP missing required v=, o=, or t= line";
        return sdp;
    }

    sdp.syntax_ok = true;
    sdp.has_trickle = session_trickle;
    for (size_t i = 0; i < sdp.sections.size(); ++i) {
        SdpSection& section = sdp.sections[i];
        if (section.mid.empty()) {
            section.mid = std::to_string(i);
        }
        if (section.has_trickle) sdp.has_trickle = true;
        if (section.port != 0 && section.media == "application") {
            if (section.ice_ufrag.empty() || section.ice_pwd.empty()) {
                sdp.why = "Active m= section is missing a=ice-ufrag or a=ice-pwd";
                return sdp;
            }
            if (section.fingerprint.empty()) {
                sdp.why = "Active m= section is missing a=fingerprint";
                return sdp;
            }
        }
    }

    sdp.content_ok = true;
    return sdp;
}

bool sdp_matches_created(const std::string& candidate_text, const std::string& created_text) {
    if (candidate_text == created_text) return true;
    Sdp cand = parse_sdp(candidate_text);
    Sdp orig = parse_sdp(created_text);
    if (!cand.syntax_ok || !cand.content_ok || !orig.syntax_ok) return false;
    if (cand.session_id != orig.session_id) return false;
    if (cand.sections.size() != orig.sections.size()) return false;
    for (size_t i = 0; i < cand.sections.size(); ++i) {
        const SdpSection& a = cand.sections[i];
        const SdpSection& b = orig.sections[i];
        if (a.media != b.media || a.port != b.port || a.proto != b.proto ||
            a.mid != b.mid || a.fingerprint != b.fingerprint) {
            return false;
        }
    }
    return true;
}

void append_candidate_line_to_sdp_section(std::string& sdp, size_t target_section_idx,
                                          const std::string& normalized_cand) {
    size_t pos = 0;
    size_t current_m = static_cast<size_t>(-1);
    size_t insert_pos = sdp.size();
    while (pos < sdp.size()) {
        size_t line_end = pos;
        while (line_end < sdp.size() && !is_eol(sdp[line_end])) ++line_end;
        std::string trimmed = trim_ows(std::string_view(sdp).substr(pos, line_end - pos));
        if (trimmed.size() >= 2 && trimmed[0] == 'm' && trimmed[1] == '=') {
            if (current_m == static_cast<size_t>(-1)) current_m = 0;
            else ++current_m;
            if (current_m == target_section_idx + 1u) {
                insert_pos = pos;
                break;
            }
        }
        if (line_end < sdp.size() && sdp[line_end] == '\r' &&
            line_end + 1u < sdp.size() && sdp[line_end + 1u] == '\n') {
            pos = line_end + 2u;
        } else if (line_end < sdp.size()) {
            pos = line_end + 1u;
        } else {
            pos = line_end;
        }
    }
    std::string insertion;
    if (insert_pos > 0 && sdp[insert_pos - 1u] != '\n' && sdp[insert_pos - 1u] != '\r') {
        insertion += "\r\n";
    }
    insertion += "a=" + normalized_cand + "\r\n";
    sdp.insert(insert_pos, insertion);
}

// ---------------------------------------------------------------------------
// The state of one RTCPeerConnection
// ---------------------------------------------------------------------------

struct DataChannelState {
    std::string label;
    bool ordered = true;
    bool has_max_packet_life_time = false;
    double max_packet_life_time = 0;
    bool has_max_retransmits = false;
    double max_retransmits = 0;
    std::string protocol;
    bool negotiated = false;
    bool has_id = false;
    double id = 0;
    std::string binary_type = "blob";
};

struct StoredDescription {
    std::string type;
    std::string sdp;
    std::optional<bool> can_trickle;
};

struct RemoteIceEndpoint {
    uint32_t ipv4_host = 0;
    uint16_t port = 0;
    uint32_t priority = 0;
};

struct PeerConnectionState {
    bool closed = false;
    std::string signaling_state = "stable";
    std::string ice_gathering_state = "new";
    std::string ice_connection_state = "new";
    std::string connection_state = "new";
    std::string session_id = random_decimal(19);
    std::string fingerprint = random_fingerprint();
    uint64_t next_session_version = 2;
    uint64_t tie_breaker = random_u64();

    std::optional<StoredDescription> pending_local;
    std::optional<StoredDescription> current_local;
    std::optional<StoredDescription> pending_remote;
    std::optional<StoredDescription> current_remote;

    bool has_created_offer = false;
    std::string created_offer;
    std::vector<std::string> created_offers;
    bool has_created_answer = false;
    std::string created_answer;
    std::vector<std::string> created_answers;

    std::vector<DataChannelState> channels;

    // ICE & UDP / STUN state
    int udp_fd = -1;
    uint16_t local_port = 0;
    std::string local_mdns_host;
    std::string local_foundation = random_decimal(9);
    std::string local_ufrag;
    std::string local_pwd;
    std::string local_mid = "0";
    uint16_t local_mline_index = 0;
    bool is_controlling = true;
    std::string gathered_ufrag;
    uint64_t gather_generation = 0;
    uint64_t ice_generation = 0;
    bool ice_pump_active = false;
    uint32_t pending_timer_id = 0;

    std::string remote_ufrag;
    std::string remote_pwd;
    std::vector<RemoteIceEndpoint> remote_endpoints;
    std::vector<std::array<uint8_t, 12>> sent_txids;

    ~PeerConnectionState() {
        close_transport();
    }

    void close_transport() {
        if (udp_fd >= 0) {
            ::close(udp_fd);
            udp_fd = -1;
        }
        local_port = 0;
        ice_pump_active = false;
        sent_txids.clear();
    }
};

std::string answer_setup_for(const std::string& remote_setup) {
    if (remote_setup == "active") return "passive";
    if (remote_setup == "holdconn") return "holdconn";
    return "active";
}

std::string generate_sdp(PeerConnectionState& pc, const Sdp* remote,
                         const std::string& setup, const std::string& ufrag,
                         const std::string& pwd, const std::string& fingerprint) {
    const uint64_t version = pc.next_session_version++;
    std::string out;
    out += "v=0\r\n";
    out += "o=- " + pc.session_id + " " + std::to_string(version) + " IN IP4 127.0.0.1\r\n";
    out += "s=-\r\n";
    out += "t=0 0\r\n";
    if (remote && !remote->bundle.empty()) {
        out += "a=group:BUNDLE " + remote->bundle + "\r\n";
    } else if (remote) {
        std::string mids;
        for (const SdpSection& section : remote->sections) {
            if (!mids.empty()) mids.push_back(' ');
            mids += section.mid;
        }
        if (!mids.empty()) out += "a=group:BUNDLE " + mids + "\r\n";
    } else {
        out += "a=group:BUNDLE 0\r\n";
    }
    out += "a=msid-semantic: WMS\r\n";
    if (!remote) {
        out += "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n";
        out += "c=IN IP4 0.0.0.0\r\n";
        out += "a=ice-ufrag:" + ufrag + "\r\n";
        out += "a=ice-pwd:" + pwd + "\r\n";
        out += "a=ice-options:trickle\r\n";
        out += "a=fingerprint:sha-256 " + fingerprint + "\r\n";
        out += "a=setup:" + setup + "\r\n";
        out += "a=mid:0\r\n";
        out += "a=sctp-port:5000\r\n";
        out += "a=max-message-size:262144\r\n";
        return out;
    }
    for (const SdpSection& section : remote->sections) {
        if (section.media != "application") {
            out += "m=" + section.media + " 0 " + section.proto + " " +
                   (section.fmts.empty() ? "0" : section.fmts) + "\r\n";
            out += "c=IN IP4 0.0.0.0\r\n";
            out += "a=inactive\r\n";
            out += "a=mid:" + section.mid + "\r\n";
            continue;
        }
        out += "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n";
        out += "c=IN IP4 0.0.0.0\r\n";
        out += "a=ice-ufrag:" + ufrag + "\r\n";
        out += "a=ice-pwd:" + pwd + "\r\n";
        out += "a=ice-options:trickle\r\n";
        out += "a=fingerprint:sha-256 " + fingerprint + "\r\n";
        out += "a=setup:" + setup + "\r\n";
        out += "a=mid:" + section.mid + "\r\n";
        out += "a=sctp-port:5000\r\n";
        out += "a=max-message-size:262144\r\n";
    }
    return out;
}

// ---------------------------------------------------------------------------
// The C++ state behind each script object
// ---------------------------------------------------------------------------

struct PeerConnectionExotic final : JsExotic {
    std::shared_ptr<PeerConnectionState> pc;
};

struct SessionDescriptionExotic final : JsExotic {
    bool has_type = false;
    std::string type;
    std::string sdp;
};

struct IceCandidateExotic final : JsExotic {
    std::string candidate;
    bool has_sdp_mid = false;
    std::string sdp_mid;
    bool has_sdp_mline_index = false;
    uint16_t sdp_mline_index = 0;
    bool has_username_fragment = false;
    std::string username_fragment;
    WebrtcParsedIceCandidate parsed;
};

struct DataChannelExotic final : JsExotic {
    std::shared_ptr<DataChannelState> dc;
};

struct RtcErrorExotic final : JsExotic {
    std::string error_detail;
    bool has_sdp_line_number = false;
    int32_t sdp_line_number = 0;
    bool has_sctp_cause_code = false;
    int32_t sctp_cause_code = 0;
    bool has_received_alert = false;
    uint32_t received_alert = 0;
    bool has_sent_alert = false;
    uint32_t sent_alert = 0;
    bool has_http_request_status_code = false;
    int32_t http_request_status_code = 0;
};

struct RtcErrorEventBrand {
    std::weak_ptr<JsExotic> exotic;
    JsObject* error_obj = nullptr;
};

struct IceEventBrand {
    std::weak_ptr<JsExotic> exotic;
    JsObject* candidate_obj = nullptr;
};

struct IceErrorEventBrand {
    std::weak_ptr<JsExotic> exotic;
    bool has_address = false;
    std::string address;
    bool has_port = false;
    uint16_t port = 0;
    std::string url;
    uint16_t error_code = 0;
    std::string error_text;
    std::string host_candidate;
};

std::shared_ptr<PeerConnectionState> pc_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (auto* exotic = dynamic_cast<PeerConnectionExotic*>(value.object_val->exotic.get())) return exotic->pc;
    return nullptr;
}

std::shared_ptr<SessionDescriptionExotic> sd_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (dynamic_cast<SessionDescriptionExotic*>(value.object_val->exotic.get())) {
        return std::static_pointer_cast<SessionDescriptionExotic>(value.object_val->exotic);
    }
    return nullptr;
}

std::shared_ptr<IceCandidateExotic> candidate_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (dynamic_cast<IceCandidateExotic*>(value.object_val->exotic.get())) {
        return std::static_pointer_cast<IceCandidateExotic>(value.object_val->exotic);
    }
    return nullptr;
}

std::shared_ptr<DataChannelState> channel_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (auto* exotic = dynamic_cast<DataChannelExotic*>(value.object_val->exotic.get())) return exotic->dc;
    return nullptr;
}

std::shared_ptr<RtcErrorExotic> rtc_error_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (dynamic_cast<RtcErrorExotic*>(value.object_val->exotic.get())) {
        return std::static_pointer_cast<RtcErrorExotic>(value.object_val->exotic);
    }
    return nullptr;
}

std::shared_ptr<PeerConnectionState> require_pc_this(const char* what) {
    std::shared_ptr<PeerConnectionState> pc = pc_of(JsValue::current_this());
    if (!pc) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCPeerConnection': Illegal invocation");
    }
    return pc;
}

std::shared_ptr<SessionDescriptionExotic> require_sd_this(const char* what) {
    std::shared_ptr<SessionDescriptionExotic> sd = sd_of(JsValue::current_this());
    if (!sd) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCSessionDescription': Illegal invocation");
    }
    return sd;
}

std::shared_ptr<IceCandidateExotic> require_candidate_this(const char* what) {
    std::shared_ptr<IceCandidateExotic> candidate = candidate_of(JsValue::current_this());
    if (!candidate) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCIceCandidate': Illegal invocation");
    }
    return candidate;
}

std::shared_ptr<DataChannelState> require_channel_this(const char* what) {
    std::shared_ptr<DataChannelState> dc = channel_of(JsValue::current_this());
    if (!dc) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCDataChannel': Illegal invocation");
    }
    return dc;
}

std::shared_ptr<RtcErrorExotic> require_rtc_error_this(const char* what) {
    std::shared_ptr<RtcErrorExotic> err = rtc_error_of(JsValue::current_this());
    if (!err) {
        js_throw_type_error(std::string("Failed to get the '") + what +
                            "' property on 'RTCError': Illegal invocation");
    }
    return err;
}

// ---------------------------------------------------------------------------
// The prototypes and brand tables
// ---------------------------------------------------------------------------

struct WebrtcProtos {
    JsObject* pc = nullptr;
    JsObject* sd = nullptr;
    JsObject* candidate = nullptr;
    JsObject* channel = nullptr;
    JsObject* rtc_error = nullptr;
    JsObject* rtc_error_event = nullptr;
};

std::mutex& webrtc_protos_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::unordered_map<uint64_t, WebrtcProtos>& webrtc_protos_map() {
    static std::unordered_map<uint64_t, WebrtcProtos> map;
    return map;
}

std::unordered_map<const JsExotic*, RtcErrorEventBrand>& rtc_error_event_map() {
    static std::unordered_map<const JsExotic*, RtcErrorEventBrand> map;
    return map;
}

std::unordered_map<const JsExotic*, IceEventBrand>& ice_event_map() {
    static std::unordered_map<const JsExotic*, IceEventBrand> map;
    return map;
}

std::unordered_map<const JsExotic*, IceErrorEventBrand>& ice_error_event_map() {
    static std::unordered_map<const JsExotic*, IceErrorEventBrand> map;
    return map;
}

void register_webrtc_protos(const WebrtcProtos& protos) {
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    webrtc_protos_map()[dom::current_realm().id] = protos;
}

JsObject* webrtc_proto_for_realm(uint64_t realm_id, JsObject* WebrtcProtos::* member) {
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    auto it = webrtc_protos_map().find(realm_id);
    if (it == webrtc_protos_map().end()) return nullptr;
    return it->second.*member;
}

JsObject* webrtc_proto(JsObject* WebrtcProtos::* member) {
    return webrtc_proto_for_realm(dom::current_realm().id, member);
}

void register_rtc_error_event(const std::shared_ptr<JsExotic>& exotic, JsObject* error_obj) {
    if (!exotic || !error_obj) return;
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    auto& map = rtc_error_event_map();
    if (map.size() >= 64) {
        for (auto it = map.begin(); it != map.end();) {
            if (it->second.exotic.expired()) it = map.erase(it);
            else ++it;
        }
    }
    map[exotic.get()] = RtcErrorEventBrand{exotic, error_obj};
}

void register_ice_event(const std::shared_ptr<JsExotic>& exotic, JsObject* candidate_obj) {
    if (!exotic) return;
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    auto& map = ice_event_map();
    if (map.size() >= 64) {
        for (auto it = map.begin(); it != map.end();) {
            if (it->second.exotic.expired()) it = map.erase(it);
            else ++it;
        }
    }
    map[exotic.get()] = IceEventBrand{exotic, candidate_obj};
}

void register_ice_error_event(const std::shared_ptr<JsExotic>& exotic, IceErrorEventBrand brand) {
    if (!exotic) return;
    brand.exotic = exotic;
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    auto& map = ice_error_event_map();
    if (map.size() >= 64) {
        for (auto it = map.begin(); it != map.end();) {
            if (it->second.exotic.expired()) it = map.erase(it);
            else ++it;
        }
    }
    map[exotic.get()] = std::move(brand);
}

JsValue require_rtc_error_event_error() {
    const JsValue self = JsValue::current_this();
    if (self.type == JsType::Object && self.object_val && self.object_val->exotic) {
        std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
        auto& map = rtc_error_event_map();
        auto it = map.find(self.object_val->exotic.get());
        if (it != map.end() && !it->second.exotic.expired() && it->second.error_obj) {
            return JsValue::make_object(it->second.error_obj);
        }
    }
    js_throw_type_error("Failed to get the 'error' property on 'RTCErrorEvent': Illegal invocation");
}

JsValue require_ice_event_candidate() {
    const JsValue self = JsValue::current_this();
    if (self.type == JsType::Object && self.object_val && self.object_val->exotic) {
        std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
        auto& map = ice_event_map();
        auto it = map.find(self.object_val->exotic.get());
        if (it != map.end() && !it->second.exotic.expired()) {
            return it->second.candidate_obj
                ? JsValue::make_object(it->second.candidate_obj)
                : JsValue::make_null();
        }
    }
    js_throw_type_error(
        "Failed to get the 'candidate' property on 'RTCPeerConnectionIceEvent': Illegal invocation");
}

IceErrorEventBrand require_ice_error_event_brand(const char* prop) {
    const JsValue self = JsValue::current_this();
    if (self.type == JsType::Object && self.object_val && self.object_val->exotic) {
        std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
        auto& map = ice_error_event_map();
        auto it = map.find(self.object_val->exotic.get());
        if (it != map.end() && !it->second.exotic.expired()) {
            return it->second;
        }
    }
    js_throw_type_error(std::string("Failed to get the '") + prop +
                        "' property on 'RTCPeerConnectionIceErrorEvent': Illegal invocation");
}

JsValue attach_webrtc_instance(JsObject* proto, std::shared_ptr<JsExotic> state) {
    JsValue inst = JsValue::make_object(Heap::default_heap().allocate_object());
    if (!inst.object_val) return inst;
    if (proto) inst.object_val->prototype = proto;
    inst.object_val->exotic = std::move(state);
    return inst;
}

JsValue make_session_description_value(const std::string& type, const std::string& sdp) {
    auto exotic = std::make_shared<SessionDescriptionExotic>();
    exotic->has_type = true;
    exotic->type = type;
    exotic->sdp = sdp;
    return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::sd), std::move(exotic));
}

JsValue make_ice_candidate_value_for_realm(uint64_t realm_id,
                                           const std::string& candidate_str,
                                           const std::string& sdp_mid,
                                           uint16_t sdp_mline_index,
                                           const std::string& ufrag) {
    auto exotic = std::make_shared<IceCandidateExotic>();
    exotic->candidate = candidate_str;
    exotic->has_sdp_mid = true;
    exotic->sdp_mid = sdp_mid;
    exotic->has_sdp_mline_index = true;
    exotic->sdp_mline_index = sdp_mline_index;
    exotic->has_username_fragment = true;
    exotic->username_fragment = ufrag;
    exotic->parsed = parse_webrtc_ice_candidate(candidate_str);
    return attach_webrtc_instance(
        webrtc_proto_for_realm(realm_id, &WebrtcProtos::candidate), std::move(exotic));
}

JsValue make_ice_event_for_realm(dom::Realm& realm, const JsValue& cand_val) {
    std::vector<dom::EventField> fields;
    JsObject* cand_obj = nullptr;
    if (cand_val.type == JsType::Object && cand_val.object_val) {
        cand_obj = cand_val.object_val;
        fields.push_back({"\x01rtc_ice_candidate", cand_val});
    }
    JsValue ev = dom::make_event(realm, "Event", "icecandidate", false, false, std::move(fields), false);
    if (ev.object_val) {
        ev.object_val->prototype = realm.proto("RTCPeerConnectionIceEvent");
        register_ice_event(ev.object_val->exotic, cand_obj);
    }
    return ev;
}

void ensure_webrtc_dom_interfaces_registered() {
    static std::once_flag s_once;
    std::call_once(s_once, []() {
        dom::register_interface({
            "RTCPeerConnectionIceEvent",
            "Event",
            [](dom::Iface& iface) {
                iface.getter("candidate", [](dom::Realm&) -> JsValue {
                    return require_ice_event_candidate();
                });
            },
            [](dom::Realm& realm, const dom::InterfaceDef&, dom::Args args,
               const JsValue* derived) -> JsValue {
                if (args.empty()) {
                    js_throw_type_error(
                        "Failed to construct 'RTCPeerConnectionIceEvent': 1 argument required, "
                        "but only 0 present.");
                }
                std::string type = dom::to_str(args[0]);
                bool bubbles = false;
                bool cancelable = false;
                bool composed = false;
                JsValue cand_val = JsValue::make_null();
                JsObject* cand_obj = nullptr;
                if (args.size() >= 2 && !args[1].is_nullish()) {
                    if (!webrtc_is_object_arg(args[1])) {
                        js_throw_type_error(
                            "Failed to construct 'RTCPeerConnectionIceEvent': parameter 2 is not "
                            "of type 'RTCPeerConnectionIceEventInit'.");
                    }
                    JsValue init = args[1];
                    bubbles = dict_has(init, "bubbles") && dict_member(init, "bubbles").is_truthy();
                    cancelable = dict_has(init, "cancelable") && dict_member(init, "cancelable").is_truthy();
                    composed = dict_has(init, "composed") && dict_member(init, "composed").is_truthy();
                    JsValue raw_cand = dict_member(init, "candidate");
                    if (!raw_cand.is_nullish()) {
                        if (!candidate_of(raw_cand) || !raw_cand.object_val) {
                            js_throw_type_error(
                                "Failed to construct 'RTCPeerConnectionIceEvent': Failed to read "
                                "the 'candidate' property from 'RTCPeerConnectionIceEventInit': "
                                "member is not of type 'RTCIceCandidate'.");
                        }
                        cand_val = raw_cand;
                        cand_obj = raw_cand.object_val;
                    }
                }
                std::vector<dom::EventField> fields;
                if (cand_obj) fields.push_back({"\x01rtc_ice_candidate", cand_val});
                JsValue ev = dom::make_event(
                    realm, "Event", type, bubbles, cancelable, std::move(fields), composed);
                if (derived && derived->type == JsType::Object && derived->object_val && ev.object_val) {
                    derived->object_val->exotic = ev.object_val->exotic;
                    register_ice_event(derived->object_val->exotic, cand_obj);
                    return *derived;
                }
                if (ev.object_val) {
                    ev.object_val->prototype = realm.proto("RTCPeerConnectionIceEvent");
                    register_ice_event(ev.object_val->exotic, cand_obj);
                }
                return ev;
            },
            1,
            nullptr,
            nullptr,
        });

        dom::register_interface({
            "RTCPeerConnectionIceErrorEvent",
            "Event",
            [](dom::Iface& iface) {
                iface.getter("address", [](dom::Realm&) -> JsValue {
                    IceErrorEventBrand b = require_ice_error_event_brand("address");
                    return b.has_address ? JsValue::make_string(b.address) : JsValue::make_null();
                });
                iface.getter("port", [](dom::Realm&) -> JsValue {
                    IceErrorEventBrand b = require_ice_error_event_brand("port");
                    return b.has_port ? JsValue::make_number(b.port) : JsValue::make_null();
                });
                iface.getter("url", [](dom::Realm&) -> JsValue {
                    return JsValue::make_string(require_ice_error_event_brand("url").url);
                });
                iface.getter("errorCode", [](dom::Realm&) -> JsValue {
                    return JsValue::make_number(require_ice_error_event_brand("errorCode").error_code);
                });
                iface.getter("errorText", [](dom::Realm&) -> JsValue {
                    return JsValue::make_string(require_ice_error_event_brand("errorText").error_text);
                });
                iface.getter("hostCandidate", [](dom::Realm&) -> JsValue {
                    return JsValue::make_string(
                        require_ice_error_event_brand("hostCandidate").host_candidate);
                });
            },
            [](dom::Realm& realm, const dom::InterfaceDef&, dom::Args args,
               const JsValue* derived) -> JsValue {
                if (args.size() < 2) {
                    js_throw_type_error(
                        "Failed to construct 'RTCPeerConnectionIceErrorEvent': 2 arguments "
                        "required, but only " + std::to_string(args.size()) + " present.");
                }
                std::string type = dom::to_str(args[0]);
                if (!webrtc_is_object_arg(args[1])) {
                    js_throw_type_error(
                        "Failed to construct 'RTCPeerConnectionIceErrorEvent': parameter 2 is not "
                        "of type 'RTCPeerConnectionIceErrorEventInit'.");
                }
                JsValue init = args[1];
                JsValue code_val = dict_member(init, "errorCode");
                if (code_val.is_undefined()) {
                    js_throw_type_error(
                        "Failed to construct 'RTCPeerConnectionIceErrorEvent': Failed to read the "
                        "'errorCode' property from 'RTCPeerConnectionIceErrorEventInit': "
                        "Required member is undefined.");
                }
                IceErrorEventBrand brand;
                brand.error_code = webrtc_to_uint16(code_val);

                JsValue addr_val = dict_member(init, "address");
                if (!addr_val.is_nullish()) {
                    brand.has_address = true;
                    brand.address = dom::to_str(addr_val);
                }
                JsValue port_val = dict_member(init, "port");
                if (!port_val.is_nullish()) {
                    brand.has_port = true;
                    brand.port = webrtc_to_uint16(port_val);
                }
                JsValue url_val = dict_member(init, "url");
                if (!url_val.is_undefined()) {
                    brand.url = dom::to_str(url_val);
                }
                JsValue text_val = dict_member(init, "errorText");
                if (!text_val.is_undefined()) {
                    brand.error_text = dom::to_str(text_val);
                }
                JsValue hc_val = dict_member(init, "hostCandidate");
                if (!hc_val.is_undefined()) {
                    brand.host_candidate = dom::to_str(hc_val);
                }

                bool bubbles = dict_has(init, "bubbles") && dict_member(init, "bubbles").is_truthy();
                bool cancelable = dict_has(init, "cancelable") && dict_member(init, "cancelable").is_truthy();
                bool composed = dict_has(init, "composed") && dict_member(init, "composed").is_truthy();
                JsValue ev = dom::make_event(realm, "Event", type, bubbles, cancelable, {}, composed);
                if (derived && derived->type == JsType::Object && derived->object_val && ev.object_val) {
                    derived->object_val->exotic = ev.object_val->exotic;
                    register_ice_error_event(derived->object_val->exotic, std::move(brand));
                    return *derived;
                }
                if (ev.object_val) {
                    ev.object_val->prototype = realm.proto("RTCPeerConnectionIceErrorEvent");
                    register_ice_error_event(ev.object_val->exotic, std::move(brand));
                }
                return ev;
            },
            2,
            nullptr,
            nullptr,
        });
    });
}

void finish_webrtc_proto(JsObject* cell, const JsValue& ctor, const char* tag_name) {
    auto& ctor_slot = cell->properties.entry("constructor");
    ctor_slot.second = ctor;
    ctor_slot.setter.reset();
    ctor_slot.flags = PropertyMap::Hidden;

    auto& tag = cell->properties.entry("@@\x01toStringTag");
    tag.second = JsValue::make_string(tag_name);
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
}

void define_webrtc_accessor(JsObject* proto, const char* name, JsValue::NativeFn getter, JsValue::NativeFn setter) {
    std::string getter_name = std::string("get ") + name;
    std::string setter_name = std::string("set ") + name;
    JsValue getter_fn = js_make_native(getter_name.c_str(), 0, std::move(getter));
    JsValue setter_fn = js_make_native(setter_name.c_str(), 1, std::move(setter));
    getter_fn.mark_not_constructor();
    setter_fn.mark_not_constructor();
    dom::define_accessor_value(proto, name, getter_fn, setter_fn);
}

void define_pc_event_handler(JsObject* proto, const char* name, const char* type) {
    const std::string member = name;
    const std::string event_type = type;
    define_webrtc_accessor(
        proto, name,
        [member, event_type](const std::vector<JsValue>&) {
            require_pc_this(member.c_str());
            return dom::get_event_handler(dom::current_realm(), JsValue::current_this(), event_type);
        },
        [member, event_type](const std::vector<JsValue>& args) {
            require_pc_this(member.c_str());
            dom::set_event_handler(dom::current_realm(), JsValue::current_this(), event_type,
                                   args.empty() ? JsValue::make_undefined() : args[0]);
            return JsValue::make_undefined();
        });
}

void define_channel_event_handler(JsObject* proto, const char* name, const char* type) {
    const std::string member = name;
    const std::string event_type = type;
    define_webrtc_accessor(
        proto, name,
        [member, event_type](const std::vector<JsValue>&) {
            require_channel_this(member.c_str());
            return dom::get_event_handler(dom::current_realm(), JsValue::current_this(), event_type);
        },
        [member, event_type](const std::vector<JsValue>& args) {
            require_channel_this(member.c_str());
            dom::set_event_handler(dom::current_realm(), JsValue::current_this(), event_type,
                                   args.empty() ? JsValue::make_undefined() : args[0]);
            return JsValue::make_undefined();
        });
}

// ---------------------------------------------------------------------------
// ICE UDP host socket + RFC 8489 STUN engine
// ---------------------------------------------------------------------------

bool ensure_local_udp_bound(PeerConnectionState& pc) {
    if (pc.udp_fd >= 0) return true;
    int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags >= 0) (void)::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0);
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return false;
    }
    sockaddr_in bound{};
    socklen_t len = sizeof(bound);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&bound), &len) != 0) {
        ::close(fd);
        return false;
    }
    pc.udp_fd = fd;
    pc.local_port = ntohs(bound.sin_port);
    pc.local_mdns_host = random_uuid_v4_local();
    register_mdns_ipv4_host(pc.local_mdns_host, INADDR_LOOPBACK);
    return true;
}

void send_stun_checks(PeerConnectionState& pc) {
    if (pc.closed || pc.udp_fd < 0 || pc.local_ufrag.empty() ||
        pc.remote_ufrag.empty() || pc.remote_pwd.empty()) {
        return;
    }
    const std::string username = pc.remote_ufrag + ":" + pc.local_ufrag;
    constexpr uint32_t kHostPriority = 2113937151u; // (126 << 24) | (30 << 8) | 255
    for (const RemoteIceEndpoint& ep : pc.remote_endpoints) {
        if (ep.port == 0) continue;
        std::array<uint8_t, 12> txid = random_stun_txid();
        if (pc.sent_txids.size() >= 64u) {
            pc.sent_txids.erase(pc.sent_txids.begin());
        }
        pc.sent_txids.push_back(txid);
        std::vector<uint8_t> pkt = build_webrtc_stun_binding_request(
            txid, username, pc.remote_pwd, kHostPriority,
            pc.is_controlling, pc.tie_breaker, pc.is_controlling);
        sockaddr_in dst{};
        dst.sin_family = AF_INET;
        dst.sin_addr.s_addr = htonl(ep.ipv4_host);
        dst.sin_port = htons(ep.port);
        (void)::sendto(pc.udp_fd, pkt.data(), pkt.size(), 0,
                       reinterpret_cast<const sockaddr*>(&dst), sizeof(dst));
    }
}

// Returns true if a valid RFC 8489 STUN Binding Success Response verified our check.
bool drain_stun_socket(PeerConnectionState& pc) {
    if (pc.closed || pc.udp_fd < 0) return false;
    bool verified_response = false;
    uint8_t buf[2048];
    for (int iter = 0; iter < 1024; ++iter) {
        sockaddr_in peer{};
        socklen_t peer_len = sizeof(peer);
        ssize_t n = ::recvfrom(pc.udp_fd, buf, sizeof(buf), 0,
                               reinterpret_cast<sockaddr*>(&peer), &peer_len);
        if (n <= 0) break;
        const size_t pkt_len = static_cast<size_t>(n);
        if (pkt_len < 20u) continue;
        const uint16_t msg_type = read_be16(buf);

        if (msg_type == kStunBindingRequest && !pc.local_pwd.empty() && !pc.local_ufrag.empty()) {
            WebrtcParsedStunMessage req =
                parse_webrtc_stun_message(buf, pkt_len, pc.local_pwd);
            if (!req.valid) continue;
            const std::string expected_prefix = pc.local_ufrag + ":";
            if (req.username.compare(0, expected_prefix.size(), expected_prefix) != 0) continue;

            const uint32_t sender_ipv4 = ntohl(peer.sin_addr.s_addr);
            const uint16_t sender_port = ntohs(peer.sin_port);
            std::vector<uint8_t> resp = build_webrtc_stun_binding_response(
                req.transaction_id, pc.local_pwd, sender_ipv4, sender_port);
            (void)::sendto(pc.udp_fd, resp.data(), resp.size(), 0,
                           reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));

            // RFC 8445 §7.3.1.3 peer-reflexive learning: remember sender if new.
            bool known = false;
            for (const RemoteIceEndpoint& ep : pc.remote_endpoints) {
                if (ep.ipv4_host == sender_ipv4 && ep.port == sender_port) {
                    known = true;
                    break;
                }
            }
            if (!known && sender_port != 0 && pc.remote_endpoints.size() < 32u) {
                pc.remote_endpoints.push_back({sender_ipv4, sender_port, req.priority});
            }
        } else if (msg_type == kStunBindingSuccessResponse && !pc.remote_pwd.empty()) {
            WebrtcParsedStunMessage resp =
                parse_webrtc_stun_message(buf, pkt_len, pc.remote_pwd);
            if (!resp.valid) continue;
            bool tx_match = false;
            for (const auto& tx : pc.sent_txids) {
                if (tx == resp.transaction_id) {
                    tx_match = true;
                    break;
                }
            }
            if (tx_match) verified_response = true;
        }
    }
    return verified_response;
}

void schedule_ice_pump_step(uint64_t realm_id, const std::shared_ptr<PeerConnectionState>& pc,
                            const JsValue& self, uint64_t gen, int step) {
    if (pc->closed || gen != pc->ice_generation) {
        pc->ice_pump_active = false;
        return;
    }
    std::vector<JsRootSet> roots = {js_roots({self})};
    auto run_step = [realm_id, pc, self, gen, step]() {
        dom::Realm* r = dom::find_realm(realm_id);
        if (!r || !r->alive || pc->closed || gen != pc->ice_generation) {
            pc->ice_pump_active = false;
            return;
        }
        JsIntrinsics* prev = &JsIntrinsics::get();
        if (r->intrinsics) JsIntrinsics::set_current(r->intrinsics);
        struct Restore {
            JsIntrinsics* p;
            ~Restore() { JsIntrinsics::set_current(p); }
        } guard{prev};
        JsScriptScope scope;

        if (pc->ice_connection_state == "new" && !pc->remote_endpoints.empty() &&
            !pc->remote_ufrag.empty() && !pc->remote_pwd.empty()) {
            pc->ice_connection_state = "checking";
            dom::fire(*r, self, "iceconnectionstatechange");
            if (pc->closed || gen != pc->ice_generation) {
                pc->ice_pump_active = false;
                return;
            }
            if (pc->connection_state == "new") {
                pc->connection_state = "connecting";
                dom::fire(*r, self, "connectionstatechange");
                if (pc->closed || gen != pc->ice_generation) {
                    pc->ice_pump_active = false;
                    return;
                }
            }
        }

        if (step == 0 || (step % 2 == 0 && pc->ice_connection_state == "checking")) {
            send_stun_checks(*pc);
        }

        const bool got_valid_response = drain_stun_socket(*pc);
        if (got_valid_response && pc->ice_connection_state != "connected" && !pc->closed) {
            pc->ice_connection_state = "connected";
            dom::fire(*r, self, "iceconnectionstatechange");
        }

        if (pc->closed || gen != pc->ice_generation) {
            pc->ice_pump_active = false;
            return;
        }

        // One final reply-drain turn after connected ensures our peer also receives any reply.
        if (pc->ice_connection_state == "connected") {
            pc->ice_pump_active = false;
            return;
        }

        if (step + 1 < 16) {
            schedule_ice_pump_step(realm_id, pc, self, gen, step + 1);
        } else {
            pc->ice_pump_active = false;
        }
    };

    if (step < 5) {
        EventLoop::default_loop().post_task(std::move(run_step), std::move(roots));
    } else {
        EventLoop::default_loop().set_timeout(std::move(run_step), 5, std::move(roots));
    }
}

void maybe_kick_ice_connectivity(dom::Realm& realm,
                                 const std::shared_ptr<PeerConnectionState>& pc,
                                 const JsValue& self) {
    if (pc->closed || pc->udp_fd < 0 || pc->local_ufrag.empty() ||
        pc->remote_ufrag.empty() || pc->remote_pwd.empty() ||
        pc->remote_endpoints.empty()) {
        return;
    }
    if (pc->ice_pump_active) {
        // Send an immediate check for any newly added candidate while the pump is already live,
        // and reset the pump generation so fresh candidates get a full check window.
        ++pc->ice_generation;
    }
    pc->ice_pump_active = true;
    schedule_ice_pump_step(realm.id, pc, self, pc->ice_generation, 0);
}

bool add_remote_endpoint_from_parsed(PeerConnectionState& pc,
                                     const WebrtcParsedIceCandidate& parsed) {
    if (!parsed.valid || parsed.protocol != "udp" || parsed.port == 0) return false;
    std::optional<uint32_t> ipv4 = resolve_candidate_ipv4_host(parsed.raw_address);
    if (!ipv4.has_value()) return false;
    for (const RemoteIceEndpoint& existing : pc.remote_endpoints) {
        if (existing.ipv4_host == *ipv4 && existing.port == parsed.port) return true;
    }
    if (pc.remote_endpoints.size() >= 64u) {
        pc.remote_endpoints.erase(pc.remote_endpoints.begin());
    }
    pc.remote_endpoints.push_back({*ipv4, parsed.port, parsed.priority});
    return true;
}

void update_remote_ice_from_sdp(dom::Realm& realm,
                                const std::shared_ptr<PeerConnectionState>& pc,
                                const JsValue& self,
                                const Sdp& parsed_remote) {
    for (const SdpSection& sec : parsed_remote.sections) {
        if (sec.port != 0 && sec.media == "application") {
            if (!pc->remote_ufrag.empty() && pc->remote_ufrag != sec.ice_ufrag) {
                pc->remote_endpoints.clear();
                pc->sent_txids.clear();
                ++pc->ice_generation;
                pc->ice_pump_active = false;
                if (!pc->closed) pc->ice_connection_state = "new";
            }
            pc->remote_ufrag = sec.ice_ufrag;
            pc->remote_pwd = sec.ice_pwd;
            for (const std::string& cand_attr : sec.candidates) {
                WebrtcParsedIceCandidate c = parse_webrtc_ice_candidate(cand_attr);
                (void)add_remote_endpoint_from_parsed(*pc, c);
            }
            break;
        }
    }
    maybe_kick_ice_connectivity(realm, pc, self);
}

void start_local_gathering_if_needed(dom::Realm& realm,
                                     const std::shared_ptr<PeerConnectionState>& pc,
                                     const JsValue& self,
                                     const Sdp& parsed_local,
                                     const std::string& desc_type) {
    const SdpSection* active_sec = nullptr;
    size_t active_idx = 0;
    for (size_t i = 0; i < parsed_local.sections.size(); ++i) {
        if (parsed_local.sections[i].port != 0 && parsed_local.sections[i].media == "application") {
            active_sec = &parsed_local.sections[i];
            active_idx = i;
            break;
        }
    }
    if (!active_sec) return;

    pc->is_controlling = (desc_type == "offer");
    const bool same_credentials = (!pc->gathered_ufrag.empty() &&
                                   pc->gathered_ufrag == active_sec->ice_ufrag &&
                                   pc->local_pwd == active_sec->ice_pwd &&
                                   pc->udp_fd >= 0);
    pc->local_ufrag = active_sec->ice_ufrag;
    pc->local_pwd = active_sec->ice_pwd;
    pc->local_mid = active_sec->mid;
    pc->local_mline_index = static_cast<uint16_t>(active_idx);

    if (!same_credentials) {
        pc->close_transport();
        if (!ensure_local_udp_bound(*pc)) return;
        pc->gathered_ufrag = active_sec->ice_ufrag;
        const uint64_t gen = ++pc->gather_generation;
        const uint64_t realm_id = realm.id;
        const std::string mid = pc->local_mid;
        const uint16_t mline_idx = pc->local_mline_index;
        const std::string ufrag = pc->local_ufrag;
        const std::string mdns_host = pc->local_mdns_host;
        const uint16_t port = pc->local_port;
        const std::string foundation = pc->local_foundation;

        // Two-step task pipeline matching Chromium 158:
        //   sync after SLD: iceGatheringState === "new", localDescription.sdp === offer.sdp
        //   task 1: iceGatheringState -> "gathering", fire icegatheringstatechange
        //   task 2: append a=candidate to localDescription, fire icecandidate(host),
        //           iceGatheringState -> "complete", fire icegatheringstatechange,
        //           fire icecandidate(null)
        EventLoop::default_loop().post_task(
            [realm_id, pc, self, gen, active_idx, mid, mline_idx, ufrag, mdns_host, port, foundation]() {
                dom::Realm* r = dom::find_realm(realm_id);
                if (!r || !r->alive || pc->closed || gen != pc->gather_generation) return;
                {
                    JsIntrinsics* prev = &JsIntrinsics::get();
                    if (r->intrinsics) JsIntrinsics::set_current(r->intrinsics);
                    struct Restore {
                        JsIntrinsics* p;
                        ~Restore() { JsIntrinsics::set_current(p); }
                    } guard{prev};
                    JsScriptScope scope;
                    if (pc->ice_gathering_state != "gathering") {
                        pc->ice_gathering_state = "gathering";
                        dom::fire(*r, self, "icegatheringstatechange");
                    }
                }
                if (pc->closed || gen != pc->gather_generation) return;

                EventLoop::default_loop().post_task(
                    [realm_id, pc, self, gen, active_idx, mid, mline_idx, ufrag, mdns_host, port, foundation]() {
                        dom::Realm* r2 = dom::find_realm(realm_id);
                        if (!r2 || !r2->alive || pc->closed || gen != pc->gather_generation) return;
                        JsIntrinsics* prev = &JsIntrinsics::get();
                        if (r2->intrinsics) JsIntrinsics::set_current(r2->intrinsics);
                        struct Restore {
                            JsIntrinsics* p;
                            ~Restore() { JsIntrinsics::set_current(p); }
                        } guard{prev};
                        JsScriptScope scope;

                        const std::string cand_str =
                            "candidate:" + foundation + " 1 udp 2113937151 " + mdns_host + " " +
                            std::to_string(port) + " typ host generation 0 ufrag " + ufrag +
                            " network-cost 999";

                        StoredDescription* local_desc = pc->pending_local.has_value()
                            ? &*pc->pending_local
                            : (pc->current_local.has_value() ? &*pc->current_local : nullptr);
                        if (local_desc && local_desc->sdp.find(mdns_host) == std::string::npos) {
                            append_candidate_line_to_sdp_section(local_desc->sdp, active_idx, cand_str);
                        }

                        JsValue cand_obj = make_ice_candidate_value_for_realm(
                            realm_id, cand_str, mid, mline_idx, ufrag);
                        JsValue ev_host = make_ice_event_for_realm(*r2, cand_obj);
                        dom::dispatch(*r2, self, ev_host, /*trusted=*/true);
                        if (pc->closed || gen != pc->gather_generation) return;

                        pc->ice_gathering_state = "complete";
                        dom::fire(*r2, self, "icegatheringstatechange");
                        if (pc->closed || gen != pc->gather_generation) return;

                        JsValue ev_end = make_ice_event_for_realm(*r2, JsValue::make_null());
                        dom::dispatch(*r2, self, ev_end, /*trusted=*/true);
                    },
                    {js_roots({self})});
            },
            {js_roots({self})});
    }

    maybe_kick_ice_connectivity(realm, pc, self);
}

// ---------------------------------------------------------------------------
// RTCPeerConnection.prototype
// ---------------------------------------------------------------------------

void fire_signaling_state_change(dom::Realm& realm, const JsValue& instance) {
    dom::fire(realm, instance, "signalingstatechange");
}

bool is_valid_sdp_type(const std::string& type) {
    return type == "offer" || type == "answer" || type == "pranswer" || type == "rollback";
}

std::string require_remote_description_type(const JsValue& dict) {
    if (!webrtc_is_object_arg(dict)) {
        js_throw_type_error(
            "Failed to execute 'setRemoteDescription' on 'RTCPeerConnection': "
            "The provided value is not of type 'RTCSessionDescriptionInit'.");
    }
    JsValue type_value = dict_member(dict, "type");
    if (type_value.is_undefined()) {
        js_throw_type_error(
            "Failed to execute 'setRemoteDescription' on 'RTCPeerConnection': "
            "Failed to read the 'type' property from 'RTCSessionDescriptionInit': "
            "Required member is undefined.");
    }
    std::string type = dom::to_str(type_value);
    if (!is_valid_sdp_type(type)) {
        js_throw_type_error(
            "Failed to execute 'setRemoteDescription' on 'RTCPeerConnection': "
            "The provided value '" + type +
            "' is not a valid enum value of type RTCSdpType.");
    }
    return type;
}

std::string description_sdp_of(const JsValue& dict) {
    JsValue value = dict_member(dict, "sdp");
    if (value.is_undefined()) return std::string();
    return dom::to_str(value);
}

JsValue reject_dom_exception(dom::Realm& realm, const char* name, const std::string& message) {
    return Promise::make_rejected(dom::make_dom_exception(realm, name, message));
}

JsValue reject_type_error(const std::string& message) {
    return Promise::make_rejected(js_make_error(JsErrorKind::TypeError, message));
}

std::optional<bool> sdp_can_trickle(const Sdp& parsed) {
    if (parsed.sections.empty() && !parsed.has_trickle) return std::nullopt;
    return parsed.has_trickle;
}

bool sdp_matches_any_created(const std::string& candidate_text,
                             const std::vector<std::string>& created_list) {
    for (const std::string& item : created_list) {
        if (sdp_matches_created(candidate_text, item)) return true;
    }
    return false;
}

std::string create_offer_sdp(PeerConnectionState& pc) {
    std::string sdp = generate_sdp(pc, nullptr, "actpass", random_alnum(8), random_alnum(24),
                                   pc.fingerprint);
    pc.has_created_offer = true;
    pc.created_offer = sdp;
    pc.created_offers.push_back(sdp);
    return sdp;
}

bool create_answer_sdp(PeerConnectionState& pc, std::string& sdp_out, std::string& err_out) {
    if (!pc.pending_remote.has_value()) {
        err_out = "no pending remote offer";
        return false;
    }
    Sdp remote = parse_sdp(pc.pending_remote->sdp);
    if (!remote.syntax_ok) {
        err_out = remote.why;
        return false;
    }
    std::string remote_setup = "actpass";
    for (const SdpSection& section : remote.sections) {
        if (section.media == "application") {
            if (!section.setup.empty()) remote_setup = section.setup;
            break;
        }
    }
    sdp_out = generate_sdp(pc, &remote, answer_setup_for(remote_setup), random_alnum(8),
                           random_alnum(24), pc.fingerprint);
    pc.has_created_answer = true;
    pc.created_answer = sdp_out;
    pc.created_answers.push_back(sdp_out);
    return true;
}

JsValue make_webrtc_pc_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "localDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("localDescription getter");
        if (pc->pending_local.has_value()) {
            return make_session_description_value(pc->pending_local->type, pc->pending_local->sdp);
        }
        if (pc->current_local.has_value()) {
            return make_session_description_value(pc->current_local->type, pc->current_local->sdp);
        }
        return JsValue::make_null();
    });
    js_define_getter(cell, "pendingLocalDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("pendingLocalDescription getter");
        if (!pc->pending_local.has_value()) return JsValue::make_null();
        return make_session_description_value(pc->pending_local->type, pc->pending_local->sdp);
    });
    js_define_getter(cell, "currentLocalDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("currentLocalDescription getter");
        if (!pc->current_local.has_value()) return JsValue::make_null();
        return make_session_description_value(pc->current_local->type, pc->current_local->sdp);
    });
    js_define_getter(cell, "remoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("remoteDescription getter");
        if (pc->pending_remote.has_value()) {
            return make_session_description_value(pc->pending_remote->type, pc->pending_remote->sdp);
        }
        if (pc->current_remote.has_value()) {
            return make_session_description_value(pc->current_remote->type, pc->current_remote->sdp);
        }
        return JsValue::make_null();
    });
    js_define_getter(cell, "pendingRemoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("pendingRemoteDescription getter");
        if (!pc->pending_remote.has_value()) return JsValue::make_null();
        return make_session_description_value(pc->pending_remote->type, pc->pending_remote->sdp);
    });
    js_define_getter(cell, "currentRemoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("currentRemoteDescription getter");
        if (!pc->current_remote.has_value()) return JsValue::make_null();
        return make_session_description_value(pc->current_remote->type, pc->current_remote->sdp);
    });
    js_define_getter(cell, "canTrickleIceCandidates", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("canTrickleIceCandidates getter");
        const StoredDescription* remote = pc->pending_remote.has_value()
            ? &*pc->pending_remote
            : (pc->current_remote.has_value() ? &*pc->current_remote : nullptr);
        if (!remote || !remote->can_trickle.has_value()) return JsValue::make_null();
        return JsValue::make_boolean(*remote->can_trickle);
    });
    js_define_getter(cell, "signalingState", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("signalingState getter");
        return JsValue::make_string(pc->signaling_state);
    });
    js_define_getter(cell, "iceGatheringState", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("iceGatheringState getter");
        return JsValue::make_string(pc->ice_gathering_state);
    });
    js_define_getter(cell, "iceConnectionState", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("iceConnectionState getter");
        return JsValue::make_string(pc->ice_connection_state);
    });
    js_define_getter(cell, "connectionState", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("connectionState getter");
        return JsValue::make_string(pc->closed ? "closed" : pc->connection_state);
    });

    define_pc_event_handler(cell, "onsignalingstatechange", "signalingstatechange");
    define_pc_event_handler(cell, "onicecandidate", "icecandidate");
    define_pc_event_handler(cell, "onicecandidateerror", "icecandidateerror");
    define_pc_event_handler(cell, "oniceconnectionstatechange", "iceconnectionstatechange");
    define_pc_event_handler(cell, "onicegatheringstatechange", "icegatheringstatechange");
    define_pc_event_handler(cell, "onconnectionstatechange", "connectionstatechange");
    define_pc_event_handler(cell, "onnegotiationneeded", "negotiationneeded");
    define_pc_event_handler(cell, "ondatachannel", "datachannel");
    define_pc_event_handler(cell, "ontrack", "track");

    js_define_method(cell, "createOffer", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createOffer");
        dom::Realm& realm = dom::current_realm();
        if (pc->closed) {
            return reject_dom_exception(realm, "InvalidStateError", "RTCPeerConnection is closed.");
        }
        std::string sdp = create_offer_sdp(*pc);
        JsValue out = JsValue::make_object();
        out.define_property("type", JsValue::make_string("offer"), PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sdp), PropertyMap::Enumerable);
        return Promise::make_resolved(out);
    });

    js_define_method(cell, "createAnswer", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createAnswer");
        dom::Realm& realm = dom::current_realm();
        if (pc->closed) {
            return reject_dom_exception(realm, "InvalidStateError", "RTCPeerConnection is closed.");
        }
        if (pc->signaling_state != "have-remote-offer" && pc->signaling_state != "have-local-pranswer") {
            return reject_dom_exception(
                realm, "InvalidStateError",
                "PeerConnection cannot create an answer in a state other than have-remote-offer or have-local-pranswer.");
        }
        std::string sdp, why;
        if (!create_answer_sdp(*pc, sdp, why)) {
            return reject_dom_exception(realm, "OperationError",
                                        "Failed to create answer: " + why);
        }
        JsValue out = JsValue::make_object();
        out.define_property("type", JsValue::make_string("answer"), PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sdp), PropertyMap::Enumerable);
        return Promise::make_resolved(out);
    });

    js_define_method(cell, "setLocalDescription", 0, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("setLocalDescription");
        JsValue self = JsValue::current_this();
        dom::Realm& realm = dom::current_realm();

        JsValue dict = args.empty() ? JsValue::make_undefined() : args[0];
        bool has_explicit_type = false;
        std::string type;
        std::string sdp;
        if (!dict.is_nullish()) {
            if (!webrtc_is_object_arg(dict)) {
                js_throw_type_error(
                    "Failed to execute 'setLocalDescription' on 'RTCPeerConnection': "
                    "The provided value is not of type 'RTCLocalSessionDescriptionInit'.");
            }
            JsValue type_val = dict_member(dict, "type");
            if (!type_val.is_undefined()) {
                type = dom::to_str(type_val);
                if (!is_valid_sdp_type(type)) {
                    js_throw_type_error(
                        "Failed to execute 'setLocalDescription' on 'RTCPeerConnection': "
                        "The provided value '" + type +
                        "' is not a valid enum value of type RTCSdpType.");
                }
                has_explicit_type = true;
            }
            sdp = description_sdp_of(dict);
        }

        if (pc->closed) {
            return reject_dom_exception(realm, "InvalidStateError", "RTCPeerConnection is closed.");
        }

        if (!has_explicit_type) {
            if (pc->signaling_state == "have-remote-offer" || pc->signaling_state == "have-local-pranswer") {
                type = "answer";
            } else {
                type = "offer";
            }
        }

        if (type == "rollback") {
            if (pc->signaling_state != "have-local-offer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot roll back local description in signaling state " + pc->signaling_state + ".");
            }
            pc->pending_local.reset();
            ++pc->gather_generation;
            if (!pc->current_local.has_value()) {
                pc->close_transport();
                pc->gathered_ufrag.clear();
                pc->local_ufrag.clear();
                pc->local_pwd.clear();
                pc->ice_gathering_state = "new";
            }
            pc->signaling_state = "stable";
            fire_signaling_state_change(realm, self);
            return Promise::make_resolved(JsValue::make_undefined());
        }

        if (sdp.empty()) {
            if (!has_explicit_type) {
                if (type == "offer") {
                    if (pc->signaling_state != "stable" && pc->signaling_state != "have-local-offer") {
                        return reject_dom_exception(
                            realm, "InvalidStateError",
                            "Cannot set local offer in signaling state " + pc->signaling_state + ".");
                    }
                    sdp = create_offer_sdp(*pc);
                } else {
                    std::string why;
                    if (!create_answer_sdp(*pc, sdp, why)) {
                        return reject_dom_exception(realm, "OperationError",
                                                    "Failed to create implicit answer: " + why);
                    }
                }
            } else if (type == "offer") {
                if (!pc->has_created_offer) {
                    if (pc->signaling_state != "stable" && pc->signaling_state != "have-local-offer") {
                        return reject_dom_exception(
                            realm, "InvalidStateError",
                            "Cannot set local offer in signaling state " + pc->signaling_state + ".");
                    }
                    sdp = create_offer_sdp(*pc);
                } else {
                    sdp = pc->created_offer;
                }
            } else {
                if (!pc->has_created_answer) {
                    if (pc->signaling_state != "have-remote-offer" && pc->signaling_state != "have-local-pranswer") {
                        return reject_dom_exception(
                            realm, "InvalidStateError",
                            "Cannot set local " + type + " in signaling state " + pc->signaling_state + ".");
                    }
                    std::string why;
                    if (!create_answer_sdp(*pc, sdp, why)) {
                        return reject_dom_exception(realm, "OperationError",
                                                    "Failed to create answer: " + why);
                    }
                } else {
                    sdp = pc->created_answer;
                }
            }
        } else {
            if (type == "offer") {
                if (!sdp_matches_any_created(sdp, pc->created_offers)) {
                    return reject_dom_exception(
                        realm, "InvalidModificationError",
                        "Failed to execute 'setLocalDescription' on 'RTCPeerConnection': "
                        "The SDP does not match the previously generated offer.");
                }
            } else {
                if (!sdp_matches_any_created(sdp, pc->created_answers)) {
                    return reject_dom_exception(
                        realm, "InvalidModificationError",
                        "Failed to execute 'setLocalDescription' on 'RTCPeerConnection': "
                        "The SDP does not match the previously generated answer.");
                }
            }
        }

        const std::string previous = pc->signaling_state;
        Sdp parsed = parse_sdp(sdp);
        if (type == "offer") {
            if (previous != "stable" && previous != "have-local-offer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local offer in signaling state " + previous + ".");
            }
            pc->pending_local = StoredDescription{"offer", sdp, sdp_can_trickle(parsed)};
            pc->signaling_state = "have-local-offer";
        } else if (type == "pranswer") {
            if (previous != "have-remote-offer" && previous != "have-local-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local pranswer in signaling state " + previous + ".");
            }
            pc->pending_local = StoredDescription{"pranswer", sdp, sdp_can_trickle(parsed)};
            pc->signaling_state = "have-local-pranswer";
        } else {
            if (previous != "have-remote-offer" && previous != "have-local-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local answer in signaling state " + previous + ".");
            }
            pc->current_local = StoredDescription{"answer", sdp, sdp_can_trickle(parsed)};
            pc->current_remote = pc->pending_remote;
            pc->pending_local.reset();
            pc->pending_remote.reset();
            pc->signaling_state = "stable";
        }

        if (pc->signaling_state != previous) {
            fire_signaling_state_change(realm, self);
        }
        if (!pc->closed) {
            start_local_gathering_if_needed(realm, pc, self, parsed, type);
        }
        return Promise::make_resolved(JsValue::make_undefined());
    });

    js_define_method(cell, "setRemoteDescription", 1, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("setRemoteDescription");
        JsValue self = JsValue::current_this();
        dom::Realm& realm = dom::current_realm();

        JsValue dict = args.empty() ? JsValue::make_undefined() : args[0];
        std::string type = require_remote_description_type(dict);
        std::string sdp = description_sdp_of(dict);

        if (pc->closed) {
            return reject_dom_exception(realm, "InvalidStateError", "RTCPeerConnection is closed.");
        }

        if (type == "rollback") {
            if (pc->signaling_state != "have-remote-offer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot roll back remote description in signaling state " + pc->signaling_state + ".");
            }
            pc->pending_remote.reset();
            if (!pc->current_remote.has_value()) {
                pc->remote_ufrag.clear();
                pc->remote_pwd.clear();
                pc->remote_endpoints.clear();
                ++pc->ice_generation;
                pc->ice_pump_active = false;
            }
            pc->signaling_state = "stable";
            fire_signaling_state_change(realm, self);
            return Promise::make_resolved(JsValue::make_undefined());
        }

        Sdp parsed = parse_sdp(sdp);
        if (!parsed.syntax_ok) {
            return reject_dom_exception(
                realm, "OperationError",
                "Failed to execute 'setRemoteDescription' on 'RTCPeerConnection': "
                "Failed to parse SessionDescription. " + parsed.why);
        }
        if (!parsed.content_ok) {
            return reject_dom_exception(
                realm, "InvalidAccessError",
                "Failed to set remote " + type + " sdp: " + parsed.why);
        }

        const std::optional<bool> trickle = sdp_can_trickle(parsed);
        if (type == "offer") {
            if (pc->signaling_state != "stable" &&
                pc->signaling_state != "have-remote-offer" &&
                pc->signaling_state != "have-local-offer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set remote offer in signaling state " + pc->signaling_state + ".");
            }
            if (pc->signaling_state == "have-local-offer") {
                pc->pending_local.reset();
                ++pc->gather_generation;
                if (!pc->current_local.has_value()) {
                    pc->close_transport();
                    pc->gathered_ufrag.clear();
                    pc->local_ufrag.clear();
                    pc->local_pwd.clear();
                    pc->ice_gathering_state = "new";
                }
                pc->signaling_state = "stable";
                fire_signaling_state_change(realm, self);
                if (pc->closed) {
                    return reject_dom_exception(realm, "InvalidStateError", "RTCPeerConnection is closed.");
                }
            }
            const std::string previous = pc->signaling_state;
            pc->pending_remote = StoredDescription{"offer", sdp, trickle};
            pc->signaling_state = "have-remote-offer";
            if (pc->signaling_state != previous) {
                fire_signaling_state_change(realm, self);
            }
            if (!pc->closed) {
                update_remote_ice_from_sdp(realm, pc, self, parsed);
            }
            return Promise::make_resolved(JsValue::make_undefined());
        }

        const std::string previous = pc->signaling_state;
        if (type == "pranswer") {
            if (previous != "have-local-offer" && previous != "have-remote-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set remote pranswer in signaling state " + previous + ".");
            }
            pc->pending_remote = StoredDescription{"pranswer", sdp, trickle};
            pc->signaling_state = "have-remote-pranswer";
        } else {
            if (previous != "have-local-offer" && previous != "have-remote-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set remote answer in signaling state " + previous + ".");
            }
            pc->current_remote = StoredDescription{"answer", sdp, trickle};
            pc->current_local = pc->pending_local;
            pc->pending_local.reset();
            pc->pending_remote.reset();
            pc->signaling_state = "stable";
        }

        if (pc->signaling_state != previous) {
            fire_signaling_state_change(realm, self);
        }
        if (!pc->closed) {
            update_remote_ice_from_sdp(realm, pc, self, parsed);
        }
        return Promise::make_resolved(JsValue::make_undefined());
    });

    js_define_method(cell, "addIceCandidate", 0, [](const std::vector<JsValue>& args) -> JsValue {
        JsValue self = JsValue::current_this();
        std::shared_ptr<PeerConnectionState> pc = pc_of(self);
        if (!pc) {
            return reject_type_error(
                "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': Illegal invocation");
        }
        dom::Realm& realm = dom::current_realm();

        bool is_null_or_empty = true;
        std::string cand_str;
        bool has_sdp_mid = false;
        std::string sdp_mid;
        bool has_sdp_mline_index = false;
        uint16_t sdp_mline_index = 0;

        if (!args.empty() && !args[0].is_nullish()) {
            if (!webrtc_is_object_arg(args[0])) {
                return reject_type_error(
                    "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                    "The provided value is not of type 'RTCIceCandidateInit'.");
            }
            if (std::shared_ptr<IceCandidateExotic> exotic = candidate_of(args[0])) {
                cand_str = exotic->candidate;
                has_sdp_mid = exotic->has_sdp_mid;
                sdp_mid = exotic->sdp_mid;
                has_sdp_mline_index = exotic->has_sdp_mline_index;
                sdp_mline_index = exotic->sdp_mline_index;
            } else {
                JsValue thrown;
                if (!js_capture_throw([&]() {
                        JsValue cand_val = dict_member(args[0], "candidate");
                        if (!cand_val.is_undefined()) cand_str = dom::to_str(cand_val);
                        JsValue mid_val = dict_member(args[0], "sdpMid");
                        if (!mid_val.is_nullish()) {
                            has_sdp_mid = true;
                            sdp_mid = dom::to_str(mid_val);
                        }
                        JsValue idx_val = dict_member(args[0], "sdpMLineIndex");
                        if (!idx_val.is_nullish()) {
                            has_sdp_mline_index = true;
                            sdp_mline_index = webrtc_to_uint16(idx_val);
                        }
                    }, thrown)) {
                    return Promise::make_rejected(thrown);
                }
            }
            is_null_or_empty = cand_str.empty();
        }

        if (pc->closed) {
            return reject_dom_exception(
                realm, "InvalidStateError",
                "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                "The RTCPeerConnection's signalingState is 'closed'.");
        }

        if (is_null_or_empty) {
            return Promise::make_resolved(JsValue::make_undefined());
        }

        if (!has_sdp_mid && !has_sdp_mline_index) {
            return reject_type_error(
                "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                "Candidate missing values for both sdpMid and sdpMLineIndex");
        }

        StoredDescription* remote_desc = pc->pending_remote.has_value()
            ? &*pc->pending_remote
            : (pc->current_remote.has_value() ? &*pc->current_remote : nullptr);
        if (!remote_desc) {
            return reject_dom_exception(
                realm, "InvalidStateError",
                "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                "The remote description was null.");
        }

        Sdp parsed_remote = parse_sdp(remote_desc->sdp);
        size_t target_idx = static_cast<size_t>(-1);
        if (has_sdp_mid) {
            for (size_t i = 0; i < parsed_remote.sections.size(); ++i) {
                if (parsed_remote.sections[i].mid == sdp_mid) {
                    target_idx = i;
                    break;
                }
            }
            if (target_idx == static_cast<size_t>(-1)) {
                return reject_dom_exception(
                    realm, "OperationError",
                    "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                    "The specified sdpMid does not match any media description.");
            }
        } else {
            if (sdp_mline_index >= parsed_remote.sections.size()) {
                return reject_dom_exception(
                    realm, "OperationError",
                    "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                    "The specified sdpMLineIndex is out of range.");
            }
            target_idx = sdp_mline_index;
        }

        WebrtcParsedIceCandidate parsed_cand = parse_webrtc_ice_candidate(cand_str);
        if (!parsed_cand.valid) {
            return reject_dom_exception(
                realm, "OperationError",
                "Failed to execute 'addIceCandidate' on 'RTCPeerConnection': "
                "Error processing ICE candidate.");
        }

        append_candidate_line_to_sdp_section(
            remote_desc->sdp, target_idx, parsed_cand.normalized_attribute);
        (void)add_remote_endpoint_from_parsed(*pc, parsed_cand);
        maybe_kick_ice_connectivity(realm, pc, self);
        return Promise::make_resolved(JsValue::make_undefined());
    });

    js_define_method(cell, "createDataChannel", 1, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createDataChannel");
        dom::Realm& realm = dom::current_realm();
        if (args.empty()) {
            js_throw_type_error(
                "Failed to execute 'createDataChannel' on 'RTCPeerConnection': "
                "1 argument required, but only 0 present.");
        }
        std::string label = dom::to_str(args[0]);
        auto dc = std::make_shared<DataChannelState>();
        dc->label = std::move(label);
        if (args.size() >= 2 && !args[1].is_nullish()) {
            if (!webrtc_is_object_arg(args[1])) {
                js_throw_type_error(
                    "Failed to execute 'createDataChannel' on 'RTCPeerConnection': "
                    "The provided value is not of type 'RTCDataChannelInit'.");
            }
            JsValue opts = args[1];
            if (dict_has(opts, "ordered")) dc->ordered = dict_member(opts, "ordered").is_truthy();
            if (dict_has(opts, "protocol")) dc->protocol = dom::to_str(dict_member(opts, "protocol"));
            if (dict_has(opts, "negotiated")) dc->negotiated = dict_member(opts, "negotiated").is_truthy();
            if (dict_has(opts, "maxPacketLifeTime")) {
                dc->has_max_packet_life_time = true;
                dc->max_packet_life_time = js_to_number(dict_member(opts, "maxPacketLifeTime"));
            }
            if (dict_has(opts, "maxRetransmits")) {
                dc->has_max_retransmits = true;
                dc->max_retransmits = js_to_number(dict_member(opts, "maxRetransmits"));
            }
            if (dict_has(opts, "id")) {
                dc->has_id = true;
                dc->id = js_to_number(dict_member(opts, "id"));
            }
        }
        if (pc->closed) {
            dom::throw_dom(realm, "InvalidStateError",
                           "Failed to execute 'createDataChannel' on 'RTCPeerConnection': "
                           "The RTCPeerConnection's signalingState is 'closed'.");
        }
        if (dc->has_max_packet_life_time && dc->has_max_retransmits) {
            js_throw_type_error(
                "Failed to execute 'createDataChannel' on 'RTCPeerConnection': "
                "Both maxPacketLifeTime and maxRetransmits cannot be specified.");
        }
        if (dc->negotiated && !dc->has_id) {
            js_throw_type_error(
                "Failed to execute 'createDataChannel' on 'RTCPeerConnection': "
                "RTCDataChannel must have an id if negotiated is true.");
        }
        pc->channels.push_back(*dc);
        auto exotic = std::make_shared<DataChannelExotic>();
        exotic->dc = std::move(dc);
        return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::channel), std::move(exotic));
    });

    js_define_method(cell, "close", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("close");
        if (pc->closed) return JsValue::make_undefined();
        pc->closed = true;
        ++pc->gather_generation;
        ++pc->ice_generation;
        pc->close_transport();
        pc->signaling_state = "closed";
        pc->ice_connection_state = "closed";
        pc->connection_state = "closed";
        return JsValue::make_undefined();
    });

    finish_webrtc_proto(cell, ctor, "RTCPeerConnection");
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCSessionDescription.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_sd_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "type", [](const std::vector<JsValue>&) {
        std::shared_ptr<SessionDescriptionExotic> sd = require_sd_this("type getter");
        return sd->has_type ? JsValue::make_string(sd->type) : JsValue::make_null();
    });
    js_define_getter(cell, "sdp", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_sd_this("sdp getter")->sdp);
    });
    js_define_method(cell, "toJSON", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<SessionDescriptionExotic> sd = require_sd_this("toJSON");
        JsValue out = JsValue::make_object();
        out.define_property("type", sd->has_type ? JsValue::make_string(sd->type) : JsValue::make_null(),
                            PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sd->sdp), PropertyMap::Enumerable);
        return out;
    });
    finish_webrtc_proto(cell, ctor, "RTCSessionDescription");
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCIceCandidate.prototype (18 own properties matching Chromium 158)
// ---------------------------------------------------------------------------

JsValue make_webrtc_candidate_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "candidate", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_candidate_this("candidate getter")->candidate);
    });
    js_define_getter(cell, "sdpMid", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("sdpMid getter");
        return c->has_sdp_mid ? JsValue::make_string(c->sdp_mid) : JsValue::make_null();
    });
    js_define_getter(cell, "sdpMLineIndex", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("sdpMLineIndex getter");
        return c->has_sdp_mline_index ? JsValue::make_number(c->sdp_mline_index) : JsValue::make_null();
    });
    js_define_getter(cell, "foundation", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("foundation getter");
        return c->parsed.valid ? JsValue::make_string(c->parsed.foundation) : JsValue::make_null();
    });
    js_define_getter(cell, "component", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("component getter");
        return (c->parsed.valid && c->parsed.has_component)
            ? JsValue::make_string(c->parsed.component)
            : JsValue::make_null();
    });
    js_define_getter(cell, "priority", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("priority getter");
        return c->parsed.valid ? JsValue::make_number(c->parsed.priority) : JsValue::make_null();
    });
    js_define_getter(cell, "address", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("address getter");
        return c->parsed.valid ? JsValue::make_string(c->parsed.address) : JsValue::make_null();
    });
    js_define_getter(cell, "protocol", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("protocol getter");
        return c->parsed.valid ? JsValue::make_string(c->parsed.protocol) : JsValue::make_null();
    });
    js_define_getter(cell, "port", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("port getter");
        return c->parsed.valid ? JsValue::make_number(c->parsed.port) : JsValue::make_null();
    });
    js_define_getter(cell, "type", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("type getter");
        return c->parsed.valid ? JsValue::make_string(c->parsed.type) : JsValue::make_null();
    });
    js_define_getter(cell, "tcpType", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("tcpType getter");
        return (c->parsed.valid && c->parsed.has_tcp_type)
            ? JsValue::make_string(c->parsed.tcp_type)
            : JsValue::make_null();
    });
    js_define_getter(cell, "relatedAddress", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("relatedAddress getter");
        return (c->parsed.valid && c->parsed.has_related_address)
            ? JsValue::make_string(c->parsed.related_address)
            : JsValue::make_null();
    });
    js_define_getter(cell, "relatedPort", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("relatedPort getter");
        return (c->parsed.valid && c->parsed.has_related_port)
            ? JsValue::make_number(c->parsed.related_port)
            : JsValue::make_null();
    });
    js_define_getter(cell, "usernameFragment", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("usernameFragment getter");
        return c->has_username_fragment ? JsValue::make_string(c->username_fragment) : JsValue::make_null();
    });
    js_define_getter(cell, "relayProtocol", [](const std::vector<JsValue>&) {
        require_candidate_this("relayProtocol getter");
        return JsValue::make_null();
    });
    js_define_getter(cell, "url", [](const std::vector<JsValue>&) {
        require_candidate_this("url getter");
        return JsValue::make_null();
    });
    js_define_method(cell, "toJSON", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<IceCandidateExotic> c = require_candidate_this("toJSON");
        JsValue out = JsValue::make_object();
        out.define_property("candidate", JsValue::make_string(c->candidate), PropertyMap::Enumerable);
        out.define_property("sdpMid",
                            JsValue::make_string(c->has_sdp_mid ? c->sdp_mid : std::string()),
                            PropertyMap::Enumerable);
        if (c->has_sdp_mline_index) {
            out.define_property("sdpMLineIndex", JsValue::make_number(c->sdp_mline_index),
                                PropertyMap::Enumerable);
        }
        out.define_property(
            "usernameFragment",
            JsValue::make_string(c->has_username_fragment ? c->username_fragment : std::string()),
            PropertyMap::Enumerable);
        return out;
    });
    finish_webrtc_proto(cell, ctor, "RTCIceCandidate");
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCDataChannel.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_channel_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "label", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_channel_this("label getter")->label);
    });
    js_define_getter(cell, "ordered", [](const std::vector<JsValue>&) {
        return JsValue::make_boolean(require_channel_this("ordered getter")->ordered);
    });
    js_define_getter(cell, "maxPacketLifeTime", [](const std::vector<JsValue>&) {
        std::shared_ptr<DataChannelState> dc = require_channel_this("maxPacketLifeTime getter");
        return dc->has_max_packet_life_time ? JsValue::make_number(dc->max_packet_life_time) : JsValue::make_null();
    });
    js_define_getter(cell, "maxRetransmits", [](const std::vector<JsValue>&) {
        std::shared_ptr<DataChannelState> dc = require_channel_this("maxRetransmits getter");
        return dc->has_max_retransmits ? JsValue::make_number(dc->max_retransmits) : JsValue::make_null();
    });
    js_define_getter(cell, "protocol", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_channel_this("protocol getter")->protocol);
    });
    js_define_getter(cell, "negotiated", [](const std::vector<JsValue>&) {
        return JsValue::make_boolean(require_channel_this("negotiated getter")->negotiated);
    });
    js_define_getter(cell, "id", [](const std::vector<JsValue>&) {
        std::shared_ptr<DataChannelState> dc = require_channel_this("id getter");
        return dc->has_id ? JsValue::make_number(dc->id) : JsValue::make_null();
    });
    js_define_getter(cell, "readyState", [](const std::vector<JsValue>&) {
        require_channel_this("readyState getter");
        return JsValue::make_string("connecting");
    });
    define_webrtc_accessor(
        cell, "binaryType",
        [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_channel_this("binaryType getter")->binary_type);
        },
        [](const std::vector<JsValue>& args) {
            std::shared_ptr<DataChannelState> dc = require_channel_this("binaryType setter");
            std::string value = args.empty() ? std::string() : webrtc_to_str(args[0]);
            if (value != "blob" && value != "arraybuffer") {
                dom::throw_dom(dom::current_realm(), "SyntaxError",
                               "Failed to set the 'binaryType' property on 'RTCDataChannel': the provided value '" +
                                   value + "' is not a valid enum value of type RTCDataChannelType.");
            }
            dc->binary_type = value;
            return JsValue::make_undefined();
        });

    define_channel_event_handler(cell, "onopen", "open");
    define_channel_event_handler(cell, "onbufferedamountlow", "bufferedamountlow");
    define_channel_event_handler(cell, "onerror", "error");
    define_channel_event_handler(cell, "onclosing", "closing");
    define_channel_event_handler(cell, "onclose", "close");
    define_channel_event_handler(cell, "onmessage", "message");

    finish_webrtc_proto(cell, ctor, "RTCDataChannel");
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCError.prototype & RTCErrorEvent.prototype
// ---------------------------------------------------------------------------

void make_webrtc_rtc_error_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "errorDetail", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_rtc_error_this("errorDetail")->error_detail);
    });
    js_define_getter(cell, "sdpLineNumber", [](const std::vector<JsValue>&) {
        std::shared_ptr<RtcErrorExotic> err = require_rtc_error_this("sdpLineNumber");
        return err->has_sdp_line_number ? JsValue::make_number(err->sdp_line_number) : JsValue::make_null();
    });
    js_define_getter(cell, "sctpCauseCode", [](const std::vector<JsValue>&) {
        std::shared_ptr<RtcErrorExotic> err = require_rtc_error_this("sctpCauseCode");
        return err->has_sctp_cause_code ? JsValue::make_number(err->sctp_cause_code) : JsValue::make_null();
    });
    js_define_getter(cell, "receivedAlert", [](const std::vector<JsValue>&) {
        std::shared_ptr<RtcErrorExotic> err = require_rtc_error_this("receivedAlert");
        return err->has_received_alert ? JsValue::make_number(err->received_alert) : JsValue::make_null();
    });
    js_define_getter(cell, "sentAlert", [](const std::vector<JsValue>&) {
        std::shared_ptr<RtcErrorExotic> err = require_rtc_error_this("sentAlert");
        return err->has_sent_alert ? JsValue::make_number(err->sent_alert) : JsValue::make_null();
    });
    js_define_getter(cell, "httpRequestStatusCode", [](const std::vector<JsValue>&) {
        std::shared_ptr<RtcErrorExotic> err = require_rtc_error_this("httpRequestStatusCode");
        return err->has_http_request_status_code
            ? JsValue::make_number(err->http_request_status_code)
            : JsValue::make_null();
    });
    finish_webrtc_proto(cell, ctor, "RTCError");
}

void make_webrtc_rtc_error_event_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "error", [](const std::vector<JsValue>&) {
        return require_rtc_error_event_error();
    });
    finish_webrtc_proto(cell, ctor, "RTCErrorEvent");
}

} // namespace

// ---------------------------------------------------------------------------
// Public RFC 8839 candidate & RFC 8489 STUN wire parsers / builders
// ---------------------------------------------------------------------------

WebrtcParsedIceCandidate parse_webrtc_ice_candidate(std::string_view input) {
    WebrtcParsedIceCandidate out;
    if (input.empty() || input.size() > 2048u) return out;
    for (char c : input) {
        if (c == '\r' || c == '\n' || c == '\0') return out;
    }

    std::string_view rest = input;
    if (rest.size() >= 12u && rest.compare(0, 12u, "a=candidate:") == 0) {
        rest.remove_prefix(2u);
    }
    if (rest.size() <= 10u || rest.compare(0, 10u, "candidate:") != 0) {
        return out;
    }

    std::string normalized(rest);
    std::string_view body = rest.substr(10u);
    if (body.empty() || body.front() == ' ' || body.back() == ' ') return out;

    std::vector<std::string_view> tokens;
    size_t pos = 0;
    while (pos < body.size()) {
        size_t sp = body.find(' ', pos);
        if (sp == pos) return out; // reject consecutive spaces
        if (sp == std::string_view::npos) {
            tokens.push_back(body.substr(pos));
            break;
        }
        tokens.push_back(body.substr(pos, sp - pos));
        pos = sp + 1u;
    }

    if (tokens.size() < 8u || ((tokens.size() - 8u) % 2u) != 0u) return out;

    // 0: foundation (1..32 ice-char)
    std::string_view foundation = tokens[0];
    if (foundation.empty() || foundation.size() > 32u) return out;
    for (char c : foundation) {
        if (!is_ice_char(c)) return out;
    }

    // 1: component-id (1..65535)
    uint32_t comp_id = 0;
    if (!parse_u32_decimal(tokens[1], 65535u, comp_id) || comp_id == 0u) return out;

    // 2: transport ("udp" or "tcp", case-insensitive)
    std::string proto = ascii_lower_str(tokens[2]);
    if (proto != "udp" && proto != "tcp") return out;

    // 3: priority (uint32)
    uint32_t priority = 0;
    if (!parse_u32_decimal(tokens[3], 4294967295u, priority)) return out;

    // 4: connection-address
    std::string display_addr, raw_addr;
    if (!normalize_candidate_address(tokens[4], display_addr, raw_addr)) return out;

    // 5: port (0..65535)
    uint32_t port = 0;
    if (!parse_u32_decimal(tokens[5], 65535u, port)) return out;

    // 6 & 7: "typ" <cand-type>
    if (tokens[6] != "typ") return out;
    std::string_view cand_type = tokens[7];
    if (cand_type != "host" && cand_type != "srflx" &&
        cand_type != "prflx" && cand_type != "relay") {
        return out;
    }

    bool has_raddr = false;
    std::string raddr_display;
    bool has_rport = false;
    uint16_t rport_val = 0;
    bool has_tcptype = false;
    std::string tcptype_val;
    std::string ufrag_val;

    for (size_t i = 8u; i < tokens.size(); i += 2u) {
        std::string_view k = tokens[i];
        std::string_view v = tokens[i + 1u];
        if (k.empty() || v.empty()) return out;
        if (k == "raddr") {
            std::string dummy_raw;
            if (!normalize_candidate_address(v, raddr_display, dummy_raw)) return out;
            has_raddr = true;
        } else if (k == "rport") {
            uint32_t rp = 0;
            if (!parse_u32_decimal(v, 65535u, rp)) return out;
            has_rport = true;
            rport_val = static_cast<uint16_t>(rp);
        } else if (k == "tcptype") {
            if (v != "active" && v != "passive" && v != "so") return out;
            has_tcptype = true;
            tcptype_val = std::string(v);
        } else if (k == "ufrag") {
            ufrag_val = std::string(v);
        }
    }

    out.valid = true;
    out.normalized_attribute = std::move(normalized);
    out.foundation = std::string(foundation);
    out.component_id = comp_id;
    if (comp_id == 1u) {
        out.has_component = true;
        out.component = "rtp";
    } else if (comp_id == 2u) {
        out.has_component = true;
        out.component = "rtcp";
    }
    out.protocol = std::move(proto);
    out.priority = priority;
    out.address = std::move(display_addr);
    out.raw_address = std::move(raw_addr);
    out.port = static_cast<uint16_t>(port);
    out.type = std::string(cand_type);
    out.has_tcp_type = has_tcptype;
    out.tcp_type = std::move(tcptype_val);
    out.has_related_address = has_raddr;
    out.related_address = std::move(raddr_display);
    out.has_related_port = has_rport;
    out.related_port = rport_val;
    out.ufrag = std::move(ufrag_val);
    return out;
}

std::vector<uint8_t> build_webrtc_stun_binding_request(
    const std::array<uint8_t, 12>& transaction_id,
    std::string_view username,
    std::string_view ice_pwd,
    uint32_t priority,
    bool controlling,
    uint64_t tie_breaker,
    bool use_candidate) {
    std::vector<uint8_t> pkt(20u, 0u);
    write_be16(pkt.data(), kStunBindingRequest);
    write_be32(pkt.data() + 4u, kStunMagicCookie);
    std::memcpy(pkt.data() + 8u, transaction_id.data(), 12u);

    append_stun_attr(pkt, kStunAttrUsername,
                     reinterpret_cast<const uint8_t*>(username.data()),
                     static_cast<uint16_t>(username.size()));

    uint8_t prio_bytes[4];
    write_be32(prio_bytes, priority);
    append_stun_attr(pkt, kStunAttrPriority, prio_bytes, 4u);

    uint8_t tie_bytes[8];
    write_be64(tie_bytes, tie_breaker);
    append_stun_attr(pkt, controlling ? kStunAttrIceControlling : kStunAttrIceControlled,
                     tie_bytes, 8u);

    if (controlling && use_candidate) {
        append_stun_attr(pkt, kStunAttrUseCandidate, nullptr, 0u);
    }

    finish_stun_integrity_and_fingerprint(pkt, ice_pwd);
    return pkt;
}

std::vector<uint8_t> build_webrtc_stun_binding_response(
    const std::array<uint8_t, 12>& transaction_id,
    std::string_view ice_pwd,
    uint32_t mapped_ipv4_host,
    uint16_t mapped_port) {
    std::vector<uint8_t> pkt(20u, 0u);
    write_be16(pkt.data(), kStunBindingSuccessResponse);
    write_be32(pkt.data() + 4u, kStunMagicCookie);
    std::memcpy(pkt.data() + 8u, transaction_id.data(), 12u);

    uint8_t xma[8]{};
    xma[0] = 0x00u;
    xma[1] = 0x01u; // IPv4 family
    write_be16(xma + 2u, static_cast<uint16_t>(mapped_port ^ (kStunMagicCookie >> 16)));
    write_be32(xma + 4u, mapped_ipv4_host ^ kStunMagicCookie);
    append_stun_attr(pkt, kStunAttrXorMappedAddress, xma, 8u);

    finish_stun_integrity_and_fingerprint(pkt, ice_pwd);
    return pkt;
}

WebrtcParsedStunMessage parse_webrtc_stun_message(
    const uint8_t* data, size_t len, std::string_view expected_ice_pwd) {
    WebrtcParsedStunMessage out;
    if (!data || len < 20u || len > 65535u || (len & 3u) != 0u) return out;
    if ((data[0] & 0xC0u) != 0u) return out; // RFC 8489 §5: top 2 bits must be 00

    const uint16_t msg_type = read_be16(data);
    const uint16_t msg_len = read_be16(data + 2u);
    if ((msg_len & 3u) != 0u || static_cast<size_t>(msg_len) + 20u != len) return out;
    if (read_be32(data + 4u) != kStunMagicCookie) return out;

    out.message_type = msg_type;
    std::memcpy(out.transaction_id.data(), data + 8u, 12u);

    bool saw_message_integrity = false;
    bool mi_valid = false;
    size_t pos = 20u;
    while (pos < len) {
        if (len - pos < 4u) return WebrtcParsedStunMessage{};
        const uint16_t attr_type = read_be16(data + pos);
        const uint16_t attr_len = read_be16(data + pos + 2u);
        const size_t padded_len = (static_cast<size_t>(attr_len) + 3u) & ~static_cast<size_t>(3u);
        if (len - pos - 4u < padded_len) return WebrtcParsedStunMessage{};
        const uint8_t* val = data + pos + 4u;
        const size_t next_pos = pos + 4u + padded_len;

        if (saw_message_integrity && attr_type != kStunAttrFingerprint) {
            // RFC 8489 §14.5: only FINGERPRINT may appear after MESSAGE-INTEGRITY.
            return WebrtcParsedStunMessage{};
        }

        if (attr_type == kStunAttrUsername) {
            if (attr_len > 513u) return WebrtcParsedStunMessage{};
            out.username.assign(reinterpret_cast<const char*>(val), attr_len);
        } else if (attr_type == kStunAttrPriority) {
            if (attr_len != 4u) return WebrtcParsedStunMessage{};
            out.has_priority = true;
            out.priority = read_be32(val);
        } else if (attr_type == kStunAttrIceControlling) {
            if (attr_len != 8u) return WebrtcParsedStunMessage{};
            out.is_controlling = true;
            out.tie_breaker = read_be64(val);
        } else if (attr_type == kStunAttrIceControlled) {
            if (attr_len != 8u) return WebrtcParsedStunMessage{};
            out.is_controlled = true;
            out.tie_breaker = read_be64(val);
        } else if (attr_type == kStunAttrUseCandidate) {
            if (attr_len != 0u) return WebrtcParsedStunMessage{};
            out.use_candidate = true;
        } else if (attr_type == kStunAttrXorMappedAddress) {
            if (attr_len < 4u) return WebrtcParsedStunMessage{};
            const uint8_t family = val[1];
            if (family == 0x01u) {
                if (attr_len != 8u) return WebrtcParsedStunMessage{};
                out.has_xor_mapped_ipv4 = true;
                out.xor_mapped_port =
                    static_cast<uint16_t>(read_be16(val + 2u) ^ (kStunMagicCookie >> 16));
                out.xor_mapped_ipv4_host = read_be32(val + 4u) ^ kStunMagicCookie;
            } else if (family == 0x02u) {
                if (attr_len != 20u) return WebrtcParsedStunMessage{};
            } else {
                return WebrtcParsedStunMessage{};
            }
        } else if (attr_type == kStunAttrMessageIntegrity) {
            if (attr_len != 20u || saw_message_integrity) return WebrtcParsedStunMessage{};
            saw_message_integrity = true;
            if (!expected_ice_pwd.empty()) {
                std::vector<uint8_t> prefix(data, data + pos);
                write_be16(prefix.data() + 2u, static_cast<uint16_t>((pos - 20u) + 24u));
                auto expected_hmac =
                    stun_hmac_sha1(expected_ice_pwd, prefix.data(), prefix.size());
                uint8_t diff = 0u;
                for (size_t i = 0; i < 20u; ++i) diff |= static_cast<uint8_t>(expected_hmac[i] ^ val[i]);
                mi_valid = (diff == 0u);
            }
        } else if (attr_type == kStunAttrFingerprint) {
            if (attr_len != 4u || next_pos != len) return WebrtcParsedStunMessage{};
            std::vector<uint8_t> prefix(data, data + pos);
            write_be16(prefix.data() + 2u, static_cast<uint16_t>((pos - 20u) + 8u));
            const uint32_t expected_fp =
                stun_crc32(prefix.data(), prefix.size()) ^ kStunFingerprintXor;
            if (read_be32(val) != expected_fp) return WebrtcParsedStunMessage{};
            out.has_fingerprint = true;
        } else if (attr_type < 0x8000u) {
            // Comprehension-required unknown attribute -> reject cleanly.
            return WebrtcParsedStunMessage{};
        }

        pos = next_pos;
    }

    if (!expected_ice_pwd.empty() && (!saw_message_integrity || !mi_valid)) {
        return WebrtcParsedStunMessage{};
    }

    out.valid = true;
    return out;
}

std::optional<uint32_t> resolve_webrtc_mdns_ipv4_host(std::string_view host) {
    std::lock_guard<std::mutex> lock(mdns_table_mutex());
    const auto& tbl = mdns_table();
    auto it = tbl.find(ascii_lower_str(host));
    if (it == tbl.end()) return std::nullopt;
    return it->second;
}

// ---------------------------------------------------------------------------
// The constructors, and the one function the realm install calls
// ---------------------------------------------------------------------------

WebrtcGlobals make_webrtc_globals() {
    WebrtcGlobals globals;
    dom::Realm& realm = dom::current_realm();

    JsObject* event_target_proto = realm.proto("EventTarget");
    JsValue event_target_ctor = realm.ctor("EventTarget");
    JsObject* dom_exception_proto = realm.proto("DOMException");
    JsValue dom_exception_ctor = realm.ctor("DOMException");
    JsObject* event_proto = realm.proto("Event");
    JsValue event_ctor = realm.ctor("Event");

    ensure_webrtc_dom_interfaces_registered();

    JsValue sd_proto = JsValue::make_object();
    JsValue candidate_proto = JsValue::make_object();
    JsValue channel_proto = JsValue::make_object();
    JsValue pc_proto = JsValue::make_object();
    JsValue error_proto = JsValue::make_object();
    JsValue error_event_proto = JsValue::make_object();

    if (channel_proto.object_val) channel_proto.object_val->prototype = event_target_proto;
    if (pc_proto.object_val) pc_proto.object_val->prototype = event_target_proto;
    if (error_proto.object_val) error_proto.object_val->prototype = dom_exception_proto;
    if (error_event_proto.object_val) error_event_proto.object_val->prototype = event_proto;

    // ---- RTCSessionDescription ----
    JsValue sd_ctor = js_make_native(
        "RTCSessionDescription", 0,
        [](const std::vector<JsValue>& args) -> JsValue {
            if (!JsValue::current_is_construct()) {
                js_throw_type_error(
                    "Class constructor RTCSessionDescription cannot be invoked without 'new'");
            }
            auto exotic = std::make_shared<SessionDescriptionExotic>();
            if (!args.empty() && !args[0].is_nullish()) {
                if (!webrtc_is_object_arg(args[0])) {
                    js_throw_type_error(
                        "Failed to construct 'RTCSessionDescription': "
                        "The provided value is not of type 'RTCSessionDescriptionInit'.");
                }
                JsValue type_val = dict_member(args[0], "type");
                if (!type_val.is_undefined()) {
                    std::string type = dom::to_str(type_val);
                    if (!is_valid_sdp_type(type)) {
                        js_throw_type_error(
                            "Failed to construct 'RTCSessionDescription': The provided value '" +
                            type + "' is not a valid enum value of type RTCSdpType.");
                    }
                    exotic->has_type = true;
                    exotic->type = std::move(type);
                }
                JsValue sdp_val = dict_member(args[0], "sdp");
                if (!sdp_val.is_undefined()) {
                    exotic->sdp = dom::to_str(sdp_val);
                }
            }
            return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::sd), std::move(exotic));
        });
    sd_ctor.set_payload_captured({sd_proto});
    sd_ctor.define_property("prototype", sd_proto, 0);
    make_webrtc_sd_proto(sd_proto.object_val, sd_ctor);

    // ---- RTCIceCandidate ----
    JsValue candidate_ctor = js_make_native(
        "RTCIceCandidate", 0,
        [](const std::vector<JsValue>& args) -> JsValue {
            if (!JsValue::current_is_construct()) {
                js_throw_type_error(
                    "Class constructor RTCIceCandidate cannot be invoked without 'new'");
            }
            if (args.empty() || !webrtc_is_object_arg(args[0])) {
                js_throw_type_error(
                    "Failed to construct 'RTCIceCandidate': 1st argument is not of type "
                    "'RTCIceCandidateInit'.");
            }
            JsValue dict = args[0];
            auto exotic = std::make_shared<IceCandidateExotic>();
            JsValue cand_val = dict_member(dict, "candidate");
            if (!cand_val.is_undefined()) {
                exotic->candidate = dom::to_str(cand_val);
            }
            JsValue mid = dict_member(dict, "sdpMid");
            if (!mid.is_nullish()) {
                exotic->has_sdp_mid = true;
                exotic->sdp_mid = dom::to_str(mid);
            }
            JsValue mline = dict_member(dict, "sdpMLineIndex");
            if (!mline.is_nullish()) {
                exotic->has_sdp_mline_index = true;
                exotic->sdp_mline_index = webrtc_to_uint16(mline);
            }
            JsValue ufrag = dict_member(dict, "usernameFragment");
            if (!ufrag.is_nullish()) {
                exotic->has_username_fragment = true;
                exotic->username_fragment = dom::to_str(ufrag);
            }
            if (!exotic->has_sdp_mid && !exotic->has_sdp_mline_index) {
                js_throw_type_error(
                    "Failed to construct 'RTCIceCandidate': sdpMid and sdpMLineIndex are both null.");
            }
            if (!exotic->candidate.empty()) {
                exotic->parsed = parse_webrtc_ice_candidate(exotic->candidate);
            }
            return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::candidate), std::move(exotic));
        });
    candidate_ctor.set_payload_captured({candidate_proto});
    candidate_ctor.define_property("prototype", candidate_proto, 0);
    make_webrtc_candidate_proto(candidate_proto.object_val, candidate_ctor);

    // ---- RTCDataChannel ----
    JsValue channel_ctor = js_make_native(
        "RTCDataChannel", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Failed to construct 'RTCDataChannel': Illegal constructor.");
        });
    channel_ctor.set_payload_captured(
        {channel_proto, pc_proto, sd_proto, candidate_proto, error_proto, error_event_proto});
    js_set_prototype(channel_ctor.function_cell(), event_target_ctor.as_prototype());
    channel_ctor.define_property("prototype", channel_proto, 0);
    make_webrtc_channel_proto(channel_proto.object_val, channel_ctor);

    // ---- RTCPeerConnection ----
    JsValue pc_ctor = js_make_native(
        "RTCPeerConnection", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            if (!JsValue::current_is_construct()) {
                js_throw_type_error(
                    "Class constructor RTCPeerConnection cannot be invoked without 'new'");
            }
            auto pc = std::make_shared<PeerConnectionState>();
            auto exotic = std::make_shared<PeerConnectionExotic>();
            exotic->pc = pc;
            return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::pc), std::move(exotic));
        });
    pc_ctor.set_payload_captured({pc_proto});
    js_set_prototype(pc_ctor.function_cell(), event_target_ctor.as_prototype());
    pc_ctor.define_property("prototype", pc_proto, 0);
    make_webrtc_pc_proto(pc_proto.object_val, pc_ctor);

    // ---- RTCError ----
    JsValue error_ctor = js_make_native(
        "RTCError", 1,
        [](const std::vector<JsValue>& args) -> JsValue {
            if (!JsValue::current_is_construct()) {
                js_throw_type_error("Failed to construct 'RTCError': Please use the 'new' operator.");
            }
            if (args.empty() || !webrtc_is_object_arg(args[0])) {
                js_throw_type_error(
                    "Failed to construct 'RTCError': 1st argument is not of type 'RTCErrorInit'.");
            }
            JsValue init = args[0];
            JsValue detail_val = dict_member(init, "errorDetail");
            if (detail_val.is_undefined()) {
                js_throw_type_error(
                    "Failed to construct 'RTCError': Failed to read the 'errorDetail' property from "
                    "'RTCErrorInit': Required member is undefined.");
            }
            std::string detail = dom::to_str(detail_val);
            if (!is_valid_rtc_error_detail(detail)) {
                js_throw_type_error(
                    "Failed to construct 'RTCError': The provided value '" + detail +
                    "' is not a valid enum value of type RTCErrorDetailType.");
            }

            auto exotic = std::make_shared<RtcErrorExotic>();
            exotic->error_detail = std::move(detail);

            JsValue http_val = dict_member(init, "httpRequestStatusCode");
            if (!http_val.is_undefined()) {
                exotic->has_http_request_status_code = true;
                exotic->http_request_status_code = dom::to_long(http_val);
            }
            JsValue recv_val = dict_member(init, "receivedAlert");
            if (!recv_val.is_undefined()) {
                exotic->has_received_alert = true;
                exotic->received_alert = dom::to_ulong(recv_val);
            }
            JsValue sctp_val = dict_member(init, "sctpCauseCode");
            if (!sctp_val.is_undefined()) {
                exotic->has_sctp_cause_code = true;
                exotic->sctp_cause_code = dom::to_long(sctp_val);
            }
            JsValue line_val = dict_member(init, "sdpLineNumber");
            if (!line_val.is_undefined()) {
                exotic->has_sdp_line_number = true;
                exotic->sdp_line_number = dom::to_long(line_val);
            }
            JsValue sent_val = dict_member(init, "sentAlert");
            if (!sent_val.is_undefined()) {
                exotic->has_sent_alert = true;
                exotic->sent_alert = dom::to_ulong(sent_val);
            }

            std::string message;
            if (args.size() >= 2 && !args[1].is_undefined()) {
                message = dom::to_str(args[1]);
            }

            JsValue err = dom::make_dom_exception_with_prototype(
                webrtc_proto(&WebrtcProtos::rtc_error), "OperationError", message);
            if (err.object_val) {
                err.object_val->exotic = std::move(exotic);
            }
            return err;
        });
    error_ctor.set_payload_captured({error_proto});
    js_set_prototype(error_ctor.function_cell(), dom_exception_ctor.as_prototype());
    error_ctor.define_property("prototype", error_proto, 0);
    make_webrtc_rtc_error_proto(error_proto.object_val, error_ctor);

    // ---- RTCErrorEvent ----
    JsValue error_event_ctor = js_make_native(
        "RTCErrorEvent", 2,
        [](const std::vector<JsValue>& args) -> JsValue {
            if (!JsValue::current_is_construct()) {
                js_throw_type_error("Failed to construct 'RTCErrorEvent': Please use the 'new' operator.");
            }
            if (args.size() < 2) {
                js_throw_type_error(
                    "Failed to construct 'RTCErrorEvent': 2 arguments required, but only " +
                    std::to_string(args.size()) + " present.");
            }
            std::string type = dom::to_str(args[0]);
            if (!webrtc_is_object_arg(args[1])) {
                js_throw_type_error(
                    "Failed to construct 'RTCErrorEvent': parameter 2 is not of type 'RTCErrorEventInit'.");
            }
            JsValue init = args[1];
            bool bubbles = dict_has(init, "bubbles") && dict_member(init, "bubbles").is_truthy();
            bool cancelable = dict_has(init, "cancelable") && dict_member(init, "cancelable").is_truthy();
            bool composed = dict_has(init, "composed") && dict_member(init, "composed").is_truthy();
            JsValue err_val = dict_member(init, "error");
            if (!rtc_error_of(err_val) || !err_val.object_val) {
                js_throw_type_error(
                    "Failed to construct 'RTCErrorEvent': Failed to read the 'error' property from "
                    "'RTCErrorEventInit': required member is not of type 'RTCError'.");
            }

            JsValue ev = dom::make_event(
                dom::current_realm(), "Event", type, bubbles, cancelable,
                {{"\x01rtc_error", err_val}}, composed);
            if (ev.object_val) {
                ev.object_val->prototype = webrtc_proto(&WebrtcProtos::rtc_error_event);
                register_rtc_error_event(ev.object_val->exotic, err_val.object_val);
            }
            return ev;
        });
    error_event_ctor.set_payload_captured({error_event_proto});
    js_set_prototype(error_event_ctor.function_cell(), event_ctor.as_prototype());
    error_event_ctor.define_property("prototype", error_event_proto, 0);
    make_webrtc_rtc_error_event_proto(error_event_proto.object_val, error_event_ctor);

    register_webrtc_protos({pc_proto.object_val, sd_proto.object_val, candidate_proto.object_val,
                            channel_proto.object_val, error_proto.object_val,
                            error_event_proto.object_val});

    globals.peer_connection_ctor = pc_ctor;
    globals.session_description_ctor = sd_ctor;
    globals.ice_candidate_ctor = candidate_ctor;
    globals.data_channel_ctor = channel_ctor;
    globals.rtc_error_ctor = error_ctor;
    globals.rtc_error_event_ctor = error_event_ctor;
    return globals;
}

} // namespace litebird

extern "C" {

bool litebird_webrtc_parse_candidate_ok(const char* s, size_t len) {
    if (!s) return false;
    return litebird::parse_webrtc_ice_candidate(std::string_view(s, len)).valid;
}

bool litebird_webrtc_parse_stun_ok(const uint8_t* data, size_t len,
                                   const char* pwd, size_t pwd_len,
                                   uint16_t* msg_type_out, uint8_t txid_out[12],
                                   uint32_t* xip_out, uint16_t* xport_out) {
    auto msg = litebird::parse_webrtc_stun_message(
        data, len, pwd ? std::string_view(pwd, pwd_len) : std::string_view());
    if (!msg.valid) return false;
    if (msg_type_out) *msg_type_out = msg.message_type;
    if (txid_out) std::memcpy(txid_out, msg.transaction_id.data(), 12u);
    if (xip_out) *xip_out = msg.has_xor_mapped_ipv4 ? msg.xor_mapped_ipv4_host : 0u;
    if (xport_out) *xport_out = msg.has_xor_mapped_ipv4 ? msg.xor_mapped_port : 0u;
    return true;
}

size_t litebird_webrtc_build_stun_req(const uint8_t txid[12], const char* username,
                                      const char* pwd, uint32_t prio,
                                      bool controlling, uint64_t tie, bool use_cand,
                                      uint8_t* out, size_t cap) {
    std::array<uint8_t, 12> tx{};
    if (txid) std::memcpy(tx.data(), txid, 12u);
    auto pkt = litebird::build_webrtc_stun_binding_request(
        tx, username ? username : "", pwd ? pwd : "", prio, controlling, tie, use_cand);
    if (!out || pkt.size() > cap) return 0u;
    std::memcpy(out, pkt.data(), pkt.size());
    return pkt.size();
}

size_t litebird_webrtc_build_stun_resp(const uint8_t txid[12], const char* pwd,
                                       uint32_t ip_host, uint16_t port,
                                       uint8_t* out, size_t cap) {
    std::array<uint8_t, 12> tx{};
    if (txid) std::memcpy(tx.data(), txid, 12u);
    auto pkt = litebird::build_webrtc_stun_binding_response(
        tx, pwd ? pwd : "", ip_host, port);
    if (!out || pkt.size() > cap) return 0u;
    std::memcpy(out, pkt.data(), pkt.size());
    return pkt.size();
}

bool litebird_webrtc_resolve_mdns_ipv4(const char* host, uint32_t* ipv4_out) {
    if (!host) return false;
    auto ip = litebird::resolve_webrtc_mdns_ipv4_host(host);
    if (!ip.has_value()) return false;
    if (ipv4_out) *ipv4_out = *ip;
    return true;
}

}

