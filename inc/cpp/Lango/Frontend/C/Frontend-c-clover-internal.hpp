// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Clover Lowering Internals
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0
/*
	Copyright 2026 ArinaMgk

	Licensed under the Apache License, Version 2.0 (the "License");
	you may not use this file except in compliance with the License.
	You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0
	http://unisym.org/license.html

	Unless required by applicable law or agreed to in writing, software
	distributed under the License is distributed on an "AS IS" BASIS,
	WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	See the License for the specific language governing permissions and
	limitations under the License.
*/

#ifndef UNISYM_LANGO_FRONTEND_C_CLOVER_INTERNAL_HPP
#define UNISYM_LANGO_FRONTEND_C_CLOVER_INTERNAL_HPP

#include "Frontend-c-internal.hpp"

namespace clover::frontend_c_internal {

using namespace uni::lango;

// Byte-oriented bit-field accesses are shared by the C and C++ lowering paths.
template<class Emit>
Value NormalizeBitFieldValue(Value value, unsigned width, bool is_signed, Emit emit) {
	unsigned bits = value.type == Type::I64 ? 64 : value.type == Type::I32 ? 32 :
		value.type == Type::I16 ? 16 : value.type == Type::I8 ? 8 : 1;
	if (width >= bits) return value;
	Type original = value.type;
	if (bits < 32) {
		value = emit(Opcode::ZExt, Type::I32, value, {}, 0);
		bits = 32;
	}
	Value shift = emit(Opcode::Const, value.type, {}, {}, bits - width);
	value = emit(Opcode::Shl, value.type, value, shift, 0);
	value = emit(is_signed ? Opcode::AShr : Opcode::LShr, value.type, value, shift, 0);
	return original == value.type ? value : emit(Opcode::Trunc, original, value, {}, 0);
}

template<class Emit>
Value ReadLValue(Type type, Value address, Type index_type, unsigned width,
	unsigned bit_offset, bool is_signed, Emit emit) {
	Type work_type = type == Type::I1 ? Type::I8 : type;
	Value value = emit(Opcode::Const, work_type, {}, {}, 0);
	for (unsigned copied = 0; copied < width;) {
		unsigned bit = bit_offset + copied, shift = bit % 8;
		unsigned count = minof(8 - shift, width - copied);
		Value byte_address = address;
		if (bit / 8) {
			Value offset = emit(Opcode::Const, index_type, {}, {}, bit / 8);
			byte_address = emit(Opcode::PtrAdd, Type::I8, address, offset, 0);
		}
		Value part = emit(Opcode::Load, Type::I8, byte_address, {}, 0);
		if (shift) part = emit(Opcode::LShr, Type::I8, part,
			emit(Opcode::Const, Type::I8, {}, {}, shift), 0);
		part = emit(Opcode::And, Type::I8, part,
			emit(Opcode::Const, Type::I8, {}, {}, (1u << count) - 1), 0);
		if (work_type != Type::I8) part = emit(Opcode::ZExt, work_type, part, {}, 0);
		if (copied) part = emit(Opcode::Shl, work_type, part,
			emit(Opcode::Const, work_type, {}, {}, copied), 0);
		value = emit(Opcode::Or, work_type, value, part, 0);
		copied += count;
	}
	if (type == Type::I1) value = emit(Opcode::Trunc, type, value, {}, 0);
	return NormalizeBitFieldValue(value, width, is_signed, emit);
}

template<class Emit>
Value WriteLValue(Value value, Value address, Type index_type, unsigned width,
	unsigned bit_offset, bool is_signed, Emit emit) {
	value = NormalizeBitFieldValue(value, width, is_signed, emit);
	Value work = value.type == Type::I1 ? emit(Opcode::ZExt, Type::I8, value, {}, 0) : value;
	for (unsigned copied = 0; copied < width;) {
		unsigned bit = bit_offset + copied, shift = bit % 8;
		unsigned count = minof(8 - shift, width - copied);
		unsigned mask = ((1u << count) - 1) << shift;
		Value byte_address = address;
		if (bit / 8) {
			Value offset = emit(Opcode::Const, index_type, {}, {}, bit / 8);
			byte_address = emit(Opcode::PtrAdd, Type::I8, address, offset, 0);
		}
		Value part = work;
		if (copied) part = emit(Opcode::LShr, work.type, part,
			emit(Opcode::Const, work.type, {}, {}, copied), 0);
		if (part.type != Type::I8) part = emit(Opcode::Trunc, Type::I8, part, {}, 0);
		if (shift) part = emit(Opcode::Shl, Type::I8, part,
			emit(Opcode::Const, Type::I8, {}, {}, shift), 0);
		if (mask != 255) {
			part = emit(Opcode::And, Type::I8, part,
				emit(Opcode::Const, Type::I8, {}, {}, mask), 0);
			Value previous = emit(Opcode::Load, Type::I8, byte_address, {}, 0);
			previous = emit(Opcode::And, Type::I8, previous,
				emit(Opcode::Const, Type::I8, {}, {}, 255 ^ mask), 0);
			part = emit(Opcode::Or, Type::I8, previous, part, 0);
		}
		emit(Opcode::Store, Type::I8, part, byte_address, 0);
		copied += count;
	}
	return value;
}

// Result returned while recursively lowering one AST expression.
struct LoweredValue {
	Value value;
	bool valid = false;
	FrontendCType type;
	bool is_lvalue = false;
	stduint alignment = 0; // Known byte alignment of an lvalue or pointer value.
	bool is_address_value = false; // A non-lvalue object result backed by an address.
	stduint runtime_shape_id = 0; // One-based runtime array-shape identity.
	stduint runtime_dimension = 0; // Current array dimension within the shape.
	bool is_register_object = false; // Source address restrictions; independent of physical allocation.
	bool is_bit_field = false; // The storage view is a bit-field, not a byte-addressable object.
	unsigned bit_offset = 0; // Starting bit within the first addressed byte.
	Value imaginary = {}; // Second SSA component for a complex rvalue; value stores the real part.
};

// Associates a source identifier with its object address.
struct LocalValue {
	uni::String name;
	Value address;
	FrontendCType type;
	stduint alignment = 0;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
	Value runtime_element_count; // VLA element count evaluated at the declaration.
	Value runtime_size; // VLA storage size in bytes evaluated at the declaration.
	Value stack_marker; // Dynamic local-storage position before the VLA allocation.
	stduint runtime_shape_id = 0; // One-based runtime array-shape identity.
	stduint runtime_dimension = 0; // Current array dimension within the shape.
	stduint global_index = 0; // One-based module global index for block static storage.
	bool is_external_alias = false; // Block-scope extern name bound to a module object.
	bool is_variable_length = false; // The object itself is a variable-length array.
	bool is_function_name = false; // The implicit const character array __func__.
	bool address_ready = false; // The declaration point has produced the object address.
	bool active = false;
	bool is_register_object = false;
};

// One runtime-sized local object whose storage has been allocated.
struct DynamicLocalAllocation {
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
	Value marker;
};

// A flat slice of byte sizes for the array dimensions of one VM type.
struct RuntimeArrayShape {
	stduint first_size = 0;
	stduint size_count = 0;
};

// One structured branch destination and the dynamic storage active there.
struct BranchTarget {
	uni::String target;
	stduint dynamic_depth = 0;
};

// One C statement atom after transparent tok_statement wrappers are removed.
struct StatementAtom {
	uni::Nnode* node = nullptr;
	const uni::Nnode* source = nullptr;
};

// Branch destinations selected by the nearest enclosing loop statement.
struct LoopContext {
	uni::String continue_target; // Condition or step destination for the next iteration.
	stduint continue_dynamic_depth = 0;
};

// One case or default label and the Clover block entered by switch dispatch.
struct SwitchLabelTarget {
	const uni::Nnode* node = nullptr;
	stdsint value = 0;
	stduint block = 0;
	bool is_default = false;
};

// Case labels owned by one active switch statement.
struct SwitchContext {
	uni::Vector<SwitchLabelTarget> labels;
	stduint entry_dynamic_depth = 0;
};

// One named C label and its preallocated Clover basic block.
struct FunctionLabel {
	uni::String name;
	stduint block = 0;
	const uni::Nnode* declaration = nullptr;
};

// Function declaration visible at the current C translation-unit position.
struct FrontendCFunction {
	uni::String name;
	NameMangleStyle name_mangle_style = NameMangleStyle::None;
	FrontendCType return_type;
	uni::Vector<FrontendCType> parameter_types;
	stduint function_type_id = 0;
	bool is_variadic = false;
	bool has_prototype = true;
	bool has_definition = false;
	bool is_inline = false;
	SymbolBinding binding = SymbolBinding::Strong;
	stduint module_index = 0; // One-based Clover declaration or definition index.
	Linkage linkage = Linkage::External;
	bool file_scope_visible = true;
};

// A block-scope function name activated at its declaration point.
struct LocalFunction {
	uni::String name;
	const uni::Nnode* declaration = nullptr;
	const uni::Nnode* scope = nullptr;
	bool active = false;
};

// One module object plus whether its name is visible at file scope here.
struct FrontendCGlobal {
	uni::String name;
	NameMangleStyle name_mangle_style = NameMangleStyle::None;
	FrontendCType type;
	stduint alignment = 0;
	stduint module_index = 0; // One-based Clover global declaration or definition index.
	Linkage linkage = Linkage::External;
	SymbolBinding binding = SymbolBinding::Strong;
	bool has_definition = false;
	bool has_provisional_array_bound = false;
	bool file_scope_visible = true;
};

// Symbols and module state available while evaluating one static initializer.
struct StaticInitializerContext {
	Module* module = nullptr;
	const uni::Vector<FrontendCGlobal>* globals = nullptr;
	const uni::Vector<LocalValue>* locals = nullptr;
	const uni::Vector<FrontendCFunction>* functions = nullptr;
	unsigned* next_compound_literal = nullptr;
	unsigned* next_string_literal = nullptr;
	bool file_scope = false;
};

// One scalar constant represented either by bits or by a symbol relocation.
struct StaticScalarInitializer {
	stdsint low = 0;
	stdsint high = 0;
	uni::String symbol;
	stdsint addend = 0;
};

// Typed components of a complex constant; each component may contain binary128 bits.
struct ComplexConstant {
	FrontendCType type;
	stdsint real = 0;
	stdsint real_high = 0;
	stdsint imaginary = 0;
	stdsint imaginary_high = 0;
};

bool EvaluateComplexConstant(const uni::Nnode* node,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
	ComplexConstant& value);
bool ConvertComplexConstant(ComplexConstant& value, const FrontendCType& destination,
	const FrontendCTargetInfo& target);
bool IsComplexBuiltin(const char* name);

// One block-scope enumerator activated in source order while lowering a function.
struct FrontendCLocalConstant {
	const FrontendCEnumerator* constant = nullptr;
	const uni::Nnode* scope = nullptr;
	bool active = false;
};

stduint GreatestCommonDivisor(stduint left, stduint right);
bool ParseIntegerLiteral(const char* text, stdsint& value);
bool ParseIntegerLiteral(const char* text, const FrontendCTargetInfo& target,
	stdsint& value, FrontendCType& type);
bool ParseFloatingLiteral(const char* text, stdsint& bits, FrontendCType& type);
bool ParseLongDoubleLiteral(const char* text, stdsint& low, stdsint& high);
bool ParseLongDoubleConstant(const char* text, stdsint& low, stdsint& high);
bool ParseCharacterLiteral(const char* text, const FrontendCTargetInfo& target,
	stdsint& value);
bool DecodeCString(const char* text, uni::Vector<stdsint>& bytes);
bool CreateStringLiteralObject(Module& module, const uni::Nnode* node,
	const FrontendCTargetInfo& target, unsigned& next_string_literal,
	const FrontendCDiagnostics& diagnostics, uni::String& symbol,
	FrontendCType& type);
bool IsCharacterArray(const FrontendCType& type);
uni::Nnode* FindStringArrayInitializer(uni::Nnode* initializer);
bool CompleteArrayTypeFromInitializer(FrontendCType& type,
	uni::Nnode* initializer, const FrontendCTargetInfo& target,
	const FrontendCTypeInfo& type_info,
	const FrontendCDiagnostics& diagnostics);
bool CompleteCompoundLiteralObjectType(uni::Nnode* node,
	FrontendCType& type, const FrontendCTargetInfo& target,
	const FrontendCTypeInfo& type_info,
	const FrontendCDiagnostics& diagnostics);
bool BuildStringArrayValues(const FrontendCType& type,
	uni::Nnode* initializer, uni::Vector<stdsint>& values);
bool ParseStaticScalarInitializer(uni::Nnode* node,
	const FrontendCType& destination, const FrontendCTargetInfo& target,
	const FrontendCTypeInfo& type_info,
	const uni::Vector<FrontendCEnumerator>& constants,
	const FrontendCDiagnostics& diagnostics,
	const StaticInitializerContext& context,
	StaticScalarInitializer& initializer,
	uni::lango::frontend_c_detail::ConstantFailure* failure = nullptr);
bool BuildStaticObjectInitializer(Global& global, const FrontendCType& type,
	uni::Nnode* initializer, const FrontendCTargetInfo& target,
	const FrontendCTypeInfo& type_info,
	const uni::Vector<FrontendCEnumerator>& constants,
	const FrontendCDiagnostics& diagnostics,
	const StaticInitializerContext& context);
Type CloverTypeFor(const FrontendCType& type, const FrontendCTargetInfo& target);
TypeReference CloverObjectTypeFor(const FrontendCType& type,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info);
bool AppendCloverTypeDefinitions(Module& module,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info);
bool RegisterBlockExternObject(Module& module,
	uni::Vector<FrontendCGlobal>& globals,
	const uni::Vector<FrontendCFunction>& functions,
	const uni::Vector<FrontendCEnumerator>& constants, const char* name,
	const FrontendCType& type, const uni::Nnode* declaration,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
	const FrontendCDiagnostics& diagnostics, stduint& global_index,
	stduint explicit_alignment = 0);
bool RegisterBlockFunctionDeclaration(Module& module,
	uni::Vector<FrontendCFunction>& functions,
	const uni::Vector<FrontendCGlobal>& globals,
	const uni::Vector<FrontendCEnumerator>& constants,
	const uni::Nnode* declaration, const FrontendCTypeInfo& type_info,
	const FrontendCTargetInfo& target,
	const FrontendCDiagnostics& diagnostics);

// Lowers one C function body into one Clover function.
class FunctionBuilder {
private:
	Module* module = nullptr;
	Function* function = nullptr;
	FrontendCType return_type;
	stduint current_block = 0;
	unsigned next_block = 0;
	unsigned next_value = 0;
	unsigned next_static_local = 0;
	uni::Vector<LocalValue> locals;
	uni::Vector<LocalFunction> local_functions;
	uni::Vector<FrontendCLocalConstant> local_constants;
	uni::Vector<DynamicLocalAllocation> dynamic_allocations;
	uni::Vector<Value> runtime_array_sizes;
	uni::Vector<RuntimeArrayShape> runtime_array_shapes;
	uni::Vector<LoopContext> loop_contexts;
	uni::Vector<BranchTarget> break_targets;
	uni::Vector<SwitchContext> switch_contexts;
	uni::Vector<FunctionLabel> labels;
	uni::Vector<const uni::Nnode*> emitted_sources;
	uni::Vector<FrontendCFunction>* visible_functions = nullptr;
	uni::Vector<FrontendCGlobal>* visible_globals = nullptr;
	const uni::Vector<FrontendCEnumerator>* visible_constants = nullptr;
	const FrontendCTargetInfo* target = nullptr;
	const FrontendCTypeInfo* type_info = nullptr;
	const FrontendCDebugInfo* debug_info = nullptr;
	const FrontendCDiagnostics* diagnostics = nullptr;
	unsigned* next_string_literal = nullptr;
	uni::String function_name_symbol;
	bool function_name_object_created = false;
	uint32 debug_file_id = 0;
	bool failed = false;

