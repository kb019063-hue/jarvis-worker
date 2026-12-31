// WebRTC signalling, descriptions, and error interfaces
// (docs/tasks/1368-webrtc-does-not-exist.md): `RTCPeerConnection`,
// `RTCSessionDescription`, `RTCIceCandidate`, `RTCDataChannel`, `RTCError`,
// and `RTCErrorEvent` aligned against RFC 8829 (JSEP), RFC 8866 (SDP),
// WebRTC 1.0, and Chromium 158.
//
// What remains honest about not having a transport yet:
//
// - **No ICE.** `iceGatheringState` and `iceConnectionState` stay `"new"`, no
//   candidate is gathered, and `m=application` writes port 9 with `c=IN IP4
//   0.0.0.0` before ICE fills a transport address in.
// - **No DTLS.** `a=fingerprint:sha-256` writes 32 random bytes per generated
//   description; step 3 brings certificate generation and the OpenSSL DTLS
//   handshake.
// - **No SCTP.** `a=sctp-port:5000` is written and `createDataChannel`
//   returns an `EventTarget`-backed `RTCDataChannel` in `"connecting"` state;
//   step 4 brings SCTP over DTLS.
// - **No media.** Remote `m=audio` / `m=video` sections are answered as
//   refused (`port 0`, `a=inactive`).

#include "litebird/js/DomWebrtcBindings.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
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
// Small helpers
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

struct PeerConnectionState {
    bool closed = false;
    std::string signaling_state = "stable";
    std::string session_id = random_decimal(19);
    std::string fingerprint = random_fingerprint();
    uint64_t next_session_version = 2;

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
    double sdp_mline_index = 0;
    bool has_username_fragment = false;
    std::string username_fragment;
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

void register_webrtc_protos(const WebrtcProtos& protos) {
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    webrtc_protos_map()[dom::current_realm().id] = protos;
}

JsObject* webrtc_proto(JsObject* WebrtcProtos::* member) {
    std::lock_guard<std::mutex> lock(webrtc_protos_mutex());
    auto it = webrtc_protos_map().find(dom::current_realm().id);
    if (it == webrtc_protos_map().end()) return nullptr;
    return it->second.*member;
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

void finish_webrtc_proto(JsObject* cell, const JsValue& ctor, const char* tag_name) {
    auto& ctor_slot = cell->properties.entry("constructor");
    ctor_slot.second = ctor;
    ctor_slot.setter.reset();
    ctor_slot.flags = PropertyMap::Hidden;

    auto& tag = cell->properties.entry("@@toStringTag");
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
        require_pc_this("iceGatheringState getter");
        return JsValue::make_string("new");
    });
    js_define_getter(cell, "iceConnectionState", [](const std::vector<JsValue>&) {
        require_pc_this("iceConnectionState getter");
        return JsValue::make_string("new");
    });
    js_define_getter(cell, "connectionState", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("connectionState getter");
        return JsValue::make_string(pc->closed ? "closed" : "new");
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
            pc->signaling_state = "stable";
            fire_signaling_state_change(realm, self);
            return Promise::make_resolved(JsValue::make_undefined());
        }

        if (sdp.empty()) {
            if (!has_explicit_type) {
                // WebRTC 1.0 §4.4.1.5 implicit SLD: generate a fresh offer/answer.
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
            // Non-empty SDP must match a description created on this PC
            // (JSEP §5.5 / WebRTC 1.0 §4.4.1.5).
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
        if (type == "offer") {
            if (previous != "stable" && previous != "have-local-offer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local offer in signaling state " + previous + ".");
            }
            Sdp parsed = parse_sdp(sdp);
            pc->pending_local = StoredDescription{"offer", sdp, sdp_can_trickle(parsed)};
            pc->signaling_state = "have-local-offer";
        } else if (type == "pranswer") {
            if (previous != "have-remote-offer" && previous != "have-local-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local pranswer in signaling state " + previous + ".");
            }
            Sdp parsed = parse_sdp(sdp);
            pc->pending_local = StoredDescription{"pranswer", sdp, sdp_can_trickle(parsed)};
            pc->signaling_state = "have-local-pranswer";
        } else {
            if (previous != "have-remote-offer" && previous != "have-local-pranswer") {
                return reject_dom_exception(
                    realm, "InvalidStateError",
                    "Cannot set local answer in signaling state " + previous + ".");
            }
            Sdp parsed = parse_sdp(sdp);
            pc->current_local = StoredDescription{"answer", sdp, sdp_can_trickle(parsed)};
            pc->current_remote = pc->pending_remote;
            pc->pending_local.reset();
            pc->pending_remote.reset();
            pc->signaling_state = "stable";
        }

