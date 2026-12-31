// Phase 1742, finding 1742: WebRTC step 2 — ICE candidates, ICE events,
// addIceCandidate, mDNS UDP host gathering, RFC 8489 STUN connectivity checks,
// raw UDP wire verification, and deterministic wire-parser fuzzing, verified
// against Chromium 158.0.0.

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

TEST(webrtc_ice_candidates_events_mdns_and_stun) {
    using namespace litebird;
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage page;
        JsInterpreter& js = page.js;
        auto ev = [&](const std::string& script) { return js.eval(script).to_string(); };

        // ---- 1. Window globals, prototypes, and Event inheritance -----------
        assert(ev("[typeof RTCIceCandidate, typeof RTCPeerConnectionIceEvent,"
                  " typeof RTCPeerConnectionIceErrorEvent,"
                  " RTCIceCandidate.length, RTCPeerConnectionIceEvent.length,"
                  " RTCPeerConnectionIceErrorEvent.length].join(',')") ==
               "function,function,function,0,1,2");

        assert(ev("Object.getOwnPropertyNames(RTCIceCandidate.prototype).sort().join(',')") ==
               "address,candidate,component,constructor,foundation,port,priority,protocol,"
               "relatedAddress,relatedPort,relayProtocol,sdpMLineIndex,sdpMid,tcpType,toJSON,"
               "type,url,usernameFragment");
        assert(ev("Object.getOwnPropertyNames(RTCPeerConnectionIceEvent.prototype).sort().join(',')") ==
               "candidate,constructor");
        assert(ev("Object.getOwnPropertyNames(RTCPeerConnectionIceErrorEvent.prototype).sort().join(',')") ==
               "address,constructor,errorCode,errorText,hostCandidate,port,url");

        assert(ev("[Object.getPrototypeOf(RTCPeerConnectionIceEvent.prototype) === Event.prototype,"
                  " Object.getPrototypeOf(RTCPeerConnectionIceEvent) === Event,"
                  " Object.getPrototypeOf(RTCPeerConnectionIceErrorEvent.prototype) === Event.prototype,"
                  " Object.getPrototypeOf(RTCPeerConnectionIceErrorEvent) === Event].join(',')") ==
               "true,true,true,true");

        // ---- 2. RTCIceCandidate construction, RFC 8839 parsing, toJSON ------
        assert(ev("var srflx1742 = 'candidate:842163049 1 UDP 1677729535 192.0.2.1 54400 typ srflx"
                  " raddr 10.0.0.1 rport 50000 generation 0 ufrag abcd network-cost 999';"
                  "var cSrflx = new RTCIceCandidate({candidate: srflx1742, sdpMid: '0', sdpMLineIndex: 0});"
                  "[cSrflx.foundation, cSrflx.component, cSrflx.priority, cSrflx.address,"
                  " cSrflx.protocol, cSrflx.port, cSrflx.type, cSrflx.tcpType,"
                  " cSrflx.relatedAddress, cSrflx.relatedPort, cSrflx.usernameFragment,"
                  " cSrflx.relayProtocol, cSrflx.url].map(String).join('|')") ==
               "842163049|rtp|1677729535|192.0.2.1|udp|54400|srflx|null|10.0.0.1|50000|null|null|null");

        assert(ev("JSON.stringify(new RTCIceCandidate({sdpMid: '0'}).toJSON())") ==
               "{\"candidate\":\"\",\"sdpMid\":\"0\",\"usernameFragment\":\"\"}");
        assert(ev("JSON.stringify(new RTCIceCandidate({sdpMLineIndex: -1, usernameFragment: 'u'}).toJSON())") ==
               "{\"candidate\":\"\",\"sdpMid\":\"\",\"sdpMLineIndex\":65535,\"usernameFragment\":\"u\"}");

        assert(ev("var cV6 = new RTCIceCandidate({"
                  "  candidate: 'a=candidate:7 2 tcp 100 2001:db8::1 9 typ prflx raddr 2001:db8::2 rport 0 tcptype so',"
                  "  sdpMid: '0'"
                  "});"
                  "[cV6.foundation, cV6.component, cV6.address, cV6.protocol, cV6.port,"
                  " cV6.type, cV6.tcpType, cV6.relatedAddress, cV6.relatedPort].join('|')") ==
               "7|rtcp|[2001:db8::1]|tcp|9|prflx|so|[2001:db8::2]|0");

        assert(ev("var cBad = new RTCIceCandidate({candidate: 'not-a-candidate', sdpMid: '0'});"
                  "[cBad.candidate, cBad.foundation, cBad.address, cBad.port, cBad.type].map(String).join('|')") ==
               "not-a-candidate|null|null|null|null");

        // ---- 3. RTCPeerConnectionIceEvent, RTCPeerConnectionIceErrorEvent, GC
        assert(ev("var heldIceEv = new RTCPeerConnectionIceEvent('icecandidate', {"
                  "  candidate: new RTCIceCandidate({"
                  "    candidate: 'candidate:9 1 udp 2130706431 198.51.100.7 51000 typ host',"
                  "    sdpMid: '0', usernameFragment: 'gcUfrag'"
                  "  })"
                  "});"
                  "var errEv = new RTCPeerConnectionIceErrorEvent('icecandidateerror', {"
                  "  errorCode: 65537, address: '192.0.2.5', port: 3478,"
                  "  url: 'stun:s', errorText: 'timeout', hostCandidate: '192.0.2.5:3478'"
                  "});"
                  "[errEv.errorCode, errEv.address, errEv.port, errEv.url, errEv.errorText, errEv.hostCandidate].join('|')") ==
               "1|192.0.2.5|3478|stun:s|timeout|192.0.2.5:3478");

        Heap::default_heap().collect_garbage();
        assert(ev("heldIceEv.candidate.address + ':' + heldIceEv.candidate.port + ':' + heldIceEv.candidate.usernameFragment") ==
               "198.51.100.7:51000:gcUfrag");

        // ---- 4. addIceCandidate precedence + Two-peer Trickle & Embedded ICE
        js.eval(R"JS(
            var iceLog1742 = [];
            (async function () {
              var pc0 = new RTCPeerConnection();
              var r0 = [];
              async function chk(fn) {
                try { await fn(); return 'OK'; }
                catch (e) { return e.name; }
              }
              r0.push(await chk(function () { return RTCPeerConnection.prototype.addIceCandidate.call({}, null); }));
              r0.push(await chk(function () { return pc0.addIceCandidate('prim'); }));
              r0.push(await chk(function () { return pc0.addIceCandidate(null); }));
              r0.push(await chk(function () { return pc0.addIceCandidate({}); }));
              r0.push(await chk(function () { return pc0.addIceCandidate({candidate: srflx1742}); }));
              r0.push(await chk(function () { return pc0.addIceCandidate({candidate: srflx1742, sdpMid: '0'}); }));
              pc0.close();
              r0.push(await chk(function () { return pc0.addIceCandidate(null); }));
              iceLog1742.push('pre:' + r0.join(','));

              // Trickle two-peer connection over real UDP sockets
              var a = new RTCPeerConnection();
              var b = new RTCPeerConnection();
              a.createDataChannel('d');
              var gatherSeq = [];
              var aIce = [a.iceConnectionState];
              var bIce = [b.iceConnectionState];
              var hostAddr = '';
              a.onicegatheringstatechange = function () { gatherSeq.push('g:' + a.iceGatheringState); };
              var gDone = new Promise(function (res) {
                a.onicecandidate = function (e) {
                  gatherSeq.push('c:' + (e.candidate ? e.candidate.type : 'null'));
                  if (e.candidate) {
                    hostAddr = e.candidate.address;
                    b.addIceCandidate(e.candidate);
                  } else {
                    res();
                  }
                };
              });
              b.onicecandidate = function (e) { if (e.candidate) a.addIceCandidate(e.candidate); };
              var cDone = Promise.all([
                new Promise(function (res) {
                  a.oniceconnectionstatechange = function () {
                    aIce.push(a.iceConnectionState);
                    if (a.iceConnectionState === 'connected') res();
                  };
                }),
                new Promise(function (res) {
                  b.oniceconnectionstatechange = function () {
                    bIce.push(b.iceConnectionState);
                    if (b.iceConnectionState === 'connected') res();
                  };
                })
              ]);
              var off = await a.createOffer();
              await a.setLocalDescription(off);
              var syncAfterSld = (a.localDescription.sdp === off.sdp) + ':' + a.iceGatheringState;
              await b.setRemoteDescription(off);
              var ans = await b.createAnswer();
              await b.setLocalDescription(ans);
              await a.setRemoteDescription(ans);
              await gDone;
              await cDone;
              var mdnsOk = /^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}\.local$/i.test(hostAddr);
              iceLog1742.push('sync:' + syncAfterSld);
              iceLog1742.push('seq:' + gatherSeq.join('->'));
              iceLog1742.push('mdns:' + mdnsOk + ':' + (a.localDescription.sdp.indexOf(hostAddr) > 0));
              iceLog1742.push('conn:' + aIce.join('->') + '|' + bIce.join('->') + '|' + a.connectionState);
              a.close();
              b.close();
            })();
        )JS");
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(2));

        assert(ev("iceLog1742[0]") ==
               "pre:TypeError,TypeError,OK,OK,TypeError,InvalidStateError,InvalidStateError");
        assert(ev("iceLog1742[1]") == "sync:true:new");
        assert(ev("iceLog1742[2]") == "seq:g:gathering->c:host->g:complete->c:null");
        assert(ev("iceLog1742[3]") == "mdns:true:true");
        assert(ev("iceLog1742[4]") == "conn:new->checking->connected|new->checking->connected|connecting");

        // ---- 5. Raw OS UDP socket RFC 8489 STUN handshake + forgery refusal -
        int raw_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        assert(raw_fd >= 0);
        sockaddr_in raw_addr{};
        raw_addr.sin_family = AF_INET;
        raw_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        raw_addr.sin_port = htons(0);
        assert(::bind(raw_fd, reinterpret_cast<const sockaddr*>(&raw_addr), sizeof(raw_addr)) == 0);
        socklen_t raw_len = sizeof(raw_addr);
        assert(::getsockname(raw_fd, reinterpret_cast<sockaddr*>(&raw_addr), &raw_len) == 0);
        const uint16_t raw_port = ntohs(raw_addr.sin_port);
        assert(raw_port > 0);

        js.eval(
            "var pcRaw = new RTCPeerConnection();"
            "pcRaw.createDataChannel('raw');"
            "var rawHost = '', rawPortOnPc = 0, rawLocalUfrag = '', rawLocalPwd = '';"
            "pcRaw.onicecandidate = function (e) {"
            "  if (e.candidate) { rawHost = e.candidate.address; rawPortOnPc = e.candidate.port; }"
            "};"
            "pcRaw.createOffer().then(function (o) {"
            "  rawLocalUfrag = o.sdp.match(/a=ice-ufrag:([^\\r\\n]+)/)[1];"
            "  rawLocalPwd = o.sdp.match(/a=ice-pwd:([^\\r\\n]+)/)[1];"
            "  return pcRaw.setLocalDescription(o);"
            "}).then(function () {"
            "  var remoteAns = ["
            "    'v=0', 'o=- 42424242 2 IN IP4 127.0.0.1', 's=-', 't=0 0',"
            "    'a=group:BUNDLE 0', 'm=application 9 UDP/DTLS/SCTP webrtc-datachannel',"
            "    'c=IN IP4 0.0.0.0', 'a=ice-ufrag:RAWUFRAG', 'a=ice-pwd:RAWPWD0123456789ABCDEFGH',"
            "    'a=ice-options:trickle',"
            "    'a=fingerprint:sha-256 11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00',"
            "    'a=setup:active', 'a=mid:0', 'a=sctp-port:5000'"
            "  ].join('\\r\\n') + '\\r\\n';"
            "  return pcRaw.setRemoteDescription({type: 'answer', sdp: remoteAns});"
            "}).then(function () {"
            "  return pcRaw.addIceCandidate({"
            "    candidate: 'candidate:1 1 udp 2130706431 127.0.0.1 " + std::to_string(raw_port) + " typ host',"
            "    sdpMid: '0'"
            "  });"
            "});");
        EventLoop::default_loop().tick();
        EventLoop::default_loop().tick();
        EventLoop::default_loop().tick();

        const std::string pc_mdns = ev("rawHost");
        const uint16_t pc_port = static_cast<uint16_t>(std::stoi(ev("String(rawPortOnPc)")));
        const std::string pc_ufrag = ev("rawLocalUfrag");
        const std::string pc_pwd = ev("rawLocalPwd");
        assert(pc_port > 0);
        uint32_t resolved_pc_ip = 0;
        assert(litebird_webrtc_resolve_mdns_ipv4(pc_mdns.c_str(), &resolved_pc_ip));
        assert(resolved_pc_ip == INADDR_LOOPBACK);
        assert(ev("pcRaw.iceConnectionState") == "checking");

        // Receive and verify the real RFC 8489 STUN Binding Request sent by pcRaw!
        uint8_t wire_buf[1024]{};
        sockaddr_in sender{};
        socklen_t sender_len = sizeof(sender);
        ssize_t got = ::recvfrom(raw_fd, wire_buf, sizeof(wire_buf), MSG_DONTWAIT,
                                 reinterpret_cast<sockaddr*>(&sender), &sender_len);
        assert(got >= 20);
        assert(ntohs(sender.sin_port) == pc_port);
        uint16_t req_type = 0;
        uint8_t pc_txid[12]{};
        const char* raw_pwd = "RAWPWD0123456789ABCDEFGH";
        assert(litebird_webrtc_parse_stun_ok(
            wire_buf, static_cast<size_t>(got), raw_pwd, std::strlen(raw_pwd),
            &req_type, pc_txid, nullptr, nullptr));
        assert(req_type == 0x0001u);

        sockaddr_in pc_sockaddr{};
        pc_sockaddr.sin_family = AF_INET;
        pc_sockaddr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        pc_sockaddr.sin_port = htons(pc_port);

        // Send a FORGED STUN Binding Success Response (wrong password -> invalid HMAC, valid CRC32):
        // pcRaw must reject it and remain in "checking"!
        uint8_t pkt_buf[256]{};
        size_t forged_len = litebird_webrtc_build_stun_resp(
            pc_txid, "WRONG_PASSWORD_FOR_HMAC!", INADDR_LOOPBACK, pc_port,
            pkt_buf, sizeof(pkt_buf));
        assert(forged_len > 20u);
        assert(::sendto(raw_fd, pkt_buf, forged_len, MSG_DONTWAIT,
                        reinterpret_cast<const sockaddr*>(&pc_sockaddr), sizeof(pc_sockaddr)) > 0);
        EventLoop::default_loop().tick();
        assert(ev("pcRaw.iceConnectionState") == "checking");

        // Send 128 hostile / truncated / malformed UDP datagrams directly at pcRaw's socket:
        for (uint32_t h = 0; h < 128u; ++h) {
            std::vector<uint8_t> junk((h % 72u) + 1u, static_cast<uint8_t>(h * 37u + 3u));
            if (junk.size() >= 8u && (h & 1u)) {
                junk[0] = 0x00; junk[1] = 0x01;
                junk[4] = 0x21; junk[5] = 0x12; junk[6] = 0xA4; junk[7] = 0x42;
            }
            (void)::sendto(raw_fd, junk.data(), junk.size(), MSG_DONTWAIT,
                           reinterpret_cast<const sockaddr*>(&pc_sockaddr), sizeof(pc_sockaddr));
        }

        // Send a valid STUN Binding Request from raw_fd -> pcRaw and verify pcRaw's XOR-MAPPED-ADDRESS reply!
        const uint8_t raw_req_txid[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        const std::string req_username = pc_ufrag + ":RAWUFRAG";
        size_t raw_req_len = litebird_webrtc_build_stun_req(
            raw_req_txid, req_username.c_str(), pc_pwd.c_str(), 2130706431u,
            false, 0x1122334455667788ull, false, pkt_buf, sizeof(pkt_buf));
        assert(raw_req_len > 20u);
        assert(::sendto(raw_fd, pkt_buf, raw_req_len, MSG_DONTWAIT,
                        reinterpret_cast<const sockaddr*>(&pc_sockaddr), sizeof(pc_sockaddr)) > 0);

        js.eval("pcRaw.addIceCandidate({candidate: 'candidate:2 1 udp 2130706430 127.0.0.1 " +
                std::to_string(raw_port) + " typ host', sdpMid: '0'});");
        EventLoop::default_loop().tick();
        EventLoop::default_loop().tick();

        bool saw_valid_binding_response_from_pc = false;
        for (int attempt = 0; attempt < 16; ++attempt) {
            ssize_t rlen = ::recvfrom(raw_fd, wire_buf, sizeof(wire_buf), MSG_DONTWAIT, nullptr, nullptr);
            if (rlen <= 0) break;
            uint16_t mtype = 0;
            uint8_t rtx[12]{};
            uint32_t xip = 0;
            uint16_t xport = 0;
            if (litebird_webrtc_parse_stun_ok(
                    wire_buf, static_cast<size_t>(rlen), pc_pwd.c_str(), pc_pwd.size(),
                    &mtype, rtx, &xip, &xport)) {
                if (mtype == 0x0101u && std::memcmp(rtx, raw_req_txid, 12u) == 0) {
                    assert(xip == INADDR_LOOPBACK);
                    assert(xport == raw_port);
                    saw_valid_binding_response_from_pc = true;
                }
            }
        }
        assert(saw_valid_binding_response_from_pc);
        assert(ev("pcRaw.iceConnectionState") == "checking");

        // Now send the authentic RFC 8489 STUN Binding Success Response matching pc_txid!
        size_t good_len = litebird_webrtc_build_stun_resp(
            pc_txid, raw_pwd, INADDR_LOOPBACK, pc_port, pkt_buf, sizeof(pkt_buf));
        assert(good_len > 20u);
        assert(::sendto(raw_fd, pkt_buf, good_len, MSG_DONTWAIT,
                        reinterpret_cast<const sockaddr*>(&pc_sockaddr), sizeof(pc_sockaddr)) > 0);
        js.eval("pcRaw.addIceCandidate({candidate: 'candidate:3 1 udp 2130706429 127.0.0.1 " +
                std::to_string(raw_port) + " typ host', sdpMid: '0'});");
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        assert(ev("pcRaw.iceConnectionState") == "connected");

        js.eval("pcRaw.close();");
        assert(ev("pcRaw.iceConnectionState + ',' + pcRaw.connectionState") == "closed,closed");
        ::close(raw_fd);

        // ---- 6. Deterministic mutation & boundary fuzzing of STUN + RFC 8839 -
        {
            std::mt19937_64 rng(0x1742C0FFEEULL);
            const uint8_t base_tx[12] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 11, 12};
            const char* kSecret = "secretPwd123456789012345";
            const size_t kSecretLen = std::strlen(kSecret);
            uint8_t req_raw[256]{};
            uint8_t resp_raw[256]{};
            size_t vreq_len = litebird_webrtc_build_stun_req(
                base_tx, "ufragB:ufragA", kSecret, 2113937151u,
                true, 0xCAFEBABE12345678ULL, true, req_raw, sizeof(req_raw));
            size_t vresp_len = litebird_webrtc_build_stun_resp(
                base_tx, kSecret, 0x7F000001u, 54321u, resp_raw, sizeof(resp_raw));
            assert(vreq_len > 20u && vresp_len > 20u);

            const std::vector<uint8_t> valid_req(req_raw, req_raw + vreq_len);
            const std::vector<uint8_t> valid_resp(resp_raw, resp_raw + vresp_len);

            assert(litebird_webrtc_parse_stun_ok(valid_req.data(), valid_req.size(), kSecret, kSecretLen, nullptr, nullptr, nullptr, nullptr));
            assert(litebird_webrtc_parse_stun_ok(valid_resp.data(), valid_resp.size(), kSecret, kSecretLen, nullptr, nullptr, nullptr, nullptr));

            // Every single prefix truncation must fail cleanly without OOB read.
            for (size_t cut = 0; cut < valid_req.size(); ++cut) {
                assert(!litebird_webrtc_parse_stun_ok(valid_req.data(), cut, kSecret, kSecretLen, nullptr, nullptr, nullptr, nullptr));
            }
            // Every single bit-flip in valid_req must fail integrity/CRC/header checks!
            for (size_t byte_i = 0; byte_i < valid_req.size(); ++byte_i) {
                std::vector<uint8_t> flipped = valid_req;
                flipped[byte_i] ^= 0x01u;
                assert(!litebird_webrtc_parse_stun_ok(flipped.data(), flipped.size(), kSecret, kSecretLen, nullptr, nullptr, nullptr, nullptr));
            }
            // 2,000 random & mutated STUN buffers
            for (int i = 0; i < 2000; ++i) {
                std::vector<uint8_t> mut = (i & 1) ? valid_req : valid_resp;
                const int mode = static_cast<int>(rng() % 5u);
                if (mode == 0 && !mut.empty()) {
                    mut[static_cast<size_t>(rng() % mut.size())] ^= static_cast<uint8_t>((rng() % 255u) + 1u);
                } else if (mode == 1 && mut.size() >= 24u) {
                    mut[22] = 0xFFu;
                    mut[23] = 0xFFu;
                } else if (mode == 2) {
                    mut.insert(mut.end(), {0x80, 0x22, 0x00, 0x04, 't', 'e', 's', 't'});
                    uint16_t new_len = static_cast<uint16_t>(mut.size() - 20u);
                    mut[2] = static_cast<uint8_t>(new_len >> 8);
                    mut[3] = static_cast<uint8_t>(new_len & 0xFFu);
                } else if (mode == 3) {
                    const size_t n = static_cast<size_t>(rng() % 160u);
                    mut.resize(n);
                    for (uint8_t& b : mut) b = static_cast<uint8_t>(rng() & 0xFFu);
                } else if (mut.size() > 4u) {
                    mut.resize(mut.size() - static_cast<size_t>((rng() % 4u) + 1u));
                }
                (void)litebird_webrtc_parse_stun_ok(mut.data(), mut.size(), kSecret, kSecretLen, nullptr, nullptr, nullptr, nullptr);
            }

            // 2,000 mutated RFC 8839 candidate strings
            const std::string seed_cand =
                "candidate:842163049 1 udp 1677729535 192.0.2.1 54400 typ srflx raddr 10.0.0.1 rport 50000 tcptype active ufrag abcd";
            assert(litebird_webrtc_parse_candidate_ok(seed_cand.data(), seed_cand.size()));
            for (int i = 0; i < 2000; ++i) {
                std::string s = seed_cand;
                const int mode = static_cast<int>(rng() % 5u);
                if (mode == 0 && !s.empty()) {
                    s.resize(static_cast<size_t>(rng() % s.size()));
                } else if (mode == 1 && !s.empty()) {
                    s[static_cast<size_t>(rng() % s.size())] = static_cast<char>(rng() & 0x7Fu);
                } else if (mode == 2) {
                    s.insert(static_cast<size_t>(rng() % (s.size() + 1u)), "  \r\n\0 ", 6u);
                } else if (mode == 3) {
                    s += " trailing_orphan_token";
                } else {
                    const size_t n = static_cast<size_t>(rng() % 128u);
                    s.resize(n);
                    for (char& c : s) c = static_cast<char>(rng() & 0xFFu);
                }
                (void)litebird_webrtc_parse_candidate_ok(s.data(), s.size());
            }
        }

        // ---- 7. DedicatedWorker non-exposure (classic & module) -------------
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
            "postMessage([typeof RTCIceCandidate, typeof RTCPeerConnectionIceEvent,"
            " typeof RTCPeerConnectionIceErrorEvent, typeof RTCDataChannel].join(\"|\"));";
        for (const char* opts : {"", ",{type:'module'}"}) {
            js.eval(std::string("var wReply1742='',wErr1742='';"
                                "var w1742=new Worker('data:text/javascript,'+encodeURIComponent(") +
                    "'" + worker_code + "'" + ")" + opts + ");"
                    "w1742.onmessage=function(e){wReply1742=e.data;};"
                    "w1742.onerror=function(e){wErr1742=e.message;};");
            assert(wait_for(js, "wReply1742!=='' || wErr1742!==''"));
            assert(ev("wErr1742") == "");
            assert(ev("wReply1742") == "undefined|undefined|undefined|function");
            js.eval("w1742.terminate(); w1742=null;");
            WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