	// Clover block construction, debug attachment, and primitive IR emission.
	BasicBlock& CurrentBlock();
	BasicBlock& EntryBlock();
	bool IsKeyword(const uni::Nnode* node, const char* keyword) const;
	void AppendUnsigned(uni::String& text, unsigned value);
	uni::String NewBlockName(const char* prefix);
	stduint AppendBlock(const uni::String& name);
	stduint NewBlock(const char* prefix);
	bool BlockTerminated() const;
	void EmitJump(stduint target);
	void EmitJump(const uni::String& target);
	void EmitJump(Value condition, stduint target_true, stduint target_false);
	void EmitJump(Value condition, const uni::String& target_true,
		const uni::String& target_false);
	bool SourceEmitted(const uni::Nnode* statement) const;
	void AttachSource(Instruction& instruction, const uni::Nnode* statement);
	void AttachSource(stduint instruction_index, const uni::Nnode* statement);
	Value NewValue(Type type);
	Value EmitResult(Opcode opcode, Type type, Value operand);
	Value EmitResult(Opcode opcode, Type type, Value left, Value right);
	Value EmitPtrAdd(Value pointer, Value index, const FrontendCType& pointer_type);
	Value EmitByteOffset(Value pointer, stduint offset);
	Value EmitByteOffset(Value pointer, Value offset);
	Value PointerStepSize(const LoweredValue& pointer, const uni::Nnode* source);
	Value EmitPointerOffset(const LoweredValue& pointer, LoweredValue index,
		const uni::Nnode* source);
	Value EmitLoad(Type type, Value address, stduint alignment);
	void EmitStore(Value value, Value address, stduint alignment);
	Value NormalizeBitFieldValue(Value value, const FrontendCType& type);
	Value ReadLValue(const LoweredValue& object);
	Value WriteLValue(const LoweredValue& object, Value value);
	bool EmitRecordCopy(Value destination, stduint destination_alignment,
		Value source, stduint source_alignment, const FrontendCType& type,
		const uni::Nnode* source_node);

