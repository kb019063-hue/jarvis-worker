// Phase 756, finding 756: `WebSocket` has an interface prototype object, and an
// instance has no own property. The WebSockets IDL is
// `interface WebSocket : EventTarget`: the four constants, the six attributes,
// `send`, `close` and the four event-handler attributes are members of
// `WebSocket.prototype`, whose [[Prototype]] is `EventTarget.prototype`;
// `addEventListener`, `removeEventListener` and `dispatchEvent` are inherited.
// Until this phase `WebSocket` was a bare native function with no `prototype`,
// and every instance carried all eighteen members as own properties, so
// `ws instanceof WebSocket` was false and there was nothing to patch.
//
// Node v22.22.3's `WebSocket` (undici) is the oracle for the shape: names and
// order, `length`s, and the attributes of every property. A loopback server is
// the oracle for the events, which now go through the DOM's EventTarget
// dispatch instead of a listener list of the socket's own.

namespace {

// Reads the client's upgrade request and answers it. Returns false when the
// request never came.
bool ws_handshake(int fd) {
    std::string req;
    char ch = 0;
    while (::recv(fd, &ch, 1, 0) > 0) {
        req.push_back(ch);
        if (req.size() >= 4 && req.compare(req.size() - 4, 4, "\r\n\r\n") == 0) break;
    }
    const std::string header = "Sec-WebSocket-Key: ";
    const size_t at = req.find(header);
    if (at == std::string::npos) return false;
    const size_t end = req.find("\r\n", at);
    const std::string key = req.substr(at + header.size(), end - (at + header.size()));
    const std::string response = "HTTP/1.1 101 Switching Protocols\r\n"
                                 "Upgrade: websocket\r\n"
                                 "Connection: Upgrade\r\n"
                                 "Sec-WebSocket-Accept: " +
                                 litebird::WebSocketObject::calculate_accept_key(key) + "\r\n\r\n";
    return ::send(fd, response.data(), response.size(), 0) == static_cast<ssize_t>(response.size());
}

// One masked client frame; `opcode` 0 when nothing came.
void ws_read_frame(int fd, uint8_t& opcode, std::string& payload) {
    opcode = 0;
    payload.clear();
    uint8_t head[2]{};
    if (::recv(fd, head, 2, MSG_WAITALL) != 2) return;
    opcode = head[0] & 0x0F;
    const bool masked = (head[1] & 0x80) != 0;
    uint64_t length = head[1] & 0x7F;
    if (length == 126) {
        uint8_t ext[2]{};
        if (::recv(fd, ext, 2, MSG_WAITALL) != 2) return;
        length = (static_cast<uint64_t>(ext[0]) << 8) | ext[1];
    } else if (length == 127) {
        uint8_t ext[8]{};
        if (::recv(fd, ext, 8, MSG_WAITALL) != 8) return;
        length = 0;
        for (uint8_t byte : ext) length = (length << 8) | byte;
    }
    uint8_t mask[4]{};
    if (masked && ::recv(fd, mask, 4, MSG_WAITALL) != 4) return;
    payload.resize(static_cast<size_t>(length));
    if (length > 0 && ::recv(fd, payload.data(), payload.size(), MSG_WAITALL) != static_cast<ssize_t>(length)) {
        return;
    }
    if (masked) {
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<char>(payload[i] ^ mask[i % 4]);
    }
}

// An unmasked server frame.
void ws_write_frame(int fd, uint8_t opcode, const std::string& payload) {
    std::vector<uint8_t> frame;
    frame.push_back(static_cast<uint8_t>(0x80 | opcode));
    frame.push_back(static_cast<uint8_t>(payload.size()));  // the test stays under 126 bytes
    frame.insert(frame.end(), payload.begin(), payload.end());
    (void)::send(fd, frame.data(), frame.size(), 0);
}

// The event loop until `done` is truthy in the interpreter, or the budget ends.
bool ws_pump_until(litebird::JsInterpreter& js, const char* done, int budget_ms) {
    const auto start = std::chrono::steady_clock::now();
    while (!js.global_env()->get(done).is_truthy()) {
        litebird::EventLoop::default_loop().tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(budget_ms)) return false;
    }
    return true;
}

} // namespace

