#pragma once

#include "litebird/js/JsValue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

struct WebrtcGlobals {
    JsValue peer_connection_ctor;
    JsValue session_description_ctor;
    JsValue ice_candidate_ctor;
    JsValue data_channel_ctor;
    JsValue rtc_error_ctor;
    JsValue rtc_error_event_ctor;
};

/// RFC 8839 §5.1 parsed ICE candidate fields (`candidate:...` or `a=candidate:...`).
struct WebrtcParsedIceCandidate {
    bool valid = false;
    std::string normalized_attribute; // "candidate:..." without leading "a="
    std::string foundation;
    bool has_component = false;
    std::string component;            // "rtp" (1) or "rtcp" (2)
    uint32_t component_id = 0;
    std::string protocol;             // "udp" or "tcp"
    uint32_t priority = 0;
    std::string address;              // IPv6 bracketed as "[...]"
    std::string raw_address;          // unbracketed IPv4, IPv6, or "<uuid>.local"
    uint16_t port = 0;
    std::string type;                 // "host", "srflx", "prflx", "relay"
    bool has_tcp_type = false;
    std::string tcp_type;             // "active", "passive", "so"
    bool has_related_address = false;
    std::string related_address;      // IPv6 bracketed as "[...]"
    bool has_related_port = false;
    uint16_t related_port = 0;
    std::string ufrag;
};

/// RFC 8489 / RFC 8445 parsed and integrity-verified STUN packet.
struct WebrtcParsedStunMessage {
    bool valid = false;
    uint16_t message_type = 0;        // 0x0001 Binding Request, 0x0101 Binding Success Response
    std::array<uint8_t, 12> transaction_id{};
    std::string username;
    bool has_priority = false;
    uint32_t priority = 0;
    bool is_controlling = false;
    bool is_controlled = false;
    uint64_t tie_breaker = 0;
    bool use_candidate = false;
    bool has_xor_mapped_ipv4 = false;
    uint32_t xor_mapped_ipv4_host = 0;
    uint16_t xor_mapped_port = 0;
    bool has_fingerprint = false;
};

WebrtcParsedIceCandidate parse_webrtc_ice_candidate(std::string_view input);

std::vector<uint8_t> build_webrtc_stun_binding_request(
    const std::array<uint8_t, 12>& transaction_id,
    std::string_view username,
    std::string_view ice_pwd,
    uint32_t priority,
    bool controlling,
    uint64_t tie_breaker,
    bool use_candidate);

std::vector<uint8_t> build_webrtc_stun_binding_response(
    const std::array<uint8_t, 12>& transaction_id,
    std::string_view ice_pwd,
    uint32_t mapped_ipv4_host,
    uint16_t mapped_port);

WebrtcParsedStunMessage parse_webrtc_stun_message(
    const uint8_t* data, size_t len, std::string_view expected_ice_pwd);

std::optional<uint32_t> resolve_webrtc_mdns_ipv4_host(std::string_view host);

/// `RTCPeerConnection`, `RTCSessionDescription`, `RTCIceCandidate`,
/// `RTCDataChannel`, `RTCError`, `RTCErrorEvent`, and the DOM-registered
/// `RTCPeerConnectionIceEvent` / `RTCPeerConnectionIceErrorEvent` interfaces
/// for one realm (`docs/tasks/1368-webrtc-does-not-exist.md`).
WebrtcGlobals make_webrtc_globals();

} // namespace litebird

extern "C" {
bool litebird_webrtc_parse_candidate_ok(const char* s, size_t len);
bool litebird_webrtc_parse_stun_ok(const uint8_t* data, size_t len,
                                   const char* pwd, size_t pwd_len,
                                   uint16_t* msg_type_out, uint8_t txid_out[12],
                                   uint32_t* xip_out, uint16_t* xport_out);
size_t litebird_webrtc_build_stun_req(const uint8_t txid[12], const char* username,
                                      const char* pwd, uint32_t prio,
                                      bool controlling, uint64_t tie, bool use_cand,
                                      uint8_t* out, size_t cap);
size_t litebird_webrtc_build_stun_resp(const uint8_t txid[12], const char* pwd,
                                       uint32_t ip_host, uint16_t port,
                                       uint8_t* out, size_t cap);
bool litebird_webrtc_resolve_mdns_ipv4(const char* host, uint32_t* ipv4_out);
}

