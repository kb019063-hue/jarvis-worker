#pragma once

#include "litebird/js/JsInterpreter.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace litebird {

/// `ArrayBuffer` and the typed arrays (`Int8Array` … `BigUint64Array`).
///
/// An `ArrayBuffer` is a byte buffer with no way to read it: a script gets at
/// its bytes through a view. A typed array is one such view — a window of
/// `length` elements of one element type on a shared buffer — and every write
/// through it stores the element type's conversion of the value, which is what
/// makes `new Uint8Array(1)[0] = 258` read back `2` and `new Int8Array(1)[0] =
/// 200` read back `-56`.
///
/// The bytes live in C++ (`TypedArrayData`), not in the property table, so the
/// object carries a `JsExotic` that answers the indexed reads and writes, the
/// index keys, `in`, `delete` and the key order: see `JsObject::exotic`, which
/// exists for exactly this (`a NodeList also answers list[3]`). Nothing in
/// `JsValue.cpp` or `Heap.cpp` changes for it, which is why this work could be
/// done beside the pull requests that hold those two files.
///
/// Installs `ArrayBuffer`, every typed-array constructor, `%TypedArray%` (as
/// `Object.getPrototypeOf(Uint8Array)`) and `%TypedArray%.prototype` into the
/// realm's global environment.
void install_typed_array_builtins(JsEnvironment& global);

/// `TextDecoder` and `TextEncoder` (`TextCodec.cpp`). Installed with the typed
/// arrays because they are the same subject: `encode()` answers a `Uint8Array`
/// and `decode()` takes a view, so the two cannot exist apart.
void install_text_codec_builtins(JsEnvironment& global);

/// True when `value` is an `ArrayBuffer`, a typed-array view, or a `DataView`
/// (even if its backing buffer is detached or the view is out of bounds).
bool is_buffer_source(const JsValue& value);

/// If value is a typed array, give its live length for Array Iterator next;
/// throw on detached or out-of-bounds views. False for all other objects.
bool typed_array_iteration_length(const JsValue& value, std::size_t& length);

/// Phase 852: true for a typed array (not a DataView) that is in bounds, has one
/// or more elements right now, and is not over an immutable buffer (whose elements
/// already are non-writable and non-configurable, so freezing them changes
/// nothing). A detached or out-of-bounds view has none, and so does a zero-length
/// one; `Object.freeze` refuses only the first kind (Node
/// v22.22.3: it refuses `new Uint8Array(4)` and a length-tracking view of length 4,
/// and freezes a zero-length view, a view that has been resized to 0, and a view
/// that is out of bounds).
bool typed_array_has_elements(const JsValue& value);

/// The bytes of an `ArrayBuffer`, any typed-array view, or a `DataView`, copied
/// out: the whole buffer for a buffer, and the view's live window of it for a
/// view. False when `value` is none of these, or when the buffer has been
/// detached or resized out of bounds.
bool typed_array_bytes(const JsValue& value, std::string& out);

/// A fixed-length `ArrayBuffer` holding a copy of `bytes` in the current realm.
JsValue array_buffer_from_bytes(const std::string& bytes);

/// An ArrayBuffer copy with the source's fixed/resizable metadata. For a fixed
/// buffer, max_byte_length is ignored and equals the copied byte length.
JsValue array_buffer_from_bytes(const std::string& bytes, bool resizable,
                                std::size_t max_byte_length);

/// A `SharedArrayBuffer` copy with the source's fixed/resizable metadata: the
/// same bytes as `array_buffer_from_bytes` would copy, but the shared brand and
/// `%SharedArrayBuffer.prototype%`, so the copy answers to the methods of a
/// shared buffer and to nothing of an ordinary one. A structured clone of a
/// shared buffer is made with this, so that the type survives the crossing
/// (HTML §2.7.7's "SharedArrayBuffer" in the serialized value).
JsValue shared_array_buffer_from_bytes(const std::string& bytes, bool resizable,
                                       std::size_t max_byte_length);

/// A `Uint8Array` over a copy of `bytes`: the object `new Uint8Array([...])`
/// makes. This is what `TextEncoder.prototype.encode` answers with, and what a
/// future `Response` body and `ImageData` want, so it lives beside the
/// constructor it belongs to rather than in each caller.
JsValue typed_array_from_bytes(const std::string& bytes);

/// Writes `count` raw bytes into a typed-array view at its start, which is what
/// `TextEncoder.prototype.encodeInto` does with what it encoded. False when the
/// value is not a view, its buffer is detached, or it has no room — the caller
/// has already decided how much fits, so a false answer is a bug or a detached
/// buffer, not a short write.
bool typed_array_write(const JsValue& view, const uint8_t* bytes, std::size_t count);

/// What a byte-carrying object is, for structured cloning and the transfer
/// list: the three shapes the standard gives them, and the element type and
/// geometry a typed-array view keeps.
///
/// `kind` is 0 for none, 1 for an `ArrayBuffer`, 2 for a typed-array view and
/// 3 for a `DataView`. `element_type` is the view's index into
/// `%TypedArray%`'s constructors (0 is Int8 … 8 Float64, 9 BigInt64,
/// 10 BigUint64), and `byte_offset`/`byte_length`/`length_tracking` are the
/// view's window.
/// `resizable` and `max_byte_length` describe the buffer itself or a view's
/// native backing buffer. A detached buffer or out-of-bounds view answers
/// false: there are no valid bytes/slots to clone.
/// `shared` is the buffer's brand: true for a `SharedArrayBuffer`, whose
/// clone has to keep it, and false for an ordinary `ArrayBuffer`.
inline constexpr int kTypedArrayElementTypeCount = 11;

