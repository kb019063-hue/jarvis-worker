#pragma once

#include <cstdint>
#include <string_view>

namespace litebird {

enum class OpCode : uint8_t {
    OpConstant,
    OpNull,
    OpUndefined,
    OpTrue,
    OpFalse,
    OpPop,
    OpDup,          // push a copy of the top of stack (postfix ++/--)

    // Variables & Scope
    OpGetLocal,
    OpSetLocal,
    OpGetLocalChecked,  // read local slot, throwing ReferenceError if in TDZ
    OpSetLocalChecked,  // write local slot, enforcing TDZ and const immutability
    OpMarkTDZ,          // mark local slot uninitialized (TDZ) and mutable
    /// Store a constant into a local slot without touching the stack: the
    /// compiler's way of writing the script's empty completion (`undefined`)
    /// at a construct's exit, where the VM's stack is already as it must be.
    OpSetLiteralSlot,   // operand: slot, then a tag byte (0 undefined, 1 null, 2 true, 3 false)
    OpInitLocal,        // clear TDZ on local slot and mark mutable (`let`)
    OpInitConstLocal,   // clear TDZ on local slot and mark immutable (`const`)
    OpInitConstGlobal,  // mark global lexical slot immutable (`const`)
    OpGetGlobal,
    // The same read, but a name that is not a global of the frame throws a
    // `ReferenceError` instead of pushing `undefined` (ECMA-262 §6.2.5.5,
    // GetValue on an unresolvable Reference). `OpGetGlobal` is kept for the
    // one place the quiet answer is right: an unresolvable identifier as
    // the operand of `typeof` (§13.5.3).
    OpGetGlobalChecked,
    OpSetGlobal,

    // Object properties & indexing
    OpGetProperty,
    OpSetProperty,
    OpGetIndex,
    OpSetIndex,
    OpNewArray,
    // The array literal with a hole or spread, built left to right on the stack:
    // one empty array is pushed first, and each element, elision or spread
    // appends to it in source order.
    OpArrayPush,    // append the top value onto the array below it
    OpArrayHole,    // append an elision (hole) onto the array on top of the stack
    OpArraySpread,  // iterate the top value and append each yielded element onto the array below it
    OpNewObject,
    // The object literal with a spread, built left to right on the stack:
    // one empty object is pushed first, and every property defines onto it.
    OpObjectDefine,         // define a `key: value` pair on the object below the operands
    OpObjectDefineNamed,    // like OpObjectDefine, applying SetFunctionName to method/anonymous fn
    OpObjectDefineAccessor, // operand: 0=getter, 1=setter; defines/merges accessor with SetFunctionName
    OpObjectSetProto,       // pop proto, set target's [[Prototype]] if object or null
    OpObjectSpread,         // Object.keys-order copy of a source's own enumerable properties
    OpToPropertyKey,        // convert top value in-place to String or keep Symbol
    OpTemplateObject,       // fold the strings and raw arrays into the realm's cached template object

    // Array destructuring: values come one at a time from a cursor the VM
    // holds on a stack of its own, so defaults never see the next pull and
    // `[a, ...rest]` drains exactly the remainder.
    OpIteratorInit,     // pop the source, push it as the open cursor
    OpIteratorNext,     // pull one value (undefined once exhausted)
    OpIteratorSkip,     // step for a binding elision without reading result.value
    OpIteratorStep,     // for-of: push the value and whether it was yielded
    OpIteratorDrain,    // drain the rest into a new array and push it
    OpIteratorClose,    // the normal way out: report a broken `return`, pop it
    OpForInInit,        // pop subject, push enumerable property-key cursor
    OpForInStep,        // push next key string and true, or undefined and false
    OpForInClose,       // pop the current for-in key cursor
    OpIsUndefined,      // push whether the top of stack is undefined
    OpIsNullish,        // push whether the top of stack is null or undefined

