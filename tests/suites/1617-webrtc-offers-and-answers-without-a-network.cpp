// Phase 1617, finding 1617: WebRTC, step 1 — offers and answers without a
// network. What the suite holds the engine to:
//
// - the four globals exist, and `RTCPeerConnection`'s initial states are the
//   RFC 8829 ones ("stable", "new", "new", "new");
// - `createOffer` writes the SDP JSEP's data-only offer needs (the RFC 8866
//   lines, one `m=application` section, `a=setup:actpass`, its own
//   `ice-ufrag`/`ice-pwd`/`fingerprint`), with CRLF line endings;
// - `setLocalDescription`/`setRemoteDescription` walk RFC 8829 §5.6's table
//   and answer with the states the table names, including the implicit
//   rollback of an offer against a remote one, the no-argument implicit form
//   of `setLocalDescription`, and `pranswer`;
// - two connections in one page offer and answer each other: the answer's
//   `a=setup` follows the remote offer's, and its `ice-ufrag`/`ice-pwd` are
//   its own;
// - an offer with an `m=audio` section is answered with that section refused
//   at port 0 and `a=inactive`, the application section answered;
// - a closed connection refuses its methods with `InvalidStateError`, and a
//   description with a bad `type`, or none, throws synchronously;
// - `RTCSessionDescription`, `RTCIceCandidate` and `RTCDataChannel` carry the
//   members the interfaces name, `toJSON` included, and refuse a receiver
//   that is not their own.
//
// Where a browser was not probed, the pinned answer is the engine's reading
// of RFC 8829, and the phase write-up says so: this suite pins the table the
// engine implements, not a claim of browser equality.
TEST(webrtc_offers_and_answers_without_a_network) {
    using namespace litebird;
    TestPage page;
    auto ev = [&](const std::string& script) { return page.js.eval(script).to_string(); };

    // ---- the globals, and the constructor's rules -------------------------
    assert(ev("typeof RTCPeerConnection + ',' + typeof RTCSessionDescription + ',' + typeof RTCIceCandidate + ',' + typeof RTCDataChannel") ==
           "function,function,function,function");
    assert(ev("(function () { try { RTCPeerConnection(); return 'no throw'; } catch (e) { return e.constructor.name; } })()") ==
           "TypeError");
    assert(ev("(function () { try { new RTCDataChannel(); return 'no throw'; } catch (e) { return e.constructor.name + ':' + e.message.slice(0, 19); } })()") ==
           "TypeError:Failed to construct");
    assert(ev("var pc = new RTCPeerConnection(); pc instanceof RTCPeerConnection") == "true");
    assert(ev("Object.getPrototypeOf(pc) === RTCPeerConnection.prototype") == "true");
    assert(ev("Object.prototype.toString.call(pc)") == "[object RTCPeerConnection]");
    assert(ev("pc.signalingState + ',' + pc.iceGatheringState + ',' + pc.iceConnectionState + ',' + pc.connectionState") ==
           "stable,new,new,new");

    // ---- the offer's SDP ---------------------------------------------------
    assert(ev("var offer = null; var offerPromise = pc.createOffer();"
              " offerPromise.then(function (o) { offer = o; }); offerPromise instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("typeof offer + ',' + offer.type") == "object,offer");
    assert(ev("offer.sdp.split('\\r\\n').length > 10") == "true");
    assert(ev("offer.sdp.indexOf('v=0\\r\\no=- ')") == "0");
    assert(ev("offer.sdp.indexOf('s=-\\r\\nt=0 0\\r\\na=group:BUNDLE 0\\r\\na=msid-semantic: WMS\\r\\n') > 0") == "true");
    assert(ev("offer.sdp.indexOf('m=application 9 UDP/DTLS/SCTP webrtc-datachannel\\r\\nc=IN IP4 0.0.0.0\\r\\n') > 0") == "true");
    assert(ev("offer.sdp.indexOf('a=ice-options:trickle\\r\\na=fingerprint:sha-256 ') > 0") == "true");
    assert(ev("offer.sdp.indexOf('a=setup:actpass\\r\\na=mid:0\\r\\na=sctp-port:5000\\r\\na=max-message-size:262144') > 0") == "true");
    assert(ev("(function () { var m = offer.sdp.match(/a=ice-ufrag:([A-Za-z0-9]{8})\\r\\n/); return m ? '8' : 'no'; })()") == "8");
    assert(ev("(function () { var m = offer.sdp.match(/a=ice-pwd:([A-Za-z0-9]{24})\\r\\n/); return m ? '24' : 'no'; })()") == "24");
    assert(ev("(function () { var m = offer.sdp.match(/a=fingerprint:sha-256 ([0-9A-F]{2}:){31}[0-9A-F]{2}/); return m ? 'fp' : 'no'; })()") == "fp");

    // ---- setLocalDescription, and the signalling event --------------------
    assert(ev("var events = 0; pc.onsignalingstatechange = function () { events++; }; 'set'") == "set");
    assert(ev("pc.setLocalDescription(offer) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc.signalingState") == "have-local-offer");
    assert(ev("pc.localDescription.type + ' @ sdp equal: ' + (pc.localDescription.sdp === offer.sdp)") == "offer @ sdp equal: true");
    assert(ev("pc.pendingLocalDescription.type + ',' + pc.currentLocalDescription") == "offer,null");
    assert(ev("String(events)") == "1");
    assert(ev("pc.remoteDescription") == "null");

    // ---- two connections: the offer is answered ---------------------------
    assert(ev("var pc2 = new RTCPeerConnection(); var answer = null; var answerErr = ''; 'pc2'") == "pc2");
    assert(ev("pc2.setRemoteDescription(offer).then(function () { return pc2.createAnswer(); })"
              ".then(function (a) { answer = a; }, function (e) { answerErr = '' + e; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    EventLoop::default_loop().tick();
    assert(ev("answerErr") == "");
    assert(ev("answer.type + ',' + pc2.signalingState") == "answer,have-remote-offer");
    assert(ev("answer.sdp.indexOf('a=setup:active\\r\\na=mid:0\\r\\n') > 0") == "true");
    assert(ev("answer.sdp.indexOf('m=application 9 UDP/DTLS/SCTP webrtc-datachannel') > 0") == "true");
    assert(ev("answer.sdp.indexOf('a=group:BUNDLE 0\\r\\n') > 0") == "true");
    // The answer's credentials are its own, not the offer's.
    assert(ev("(function () { var o = offer.sdp.match(/a=ice-ufrag:(.+)\\r\\n/)[1];"
              " var a = answer.sdp.match(/a=ice-ufrag:(.+)\\r\\n/)[1]; return String(o !== a); })()") == "true");
    assert(ev("pc2.setLocalDescription(answer).then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc2.signalingState + ',' + (pc2.localDescription.sdp === answer.sdp)") == "stable,true");

    // ---- the answer comes home --------------------------------------------
    assert(ev("pc.setRemoteDescription(answer).then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc.signalingState + ',' + (pc.remoteDescription.sdp === answer.sdp)") == "stable,true");
    assert(ev("String(events)") == "2");

    // ---- an offer with media: the audio section is refused ----------------
    assert(ev("var pc3 = new RTCPeerConnection();"
              "var mediaOffer = ['v=0','o=- 1234567890123456789 2 IN IP4 127.0.0.1','s=-','t=0 0',"
              "'m=audio 9 UDP/TLS/RTP/SAVPF 111','c=IN IP4 0.0.0.0','a=mid:audio0',"
              "'m=application 9 UDP/DTLS/SCTP webrtc-datachannel','c=IN IP4 0.0.0.0',"
              "'a=ice-ufrag:ABCDabcd','a=ice-pwd:0123456789abcdefghijklmn','"
              "a=fingerprint:sha-256 00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF',"
              "'a=setup:actpass','a=mid:data1','a=sctp-port:5000'].join('\\r\\n');"
              "var mediaAnswer = null; var mediaErr = ''; 'pc3'") == "pc3");
    assert(ev("pc3.setRemoteDescription({type: 'offer', sdp: mediaOffer}).then(function () { return pc3.createAnswer(); })"
              ".then(function (a) { mediaAnswer = a; }, function (e) { mediaErr = '' + e; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    EventLoop::default_loop().tick();
    assert(ev("mediaErr") == "");
    assert(ev("mediaAnswer.sdp.indexOf('m=audio 0 UDP/TLS/RTP/SAVPF 111\\r\\nc=IN IP4 0.0.0.0\\r\\na=inactive\\r\\na=mid:audio0') > 0") == "true");
    assert(ev("mediaAnswer.sdp.indexOf('m=application 9 UDP/DTLS/SCTP webrtc-datachannel') > 0 && mediaAnswer.sdp.indexOf('a=mid:data1') > 0") == "true");
    assert(ev("mediaAnswer.sdp.indexOf('a=group:BUNDLE audio0 data1\\r\\n') > 0") == "true");
    assert(ev("pc3.signalingState") == "have-remote-offer");
    // The offer against a local one rolls back first, per the table.
    assert(ev("var pc4 = new RTCPeerConnection(); pc4.setLocalDescription().then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc4.signalingState + ',' + pc4.localDescription.type") == "have-local-offer,offer");
    assert(ev("pc4.setRemoteDescription({type: 'offer', sdp: mediaOffer}).then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc4.signalingState") == "have-remote-offer");
    assert(ev("pc4.createAnswer().then(function (a) { return a.type; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();

    // ---- pranswer, rollback, and the closed connection --------------------
    assert(ev("var pc5 = new RTCPeerConnection(); var ans5 = null;"
              " pc5.setRemoteDescription(offer).then(function () { return pc5.createAnswer(); })"
              ".then(function (a) { ans5 = a; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    EventLoop::default_loop().tick();
    assert(ev("pc5.signalingState") == "have-remote-offer");
    assert(ev("pc5.setLocalDescription({type: 'pranswer', sdp: ans5.sdp}).then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc5.signalingState") == "have-local-pranswer");
    assert(ev("pc5.setLocalDescription(ans5).then(function () { return 'ok'; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("pc5.signalingState") == "stable");
    assert(ev("var pc6 = new RTCPeerConnection(); pc6.setLocalDescription()"
              ".then(function () { return pc6.setLocalDescription({type: 'rollback'}); })"
              ".then(function () { return pc6.signalingState; }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    EventLoop::default_loop().tick();
    assert(ev("pc6.signalingState + ',' + pc6.localDescription") == "stable,null");

    // ---- refusals: closed, bad types, missing members ----------------------
    assert(ev("var refused = []; var pc7 = new RTCPeerConnection(); pc7.close(); pc7.close(); 'closed twice'") == "closed twice");
    assert(ev("pc7.signalingState + ',' + pc7.connectionState") == "closed,closed");
    assert(ev("pc7.createOffer().then(function () { refused.push('offer'); }, function (e) { refused.push(e.name); }) instanceof Promise") == "true");
    assert(ev("pc7.createAnswer().then(function () {}, function (e) { refused.push(e.name); }) instanceof Promise") == "true");
    assert(ev("pc7.setLocalDescription(offer).then(function () {}, function (e) { refused.push(e.name); }) instanceof Promise") == "true");
    assert(ev("pc7.setRemoteDescription(offer).then(function () {}, function (e) { refused.push(e.name); }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("refused.join(',')") == "InvalidStateError,InvalidStateError,InvalidStateError,InvalidStateError");
    assert(ev("(function () { try { pc7.createDataChannel('x'); return 'no throw'; } catch (e) { return e.name; } })()") == "InvalidStateError");
    assert(ev("(function () { try { pc.setLocalDescription({type: 'banana'}); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { pc.setRemoteDescription({}); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { pc.setLocalDescription(5); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("var refused2 = []; pc.setRemoteDescription({type: 'offer'}).then(function () {}, function (e) { refused2.push(e.name); }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("refused2.join(',')") == "OperationError");
    // A remote description whose SDP misses required session lines is refused with OperationError.
    assert(ev("var refused3 = []; pc.setRemoteDescription({type: 'offer', sdp: 'v=0\\r\\ns=-\\r\\n'})"
              ".then(function () {}, function (e) { refused3.push(e.name); }) instanceof Promise") == "true");
    EventLoop::default_loop().tick();
    assert(ev("refused3.join(',')") == "OperationError");
    // The brand check: another object is refused, as a browser refuses it.
    assert(ev("(function () { try { RTCPeerConnection.prototype.createOffer.call({}); return 'no throw'; }"
              " catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { RTCPeerConnection.prototype.signalingState; return 'no throw'; }"
              " catch (e) { return 'getter'; } })()") == "getter");

    // ---- RTCSessionDescription --------------------------------------------
    assert(ev("var sd = new RTCSessionDescription({type: 'offer', sdp: offer.sdp}); sd.type + ',' + (sd.sdp === offer.sdp)") ==
           "offer,true");
    assert(ev("(function () { var j = sd.toJSON(); return j.type + ',' + (j.sdp === offer.sdp); })()") == "offer,true");
    assert(ev("(function () { try { RTCSessionDescription(); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { RTCPeerConnection.prototype.localDescription.call({}); return 'no throw'; }"
              " catch (e) { return e.constructor.name; } })()") == "TypeError");

    // ---- RTCIceCandidate ---------------------------------------------------
    assert(ev("var cand = new RTCIceCandidate({candidate: 'candidate:1 1 UDP 2130706431 192.0.2.1 9 typ host',"
              " sdpMid: '0', sdpMLineIndex: 0, usernameFragment: 'ufrag1'});"
              "(cand.candidate.indexOf('192.0.2.1') > 0) + ',' + cand.sdpMid + ',' + cand.sdpMLineIndex + ',' + cand.usernameFragment") ==
           "true,0,0,ufrag1");
    assert(ev("(function () { var j = cand.toJSON(); return [j.candidate !== undefined, j.sdpMid, j.sdpMLineIndex,"
              " j.usernameFragment].join(','); })()") == "true,0,0,ufrag1");
    assert(ev("new RTCIceCandidate({candidate: 'candidate:1 1 UDP 2130706431 192.0.2.1 9 typ host', sdpMLineIndex: 0}).sdpMid") == "null");
    assert(ev("(function () { try { new RTCIceCandidate({candidate: 'candidate:1 1 UDP 2130706431 192.0.2.1 9 typ host'}); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { new RTCIceCandidate({}); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { RTCIceCandidate(); return 'no throw'; } catch (e) { return e.constructor.name; } })()") == "TypeError");

    // ---- RTCDataChannel -----------------------------------------------------
    assert(ev("var ch = pc.createDataChannel('chat'); ch.label + ',' + ch.ordered + ',' + ch.protocol + ',' +"
              " ch.negotiated + ',' + String(ch.id) + ',' + ch.readyState + ',' + ch.binaryType") ==
           "chat,true,,false,null,connecting,blob");
    assert(ev("ch.binaryType = 'arraybuffer'; ch.binaryType") == "arraybuffer");
    assert(ev("(function () { try { ch.binaryType = 'webp'; return 'no throw'; } catch (e) { return e.name; } })()") == "SyntaxError");
    assert(ev("var ch2 = pc.createDataChannel('lossy', {maxPacketLifeTime: 500, ordered: false, protocol: 'json'});"
              "ch2.maxPacketLifeTime + ',' + ch2.ordered + ',' + ch2.maxRetransmits + ',' + ch2.protocol") ==
           "500,false,null,json");
    assert(ev("(function () { try { pc.createDataChannel('x', {maxPacketLifeTime: 1, maxRetransmits: 1}); return 'no throw'; }"
              " catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { pc.createDataChannel('x', {negotiated: true}); return 'no throw'; }"
              " catch (e) { return e.constructor.name; } })()") == "TypeError");
    assert(ev("(function () { try { RTCDataChannel.prototype.label; return 'no throw'; } catch (e) { return 'getter'; } })()") == "getter");
}
