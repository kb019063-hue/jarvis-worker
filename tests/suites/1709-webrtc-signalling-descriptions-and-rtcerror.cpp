// Phase 1709, finding 1709: WebRTC signalling pending/current split, session
// versions, EventTarget inheritance, Worker exposure, and RTCError/RTCErrorEvent,
// verified against Chromium 158.0.0.
TEST(webrtc_signalling_descriptions_and_rtcerror) {
    using namespace litebird;
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage page;
        JsInterpreter& js = page.js;
        auto ev = [&](const std::string& script) { return js.eval(script).to_string(); };

        // ---- 1. Window globals, prototypes, and EventTarget inheritance -----
        assert(ev("[typeof RTCPeerConnection, typeof RTCSessionDescription, typeof RTCIceCandidate,"
                  " typeof RTCDataChannel, typeof RTCError, typeof RTCErrorEvent].join(',')") ==
               "function,function,function,function,function,function");
        assert(ev("[Object.getPrototypeOf(RTCPeerConnection.prototype) === EventTarget.prototype,"
                  " Object.getPrototypeOf(RTCPeerConnection) === EventTarget,"
                  " RTCPeerConnection.prototype.constructor === RTCPeerConnection].join(',')") ==
               "true,true,true");
        assert(ev("[Object.getPrototypeOf(RTCDataChannel.prototype) === EventTarget.prototype,"
                  " Object.getPrototypeOf(RTCDataChannel) === EventTarget,"
                  " RTCDataChannel.prototype.constructor === RTCDataChannel].join(',')") ==
               "true,true,true");
        assert(ev("[Object.getPrototypeOf(RTCError.prototype) === DOMException.prototype,"
                  " Object.getPrototypeOf(RTCError) === DOMException,"
                  " RTCError.prototype.constructor === RTCError].join(',')") ==
               "true,true,true");
        assert(ev("[Object.getPrototypeOf(RTCErrorEvent.prototype) === Event.prototype,"
                  " Object.getPrototypeOf(RTCErrorEvent) === Event,"
                  " RTCErrorEvent.prototype.constructor === RTCErrorEvent].join(',')") ==
               "true,true,true");

        assert(ev("var pc0 = new RTCPeerConnection(); var dc0 = pc0.createDataChannel('ctrl');"
                  "[pc0 instanceof EventTarget, dc0 instanceof EventTarget,"
                  " pc0.localDescription === null, pc0.pendingLocalDescription === null,"
                  " pc0.currentLocalDescription === null, pc0.remoteDescription === null,"
                  " pc0.pendingRemoteDescription === null, pc0.currentRemoteDescription === null,"
                  " pc0.canTrickleIceCandidates === null].join(',')") ==
               "true,true,true,true,true,true,true,true,true");

        assert(ev("var hits1709 = [];"
                  "function hPc(e) { hits1709.push('pc:' + e.type); }"
                  "pc0.addEventListener('ping', hPc);"
                  "pc0.dispatchEvent(new Event('ping'));"
                  "pc0.removeEventListener('ping', hPc);"
                  "pc0.dispatchEvent(new Event('ping'));"
                  "dc0.addEventListener('pong', function (e) { hits1709.push('dc:' + e.type); });"
                  "dc0.dispatchEvent(new Event('pong'));"
                  "hits1709.join(',')") == "pc:ping,dc:pong");

        assert(ev("[pc0.onsignalingstatechange, pc0.onicecandidate, pc0.onicecandidateerror,"
                  " pc0.oniceconnectionstatechange, pc0.onicegatheringstatechange,"
                  " pc0.onconnectionstatechange, pc0.onnegotiationneeded,"
                  " pc0.ondatachannel, pc0.ontrack].every(function (v) { return v === null; })") == "true");
        assert(ev("[dc0.onopen, dc0.onbufferedamountlow, dc0.onerror,"
                  " dc0.onclosing, dc0.onclose, dc0.onmessage].every(function (v) { return v === null; })") == "true");

        pc0_close:
        assert(ev("pc0.close();"
                  "(function () { try { pc0.createDataChannel('x'); return 'ok'; }"
                  " catch (e) { return (e instanceof DOMException) + ':' + e.name; } })()") ==
               "true:InvalidStateError");
        (void)&&pc0_close;
        assert(ev("JSON.stringify((new RTCSessionDescription()).toJSON())") ==
               "{\"type\":null,\"sdp\":\"\"}");

        // ---- 2. RTCError and RTCErrorEvent ----------------------------------
        assert(ev("var eDef = new RTCError({errorDetail: 'sdp-syntax-error'});"
                  "[eDef instanceof RTCError, eDef instanceof DOMException, eDef instanceof Error,"
                  " Object.prototype.toString.call(eDef), eDef.name, eDef.code, eDef.message,"
                  " eDef.errorDetail, eDef.sdpLineNumber === null, eDef.sctpCauseCode === null,"
                  " eDef.receivedAlert === null, eDef.sentAlert === null,"
                  " eDef.httpRequestStatusCode === null].join('|')") ==
               "true|true|true|[object RTCError]|OperationError|0||sdp-syntax-error|true|true|true|true|true");

        assert(ev("var eFull = new RTCError({"
                  "  errorDetail: 'sctp-failure', sdpLineNumber: -3, sctpCauseCode: 12,"
                  "  receivedAlert: -1, sentAlert: '9', httpRequestStatusCode: null"
                  "}, 'boom');"
                  "[eFull.errorDetail, eFull.message, eFull.sdpLineNumber, eFull.sctpCauseCode,"
                  " eFull.receivedAlert, eFull.sentAlert, eFull.httpRequestStatusCode].join('|')") ==
               "sctp-failure|boom|-3|12|4294967295|9|0");

        assert(ev("['data-channel-failure','dtls-failure','fingerprint-failure','sctp-failure',"
                  " 'sdp-syntax-error','hardware-encoder-not-available','hardware-encoder-error',"
                  " 'idp-bad-script-failure','idp-execution-failure','idp-load-failure',"
                  " 'idp-need-login','idp-timeout','idp-tls-failure','idp-token-expired',"
                  " 'idp-token-invalid'].every(function (d) {"
                  "   return new RTCError({errorDetail: d}).errorDetail === d;"
                  " })") == "true");

        assert(ev("["
                  "  (function(){try{RTCError({errorDetail:'dtls-failure'});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCError();return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCError({});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCError({errorDetail:'nope'});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{RTCError.prototype.errorDetail;return 'ok';}catch(e){return e.name;}})()"
                  "].join(',')") == "TypeError,TypeError,TypeError,TypeError,TypeError");

        assert(ev("var evErr = new RTCErrorEvent('rtc-err', {error: eFull, bubbles: true, cancelable: true});"
                  "[evErr instanceof RTCErrorEvent, evErr instanceof Event,"
                  " Object.prototype.toString.call(evErr), evErr.type, evErr.bubbles,"
                  " evErr.cancelable, evErr.error === eFull].join('|')") ==
               "true|true|[object RTCErrorEvent]|rtc-err|true|true|true");

        assert(ev("["
                  "  (function(){try{RTCErrorEvent('e',{error:eFull});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCErrorEvent('e');return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCErrorEvent('e',{});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{new RTCErrorEvent('e',{error:new DOMException('x','OperationError')});return 'ok';}catch(e){return e.name;}})(),"
                  "  (function(){try{RTCErrorEvent.prototype.error;return 'ok';}catch(e){return e.name;}})()"
                  "].join(',')") == "TypeError,TypeError,TypeError,TypeError,TypeError");

        // Ensure GC traces `error` held inside `RTCErrorEvent` even after the JS root is dropped.
        assert(ev("var heldEv = new RTCErrorEvent('gc-err', {error: new RTCError({errorDetail: 'dtls-failure', receivedAlert: 42}, 'tls')});"
                  "eFull = null; eDef = null; evErr = null; 'armed'") == "armed");
        Heap::default_heap().collect_garbage();
        assert(ev("heldEv.error.errorDetail + ':' + heldEv.error.receivedAlert + ':' + heldEv.error.message") ==
               "dtls-failure:42:tls");

        // ---- 3. Pending vs current descriptions, versions, glare, rollback --
        js.eval(R"JS(
            function snap1709(p) {
              function t(d) { return d ? d.type : 'null'; }
              return [
                p.signalingState,
                t(p.localDescription), t(p.pendingLocalDescription), t(p.currentLocalDescription),
                t(p.remoteDescription), t(p.pendingRemoteDescription), t(p.currentRemoteDescription),
                String(p.canTrickleIceCandidates)
              ].join(',');
            }
            function orig1709(sdp) {
              var m = sdp.match(/\bo=- (\d+) (\d+) IN IP4 127\.0\.0\.1\r\n/);
              return m ? {id: m[1], ver: m[2]} : {id: 'bad', ver: 'bad'};
            }
            var flowLog = [];
            var pcA = new RTCPeerConnection();
            var pcB = new RTCPeerConnection();
            var aStates = [];
            pcA.addEventListener('signalingstatechange', function () { aStates.push(pcA.signalingState); });
            pcA.createDataChannel('c');
            var o1, o2, ans1;
            pcA.createOffer().then(function (x) {
              o1 = x;
              return pcA.createOffer();
            }).then(function (y) {
              o2 = y;
              var r1 = orig1709(o1.sdp), r2 = orig1709(o2.sdp);
              var fp1 = o1.sdp.match(/a=fingerprint:(.*)\r\n/)[1];
              var fp2 = o2.sdp.match(/a=fingerprint:(.*)\r\n/)[1];
              flowLog.push('vers:' + [r1.id === r2.id, fp1 === fp2, r1.ver, r2.ver].join(','));
              var badFp = o2.sdp.replace(/a=fingerprint:sha-256 [0-9A-F:]+/,
                'a=fingerprint:sha-256 00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00');
              return pcA.setLocalDescription({type: 'offer', sdp: badFp}).then(
                function () { flowLog.push('tamper:ok'); },
                function (e) { flowLog.push('tamper:' + e.name); }
              );
            }).then(function () {
              return pcA.setLocalDescription(o2);
            }).then(function () {
              flowLog.push('a_hlo:' + snap1709(pcA));
              return pcB.setRemoteDescription(o2);
            }).then(function () {
              flowLog.push('b_hro:' + snap1709(pcB));
              return pcB.createAnswer();
            }).then(function (a) {
              ans1 = a;
              return pcB.setLocalDescription({type: 'pranswer', sdp: ans1.sdp});
            }).then(function () {
              flowLog.push('b_hlpra:' + snap1709(pcB));
              return pcB.setLocalDescription(ans1);
            }).then(function () {
              flowLog.push('b_stable:' + snap1709(pcB));
              return pcA.setRemoteDescription({type: 'pranswer', sdp: ans1.sdp});
            }).then(function () {
              flowLog.push('a_hrpra:' + snap1709(pcA));
              return pcA.setRemoteDescription(ans1);
            }).then(function () {
              flowLog.push('a_stable:' + snap1709(pcA));
              flowLog.push('a_events:' + aStates.join(','));
              return pcA.setLocalDescription();
            }).then(function () {
              flowLog.push('reneg:' + snap1709(pcA) + '|' +
                orig1709(pcA.pendingLocalDescription.sdp).ver + '|' +
                orig1709(pcA.currentLocalDescription.sdp).ver);
              return pcA.setLocalDescription({type: 'rollback'});
            }).then(function () {
              flowLog.push('reneg_rb:' + snap1709(pcA) + '|' +
                orig1709(pcA.currentLocalDescription.sdp).ver);
            });
        )JS");
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

        assert(ev("flowLog[0]") == "vers:true,true,2,3");
        assert(ev("flowLog[1]") == "tamper:InvalidModificationError");
        assert(ev("flowLog[2]") == "a_hlo:have-local-offer,offer,offer,null,null,null,null,null");
        assert(ev("flowLog[3]") == "b_hro:have-remote-offer,null,null,null,offer,offer,null,true");
        assert(ev("flowLog[4]") == "b_hlpra:have-local-pranswer,pranswer,pranswer,null,offer,offer,null,true");
        assert(ev("flowLog[5]") == "b_stable:stable,answer,null,answer,offer,null,offer,true");
        assert(ev("flowLog[6]") == "a_hrpra:have-remote-pranswer,offer,offer,null,pranswer,pranswer,null,true");
        assert(ev("flowLog[7]") == "a_stable:stable,offer,null,offer,answer,null,answer,true");
        assert(ev("flowLog[8]") == "a_events:have-local-offer,have-remote-pranswer,stable");
        assert(ev("flowLog[9]") == "reneg:have-local-offer,offer,offer,offer,answer,null,answer,true|4|3");
        assert(ev("flowLog[10]") == "reneg_rb:stable,offer,null,offer,answer,null,answer,true|3");

        // Glare (including re-entrant close() inside signalingstatechange) + validation errors
        js.eval(R"JS(
            var g1Log = [], gCloseLog = [], pValLog = [];
            var g1 = new RTCPeerConnection();
            var g1States = [];
            g1.addEventListener('signalingstatechange', function () { g1States.push(g1.signalingState); });
            var noTrickle = o2.sdp.replace('a=ice-options:trickle\r\n', '');
            g1.setLocalDescription({}).then(function () {
              return g1.setRemoteDescription({type: 'offer', sdp: noTrickle});
            }).then(function () {
              g1Log.push('glare:' + g1States.join(',') + '|' + snap1709(g1));
              return g1.setRemoteDescription({type: 'rollback'});
            }).then(function () {
              g1Log.push('glare_rb:' + snap1709(g1));
            });

            var gClose = new RTCPeerConnection();
            gClose.setLocalDescription().then(function () {
              gClose.onsignalingstatechange = function () {
                if (gClose.signalingState === 'stable') gClose.close();
              };
              return gClose.setRemoteDescription(o2);
            }).then(
              function () { gCloseLog.push('reentrant_close:ok'); },
              function (e) { gCloseLog.push('reentrant_close:' + e.name + ':' + gClose.signalingState); }
            );

            var pVal = new RTCPeerConnection();
            pVal.setLocalDescription(o2).then(
              function () {}, function (e) { pValLog.push('foreign:' + e.name); }
            ).then(function () {
              return pVal.setLocalDescription({type: 'rollback'}).then(
                function () {}, function (e) { pValLog.push('rb_stable:' + e.name); }
              );
            }).then(function () {
              return pVal.createAnswer().then(
                function () {}, function (e) { pValLog.push('ca_stable:' + e.name); }
              );
            }).then(function () {
              return pVal.setRemoteDescription({type: 'offer', sdp: ''}).then(
                function () {}, function (e) { pValLog.push('empty:' + e.name); }
              );
            }).then(function () {
              var noIce = o2.sdp.replace(/a=ice-ufrag:.*\r\n/, '').replace(/a=ice-pwd:.*\r\n/, '');
              return pVal.setRemoteDescription({type: 'offer', sdp: noIce}).then(
                function () {}, function (e) { pValLog.push('no_ice:' + e.name); }
              );
            }).then(function () {
              var noFp = o2.sdp.replace(/a=fingerprint:.*\r\n/, '');
              return pVal.setRemoteDescription({type: 'offer', sdp: noFp}).then(
                function () {}, function (e) { pValLog.push('no_fp:' + e.name); }
              );
            }).then(function () {
              var sessOnly = 'v=0\r\no=- 999 2 IN IP4 127.0.0.1\r\ns=-\r\nt=0 0\r\n';
              return pVal.setRemoteDescription({type: 'offer', sdp: sessOnly}).then(
                function () { pValLog.push('sess_only:' + pVal.signalingState + ':' + pVal.canTrickleIceCandidates); },
                function (e) { pValLog.push('sess_only:err:' + e.name); }
              );
            });
        )JS");
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

        assert(ev("g1Log.join(' | ')") ==
               "glare:have-local-offer,stable,have-remote-offer|have-remote-offer,null,null,null,offer,offer,null,false"
               " | glare_rb:stable,null,null,null,null,null,null,null");
        assert(ev("gCloseLog.join(' | ')") == "reentrant_close:InvalidStateError:closed");
        assert(ev("pValLog.join(' | ')") ==
               "foreign:InvalidModificationError"
               " | rb_stable:InvalidStateError"
               " | ca_stable:InvalidStateError"
               " | empty:OperationError"
               " | no_ice:InvalidAccessError"
               " | no_fp:InvalidAccessError"
               " | sess_only:have-remote-offer:null");

        // ---- 4. DedicatedWorker exposure (classic & module) -----------------
        const auto wait_for = [](JsInterpreter& interpreter, const std::string& expression) {
            const auto start = std::chrono::steady_clock::now();
            while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
                EventLoop::default_loop().tick();
                EventLoop::default_loop().run_microtasks();
                if (interpreter.eval(expression).is_truthy()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return interpreter.eval(expression).is_truthy();
        };

        std::string worker_code =
            "postMessage([typeof RTCPeerConnection, typeof RTCSessionDescription,"
            " typeof RTCIceCandidate, typeof RTCDataChannel, typeof RTCError,"
            " typeof RTCErrorEvent, typeof self.RTCDataChannel,"
            " Object.getPrototypeOf(RTCDataChannel.prototype) === EventTarget.prototype].join(\"|\"));";
        for (const char* opts : {"", ",{type:'module'}"}) {
            js.eval(std::string("var wReply1709='',wErr1709='';"
                                "var w1709=new Worker('data:text/javascript,'+encodeURIComponent(") +
                    "'" + worker_code + "'" + ")" + opts + ");"
                    "w1709.onmessage=function(e){wReply1709=e.data;};"
                    "w1709.onerror=function(e){wErr1709=e.message;};");
            assert(wait_for(js, "wReply1709!=='' || wErr1709!==''"));
            assert(ev("wErr1709") == "");
            assert(ev("wReply1709") ==
                   "undefined|undefined|undefined|function|undefined|undefined|function|true");
            js.eval("w1709.terminate(); w1709=null;");
            WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