    // Object destructuring: source and excluded property keys stay off the
    // operand stack so local slot allocation remains aligned with m_locals.
    OpObjectPatternInit,     // pop source, RequireObjectCoercible, push state
    OpObjectPatternInitRest, // pop source, RequireObjectCoercible, push state tracking used keys
    OpObjectPropGet,         // ToPropertyKey(peek(0)), record if tracking, read source.get_property, replace top
    OpObjectRest,            // copy remaining own enumerable properties of source into fresh object, push it
    OpObjectPatternClose,    // pop current object-destructuring state

    // Arithmetic & Bitwise
    OpAdd,
    OpSubtract,
    OpMultiply,
    OpDivide,
    OpModulo,
    OpPower,
    OpBitAnd,
    OpBitOr,
    OpBitXor,
    OpShiftLeft,
    OpShiftRight,
    OpShiftRightUnsigned,
    OpIncrement,
    OpDecrement,

    // Logic & Comparison
    OpEqual,
    OpNotEqual,
    OpStrictEqual,
    OpStrictNotEqual,
    OpGreater,
    OpGreaterEqual,
    OpLess,
    OpLessEqual,
    OpIn,
    OpInstanceOf,
    OpNot,
    OpBitNot,
    OpNegate,
    OpTypeOf,
    OpDeleteProperty, // operand: prop_const_idx; pops base, pushes bool
    OpDeleteIndex,    // pops key, pops base, pushes bool
    OpDeleteGlobal,   // operand: name_const_idx; pushes bool

    // Control Flow
    OpJump,
    OpJumpIfFalse,
    OpLoop,
    OpTry,          // forward offset to catch; save frame, stack and iterator depths
    OpEndTry,       // leave the protected block normally
    OpThrow,        // throw the top value
    OpThrowTypeError, // operand: msg_const_idx; throw JS TypeError with message

    // Functions
    OpCall,
    OpCallSpread,       // stack: [callee, args_array]
    OpCallMethod,       // operands: arg_count; stack: [receiver, callee, arg0..arg_{N-1}]
    OpCallMethodSpread, // stack: [receiver, callee, args_array]
    OpConstruct,        // operands: arg_count; stack: [ctor, arg0..arg_{N-1}]
    OpConstructSpread,  // stack: [ctor, args_array]
    OpGetArg,           // operands: args_slot, arg_index; push args[arg_index] or undefined
    OpBuildRest,        // operands: args_slot, start_index; push fresh array of args[start_index..]
    OpCreateArguments,  // operands: args_slot, flags, map_count, map_slots...; push arguments object
    OpReturn,

    // Swap the top two values, e.g. [base, value] -> [value, base] for
    // OpSetProperty while keeping the base rooted across RHS evaluation.
    OpSwap,
    // [base, old, new] -> [old, new, base] for a postfix property store.
    OpRotate3,
    // ToNumber / ToNumeric the top value, retaining it as a GC root during coercion.
    OpToNumber,
    OpToNumeric,
    // Duplicate the top pair: [base, key] -> [base, key, base, key].
    OpDup2,
    // [base, key, old, new] -> [old, new, base, key].
    OpRotate4,
    // `delete super.x` / `delete super[k]`: throws ReferenceError. The
    // compiler evaluates a computed key expression first, without converting
    // it to a property key. This opcode has no operands.
    OpDeleteSuper,

    // Closures & upvalues
    OpClosure,           // operands: fn_const_idx, upvalue_count, (is_local, index)*
    OpGetUpvalue,        // operand: upval_idx
    OpGetUpvalueChecked, // operands: upval_idx, name_const_idx (TDZ check)
    OpSetUpvalue,        // operand: upval_idx
    OpSetUpvalueChecked, // operands: upval_idx, name_const_idx (TDZ/const check)
    OpCloseUpvalues,     // operand: from_slot (close open upvalues >= slots_offset + from_slot)