	// Target-aware C type queries, integer conversions, and common-type rules.
	unsigned IntegerBits(const FrontendCType& type) const;
	Type CloverType(const FrontendCType& type) const;
	stduint TypeAlignment(const FrontendCType& type) const;
	stduint TypeSize(const FrontendCType& type) const;
	stduint OffsetAlignment(stduint base_alignment, stduint offset) const;
	stduint PointerStepAlignment(stduint pointer_alignment,
		const FrontendCType& pointer_type) const;
	bool IsModifiableObjectType(const FrontendCType& type) const;
	FrontendCType FunctionNameType() const;
	FrontendCType IntType() const;
	FrontendCType SizeType() const;
	FrontendCType PointerIntegerType(bool is_signed) const;
	bool PointerDifferenceType(const FrontendCType& left,
		const FrontendCType& right, FrontendCType& result,
		const uni::Nnode* source);
	Value EmitConversion(Opcode opcode, Type destination, Value operand);
	LoweredValue ConvertInteger(LoweredValue lowered,
		const FrontendCType& destination, const uni::Nnode* node);
	LoweredValue ConvertPointerValue(LoweredValue lowered,
		const FrontendCType& destination, uni::Nnode* node);
	LoweredValue ConvertArithmetic(LoweredValue lowered,
		const FrontendCType& destination, const uni::Nnode* node);
	LoweredValue ConvertComplex(LoweredValue lowered,
		const FrontendCType& destination, const uni::Nnode* node);
	LoweredValue ReadComplex(LoweredValue object);
	LoweredValue MaterializeComplex(LoweredValue value);
	void StoreComplex(Value address, stduint alignment, const LoweredValue& value);
	LoweredValue LowerComplexBinary(const char* operation, LoweredValue left,
		LoweredValue right, const uni::Nnode* node);
	LoweredValue LowerComplexBuiltin(uni::Nnode* node);
	bool ResolveComplexBuiltinType(uni::Nnode* node, FrontendCType& type);
	FrontendCType PromoteType(FrontendCType type) const;
	FrontendCType CommonIntegerType(FrontendCType left,
		FrontendCType right) const;
	FrontendCType CommonArithmeticType(FrontendCType left,
		FrontendCType right) const;
	bool NormalizeIntegerConstant(stdsint& value,
		const FrontendCType& type) const;
	bool IsNullPointerConstant(const uni::Nnode* node) const;
	bool CommonConditionalType(const FrontendCType& true_type,
		const FrontendCType& false_type, const uni::Nnode* true_node,
		const uni::Nnode* false_node, FrontendCType& result) const;