struct BufferViewInfo {
    int kind{0};
    int element_type{0};
    std::size_t byte_offset{0};
    std::size_t byte_length{0};
    bool length_tracking{false};
    bool resizable{false};
    std::size_t max_byte_length{0};
    bool shared{false};
    JsValue buffer; // the native [[ViewedArrayBuffer]], never an author Get
};
bool buffer_view_info(const JsValue& value, BufferViewInfo& out);

/// The view's [[TypedArrayName]] — "Uint8Array" and its ten siblings — or
/// null when the value is not a typed-array view. This is what
/// `%TypedArray%.prototype[@@toStringTag]` answers (§23.2.3.38) and what
/// `Object.prototype.toString` brands a view with (§20.1.3.6 step 16), which
/// asks the slot and never the property.
const char* js_typed_array_name(const JsValue& value);

/// True when `value` is a live ArrayBuffer a transfer list may move: not
/// detached, not immutable, and not shared. `array_buffer_transfer` detaches
/// as it moves, so a transfer list is validated with this first and the
/// sources detach only once the packet they are moving into is whole — a
/// failed `postMessage` leaves the source attached, as Node v22.22.3
/// answers. A `SharedArrayBuffer` is never one of these: the list holds
/// `ArrayBuffer`s, and a shared buffer has no bytes to move.
bool array_buffer_is_transferable(const JsValue& value);

/// True when `value` is a `SharedArrayBuffer`: the buffer whose brand a
/// structured clone has to carry across, and the one a transfer list may not
/// name.
bool array_buffer_is_shared(const JsValue& value);

/// True when `value` is an ArrayBuffer at all, detached included (a typed
/// array, a DataView and everything else are not): the kind question a
/// transfer list asks before the liveness question, so a detached buffer's
/// refusal says "detached" and not "not an ArrayBuffer".
bool value_is_array_buffer(const JsValue& value);

/// True when `key` is an in-bounds integer index on a typed array whose
/// backing ArrayBuffer is immutable. Used to report the proposal's
/// non-configurable indexed property descriptor.
bool typed_array_immutable_index(const JsValue& value, const std::string& key);
/// True when `value` is a typed-array view backed by an immutable ArrayBuffer.
bool typed_array_has_immutable_buffer(const JsValue& value);

/// `new <element_type>Array(buffer, byte_offset, length)`, and
/// `new DataView(buffer, byte_offset, byte_length)`, for a buffer that is
/// already an object of this realm. A structured clone uses these so that a
/// view and the views beside it share the one cloned buffer.
JsValue typed_array_view_over(int element_type, const JsValue& buffer,
                              std::size_t byte_offset, std::size_t byte_length,
                              bool length_tracking);
JsValue data_view_over(const JsValue& buffer, std::size_t byte_offset,
                       std::size_t byte_length, bool length_tracking = false);

/// Fill a reserved structured-clone destination in place, preserving the
/// source's resizability/max length and all views already pointing at target.
/// No script runs. Detaches source on success; false for a detached/immutable
/// source (without changing either buffer). Unlike ArrayBuffer.prototype's
/// transfer operation, this preserves resizability.
bool array_buffer_transfer_into(const JsValue& source, const JsValue& target);

/// `ArrayBufferCopyAndDetach` (ECMA-262 §25.1.3.4) with no length argument: the
/// bytes leave `value` and a fresh buffer holds them, which is what a transfer
/// does. False when `value` is not a buffer or is already detached.
bool array_buffer_transfer(const JsValue& value, JsValue& out);

/// An `ArrayBuffer` over bytes someone else keeps using: a WebAssembly
/// memory's. The bytes move into the buffer and `bytes` then points at them
/// there, so both see every write. A script cannot detach such a buffer: a
/// transfer of one is refused. A resizable external buffer supplies the hook
/// that grows its owner; `external_owner` keeps that owner alive while the
/// buffer can be reached.
using ExternalBufferResize = void (*)(void* context, std::size_t new_byte_length);
JsValue array_buffer_over_external(std::shared_ptr<std::vector<std::uint8_t>>& bytes,
                                   bool resizable = false, std::size_t max_byte_length = 0,
                                   ExternalBufferResize resize = nullptr, void* resize_context = nullptr,
                                   JsObject* external_owner = nullptr);
/// Ends that: the buffer is detached, and `bytes` holds them alone again.
void array_buffer_release_external(const JsValue& buffer, std::shared_ptr<std::vector<std::uint8_t>>& bytes);
/// Whether an ArrayBuffer has the resizable internal slot. This reads the
/// slot, never an author-writable JavaScript property.
bool array_buffer_is_resizable(const JsValue& value);

/// A BigInt from the 64 bits of an integer, and ToBigInt (it throws what that
/// throws) reduced to them: what a BigInt64Array's element and an i64 are.
JsValue bigint_from_raw64(std::uint64_t raw, bool is_signed);
std::uint64_t bigint_to_raw64(const JsValue& value);

/// The prototype each typed-array constructor's instances have, by element
/// type. Used where a clone has to name the constructor the bytes belong to.
JsObject* typed_array_prototype_for(int element_type);

} // namespace litebird