    // Classes, [[HomeObject]], super, and private members
    OpGetHomeObject,     // push callee's [[HomeObject]] slot or undefined
    OpSuperBase,         // replace top [home] with home.prototype_object() or null
    OpGetSuper,          // operands: flags (bit0=keep_recv, bit1=const_prop) [+ prop_idx]; stack [recv, home, key?]
    OpSuperGetRef,       // peek [recv, base, raw_key], push js_get_from_chain
    OpSuperSetRef,       // operand: flags (bit0=strict, bit1=postfix); [recv, base, raw_key, old?, val]
    OpPackSuperRef,      // [recv, base, raw_key] -> [array{recv, base, raw_key}]
    OpStorePackedSuper,  // operand: is_strict; [packed_ref, val] -> pops both, stores
    OpSuperCall,         // operands: state_is_local, state_idx, this_is_local, this_idx, argc_or_255_spread
    OpInitClassFields,   // initialize instance fields on [callee, this]
    OpInitSuperState,    // [raw_this, ctor, new_target] -> [derived_super_state]
    OpNewPrivateName,    // operand: name_const_idx; push unique private key string
    OpCheckPrivateBase,  // operand: display_const_idx; peek base, throw TypeError if nullish
    OpGetPrivate,        // operand: display_const_idx; [base, priv_key] -> [val]
    OpGetPrivateRef,     // operand: display_const_idx; peek [base, priv_key], push val
    OpSetPrivate,        // operand: flags (bit0=postfix), display_const_idx; [base, priv_key, old?, val] -> [res]
    OpPackPrivateRef,    // [base, priv_key] -> [array{base, priv_key}]
    OpStorePackedPrivate,// operand: display_const_idx; [packed_ref, val] -> pops both, stores
    OpHasPrivate,        // operand: display_const_idx; [obj, priv_key] -> [bool]
    OpSetFunctionName,   // stack [fn, name_str] -> pops name_str, sets fn's name
    OpClassBuild,        // operand: has_super_expr; [super_val, ctor] -> [ctor, proto]
    OpClassCheckStaticProto, // [key_val] -> pops key_val, throws if "prototype"
    OpClassDefineMethod, // operands: flags, const_idx; [ctor, proto, key_val?, fn] -> [ctor, proto]
    OpClassAddInstanceField, // operand: flags, const_idx; [ctor, proto, key_val?, display?, init_fn?] -> [ctor, proto]
    OpClassSetName,      // operands: flags, const_idx; [ctor, proto, stack_hint?] -> [ctor, proto]
    OpClassDefineStaticField, // operand: flags, const_idx; [ctor, proto, key_val?, display?, init_fn?] -> [ctor, proto]
    OpClassRunStaticBlock, // [ctor, proto, block_fn] -> [ctor, proto]