	// Value categories, temporary storage, and visible symbol lookup.
	LoweredValue ToRValue(LoweredValue lowered, const uni::Nnode* node);
	Value AsCondition(LoweredValue lowered, const uni::Nnode* node);
	Value EmitConst(stdsint immediate,
		const FrontendCType& type = FrontendCType());
	Value EmitFloatConst(stdsint bits, const FrontendCType& type,
		stdsint high_bits = 0);
	Value EmitTypedConst(Type type, stdsint immediate);
	LoweredValue CreateTemporaryStorage(const FrontendCType& type);
	LocalValue* FindLocal(const char* name);
	LocalFunction* FindLocalFunction(const char* name);
	const FrontendCFunction* FindFunctionEntity(const char* name) const;
	const FrontendCFunction* FindFunction(const char* name) const;
	const FrontendCFunctionType* FunctionType(const FrontendCType& type,
		FrontendCType& return_type) const;
	const FrontendCGlobal* FindGlobal(const char* name) const;
	const FrontendCEnumerator* FindConstant(const char* name) const;
	bool ActivateEnum(const uni::Nnode* declaration, const uni::Nnode* scope);
	Value EmitGlobalAddress(const uni::String& name);
	Value EmitGlobalAddress(const FrontendCGlobal& global);
	Value EmitFunctionAddress(const uni::String& name);
	LoweredValue LowerStringLiteral(uni::Nnode* node);
	LoweredValue LowerFunctionName();