TEST(websocket_has_an_interface_prototype_and_its_instances_have_none) {
    using namespace litebird;

    // 1. The constructor and the prototype object, with nothing connected.
    //    `JsInterpreter(nullptr)` is a realm with no window (a worker's, or a
    //    script run on its own): it has no `EventTarget` binding, and the
    //    suite reaches the interface by the name the member belongs to.
    {
        JsInterpreter js(nullptr);
        const std::string result = js.eval(R"JS(
            (function () {
                var checks = 0, failures = [];
                function check(name, ok) {
                    checks++;
                    if (ok !== true) failures.push(name);
                }
                function throwsTypeError(fn) {
                    try { fn(); return false; } catch (e) { return e && e.name === 'TypeError'; }
                }
                function flags(d) {
                    return (d.writable ? 'w' : '') + (d.enumerable ? 'e' : '') + (d.configurable ? 'c' : '');
                }
                var get = Object.getOwnPropertyDescriptor;
                var P = WebSocket.prototype;
                if (typeof P !== 'object' || P === null) {
                    return 'FAILED: WebSocket.prototype is ' + typeof P + ', and an interface prototype object is what this suite is about';
                }
                var eventTargetProto = Object.getPrototypeOf(P);
                var EventTarget = eventTargetProto && eventTargetProto.constructor;

                check('WebSocket is a function named WebSocket of length 1',
                      typeof WebSocket === 'function' && WebSocket.name === 'WebSocket' && WebSocket.length === 1);
                check('WebSocket.prototype is an object', typeof P === 'object' && P !== null);
                check('the prototype has the IDL members in the IDL order',
                      Object.getOwnPropertyNames(P).join(',') ===
                          'constructor,close,send,readyState,bufferedAmount,url,extensions,protocol,' +
                          'onopen,onerror,onclose,onmessage,binaryType,CONNECTING,OPEN,CLOSING,CLOSED');
                check('the constructor has length, name, prototype and the constants',
                      Object.getOwnPropertyNames(WebSocket).join(',') ===
                          'length,name,prototype,CONNECTING,OPEN,CLOSING,CLOSED');
                check('the prototype inherits from EventTarget.prototype',
                      eventTargetProto !== null && eventTargetProto !== Object.prototype &&
                      EventTarget.name === 'EventTarget' &&
                      eventTargetProto === EventTarget.prototype);
                check('addEventListener and the rest come from EventTarget.prototype',
                      typeof eventTargetProto.addEventListener === 'function' &&
                      typeof eventTargetProto.removeEventListener === 'function' &&
                      typeof eventTargetProto.dispatchEvent === 'function');
                check('P.constructor is WebSocket', P.constructor === WebSocket);
                check('the prototype is tagged WebSocket', Object.prototype.toString.call(P) === '[object WebSocket]');

                check('send is a writable, enumerable, configurable operation of length 1',
                      flags(get(P, 'send')) === 'wec' && P.send.name === 'send' && P.send.length === 1);
                check('close is a writable, enumerable, configurable operation of length 0',
                      flags(get(P, 'close')) === 'wec' && P.close.name === 'close' && P.close.length === 0);
                check('constructor is writable and configurable, not enumerable',
                      flags(get(P, 'constructor')) === 'wc');
                check('the constants are enumerable, not writable, not configurable',
                      flags(get(P, 'CONNECTING')) === 'e' && flags(get(P, 'OPEN')) === 'e' &&
                      flags(get(P, 'CLOSING')) === 'e' && flags(get(P, 'CLOSED')) === 'e' &&
                      P.CONNECTING === 0 && P.OPEN === 1 && P.CLOSING === 2 && P.CLOSED === 3);
                check('the constants of the constructor are the same four',
                      flags(get(WebSocket, 'CONNECTING')) === 'e' &&
                      WebSocket.CONNECTING === 0 && WebSocket.OPEN === 1 &&
                      WebSocket.CLOSING === 2 && WebSocket.CLOSED === 3);
                check('prototype of the constructor is not writable, not enumerable, not configurable',
                      flags(get(WebSocket, 'prototype')) === '');

                var readonly = ['url', 'readyState', 'bufferedAmount', 'extensions', 'protocol'];
                for (var i = 0; i < readonly.length; i++) {
                    var d = get(P, readonly[i]);
                    check(readonly[i] + ' is an enumerable, configurable accessor with a getter only',
                          d && flags(d) === 'ec' && typeof d.get === 'function' &&
                          d.get.name === 'get ' + readonly[i] && d.get.length === 0 && d.set === undefined);
                }
                var binary = get(P, 'binaryType');
                check('binaryType has a getter and a setter',
                      binary && flags(binary) === 'ec' && binary.get.name === 'get binaryType' &&
                      binary.get.length === 0 && binary.set.name === 'set binaryType' && binary.set.length === 1);
                var handlers = ['onopen', 'onmessage', 'onerror', 'onclose'];
                for (var h = 0; h < handlers.length; h++) {
                    var hd = get(P, handlers[h]);
                    check(handlers[h] + ' is an event-handler accessor',
                          hd && flags(hd) === 'ec' && hd.get.name === 'get ' + handlers[h] &&
                          hd.set.name === 'set ' + handlers[h] && hd.set.length === 1);
                }

                // A constant and the prototype property itself do not move.
                P.CONNECTING = 9;
                WebSocket.prototype = {};
                check('a constant does not move and prototype is not replaced',
                      P.CONNECTING === 0 && WebSocket.prototype === P);
                check('prototype is not configurable', (function () {
                    try { return delete WebSocket.prototype === false; } catch (e) { return false; }
                })());

                // Web IDL's brand check, on every kind of member.
                check('send refuses a receiver that is not a WebSocket',
                      throwsTypeError(function () { P.send.call({}, 'x'); }));
                check('close refuses a receiver that is not a WebSocket',
                      throwsTypeError(function () { P.close.call(null); }));
                check('the url getter refuses a receiver that is not a WebSocket',
                      throwsTypeError(function () { get(P, 'url').get.call({}); }));
                check('the readyState getter refuses a receiver that is not a WebSocket',
                      throwsTypeError(function () { get(P, 'readyState').get.call(Object.create(P)); }));
                check('the binaryType setter refuses a receiver that is not a WebSocket',
                      throwsTypeError(function () { get(P, 'binaryType').set.call({}, 'blob'); }));
                check('the onopen accessors refuse a receiver that is not a WebSocket',
                      throwsTypeError(function () { get(P, 'onopen').get.call({}); }) &&
                      throwsTypeError(function () { get(P, 'onopen').set.call({}, function () {}); }));

                // No member is a constructor: `new` in front of an operation
                // or of an accessor function is a TypeError.
                check('send is not a constructor',
                      throwsTypeError(function () { new P.send('x'); }));
                check('an accessor function is not a constructor',
                      throwsTypeError(function () { new (get(P, 'url').get)(); }) &&
                      throwsTypeError(function () { new (get(P, 'binaryType').set)(); }));

                check('WebSocket cannot be called without new',
                      throwsTypeError(function () { WebSocket('ws://127.0.0.1:1/'); }));
                check('WebSocket requires a URL',
                      throwsTypeError(function () { new WebSocket(); }));

                return failures.length === 0 ? checks + ' ok' : 'FAILED: ' + failures.join(' | ');
            })()
        )JS").to_string();
        // A failing check names itself: the script answers the names of the
        // checks that failed, not a count.
        if (result != "36 ok") std::cerr << "websocket shape: " << result << "\n";
        assert(result == "36 ok");
    }

    // 2. An instance against a loopback server: no own property, the members
    //    of the prototype, and the events through the EventTarget dispatch.
    {
        std::atomic<bool> server_saw_two{false};
        auto loopback = WebSocketObject::start_loopback_server([&](int client_fd) {
            if (!ws_handshake(client_fd)) return;
            for (int i = 0; i < 2; ++i) {
                uint8_t opcode = 0;
                std::string payload;
                ws_read_frame(client_fd, opcode, payload);
                if (opcode != 0x1) return;
                ws_write_frame(client_fd, 0x1, "echo:" + payload);
            }
            server_saw_two = true;
            const std::vector<uint8_t> close_frame = {0x88, 0x02, 0x03, 0xE8};  // 1000
            (void)::send(client_fd, close_frame.data(), close_frame.size(), 0);
            ::close(client_fd);
        });

        JsInterpreter js(nullptr);
        // A realm with no window has no `Event` binding of its own (the
        // worker globals are another phase's work); the suite asks the realm
        // for the constructor, so that `dispatchEvent` has an untrusted event
        // to be given.
        js.global_env()->define("__event_constructor", JsValue::make_native_function([](const std::vector<JsValue>&) {
            return dom::current_realm().ctor("Event");
        }));
        const std::string script = R"JS(
            (function () {
                var log = [];
                var ws = new WebSocket("ws://127.0.0.1:)JS" + std::to_string(loopback->port) + R"JS(/chat");
                var P = WebSocket.prototype;
                var eventTargetProto = Object.getPrototypeOf(P);
                var shape = {
                    ownNames: Object.getOwnPropertyNames(ws).length,
                    proto: Object.getPrototypeOf(ws) === P,
                    isSocket: ws instanceof WebSocket,
                    isTarget: ws instanceof eventTargetProto.constructor,
                    tag: Object.prototype.toString.call(ws),
                    url: ws.url,
                    readyState: ws.readyState,
                    bufferedAmount: ws.bufferedAmount,
                    protocol: ws.protocol,
                    extensions: ws.extensions,
                    binaryType: ws.binaryType,
                    constants: [ws.CONNECTING, ws.OPEN, ws.CLOSING, ws.CLOSED].join(','),
                    sendShared: ws.send === P.send && ws.close === P.close,
                    listenersInherited: ws.addEventListener === eventTargetProto.addEventListener &&
                                        ws.removeEventListener === eventTargetProto.removeEventListener &&
                                        ws.dispatchEvent === eventTargetProto.dispatchEvent,
                    handlersNull: ws.onopen === null && ws.onmessage === null &&
                                 ws.onerror === null && ws.onclose === null
                };

                // The binaryType accessor: the two values, and anything else ignored.
                ws.binaryType = 'arraybuffer';
                var afterArraybuffer = ws.binaryType;
                ws.binaryType = 'nonsense';
                shape.binaryTypeAccessor = afterArraybuffer === 'arraybuffer' && ws.binaryType === 'arraybuffer';

                // A handler that is not callable reads as null again.
                ws.onerror = 5;
                shape.handlerNonCallable = ws.onerror === null;

                // Patching the prototype is what an instance calls.
                var original = P.send;
                var sent = [];
                P.send = function (data) { sent.push(data); return original.call(this, data); };

                ws.addEventListener('open', function (e) {
                    log.push('open:' + (e.target === ws) + (e.currentTarget === ws) + e.type + e.eventPhase + e.isTrusted);
                    ws.send('one');
                });
                ws.onopen = function (e) { log.push('onopen:' + (e.target === ws)); };
                ws.addEventListener('message', function (e) {
                    log.push('once:' + e.data);
                    ws.send('two');
                }, { once: true });
                ws.addEventListener('message', { handleEvent: function (e) { log.push('handle:' + e.data); } });
                ws.onmessage = function (e) { log.push('onmessage:' + e.data); };
                ws.onclose = function (e) {
                    log.push('close:' + e.code + e.wasClean + (e.target === ws) + e.type);
                    done = true;
                };
                shape = shape;
                window_shape = shape;
                window_sent = sent;
                window_log = log;
                window_ws = ws;
                return 'armed';
            })()
        )JS";
        const std::string armed =
            js.eval("var done = false, window_shape = null, window_sent = null, window_log = null, window_ws = null;" +
                    script).to_string();
        assert(armed == "armed");
        assert(ws_pump_until(js, "done", 5000));

        assert(server_saw_two.load());
        assert(js.global_env()->get("window_sent").to_string() == "one,two");
        assert(js.global_env()->get("window_log").to_string() ==
               "open:truetrueopen2true,onopen:true,once:echo:one,handle:echo:one,onmessage:echo:one,"
               "handle:echo:two,onmessage:echo:two,close:1000truetrueclose");

        const JsValue shape = js.global_env()->get("window_shape");
        assert(shape.get_property("ownNames").to_number() == 0);
        assert(shape.get_property("proto").is_truthy());
        assert(shape.get_property("isSocket").is_truthy());
        assert(shape.get_property("isTarget").is_truthy());
        assert(shape.get_property("tag").to_string() == "[object WebSocket]");
        assert(shape.get_property("url").to_string() == "ws://127.0.0.1:" + std::to_string(loopback->port) + "/chat");
        assert(shape.get_property("readyState").to_number() == 0);
        assert(shape.get_property("bufferedAmount").to_number() == 0);
        assert(shape.get_property("protocol").to_string().empty());
        assert(shape.get_property("extensions").to_string().empty());
        assert(shape.get_property("binaryType").to_string() == "blob");
        assert(shape.get_property("constants").to_string() == "0,1,2,3");
        assert(shape.get_property("sendShared").is_truthy());
        assert(shape.get_property("listenersInherited").is_truthy());
        assert(shape.get_property("handlersNull").is_truthy());
        assert(shape.get_property("binaryTypeAccessor").is_truthy());
        assert(shape.get_property("handlerNonCallable").is_truthy());

        // 3. After the close: the instance is still what it was, and what the
        //    spec says a closed socket does (nothing) is what it does.
        const std::string after = js.eval(R"JS(
            (function () {
                var Event = __event_constructor();
                var ws = window_ws;
                var out = [];
                out.push(ws.readyState === ws.CLOSED);
                out.push(ws.url === window_shape.url);
                out.push(Object.getOwnPropertyNames(ws).length === 0);
                var threw = false;
                try { ws.send('late'); ws.close(); ws.close(1000, 'again'); } catch (e) { threw = true; }
                out.push(threw === false);
                // dispatchEvent is the inherited one, and the event is untrusted.
                var seen = [];
                function onPing(e) { seen.push(e.type + e.isTrusted + (e.target === ws)); }
                ws.addEventListener('ping', onPing);
                ws.dispatchEvent(new Event('ping'));
                ws.removeEventListener('ping', onPing);
                ws.dispatchEvent(new Event('ping'));
                out.push(seen.join('|') === 'pingfalsetrue');
                // The handler attributes still answer, and are cleared by null.
                ws.onclose = function () {};
                out.push(typeof ws.onclose === 'function');
                ws.onclose = null;
                out.push(ws.onclose === null);
                return out.join(',');
            })()
        )JS").to_string();
        assert(after == "true,true,true,true,true,true,true");
    }
}