    // RegExp literals, dynamic import(), and `with` environments
    OpRegExp,            // operands: pattern_const_idx, flags_const_idx; pushes fresh RegExp
    OpToString,          // coerces top of stack via js_to_string (preserving root during coercion)
    OpImportCall,        // operand: has_options (0 or 1); [spec_str, options?] -> [Promise]
    OpToObject,          // pops top of stack, pushes js_to_object (throws TypeError on nullish)
    OpResolveWithRead,   // operands: name_idx, count, (is_local, idx)*; pushes [val, true] or [false]
    OpResolveWithCall,   // operands: name_idx, count, (is_local, idx)*; pushes [this_base, fn, true] or [false]
    OpResolveWithRef,    // operands: name_idx, count, (is_local, idx)*; pushes [with_obj] or [undefined]
    OpSetPropertyWith,   // operand: name_idx; [val, with_obj] -> [val], with strict §9.1.1.2.5 check
    OpDeleteWith         // operands: name_idx, count, (is_local, idx)*; pushes [ok, true] or [false]
};

inline std::string_view opcode_name(OpCode op) {
    switch (op) {
        case OpCode::OpConstant:     return "OP_CONSTANT";
        case OpCode::OpNull:         return "OP_NULL";
        case OpCode::OpUndefined:    return "OP_UNDEFINED";
        case OpCode::OpTrue:         return "OP_TRUE";
        case OpCode::OpFalse:        return "OP_FALSE";
        case OpCode::OpPop:          return "OP_POP";
        case OpCode::OpDup:          return "OP_DUP";
        case OpCode::OpGetLocal:     return "OP_GET_LOCAL";
        case OpCode::OpSetLocal:     return "OP_SET_LOCAL";
        case OpCode::OpGetLocalChecked: return "OP_GET_LOCAL_CHECKED";
        case OpCode::OpSetLocalChecked: return "OP_SET_LOCAL_CHECKED";
        case OpCode::OpMarkTDZ:      return "OP_MARK_TDZ";
        case OpCode::OpInitLocal:    return "OP_INIT_LOCAL";
        case OpCode::OpInitConstLocal: return "OP_INIT_CONST_LOCAL";
        case OpCode::OpInitConstGlobal: return "OP_INIT_CONST_GLOBAL";
        case OpCode::OpGetGlobal:        return "OP_GET_GLOBAL";
        case OpCode::OpGetGlobalChecked: return "OP_GET_GLOBAL_CHECKED";
        case OpCode::OpSetGlobal:    return "OP_SET_GLOBAL";
        case OpCode::OpGetProperty:  return "OP_GET_PROPERTY";
        case OpCode::OpSetProperty:  return "OP_SET_PROPERTY";
        case OpCode::OpGetIndex:     return "OP_GET_INDEX";
        case OpCode::OpSetIndex:     return "OP_SET_INDEX";
        case OpCode::OpNewArray:     return "OP_NEW_ARRAY";
    case OpCode::OpArrayPush:    return "OP_ARRAY_PUSH";
    case OpCode::OpArrayHole:    return "OP_ARRAY_HOLE";
    case OpCode::OpArraySpread:  return "OP_ARRAY_SPREAD";
        case OpCode::OpNewObject:    return "OP_NEW_OBJECT";
    case OpCode::OpObjectDefine: return "OP_OBJECT_DEFINE";
    case OpCode::OpObjectDefineNamed: return "OP_OBJECT_DEFINE_NAMED";
    case OpCode::OpObjectDefineAccessor: return "OP_OBJECT_DEFINE_ACCESSOR";
    case OpCode::OpObjectSetProto: return "OP_OBJECT_SET_PROTO";
    case OpCode::OpObjectSpread: return "OP_OBJECT_SPREAD";
    case OpCode::OpToPropertyKey: return "OP_TO_PROPERTY_KEY";
    case OpCode::OpTemplateObject: return "OP_TEMPLATE_OBJECT";
    case OpCode::OpSetLiteralSlot: return "OP_SET_LITERAL_SLOT";
    case OpCode::OpIteratorInit:     return "OP_ITERATOR_INIT";
    case OpCode::OpIteratorNext:     return "OP_ITERATOR_NEXT";
    case OpCode::OpIteratorSkip:     return "OP_ITERATOR_SKIP";
    case OpCode::OpIteratorStep:     return "OP_ITERATOR_STEP";
    case OpCode::OpIteratorDrain:    return "OP_ITERATOR_DRAIN";
    case OpCode::OpIteratorClose:    return "OP_ITERATOR_CLOSE";
    case OpCode::OpForInInit:        return "OP_FOR_IN_INIT";
    case OpCode::OpForInStep:        return "OP_FOR_IN_STEP";
    case OpCode::OpForInClose:       return "OP_FOR_IN_CLOSE";
    case OpCode::OpIsUndefined:      return "OP_IS_UNDEFINED";
    case OpCode::OpIsNullish:        return "OP_IS_NULLISH";
    case OpCode::OpObjectPatternInit:     return "OP_OBJECT_PATTERN_INIT";
    case OpCode::OpObjectPatternInitRest: return "OP_OBJECT_PATTERN_INIT_REST";
    case OpCode::OpObjectPropGet:         return "OP_OBJECT_PROP_GET";
    case OpCode::OpObjectRest:            return "OP_OBJECT_REST";
    case OpCode::OpObjectPatternClose:    return "OP_OBJECT_PATTERN_CLOSE";
        case OpCode::OpAdd:          return "OP_ADD";
        case OpCode::OpSubtract:     return "OP_SUBTRACT";
        case OpCode::OpMultiply:     return "OP_MULTIPLY";
        case OpCode::OpDivide:       return "OP_DIVIDE";
        case OpCode::OpModulo:       return "OP_MODULO";
        case OpCode::OpPower:        return "OP_POWER";
        case OpCode::OpBitAnd:       return "OP_BIT_AND";
        case OpCode::OpBitOr:        return "OP_BIT_OR";
        case OpCode::OpBitXor:       return "OP_BIT_XOR";
        case OpCode::OpShiftLeft:    return "OP_SHIFT_LEFT";
        case OpCode::OpShiftRight:   return "OP_SHIFT_RIGHT";
        case OpCode::OpShiftRightUnsigned: return "OP_SHIFT_RIGHT_UNSIGNED";
        case OpCode::OpIncrement:    return "OP_INCREMENT";
        case OpCode::OpDecrement:    return "OP_DECREMENT";
        case OpCode::OpEqual:        return "OP_EQUAL";
        case OpCode::OpNotEqual:     return "OP_NOT_EQUAL";
        case OpCode::OpStrictEqual:  return "OP_STRICT_EQUAL";
        case OpCode::OpStrictNotEqual: return "OP_STRICT_NOT_EQUAL";
        case OpCode::OpGreater:      return "OP_GREATER";
        case OpCode::OpGreaterEqual: return "OP_GREATER_EQUAL";
        case OpCode::OpLess:         return "OP_LESS";
        case OpCode::OpLessEqual:    return "OP_LESS_EQUAL";
        case OpCode::OpIn:           return "OP_IN";
        case OpCode::OpInstanceOf:   return "OP_INSTANCE_OF";
        case OpCode::OpNot:          return "OP_NOT";
        case OpCode::OpBitNot:       return "OP_BIT_NOT";
        case OpCode::OpNegate:       return "OP_NEGATE";
        case OpCode::OpTypeOf:       return "OP_TYPE_OF";
        case OpCode::OpDeleteProperty: return "OP_DELETE_PROPERTY";
        case OpCode::OpDeleteIndex:    return "OP_DELETE_INDEX";
        case OpCode::OpDeleteGlobal:   return "OP_DELETE_GLOBAL";
        case OpCode::OpJump:         return "OP_JUMP";
        case OpCode::OpJumpIfFalse:  return "OP_JUMP_IF_FALSE";
        case OpCode::OpTry:          return "OP_TRY";
        case OpCode::OpEndTry:       return "OP_END_TRY";
        case OpCode::OpThrow:        return "OP_THROW";
        case OpCode::OpThrowTypeError: return "OP_THROW_TYPE_ERROR";
        case OpCode::OpLoop:         return "OP_LOOP";
        case OpCode::OpCall:         return "OP_CALL";
        case OpCode::OpCallSpread:   return "OP_CALL_SPREAD";
        case OpCode::OpCallMethod:   return "OP_CALL_METHOD";
        case OpCode::OpCallMethodSpread: return "OP_CALL_METHOD_SPREAD";
        case OpCode::OpConstruct:    return "OP_CONSTRUCT";
        case OpCode::OpConstructSpread:  return "OP_CONSTRUCT_SPREAD";
        case OpCode::OpGetArg:       return "OP_GET_ARG";
        case OpCode::OpBuildRest:    return "OP_BUILD_REST";
        case OpCode::OpCreateArguments: return "OP_CREATE_ARGUMENTS";
        case OpCode::OpReturn:       return "OP_RETURN";
        case OpCode::OpSwap:         return "OP_SWAP";
        case OpCode::OpRotate3:      return "OP_ROTATE3";
        case OpCode::OpToNumber:     return "OP_TO_NUMBER";
        case OpCode::OpToNumeric:    return "OP_TO_NUMERIC";
        case OpCode::OpDup2:         return "OP_DUP2";
        case OpCode::OpRotate4:      return "OP_ROTATE4";
        case OpCode::OpDeleteSuper:  return "OP_DELETE_SUPER";
        case OpCode::OpClosure:           return "OP_CLOSURE";
        case OpCode::OpGetUpvalue:        return "OP_GET_UPVALUE";
        case OpCode::OpGetUpvalueChecked: return "OP_GET_UPVALUE_CHECKED";
        case OpCode::OpSetUpvalue:        return "OP_SET_UPVALUE";
        case OpCode::OpSetUpvalueChecked: return "OP_SET_UPVALUE_CHECKED";
        case OpCode::OpCloseUpvalues:     return "OP_CLOSE_UPVALUES";
        case OpCode::OpGetHomeObject:     return "OP_GET_HOME_OBJECT";
        case OpCode::OpSuperBase:         return "OP_SUPER_BASE";
        case OpCode::OpGetSuper:          return "OP_GET_SUPER";
        case OpCode::OpSuperGetRef:       return "OP_SUPER_GET_REF";
        case OpCode::OpSuperSetRef:       return "OP_SUPER_SET_REF";
        case OpCode::OpPackSuperRef:      return "OP_PACK_SUPER_REF";
        case OpCode::OpStorePackedSuper:  return "OP_STORE_PACKED_SUPER";
        case OpCode::OpSuperCall:         return "OP_SUPER_CALL";
        case OpCode::OpInitClassFields:   return "OP_INIT_CLASS_FIELDS";
        case OpCode::OpInitSuperState:    return "OP_INIT_SUPER_STATE";
        case OpCode::OpNewPrivateName:    return "OP_NEW_PRIVATE_NAME";
        case OpCode::OpCheckPrivateBase:  return "OP_CHECK_PRIVATE_BASE";
        case OpCode::OpGetPrivate:        return "OP_GET_PRIVATE";
        case OpCode::OpGetPrivateRef:     return "OP_GET_PRIVATE_REF";
        case OpCode::OpSetPrivate:        return "OP_SET_PRIVATE";
        case OpCode::OpPackPrivateRef:    return "OP_PACK_PRIVATE_REF";
        case OpCode::OpStorePackedPrivate: return "OP_STORE_PACKED_PRIVATE";
        case OpCode::OpHasPrivate:        return "OP_HAS_PRIVATE";
        case OpCode::OpSetFunctionName:   return "OP_SET_FUNCTION_NAME";
        case OpCode::OpClassBuild:        return "OP_CLASS_BUILD";
        case OpCode::OpClassCheckStaticProto: return "OP_CLASS_CHECK_STATIC_PROTO";
        case OpCode::OpClassDefineMethod: return "OP_CLASS_DEFINE_METHOD";
        case OpCode::OpClassAddInstanceField: return "OP_CLASS_ADD_INSTANCE_FIELD";
        case OpCode::OpClassSetName:      return "OP_CLASS_SET_NAME";
        case OpCode::OpClassDefineStaticField: return "OP_CLASS_DEFINE_STATIC_FIELD";
        case OpCode::OpClassRunStaticBlock: return "OP_CLASS_RUN_STATIC_BLOCK";
        case OpCode::OpRegExp:            return "OP_REGEXP";
        case OpCode::OpToString:          return "OP_TO_STRING";
        case OpCode::OpImportCall:        return "OP_IMPORT_CALL";
        case OpCode::OpToObject:          return "OP_TO_OBJECT";
        case OpCode::OpResolveWithRead:   return "OP_RESOLVE_WITH_READ";
        case OpCode::OpResolveWithCall:   return "OP_RESOLVE_WITH_CALL";
        case OpCode::OpResolveWithRef:    return "OP_RESOLVE_WITH_REF";
        case OpCode::OpSetPropertyWith:   return "OP_SET_PROPERTY_WITH";
        case OpCode::OpDeleteWith:        return "OP_DELETE_WITH";
    }
    return "UNKNOWN_OPCODE";
}

} // namespace litebird