	// Local declarator collection, activation, initialization, and scope exit.
	bool PredeclareLocal(const char* name, const FrontendCType& type,
		const uni::Nnode* declaration, const uni::Nnode* scope,
		FrontendCStorageClass storage_class = FrontendCStorageClass::None,
		stduint explicit_alignment = 0);
	bool ParseDeclaratorNode(uni::Nnode* node, uni::Nnode*& identifier,
		FrontendCType& type, const uni::Nnode* end = nullptr);
	bool ParseDeclarator(uni::Nnode* node, uni::Nnode*& identifier,
		FrontendCType& type, const FrontendCType& base_type,
		const uni::Nnode* end = nullptr);
	bool PredeclareDeclarator(uni::Nnode* node, const uni::Nnode* declaration,
		const uni::Nnode* scope, const FrontendCType& base_type);
	bool PredeclareBlock(uni::Nnode* block);
	LocalValue* FindDeclaredLocal(const char* name,
		const uni::Nnode* declaration);
	LocalValue* ActivateLocal(const char* name, const uni::Nnode* declaration);
	Value EmitStackSave();
	void EmitStackRestore(Value marker);
	void EmitDynamicCleanup(stduint target_depth);
	void TruncateDynamicAllocations(stduint target_depth);
	Value RuntimeArraySize(stduint shape_id, stduint dimension) const;
	bool BuildRuntimeArrayShape(const FrontendCType& type,
		stduint first_array_layer, const uni::Nnode* source,
		stduint& shape_id, Value& element_count,
		FrontendCType& element_type);
	LoweredValue LowerRuntimeTypeSize(const FrontendCType& type,
		const uni::Nnode* source);
	bool LowerVariableLengthArray(LocalValue& local,
		const FrontendCObjectDeclarator& object);
	bool InitializeScalar(Value address, const FrontendCType& type,
		stduint alignment, uni::Nnode* initializer, unsigned bit_offset = 0);
	bool InitializeRecordCopy(Value address, const FrontendCType& type,
		stduint alignment, uni::Nnode* initializer);
	bool ZeroInitializeObject(Value address, const FrontendCType& type,
		stduint alignment, const uni::Nnode* source, unsigned bit_offset = 0);
	bool ZeroInitializeBitFieldStorage(Value address,
		const FrontendCRecord& record, const uni::Nnode* source);
	bool InitializeDesignatedAggregate(Value address, const FrontendCType& type,
		stduint alignment, uni::Vector<uni::Nnode*>& items,
		const uni::Nnode* source);
	bool InitializeAggregateFromItems(Value address, const FrontendCType& type,
		stduint alignment, uni::Vector<uni::Nnode*>& items, stduint& cursor,
		const uni::Nnode* source);
	bool InitializeObjectFromItems(Value address, const FrontendCType& type,
		stduint alignment, uni::Vector<uni::Nnode*>& items, stduint& cursor,
		const uni::Nnode* source, unsigned bit_offset = 0);
	bool InitializeObject(Value address, const FrontendCType& type,
		stduint alignment, uni::Nnode* initializer, unsigned bit_offset = 0);
	bool InitializeStatic(LocalValue& local, uni::Nnode* initializer);
	bool LowerDeclarator(uni::Nnode* node, const uni::Nnode* declaration);
	void LeaveScope(const uni::Nnode* block);

