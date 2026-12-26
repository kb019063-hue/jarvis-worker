#pragma once

// The Streams Standard (https://streams.spec.whatwg.org/), as the engine's own
// code sees it: how a native object hands its bytes to a script as a
// ReadableStream, takes a stream a script gave it, and makes a transform.
// The stream classes themselves are in BuiltinsStreams.cpp.

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"

#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace litebird {

class JsEnvironment;

namespace dom {

/// Registers ReadableStream, WritableStream, TransformStream, their readers,
/// writer, controllers and the two queuing strategies.
void register_stream_interfaces();
/// Registers TextDecoderStream and TextEncoderStream (TextCodec.cpp).
void register_codec_stream_interfaces();
/// Gives a realm without a window (a worker, a script run on its own) the
/// names above. A window finds every registered interface by name.
void install_stream_globals(JsEnvironment& global, Realm& realm);

bool is_readable_stream(const JsValue& value);
bool readable_stream_locked(const JsValue& stream);
/// True once something has been read from the stream or it was cancelled.
bool readable_stream_disturbed(const JsValue& stream);

/// A byte stream that delivers `bytes` in chunks of at most 64 KiB and closes.
JsValue make_byte_stream(Realm& realm, std::string bytes);

/// Locks `stream` and reads it to its end. `done` is called once: with every
/// byte when the stream closed, or with the reason when it failed (a chunk
/// that is not a Uint8Array is a TypeError). `keep` is what `done` captured,
/// for the collector.
void read_all_bytes(const JsValue& stream, JsRootSet keep,
                    std::function<void(bool failed, const std::string& bytes, const JsValue& reason)> done);

/// `stream.tee()`, for a body that is cloned: the two branches in order.
std::pair<JsValue, JsValue> tee_readable_stream(const JsValue& stream);

/// "Create a proxy" for a stream: a new one with the same chunks, to which
/// `stream` is piped and which `stream` is therefore locked for.
JsValue proxy_readable_stream(const JsValue& stream);

/// What a transform written in C++ does with a chunk and at the end. Both may
/// throw (JsThrow); the stream then errors with the thrown value. `emit`
/// enqueues on the readable side.
struct NativeTransform {
    virtual ~NativeTransform() = default;
    using Emit = std::function<void(const JsValue& chunk)>;
    virtual void transform(const JsValue& chunk, const Emit& emit) = 0;
    virtual void flush(const Emit& emit) = 0;
};
/// A TransformStream running `transform`, and its two sides.
JsValue make_native_transform(Realm& realm, std::shared_ptr<NativeTransform> transform);
JsValue transform_stream_readable(const JsValue& stream);
JsValue transform_stream_writable(const JsValue& stream);

} // namespace dom
} // namespace litebird
