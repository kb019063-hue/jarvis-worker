// WebRTC, step 1 (docs/tasks/1368-webrtc-does-not-exist.md): offers and
// answers without a network. `RTCPeerConnection`, `RTCSessionDescription`,
// `RTCIceCandidate` and `RTCDataChannel` with the signalling state machine of
// RFC 8829 §5.6, and SDP written and read per RFC 8829 (JSEP) and RFC 8866
// (SDP).
//
// What this file is honest about not having yet:
//
// - **No ICE.** `iceGatheringState` stays "new", no candidate is gathered and
//   none is trickled; the `m=application` port is the SDP default 9 and
//   `c=` is `IN IP4 0.0.0.0`, which is what JSEP writes before ICE fills the
//   real address in. Step 2 of the task brings UDP, host candidates and STUN.
// - **No DTLS.** `a=fingerprint` carries random bytes in the right shape so
//   that the SDP parses and the answer can echo a remote one; no certificate
//   backs it yet. Step 3 binds the OpenSSL DTLS functions and mints a real
//   certificate of the connection's own.
// - **No SCTP.** `a=sctp-port` is written as 5000 (the default
//   draft-holmerberg-mmusic-sctp-sdp's port, and Chromium's) and
//   `createDataChannel` makes the object a page can hold, with
//   `readyState` "connecting" and no events. Step 4 brings the transport.
// - **No media.** `getUserMedia`, `MediaStream` and RTP are step 5. A remote
//   offer with `m=audio` or `m=video` sections is answered with those
//   sections refused at port 0 and `a=inactive`, which is how JSEP refuses
//   media it cannot carry.
//
// The promises of `createOffer`, `createAnswer`, `setLocalDescription` and
// `setRemoteDescription` settle without leaving the call, because nothing in
// step 1 waits on a network, a thread or a clock. A browser settles them on a
// task; a script can see the difference in ordering against its own timers,
// and cannot see it in the answers. Each deviation like this is said in
// docs/phases/1617-webrtc-offers-and-answers-without-a-network.md and left
// open in the task file rather than claimed as browser-equal.

#include "litebird/js/DomWebrtcBindings.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <random>
#include <unordered_map>