	// Recursive expression lowering and expression-only type resolution.
	LoweredValue Error(const char* message, const uni::Nnode* node);
	void AppendCallArguments(uni::Nnode* node,
		uni::Vector<uni::Nnode*>& arguments);
	LoweredValue LowerCall(uni::Nnode* node, uni::Nnode* callee_node = nullptr,
		uni::Nnode* argument_node = nullptr,
		LoweredValue* resolved_callee = nullptr);
	LoweredValue LowerVaBuiltin(uni::Nnode* node);
	LoweredValue LowerSubscriptOperands(LoweredValue left,
		uni::Nnode* left_node, uni::Nnode* right_node, uni::Nnode* node);
	LoweredValue LowerSubscript(uni::Nnode* node);
	FrontendCType MemberType(const FrontendCType& record_type,
		const FrontendCType& member_type) const;
	LoweredValue LowerRecordMember(Value record_address,
		const FrontendCType& record_type, stduint record_alignment,
		bool record_is_lvalue, uni::Nnode* designator, bool is_register_object = false);
	LoweredValue LowerMember(uni::Nnode* node);
	LoweredValue LowerPointerMember(uni::Nnode* node);
	bool ResolveRecordMemberType(const FrontendCType& record_type,
		uni::Nnode* designator, FrontendCType& type);
	bool CompleteCompoundLiteralType(uni::Nnode* node, FrontendCType& type);
	LoweredValue LowerCompoundLiteral(uni::Nnode* node);
	LoweredValue LowerIncrement(uni::Nnode* operand, bool increment,
		bool return_updated);
	bool ResolveExpressionType(uni::Nnode* node, FrontendCType& type);
	bool IsBitFieldDesignator(uni::Nnode* node);
	bool IsRegisterObject(uni::Nnode* node);
	bool CheckRegisterAddresses(uni::Nnode* node);
	stdsint SizeOf(const FrontendCType& type) const;
	LoweredValue LowerSizeof(uni::Nnode* operand);
	LoweredValue LowerCast(uni::Nnode* node, uni::Nnode* operand);
	bool IsCompoundAssignment(const char* operation) const;
	LoweredValue LowerCompoundAssignment(uni::Nnode* node,
		const char* operation, uni::Nnode* left_node, uni::Nnode* right_node);
	LoweredValue LowerLogical(uni::Nnode* node, bool is_and,
		uni::Nnode* left_node, uni::Nnode* right_node);
	LoweredValue ConvertConditionalBranch(LoweredValue branch,
		const FrontendCType& result_type, uni::Nnode* branch_node);
	LoweredValue LowerConditional(uni::Nnode* node, uni::Nnode* condition_node,
		uni::Nnode* true_node, uni::Nnode* false_node);
	LoweredValue LowerOperator(uni::Nnode* node);
	LoweredValue LowerExpression(uni::Nnode* node);

