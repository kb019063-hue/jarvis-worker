#pragma once

#include "litebird/js/JsValue.hpp"

namespace litebird {

struct WebrtcGlobals {
    JsValue peer_connection_ctor;
    JsValue session_description_ctor;
    JsValue ice_candidate_ctor;
    JsValue data_channel_ctor;
    JsValue rtc_error_ctor;
    JsValue rtc_error_event_ctor;
};

/// `RTCPeerConnection`, `RTCSessionDescription`, `RTCIceCandidate`,
/// `RTCDataChannel`, `RTCError`, and `RTCErrorEvent` for one realm
/// (`docs/tasks/1368-webrtc-does-not-exist.md`). `Window` realms expose all
/// six constructors; worker realms expose only `RTCDataChannel`, matching
/// WebRTC 1.0's `[Exposed]` attributes and Chromium 158.
WebrtcGlobals make_webrtc_globals();

} // namespace litebird
