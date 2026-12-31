#pragma once

#include "litebird/js/JsValue.hpp"

namespace litebird {

struct WebrtcGlobals {
    JsValue peer_connection_ctor;
    JsValue session_description_ctor;
    JsValue ice_candidate_ctor;
    JsValue data_channel_ctor;
};

/// `RTCPeerConnection`, `RTCSessionDescription`, `RTCIceCandidate` and
/// `RTCDataChannel` for one realm: step 1 of
/// `docs/tasks/1368-webrtc-does-not-exist.md`, offers and answers without a
/// network. The SDP is written and read per RFC 8829 (JSEP) and RFC 8866; the
/// signalling state machine is RFC 8829 §5.6's table. There is no ICE, no
/// DTLS and no SCTP yet: the `m=application` section is written so a step-2
/// ICE engine can fill the ports in, and the `a=fingerprint` is random bytes
/// that stand in for the certificate DTLS brings.
///
/// The constructors are illegal to call without `new`, as in a browser,
/// except `RTCDataChannel`, which a browser does not let a page construct at
/// all.
WebrtcGlobals make_webrtc_globals();

} // namespace litebird