        if (pc->signaling_state != previous) {
            fire_signaling_state_change(realm, self);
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
            // Glare (RFC 8829 §5.6 / WebRTC 1.0 §4.4.1.6): implicit local rollback first.
            if (pc->signaling_state == "have-local-offer") {
                pc->pending_local.reset();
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
        pc->signaling_state = "closed";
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
// RTCIceCandidate.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_candidate_proto(JsObject* cell, const JsValue& ctor) {
    js_define_getter(cell, "candidate", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_candidate_this("candidate getter")->candidate);
    });
    js_define_getter(cell, "sdpMid", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> candidate = require_candidate_this("sdpMid getter");
        return candidate->has_sdp_mid ? JsValue::make_string(candidate->sdp_mid) : JsValue::make_null();
    });
    js_define_getter(cell, "sdpMLineIndex", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> candidate = require_candidate_this("sdpMLineIndex getter");
        return candidate->has_sdp_mline_index ? JsValue::make_number(candidate->sdp_mline_index) : JsValue::make_null();
    });
    js_define_getter(cell, "usernameFragment", [](const std::vector<JsValue>&) {
        std::shared_ptr<IceCandidateExotic> candidate = require_candidate_this("usernameFragment getter");
        return candidate->has_username_fragment ? JsValue::make_string(candidate->username_fragment) : JsValue::make_null();
    });
    js_define_method(cell, "toJSON", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<IceCandidateExotic> candidate = require_candidate_this("toJSON");
        JsValue out = JsValue::make_object();
        out.define_property("candidate", JsValue::make_string(candidate->candidate), PropertyMap::Enumerable);
        out.define_property("sdpMid", candidate->has_sdp_mid ? JsValue::make_string(candidate->sdp_mid) : JsValue::make_null(),
                            PropertyMap::Enumerable);
        out.define_property("sdpMLineIndex",
                            candidate->has_sdp_mline_index ? JsValue::make_number(candidate->sdp_mline_index) : JsValue::make_null(),
                            PropertyMap::Enumerable);
        out.define_property("usernameFragment",
                            candidate->has_username_fragment ? JsValue::make_string(candidate->username_fragment) : JsValue::make_null(),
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
            auto exotic = std::make_shared<IceCandidateExotic>();
            if (!args.empty() && webrtc_is_object_arg(args[0])) {
                JsValue dict = args[0];
                if (!dict_has(dict, "candidate")) {
                    js_throw_type_error(
                        "Failed to construct 'RTCIceCandidate': candidate member is required.");
                }
                exotic->candidate = webrtc_to_str(dict_member(dict, "candidate"));
                JsValue mid = dict_member(dict, "sdpMid");
                if (!mid.is_nullish()) {
                    exotic->has_sdp_mid = true;
                    exotic->sdp_mid = webrtc_to_str(mid);
                }
                JsValue mline = dict_member(dict, "sdpMLineIndex");
                if (!mline.is_nullish()) {
                    exotic->has_sdp_mline_index = true;
                    exotic->sdp_mline_index = js_to_number(mline);
                }
                JsValue ufrag = dict_member(dict, "usernameFragment");
                if (!ufrag.is_nullish()) {
                    exotic->has_username_fragment = true;
                    exotic->username_fragment = webrtc_to_str(ufrag);
                }
            } else {
                js_throw_type_error(
                    "Failed to construct 'RTCIceCandidate': candidate member is required.");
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