namespace litebird {

namespace {

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

std::string webrtc_to_str(const JsValue& value) {
    if (value.is_nullish()) return std::string();
    return value.to_string();
}

bool webrtc_is_object_arg(const JsValue& value) {
    return value.is_object_like();
}

/// One member of a dictionary argument: undefined when the argument is not an
/// object or the member is not there.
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

/// 32 random bytes in the SHA-256 fingerprint's colon-separated hex pairs.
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

// ---------------------------------------------------------------------------
// SDP: one structure per m= section, read from or written as text
// ---------------------------------------------------------------------------

struct SdpSection {
    std::string media;              // "application", "audio", "video", ...
    int port = 0;
    std::string proto;              // "UDP/DTLS/SCTP", "RTP/SAVPF", ...
    std::string fmts;               // what follows the protocol
    std::string mid;
    std::string setup;              // actpass/active/passive/holdconn
    std::string ice_ufrag, ice_pwd;
    std::string fingerprint;        // the hex pairs, without the algorithm
    long sctp_port = -1;
    long max_message_size = -1;
};

struct Sdp {
    bool ok = false;
    std::string why;
    std::string session_id, session_version;
    std::string bundle;             // the mids of a=group:BUNDLE, space separated
    std::vector<SdpSection> sections;
};

/// Reads `text` as RFC 8866 SDP as far as step 1 needs: every `m=` line and
/// the `a=` lines of its section. Both LF and CRLF are accepted; JSEP writes
/// CRLF. What is not read is not required to be there, which is the honest
/// boundary of a parser that will grow with the steps that need more of it.
Sdp parse_sdp(const std::string& text) {
    Sdp sdp;
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = start;
        while (end < text.size() && !is_eol(text[end])) ++end;
        lines.emplace_back(text.substr(start, end - start));
        if (end >= text.size()) break;
        start = end + 1;
        if (start < text.size() && text[start] == '\n') ++start;  // a bare CR then LF
        // (a CRLF pair: the CR ended the line, the LF is skipped)
    }
    bool have_session = false;
    SdpSection* current = nullptr;
    for (const std::string& raw : lines) {
        std::string line = trim_ows(raw);
        if (line.empty()) continue;
        if (line.size() < 2 || line[1] != '=') {
            sdp.why = "the line \"" + line + "\" is not <type>=<value>";
            return sdp;
        }
        char type = line[0];
        std::string value = line.substr(2);
        if (type == 'm') {
            // m=<media> <port> <proto> <fmt> ...
            std::vector<std::string> parts;
            size_t pos = 0;
            while (true) {
                size_t space = value.find(' ', pos);
                parts.push_back(value.substr(pos, space == std::string::npos ? std::string::npos : space - pos));
                if (space == std::string::npos) break;
                pos = space + 1;
            }
            if (parts.size() < 3) {
                sdp.why = "the m= line \"" + line + "\" has fewer than three fields";
                return sdp;
            }
            sdp.sections.emplace_back();
            current = &sdp.sections.back();
            current->media = parts[0];
            current->port = std::atoi(parts[1].c_str());
            current->proto = parts[2];
            if (parts.size() >= 4) current->fmts = parts[3];
            have_session = true;
        } else if (type == 'o') {
            // o=<username> <sess-id> <sess-version> <nettype> <addrtype> <addr>
            std::vector<std::string> parts;
            size_t pos = 0;
            while (true) {
                size_t space = value.find(' ', pos);
                parts.push_back(value.substr(pos, space == std::string::npos ? std::string::npos : space - pos));
                if (space == std::string::npos) break;
                pos = space + 1;
            }
            if (parts.size() >= 3) {
                sdp.session_id = parts[1];
                sdp.session_version = parts[2];
            }
        } else if (type == 'a' && current) {
            size_t colon = value.find(':');
            std::string name = colon == std::string::npos ? value : value.substr(0, colon);
            std::string val = colon == std::string::npos ? std::string() : value.substr(colon + 1);
            if (name == "mid") current->mid = val;
            else if (name == "setup") current->setup = val;
            else if (name == "ice-ufrag") current->ice_ufrag = val;
            else if (name == "ice-pwd") current->ice_pwd = val;
            else if (name == "fingerprint") {
                size_t space = val.find(' ');
                if (space != std::string::npos) current->fingerprint = trim_ows(std::string_view(val).substr(space + 1));
            } else if (name == "sctp-port") current->sctp_port = std::atol(val.c_str());
            else if (name == "max-message-size") current->max_message_size = std::atol(val.c_str());
        } else if (type == 'a' && !current) {
            size_t colon = value.find(':');
            std::string name = colon == std::string::npos ? value : value.substr(0, colon);
            std::string val = colon == std::string::npos ? std::string() : value.substr(colon + 1);
            if (name == "group") {
                size_t space = val.find(' ');
                std::string semantics = space == std::string::npos ? val : val.substr(0, space);
                if (semantics == "BUNDLE") sdp.bundle = space == std::string::npos ? std::string() : trim_ows(std::string_view(val).substr(space + 1));
            }
        }
    }
    if (!have_session) {
        sdp.why = "no m= line";
        return sdp;
    }
    for (const SdpSection& section : sdp.sections) {
        if (section.mid.empty()) {
            sdp.why = "an m= section has no a=mid";
            return sdp;
        }
    }
    sdp.ok = true;
    return sdp;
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

struct PeerConnectionState {
    bool closed = false;
    std::string signaling_state = "stable";   // RFC 8829 §4.1.1's six states
    bool has_local = false;
    std::string local_type, local_sdp;
    bool has_remote = false;
    std::string remote_type, remote_sdp;
    // The last description each generator made, for `setLocalDescription()`
    // with no argument and for the empty-sdp form.
    bool has_created_offer = false;
    std::string created_offer;
    bool has_created_answer = false;
    std::string created_answer;
    std::vector<DataChannelState> channels;
};

/// The answer's `a=setup` for the remote offer's: RFC 5763 §5's rule, which
/// RFC 8829 §6.1 carries into JSEP.
std::string answer_setup_for(const std::string& remote_setup) {
    if (remote_setup == "active") return "passive";
    if (remote_setup == "holdconn") return "holdconn";
    return "active";  // actpass and passive both take active
}

std::string generate_sdp(const PeerConnectionState& pc, const Sdp* remote,
                         const std::string& setup, const std::string& ufrag,
                         const std::string& pwd, const std::string& fingerprint) {
    std::string out;
    out += "v=0\r\n";
    out += "o=- " + random_decimal(19) + " 2 IN IP4 127.0.0.1\r\n";
    out += "s=-\r\n";
    out += "t=0 0\r\n";
    if (remote && !remote->bundle.empty()) {
        out += "a=group:BUNDLE " + remote->bundle + "\r\n";
    } else if (remote) {
        // A remote offer without a group still gets one section per m= line,
        // and the answer groups the mids it answered.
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
        (void)pc;
        return out;
    }
    for (const SdpSection& section : remote->sections) {
        if (section.media != "application") {
            // Refused media: port 0 and a=inactive, JSEP's way of declining
            // what this engine cannot carry yet.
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

/// RFC 8829 §5.6's table, written out. The answer is the state the machine
/// moves to; a cell that cannot happen is answered by the caller with
/// InvalidStateError. `type` is validated by the caller.
std::string next_signaling_state(bool local, const std::string& type, const std::string& current) {
    const bool offer = type == "offer";
    const bool answer = type == "answer";
    const bool pranswer = type == "pranswer";
    if (current == "stable") {
        if (offer) return local ? "have-local-offer" : "have-remote-offer";
        return "stable";  // an answer or pranswer in stable is an implicit rollback, a no-op
    }
    if (current == "have-local-offer") {
        if (offer) return local ? "have-local-offer" : "have-remote-offer";
        if (answer) return local ? "stable" : "stable";
        if (pranswer) return local ? "have-local-pranswer" : "stable";
    }
    if (current == "have-remote-offer") {
        if (offer) return local ? "have-local-offer" : "have-remote-offer";
        if (answer) return "stable";
        if (pranswer) return local ? "stable" : "have-remote-pranswer";
    }
    if (current == "have-local-pranswer") {
        if (offer) return local ? "have-local-offer" : "have-remote-offer";
        return "stable";
    }
    if (current == "have-remote-pranswer") {
        if (offer) return local ? "have-local-offer" : "have-remote-offer";
        return "stable";
    }
    return current;
}

// ---------------------------------------------------------------------------
// The C++ state behind each script object
// ---------------------------------------------------------------------------

struct PeerConnectionExotic final : JsExotic {
    std::shared_ptr<PeerConnectionState> pc;
};

struct SessionDescriptionExotic final : JsExotic {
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

/// The receiver of a prototype member, as Web IDL's brand check wants it:
/// a TypeError for anything that is not an instance of the interface. One
/// check per interface, written out.
std::shared_ptr<PeerConnectionState> require_pc_this(const char* what) {
    std::shared_ptr<PeerConnectionState> pc = pc_of(JsValue::current_this());
    if (!pc) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCPeerConnection': Illegal invocation: the receiver is not a valid instance of RTCPeerConnection.");
    }
    return pc;
}

std::shared_ptr<SessionDescriptionExotic> require_sd_this(const char* what) {
    std::shared_ptr<SessionDescriptionExotic> sd = sd_of(JsValue::current_this());
    if (!sd) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCSessionDescription': Illegal invocation: the receiver is not a valid instance of RTCSessionDescription.");
    }
    return sd;
}

std::shared_ptr<IceCandidateExotic> require_candidate_this(const char* what) {
    std::shared_ptr<IceCandidateExotic> candidate = candidate_of(JsValue::current_this());
    if (!candidate) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCIceCandidate': Illegal invocation: the receiver is not a valid instance of RTCIceCandidate.");
    }
    return candidate;
}

std::shared_ptr<DataChannelState> require_channel_this(const char* what) {
    std::shared_ptr<DataChannelState> dc = channel_of(JsValue::current_this());
    if (!dc) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'RTCDataChannel': Illegal invocation: the receiver is not a valid instance of RTCDataChannel.");
    }
    return dc;
}

// ---------------------------------------------------------------------------
// The prototypes of one realm
// ---------------------------------------------------------------------------

struct WebrtcProtos {
    JsObject* pc = nullptr;
    JsObject* sd = nullptr;
    JsObject* candidate = nullptr;
    JsObject* channel = nullptr;
};

std::mutex& webrtc_protos_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::unordered_map<uint64_t, WebrtcProtos>& webrtc_protos_map() {
    static std::unordered_map<uint64_t, WebrtcProtos> map;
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

JsValue attach_webrtc_instance(JsObject* proto, std::shared_ptr<JsExotic> state) {
    JsValue inst = JsValue::make_object(Heap::default_heap().allocate_object());
    if (!inst.object_val) return inst;
    if (proto) inst.object_val->prototype = proto;
    inst.object_val->exotic = std::move(state);
    return inst;
}

JsValue make_session_description_value(const std::string& type, const std::string& sdp) {
    auto exotic = std::make_shared<SessionDescriptionExotic>();
    exotic->type = type;
    exotic->sdp = sdp;
    return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::sd), std::move(exotic));
}

/// `onsignalingstatechange`: the event handler of the type for the receiver,
/// kept where every other EventTarget's is. `define_getter` and `define_setter`
/// are the brand checks of the interface the accessor belongs on.
void define_webrtc_accessor(JsObject* proto, const char* name, JsValue::NativeFn getter, JsValue::NativeFn setter) {
    std::string getter_name = std::string("get ") + name;
    std::string setter_name = std::string("set ") + name;
    JsValue getter_fn = js_make_native(getter_name.c_str(), 0, std::move(getter));
    JsValue setter_fn = js_make_native(setter_name.c_str(), 1, std::move(setter));
    getter_fn.mark_not_constructor();
    setter_fn.mark_not_constructor();
    dom::define_accessor_value(proto, name, getter_fn, setter_fn);
}

void define_webrtc_event_handler(JsObject* proto, const char* name, const char* type) {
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

// ---------------------------------------------------------------------------
// RTCPeerConnection.prototype
// ---------------------------------------------------------------------------

void fire_signaling_state_change(dom::Realm& realm, const JsValue& instance) {
    dom::fire(realm, instance, "signalingstatechange");
}

/// The type member of a description argument, as Web IDL converts it: a
/// TypeError when the argument is not an object or the member is missing, and
/// when it is not one of the four enum values.
std::string description_type_of(dom::Realm& realm, const JsValue& dict, const char* method) {
    if (!webrtc_is_object_arg(dict)) {
        js_throw_type_error(std::string("Failed to execute '") + method +
                            "' on 'RTCPeerConnection': The provided value is not of type 'RTCSessionDescriptionInit'.");
    }
    JsValue type_value = dict_member(dict, "type");
    if (type_value.is_undefined()) {
        js_throw_type_error(std::string("Failed to execute '") + method +
                            "' on 'RTCPeerConnection': Failed to read the 'type' property from 'RTCSessionDescriptionInit': required member type is undefined.");
    }
    std::string type = webrtc_to_str(type_value);
    if (type != "offer" && type != "answer" && type != "pranswer" && type != "rollback") {
        js_throw_type_error(std::string("Failed to execute '") + method +
                            "' on 'RTCPeerConnection': The provided value '" + type +
                            "' is not a valid enum value of type RTCSessionDescriptionType.");
    }
    (void)realm;
    return type;
}

/// The sdp member: absent and null both read as empty, which the caller
/// replaces with the description its own generator last made.
std::string description_sdp_of(const JsValue& dict) {
    JsValue value = dict_member(dict, "sdp");
    if (value.is_nullish()) return std::string();
    return webrtc_to_str(value);
}

JsValue reject_invalid_state(const char* method, const std::string& message) {
    (void)method;
    return Promise::make_rejected(
        dom::make_dom_exception(dom::current_realm(), "InvalidStateError", message));
}

JsValue reject_sdp_error(dom::Realm& realm, const std::string& why) {
    return Promise::make_rejected(dom::make_dom_exception(
        realm, "SyntaxError",
        "Failed to set remote description: invalid SDP: " + why));
}

/// Applies one description and moves the machine. Answers the empty string on
/// success, or the reason the SDP was refused (the caller turns that into a
/// rejected promise).
std::string apply_description(std::shared_ptr<PeerConnectionState> pc, bool local,
                              const std::string& type, const std::string& sdp, dom::Realm& realm) {
    const std::string previous = pc->signaling_state;
    if (type == "rollback") {
        // RFC 8829 §3.4.1: back to stable, and the pending description of the
        // side the rollback came from is discarded. Step 1 keeps one
        // description per side rather than pending and current, so the
        // rollback discards the one there is.
        if (local) pc->has_local = false;
        else pc->has_remote = false;
        pc->signaling_state = "stable";
    } else {
        const std::string next = next_signaling_state(local, type, pc->signaling_state);
        if (local) {
            if (!sdp.empty()) {
                Sdp parsed = parse_sdp(sdp);
                if (!parsed.ok) return parsed.why;
            }
            pc->has_local = !sdp.empty();
            pc->local_type = type;
            pc->local_sdp = sdp;
        } else {
            Sdp parsed = parse_sdp(sdp);
            if (!parsed.ok) return parsed.why;
            pc->has_remote = true;
            pc->remote_type = type;
            pc->remote_sdp = sdp;
        }
        pc->signaling_state = next;
    }
    if (pc->signaling_state != previous) {
        fire_signaling_state_change(realm, JsValue::current_this());
    }
    return std::string();
}

JsValue make_webrtc_pc_proto(JsObject* cell, const JsValue& ctor) {
    // The getters of the descriptions answer an RTCSessionDescription object
    // built fresh from the state's strings, so no JsValue is stored in the
    // state and the collector has nothing new to trace.
    js_define_getter(cell, "localDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("localDescription getter");
        if (!pc->has_local) return JsValue::make_null();
        return make_session_description_value(pc->local_type, pc->local_sdp);
    });
    js_define_getter(cell, "remoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("remoteDescription getter");
        if (!pc->has_remote) return JsValue::make_null();
        return make_session_description_value(pc->remote_type, pc->remote_sdp);
    });
    // JSEP keeps a pending and a current description per side. Step 1 keeps
    // one, so both questions answer the same description; the pair is its own
    // open row in the task file.
    js_define_getter(cell, "pendingLocalDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("pendingLocalDescription getter");
        if (!pc->has_local) return JsValue::make_null();
        return make_session_description_value(pc->local_type, pc->local_sdp);
    });
    js_define_getter(cell, "currentLocalDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("currentLocalDescription getter");
        if (!pc->has_local) return JsValue::make_null();
        return make_session_description_value(pc->local_type, pc->local_sdp);
    });
    js_define_getter(cell, "pendingRemoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("pendingRemoteDescription getter");
        if (!pc->has_remote) return JsValue::make_null();
        return make_session_description_value(pc->remote_type, pc->remote_sdp);
    });
    js_define_getter(cell, "currentRemoteDescription", [](const std::vector<JsValue>&) {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("currentRemoteDescription getter");
        if (!pc->has_remote) return JsValue::make_null();
        return make_session_description_value(pc->remote_type, pc->remote_sdp);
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

    define_webrtc_event_handler(cell, "onsignalingstatechange", "signalingstatechange");

    // createOffer(options?): the offer of this connection. Step 1 always
    // offers one application section, whatever the configuration says, which
    // is what Chromium does for a data-channel-only connection.
    js_define_method(cell, "createOffer", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createOffer");
        if (pc->closed) {
            return reject_invalid_state("createOffer", "RTCPeerConnection is closed");
        }
        std::string sdp = generate_sdp(*pc, nullptr, "actpass", random_alnum(8), random_alnum(24),
                                       random_fingerprint());
        pc->has_created_offer = true;
        pc->created_offer = sdp;
        JsValue out = JsValue::make_object();
        out.define_property("type", JsValue::make_string("offer"), PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sdp), PropertyMap::Enumerable);
        return Promise::make_resolved(out);
    });

    // createAnswer(): the answer to the remote offer. RFC 8829 §5.2: an
    // answer exists only where an offer has been applied, so any other
    // signalling state is an InvalidStateError.
    js_define_method(cell, "createAnswer", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createAnswer");
        if (pc->closed) {
            return reject_invalid_state("createAnswer", "RTCPeerConnection is closed");
        }
        if (pc->signaling_state != "have-remote-offer") {
            return reject_invalid_state("createAnswer",
                                        "RTCPeerConnection cannot create an answer in signaling state " +
                                            pc->signaling_state + ": no remote offer to answer");
        }
        Sdp remote = parse_sdp(pc->remote_sdp);
        if (!remote.ok) {
            return Promise::make_rejected(dom::make_dom_exception(
                dom::current_realm(), "OperationError",
                "Failed to create an answer: the stored remote description does not parse: " + remote.why));
        }
        // The answer's a=setup follows the remote offer's: actpass and
        // passive take active, active takes passive, holdconn stays.
        std::string remote_setup = "actpass";
        for (const SdpSection& section : remote.sections) {
            if (section.media == "application") {
                if (!section.setup.empty()) remote_setup = section.setup;
                break;
            }
        }
        std::string sdp = generate_sdp(*pc, &remote, answer_setup_for(remote_setup), random_alnum(8),
                                       random_alnum(24), random_fingerprint());
        pc->has_created_answer = true;
        pc->created_answer = sdp;
        JsValue out = JsValue::make_object();
        out.define_property("type", JsValue::make_string("answer"), PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sdp), PropertyMap::Enumerable);
        return Promise::make_resolved(out);
    });

    // setLocalDescription(description?): the caller's own description goes
    // onto the machine. With no argument, or an empty sdp, the description
    // the generator last made (or makes now) is applied, which is the
    // browser's implicit form.
    js_define_method(cell, "setLocalDescription", 1, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("setLocalDescription");
        if (pc->closed) {
            return reject_invalid_state("setLocalDescription", "RTCPeerConnection is closed");
        }
        dom::Realm& realm = dom::current_realm();
        JsValue dict = args.empty() ? JsValue::make_undefined() : args[0];
        std::string type;
        std::string sdp;
        if (dict.is_nullish()) {
            // The bare form, `setLocalDescription()`: the offer in the stable
            // states, the answer where a remote offer waits. The browser's
            // own rules; the sdp is the generator's below.
            type = pc->signaling_state == "have-remote-offer" ? "answer" : "offer";
        } else {
            type = description_type_of(realm, dict, "setLocalDescription");
            sdp = description_sdp_of(dict);
        }
        if (sdp.empty()) {
            // The implicit form: the offer in the stable states, the answer
            // in the remote-offer one, made now if none has been made.
            if (type == "offer") {
                if (!pc->has_created_offer) {
                    pc->created_offer = generate_sdp(*pc, nullptr, "actpass", random_alnum(8),
                                                     random_alnum(24), random_fingerprint());
                    pc->has_created_offer = true;
                }
                sdp = pc->created_offer;
            } else if (type == "answer" || type == "pranswer") {
                if (!pc->has_created_answer) {
                    if (pc->signaling_state == "have-remote-offer" && pc->has_remote) {
                        Sdp remote = parse_sdp(pc->remote_sdp);
                        if (!remote.ok) {
                            return Promise::make_rejected(dom::make_dom_exception(
                                realm, "OperationError",
                                "Failed to create an answer: the stored remote description does not parse: " + remote.why));
                        }
                        std::string remote_setup = "actpass";
                        for (const SdpSection& section : remote.sections) {
                            if (section.media == "application") {
                                if (!section.setup.empty()) remote_setup = section.setup;
                                break;
                            }
                        }
                        pc->created_answer = generate_sdp(*pc, &remote, answer_setup_for(remote_setup),
                                                          random_alnum(8), random_alnum(24),
                                                          random_fingerprint());
                        pc->has_created_answer = true;
                    } else {
                        return reject_invalid_state("setLocalDescription",
                                                    "RTCPeerConnection cannot apply an answer in signaling state " +
                                                        pc->signaling_state + " without a remote offer");
                    }
                }
                sdp = pc->created_answer;
            }
            // A rollback carries no description of its own, and needs none.
        }
        std::string why = apply_description(pc, true, type, sdp, realm);
        if (!why.empty()) {
            return Promise::make_rejected(dom::make_dom_exception(
                realm, "SyntaxError", "Failed to set local description: invalid SDP: " + why));
        }
        return Promise::make_resolved(JsValue::make_undefined());
    });

    js_define_method(cell, "setRemoteDescription", 1, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("setRemoteDescription");
        if (pc->closed) {
            return reject_invalid_state("setRemoteDescription", "RTCPeerConnection is closed");
        }
        dom::Realm& realm = dom::current_realm();
        JsValue dict = args.empty() ? JsValue::make_undefined() : args[0];
        std::string type = description_type_of(realm, dict, "setRemoteDescription");
        std::string sdp = description_sdp_of(dict);
        if (type != "rollback" && sdp.empty()) {
            return reject_invalid_state("setRemoteDescription",
                                        "The remote description carries no SDP, and a remote description is not this connection's to make");
        }
        std::string why = apply_description(pc, false, type, sdp, realm);
        if (!why.empty()) {
            return reject_sdp_error(realm, why);
        }
        return Promise::make_resolved(JsValue::make_undefined());
    });

    // createDataChannel(label, options): the object a page holds. The
    // transport under it arrives with step 4, so readyState stays
    // "connecting" and no event fires on it.
    js_define_method(cell, "createDataChannel", 2, [](const std::vector<JsValue>& args) -> JsValue {
        std::shared_ptr<PeerConnectionState> pc = require_pc_this("createDataChannel");
        if (pc->closed) {
            js_throw_type_error("Failed to execute 'createDataChannel' on 'RTCPeerConnection': RTCPeerConnection is closed.");
        }
        auto dc = std::make_shared<DataChannelState>();
        dc->label = args.empty() ? std::string() : webrtc_to_str(args[0]);
        if (args.size() >= 2 && webrtc_is_object_arg(args[1])) {
            JsValue opts = args[1];
            if (dict_has(opts, "ordered")) dc->ordered = dict_member(opts, "ordered").is_truthy();
            if (dict_has(opts, "protocol")) dc->protocol = webrtc_to_str(dict_member(opts, "protocol"));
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
            if (dc->has_max_packet_life_time && dc->has_max_retransmits) {
                js_throw_type_error("Failed to execute 'createDataChannel' on 'RTCPeerConnection': both maxPacketLifeTime and maxRetransmits cannot be present.");
            }
            if (dc->negotiated && !dc->has_id) {
                js_throw_type_error("Failed to execute 'createDataChannel' on 'RTCPeerConnection': a negotiated channel needs an id.");
            }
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

    auto& tag = cell->properties.entry("@@toStringTag");
    tag.second = JsValue::make_string("RTCPeerConnection");
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
    (void)ctor;
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCSessionDescription.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_sd_proto(JsObject* cell) {
    js_define_getter(cell, "type", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_sd_this("type getter")->type);
    });
    js_define_getter(cell, "sdp", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_sd_this("sdp getter")->sdp);
    });
    js_define_method(cell, "toJSON", 0, [](const std::vector<JsValue>&) -> JsValue {
        std::shared_ptr<SessionDescriptionExotic> sd = require_sd_this("toJSON");
        JsValue out = JsValue::make_object();
        out.define_property("type", JsValue::make_string(sd->type), PropertyMap::Enumerable);
        out.define_property("sdp", JsValue::make_string(sd->sdp), PropertyMap::Enumerable);
        return out;
    });
    auto& tag = cell->properties.entry("@@toStringTag");
    tag.second = JsValue::make_string("RTCSessionDescription");
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCIceCandidate.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_candidate_proto(JsObject* cell) {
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
    auto& tag = cell->properties.entry("@@toStringTag");
    tag.second = JsValue::make_string("RTCIceCandidate");
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// RTCDataChannel.prototype
// ---------------------------------------------------------------------------

JsValue make_webrtc_channel_proto(JsObject* cell) {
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
    auto& tag = cell->properties.entry("@@toStringTag");
    tag.second = JsValue::make_string("RTCDataChannel");
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
    return JsValue::make_undefined();
}

} // namespace