	// Structured statement and function-body lowering.
	bool EmitReturnExpression(uni::Nnode* expression);
	bool BeginIf(uni::Nnode* condition_node, const uni::Nnode* source_statement,
		stduint& then_block, stduint& else_block, uni::String& end_block);
	void EndIfBranch(const uni::String& end_block);
	void AppendStatementAtoms(uni::Nnode* node,
		uni::Vector<StatementAtom>& atoms);
	FunctionLabel* FindLabel(const char* name);
	bool CollectLabels(uni::Nnode* node);
	bool CollectSwitchStatement(uni::Vector<StatementAtom>& atoms,
		stduint& index, SwitchContext& context, bool collect);
	bool CollectSwitchBlock(uni::Nnode* block, SwitchContext& context);
	uni::Nnode* ForClause(uni::Nnode* clause);
	bool LowerSwitch(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index);
	bool LowerWhile(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index);
	bool LowerDoWhile(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index);
	bool LowerFor(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index);
	bool LowerStatement(uni::Vector<StatementAtom>& atoms, stduint& index);
	bool LowerBlock(uni::Nnode* block);
	bool InitializeFunctionName(const uni::Nnode* body);
	bool InitializeParameters(uni::Nnode* parameter_node,
		const uni::Nnode* body);

public:
	FunctionBuilder(Module& output_module, Function& function,
		uni::Vector<FrontendCFunction>& functions,
		uni::Vector<FrontendCGlobal>& globals,
		const uni::Vector<FrontendCEnumerator>& constants,
		const FrontendCType& function_return_type,
		const FrontendCTargetInfo& target_info,
		const FrontendCTypeInfo& semantic_types,
		const FrontendCDiagnostics& diagnostic_output,
		const FrontendCDebugInfo* debug_information,
		unsigned& string_literal_index, uint32 source_file_id);
	bool Lower(uni::Nnode* body, uni::Nnode* parameters);
};

}

#endif