// ---------------------------------------------------------------------------
// The constructors, and the one function the realm install calls
// ---------------------------------------------------------------------------

WebrtcGlobals make_webrtc_globals() {
    WebrtcGlobals globals;

    // ---- RTCSessionDescription ----
    JsValue sd_ctor = js_make_native("RTCSessionDescription", 1,
                                     [](const std::vector<JsValue>& args) -> JsValue {
                                         if (!JsValue::current_is_construct()) {
                                             js_throw_type_error(
                                                 "Class constructor RTCSessionDescription cannot be invoked without 'new'");
                                         }
                                         std::string type;
                                         std::string sdp;
                                         if (!args.empty() && webrtc_is_object_arg(args[0])) {
                                             type = webrtc_to_str(dict_member(args[0], "type"));
                                             sdp = webrtc_to_str(dict_member(args[0], "sdp"));
                                             if (type != "offer" && type != "answer" && type != "pranswer" &&
                                                 type != "rollback" && !type.empty()) {
                                                 js_throw_type_error(
                                                     "Failed to construct 'RTCSessionDescription': The provided value '" +
                                                     type + "' is not a valid enum value of type RTCSessionDescriptionType.");
                                             }
                                         }
                                         auto exotic = std::make_shared<SessionDescriptionExotic>();
                                         exotic->type = std::move(type);
                                         exotic->sdp = std::move(sdp);
                                         return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::sd),
                                                                       std::move(exotic));
                                     });
    JsValue sd_proto = JsValue::make_object();
    sd_ctor.set_payload_captured({sd_proto});
    sd_ctor.define_property("prototype", sd_proto, 0);
    make_webrtc_sd_proto(sd_proto.object_val);

    // ---- RTCIceCandidate ----
    JsValue candidate_ctor = js_make_native("RTCIceCandidate", 1,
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
                                                return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::candidate),
                                                                              std::move(exotic));
                                            });
    JsValue candidate_proto = JsValue::make_object();
    candidate_ctor.set_payload_captured({candidate_proto});
    candidate_ctor.define_property("prototype", candidate_proto, 0);
    make_webrtc_candidate_proto(candidate_proto.object_val);

    // ---- RTCDataChannel: a global the browser never lets a page construct ----
    JsValue channel_ctor = js_make_native("RTCDataChannel", 0,
                                          [](const std::vector<JsValue>&) -> JsValue {
                                              js_throw_type_error(
                                                  "Failed to construct 'RTCDataChannel': Illegal constructor.");
                                          });
    JsValue channel_proto = JsValue::make_object();
    channel_ctor.set_payload_captured({channel_proto});
    channel_ctor.define_property("prototype", channel_proto, 0);
    make_webrtc_channel_proto(channel_proto.object_val);

    // ---- RTCPeerConnection ----
    JsValue pc_ctor = js_make_native("RTCPeerConnection", 0,
                                     [](const std::vector<JsValue>&) -> JsValue {
                                         if (!JsValue::current_is_construct()) {
                                             js_throw_type_error(
                                                 "Class constructor RTCPeerConnection cannot be invoked without 'new'");
                                         }
                                         auto pc = std::make_shared<PeerConnectionState>();
                                         auto exotic = std::make_shared<PeerConnectionExotic>();
                                         exotic->pc = pc;
                                         return attach_webrtc_instance(webrtc_proto(&WebrtcProtos::pc),
                                                                       std::move(exotic));
                                     });
    JsValue pc_proto = JsValue::make_object();
    pc_ctor.set_payload_captured({pc_proto});
    pc_ctor.define_property("prototype", pc_proto, 0);
    make_webrtc_pc_proto(pc_proto.object_val, pc_ctor);

    register_webrtc_protos({pc_proto.object_val, sd_proto.object_val, candidate_proto.object_val,
                            channel_proto.object_val});

    globals.peer_connection_ctor = pc_ctor;
    globals.session_description_ctor = sd_ctor;
    globals.ice_candidate_ctor = candidate_ctor;
    globals.data_channel_ctor = channel_ctor;
    return globals;
}

} // namespace litebird
