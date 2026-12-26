// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Expression Lowering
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

#include "../../../../../inc/cpp/Lango/Frontend/Cpp/Frontend-cpp-internal.hpp"

namespace uni::lango::frontend_cpp_internal {

bool Parser::EmitConstant(stdsint immediate, Value& value, const Type& type,
	stdsint immediate_high) {
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = type.IsFloating() ? SyntaxKind::FConst : SyntaxKind::Const;
	instruction.source_type = type;
	instruction.type = ValueType(type);
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	instruction.immediate = immediate;
	instruction.immediate_high = immediate_high;
	if (!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building numeric constant",
			DiagnosticStage::Lowering);
	value = Value();
	value.type = type;
	value.value = instruction.result;
	value.valid = true;
	value.is_lvalue = false;
	value.alignment = 0;
	value.pointee_alignment = 0;
	value.is_null_pointer_constant = false;
	return true;
}

bool Parser::ParseLiteral(stdsint& immediate, Type& type, stdsint& immediate_high) {
	const frontend_c_preprocessor::Token* token = Current();
	if (!token) return Error("expected literal");
	type = Type();
	immediate_high = 0;
	FrontendCType literal_type;
	if (Is("true") || Is("false")) {
		immediate = Is("true") ? 1 : 0;
		type.kind = TypeKind::Bool;
		type.is_unsigned = true;
	}
	else if (token->kind == frontend_c_preprocessor::TokenKind::CharacterConstant) {
		stduint length = token->spelling.getByteCount();
		const char* spelling = token->spelling.reference();
		if (length < 3 || spelling[0] != '\'' || spelling[length - 1] != '\'')
			return Error("expected ordinary character literal");
		uni::String contents(StrHeapN(spelling + 1, length - 2), 0);
		if (!frontend_c_detail::ParseCharacterLiteral(contents.reference(), data_layout, immediate))
			return Error("invalid or unsupported character literal");
		// C++17 [lex.ccon]: an ordinary single-character literal has type char, not int.
		type.integer_rank = IntegerRank::Char;
		type.plain_char = true;
		type.is_unsigned = !data_layout.char_is_signed;
	}
	else {
		if (token->kind != frontend_c_preprocessor::TokenKind::PPNumber)
			return Error("expected numeric literal");
		if (!frontend_c_detail::ParseIntegerLiteral(token->spelling.reference(),
			data_layout, immediate, literal_type) &&
			!frontend_c_detail::ParseFloatingLiteral(token->spelling.reference(), immediate, literal_type)) {
			if (!frontend_c_detail::ParseLongDoubleLiteral(token->spelling.reference(), immediate, immediate_high))
				return Error("invalid, out-of-range, or unsupported numeric literal");
			literal_type.scalar_kind = FrontendCScalarKind::LongDouble;
		}
		type = Type::FromCArithmeticType(literal_type);
	}
	position++;
	return true;
}

bool Parser::EmitLoad(Value& value) {
	if (value.type.IsArray())
		return Error("array-to-pointer conversion is not supported yet",
			DiagnosticStage::Semantic);
	if (value.type.IsRecord())
		return Error("record value operations are not supported", DiagnosticStage::Semantic);
	if (!value.valid || !value.is_lvalue)
		return Error("invalid object read", DiagnosticStage::Lowering);
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Load;
	instruction.source_type = value.type;
	instruction.bit_offset = value.bit_offset;
	instruction.constant = value.constant;
	instruction.is_volatile = value.type.IsVolatile();
	instruction.type = value.type.kind == TypeKind::Bool && !value.type.IsPointer() ?
		clover::Type::I8 : ValueType(value.type);
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	instruction.alignment = value.alignment;
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while reading local variable",
			DiagnosticStage::Lowering);
	value.value = instruction.result;
	value.is_lvalue = false;
	value.alignment = 0;
	value.type.RemoveTopLevelCV();
	value.pointee_alignment = value.type.IsPointer() ? 1 : 0;
	value.pointee_under_aligned = false;
	value.under_aligned = false;
	if (value.type.IsInteger() && value.type.kind == TypeKind::Bool) {
		Value zero;
		Type byte_type;
		byte_type.integer_rank = IntegerRank::Char;
		byte_type.is_unsigned = true;
		if (!EmitConstant(0, zero, byte_type)) return false;
		AnalyzedNode comparison;
		comparison.source_token = position;
		comparison.kind = SyntaxKind::ICmp;
		comparison.type = clover::Type::I8;
		comparison.has_result = true;
		comparison.result = NewValue(clover::Type::I1);
		comparison.predicate = clover::ICmpPredicate::NE;
		if (!comparison.operands.Append(value.value) || !comparison.operands.Append(zero.value) ||
			!CurrentBlock().nodes.Append(comparison)) return Error("not enough memory while loading bool");
		value.value = comparison.result;
	}
	return true;
}

bool Parser::EmitStore(Value source, const Value& destination, bool initializing) {
	if (!initializing && destination.is_temporary)
		return Error("assignment requires an object lvalue, not a temporary subobject", DiagnosticStage::Semantic);
	if (destination.type.IsVaList())
		return Error("para_list initialization and assignment require a cursor copy builtin", DiagnosticStage::Semantic);
	if (destination.type.IsFunction())
		return Error("function is not an assignable object", DiagnosticStage::Semantic);
	if (destination.type.IsArray())
		return Error("array assignment is not supported", DiagnosticStage::Semantic);
	if (source.type.IsRecord() || destination.type.IsRecord())
		return Error("record assignment is not supported", DiagnosticStage::Semantic);
	if (!initializing && ((!destination.type.IsPointer() && destination.type.is_const) ||
		(destination.type.IsPointer() &&
			destination.type.layers.begin()[destination.type.layers.Count() - 1].is_const)))
		return Error("assignment to const object", DiagnosticStage::Semantic);
	if (!ConvertForAssignment(source, destination.type)) return false;
	if (!source.valid || source.is_lvalue || !destination.valid ||
		!destination.is_lvalue)
		return Error("invalid local variable store", DiagnosticStage::Lowering);
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Store;
	instruction.is_initialization = initializing;
	instruction.source_type = destination.type;
	instruction.bit_offset = destination.bit_offset;
	instruction.is_volatile = destination.type.IsVolatile();
	instruction.type = ValueType(destination.type);
	if (destination.type.IsInteger() && destination.type.kind == TypeKind::Bool) {
		AnalyzedNode extension;
		extension.source_token = position;
		extension.kind = SyntaxKind::ZExt;
		extension.type = clover::Type::I8;
		extension.has_result = true;
		extension.result = NewValue(clover::Type::I8);
		if (!extension.operands.Append(source.value) ||
			!CurrentBlock().nodes.Append(extension)) return Error("not enough memory while storing bool");
		source.value = extension.result;
		instruction.type = clover::Type::I8;
	}
	instruction.alignment = destination.alignment;
	if (!instruction.operands.Append(source.value) ||
		!instruction.operands.Append(destination.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while storing local variable",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::EmitVirtualCallTarget(const ExpressionReference& receiver,
	const Type& receiver_type, stduint function_index, ExpressionReference& call_target) {
	if (!receiver_type.IsRecord() || receiver_type.record_id > records.Count() ||
		receiver.type != clover::Type::Ptr)
		return Error("virtual call requires a pointer to a record", DiagnosticStage::Semantic);
	const RecordSymbol& record = records[receiver_type.record_id - 1];
	if (!record.has_virtual_functions || !record.vtable_name.getByteCount())
		return Error("virtual call has no virtual table", DiagnosticStage::Semantic);
	if (!function_index || function_index > symbols.Count())
		return Error("invalid virtual function identity", DiagnosticStage::Lowering);

	stduint slot = stduint(-1);
	for (stduint candidate = 0; candidate < record.virtual_functions.Count(); candidate++) {
		stduint current = record.virtual_functions.begin()[candidate];
		while (current) {
			if (current == function_index) {
				slot = candidate;
				break;
			}
			if (current > symbols.Count()) break;
			current = symbols[current - 1].overridden_function;
		}
		if (slot != stduint(-1)) break;
	}
	if (slot == stduint(-1))
		return Error("virtual function has no table slot", DiagnosticStage::Lowering);

	Type offset_type = Type::FromCArithmeticType(
		frontend_c_detail::PointerIntegerType(data_layout, true));
	Type byte_type;
	byte_type.integer_rank = IntegerRank::Char;
	byte_type.is_unsigned = true;
	ExpressionReference vptr_address = receiver;
	if (record.vptr_offset_bits) {
		if (record.vptr_offset_bits % target.byte_bits)
			return Error("virtual pointer is not byte aligned", DiagnosticStage::Lowering);
		Value offset;
		if (!EmitConstant((stdsint)(record.vptr_offset_bits / target.byte_bits), offset, offset_type)) return false;
		AnalyzedNode address;
		address.source_token = position;
		address.kind = SyntaxKind::PtrAdd;
		address.source_type = byte_type;
		address.has_object_type = true;
		address.type = clover::Type::I8;
		address.has_result = true;
		address.result = NewValue(clover::Type::Ptr);
		if (!address.operands.Append(receiver) || !address.operands.Append(offset.value) ||
			!CurrentBlock().nodes.Append(address))
			return Error("not enough memory while addressing virtual pointer", DiagnosticStage::Lowering);
		vptr_address = address.result;
	}

	AnalyzedNode vtable_load;
	vtable_load.source_token = position;
	vtable_load.kind = SyntaxKind::Load;
	vtable_load.source_type.kind = TypeKind::Void;
	vtable_load.source_type.AddPointer();
	vtable_load.type = clover::Type::Ptr;
	vtable_load.has_result = true;
	vtable_load.result = NewValue(clover::Type::Ptr);
	vtable_load.alignment = target.pointer_bits / target.byte_bits;
	if (!vtable_load.operands.Append(vptr_address) || !CurrentBlock().nodes.Append(vtable_load))
		return Error("not enough memory while loading virtual table pointer", DiagnosticStage::Lowering);

	Value slot_offset;
	stduint pointer_bytes = target.pointer_bits / target.byte_bits;
	if (!EmitConstant((stdsint)((slot + 2) * pointer_bytes), slot_offset, offset_type)) return false;
	AnalyzedNode function_address;
	function_address.source_token = position;
	function_address.kind = SyntaxKind::PtrAdd;
	function_address.source_type = byte_type;
	function_address.has_object_type = true;
	function_address.type = clover::Type::I8;
	function_address.has_result = true;
	function_address.result = NewValue(clover::Type::Ptr);
	if (!function_address.operands.Append(vtable_load.result) ||
		!function_address.operands.Append(slot_offset.value) ||
		!CurrentBlock().nodes.Append(function_address))
		return Error("not enough memory while addressing virtual function", DiagnosticStage::Lowering);

	AnalyzedNode function_load;
	function_load.source_token = position;
	function_load.kind = SyntaxKind::Load;
	function_load.source_type.kind = TypeKind::Void;
	function_load.source_type.AddPointer();
	function_load.type = clover::Type::Ptr;
	function_load.has_result = true;
	function_load.result = NewValue(clover::Type::Ptr);
	function_load.alignment = target.pointer_bits / target.byte_bits;
	if (!function_load.operands.Append(function_address.result) || !CurrentBlock().nodes.Append(function_load))
		return Error("not enough memory while loading virtual function", DiagnosticStage::Lowering);
	call_target = function_load.result;
	return true;
}

bool Parser::ToRValue(Value& value) {
	if (value.type.IsVaList())
		return Error("para_list is an opaque cursor, not a scalar value", DiagnosticStage::Semantic);
	if (value.has_method_receiver)
		return Error("member function must be called directly", DiagnosticStage::Semantic);
	if (value.template_candidates.Count())
		return Error("function template requires a call", DiagnosticStage::Semantic);
	if (value.function_candidates.Count() > 1)
		return Error("overloaded function requires a call or an explicit target type",
			DiagnosticStage::Semantic);
	if (value.function_candidates.Count() == 1) {
		value.direct_function = value.function_candidates[0] + 1;
		value.type = symbols.begin()[value.function_candidates[0]].type;
		value.function_candidates.Clear();
	}
	if (value.type.IsArray() || value.type.IsFunction()) {
		if (!value.valid || !value.is_lvalue) return Error("invalid array or function expression", DiagnosticStage::Semantic);
		if (value.type.IsArray()) {
			Type element;
			value.type.RemoveArray(element);
			value.type = element;
		}
		else if (value.direct_function) {
			if (symbols[value.direct_function - 1].is_deleted)
				return Error("use of deleted function", DiagnosticStage::Semantic);
			AnalyzedNode instruction;
			instruction.source_token = position;
			instruction.kind = SyntaxKind::FunctionAddr;
			instruction.type = clover::Type::Ptr;
			instruction.has_result = true;
			instruction.result = NewValue(clover::Type::Ptr);
			instruction.name = symbols[value.direct_function - 1].linkage_name;
			if (!CurrentBlock().nodes.Append(instruction))
				return Error("not enough memory while taking function address", DiagnosticStage::Lowering);
			value.value = instruction.result;
		}
		if (!value.type.AddPointer()) return Error("not enough memory while converting array or function to pointer");
		value.is_lvalue = false;
		value.pointee_alignment = value.alignment;
		value.pointee_under_aligned = value.under_aligned;
		value.alignment = 0;
		value.direct_function = 0;
		value.is_null_pointer_constant = false;
		return true;
	}
	if (value.type.IsRecord())
		return Error("record value operations are not supported", DiagnosticStage::Semantic);
	return value.is_lvalue ? EmitLoad(value) : value.valid;
}

bool Parser::DiscardValue(Value& value) {
	return !value.is_lvalue || !value.discarded_read || !value.type.IsVolatile() ||
		value.type.IsRecord() || value.type.IsArray() || ToRValue(value);
}

bool Parser::ConvertForAssignment(Value& source, const Type& destination) {
	if (destination.IsVaList()) {
		if (!source.type.IsVaList() || !source.valid || !source.is_lvalue || source.type.IsConst() || source.type.IsVolatile())
			return Error("para_list parameter requires a modifiable cursor object", DiagnosticStage::Semantic);
		return true;
	}
	if (destination.IsReference()) {
		if (source.type.bit_field_width)
			return Error("reference binding to a bit-field is not supported", DiagnosticStage::Semantic);
		Type referred;
		if (!destination.RemoveReference(referred) || !source.valid || !source.is_lvalue)
			return Error("reference initializer requires an lvalue",
				DiagnosticStage::Semantic);
		Type source_type = source.type;
		Type target_type = referred;
		bool target_const = target_type.IsConst();
		if (source.is_temporary && (!target_const || target_type.IsVolatile()))
			return Error("temporary cannot bind to a non-const or volatile lvalue reference", DiagnosticStage::Semantic);
		if (source_type.IsConst() && !target_const)
			return Error("reference cannot discard const qualification",
				DiagnosticStage::Semantic);
		if (source_type.IsVolatile() && !target_type.IsVolatile())
			return Error("reference cannot discard volatile qualification", DiagnosticStage::Semantic);
		if (source.under_aligned)
			return Error("reference cannot bind to an under-aligned object", DiagnosticStage::Semantic);
		if (!source_type.IsSame(target_type) && source_type.IsRecord() && target_type.IsRecord() &&
			IsDerivedFrom(source_type.record_id, target_type.record_id)) {
			if (!AdjustToBase(source, target_type.record_id)) return false;
			source_type = source.type;
		}
		source_type.RemoveTopLevelCV();
		target_type.RemoveTopLevelCV();
		if (!source_type.IsSame(target_type))
			return Error("incompatible reference binding", DiagnosticStage::Semantic);
		source.type = ABIType(destination);
		source.is_lvalue = false;
		source.alignment = 0;
		source.pointee_alignment = TypeAlignmentBytes(referred);
		return true;
	}
	if (destination.kind == TypeKind::Enum && !destination.layers.Count()) {
		Type source_type = source.type, target_type = destination;
		source_type.RemoveTopLevelCV();
		target_type.RemoveTopLevelCV();
		if (!source_type.IsSame(target_type))
			return Error("implicit conversion to enum requires the same enum type", DiagnosticStage::Semantic);
		return ToRValue(source);
	}
	if (destination.IsArithmetic()) {
		if (source.type.IsInteger() && source.type.scoped_enum)
			return Error("scoped enum requires an explicit arithmetic conversion", DiagnosticStage::Semantic);
		if (destination.kind == TypeKind::Bool) return ToCondition(source);
		return ConvertArithmetic(source, destination);
	}
	if (!destination.IsPointer())
		return Error("unsupported assignment target type", DiagnosticStage::Semantic);
	if (!ToRValue(source)) return false;
	if (source.type.IsInteger() && source.is_null_pointer_constant) {
		AnalyzedNode conversion;
		conversion.source_token = position;
		conversion.kind = SyntaxKind::IntToPtr;
		conversion.type = clover::Type::Ptr;
		conversion.has_result = true;
		conversion.result = NewValue(clover::Type::Ptr);
		if (!conversion.operands.Append(source.value) ||
			!CurrentBlock().nodes.Append(conversion))
			return Error("not enough memory while converting null pointer",
				DiagnosticStage::Lowering);
		source.type = destination;
		source.value = conversion.result;
		source.is_lvalue = false;
		source.alignment = 0;
		source.pointee_alignment = 1;
		source.is_null_pointer_constant = false;
		return true;
	}
	if (CanConvertDerivedPointerTo(source.type, destination)) {
		Type target_object;
		if (!destination.RemovePointer(target_object) || !AdjustToBase(source, target_object.record_id)) return false;
		source.type = destination;
		return true;
	}
	if (!source.type.CanConvertPointerTo(destination))
		return Error("incompatible pointer types", DiagnosticStage::Semantic);
	source.type = destination;
	return true;
}

bool Parser::CanConvertDerivedPointerTo(const Type& source, const Type& destination) const {
	Type source_object, target_object;
	return source.IsPointer() && destination.IsPointer() &&
		source.RemovePointer(source_object) && destination.RemovePointer(target_object) &&
		source_object.IsRecord() && target_object.IsRecord() &&
		IsDerivedFrom(source_object.record_id, target_object.record_id) &&
		(!source_object.IsConst() || target_object.IsConst()) &&
		(!source_object.IsVolatile() || target_object.IsVolatile());
}

bool Parser::AdjustToBase(Value& object, stduint base_record_id) {
	bool pointer = object.type.IsPointer();
	Type derived_type = object.type;
	if (pointer && !derived_type.RemovePointer(derived_type)) return false;
	if (!derived_type.IsRecord() || !IsDerivedFrom(derived_type.record_id, base_record_id))
		return derived_type.IsRecord() && derived_type.record_id == base_record_id;
	stduint derived_record_id = derived_type.record_id;
	stduint offset_bits = 0;
	for (unsigned depth = 0; derived_record_id != base_record_id && depth < 128; depth++) {
		const RecordSymbol& record = records.begin()[derived_record_id - 1];
		if (record.bases.Count() != 1) return Error("base conversion requires a single inheritance path",
			DiagnosticStage::Semantic);
		const RecordBase& base = record.bases.begin()[0];
		if (base.access != MemberAccess::Public && active_method_owner != derived_record_id &&
			!(base.access == MemberAccess::Protected &&
				IsDerivedFrom(active_method_owner, derived_record_id)))
			return Error("base conversion is inaccessible", DiagnosticStage::Semantic);
		if (offset_bits > stduint(-1) - base.offset_bits)
			return Error("base subobject offset is too large", DiagnosticStage::Lowering);
		offset_bits += base.offset_bits;
		derived_record_id = base.record_id;
	}
	if (derived_record_id != base_record_id || offset_bits % target.byte_bits)
		return Error("invalid base subobject layout", DiagnosticStage::Lowering);
	if (pointer && !ToRValue(object)) return false;
	if (offset_bits) {
		Type offset_type = Type::FromCArithmeticType(
			frontend_c_detail::PointerIntegerType(data_layout, true));
		Value offset;
		if (!EmitConstant((stdsint)(offset_bits / target.byte_bits), offset, offset_type)) return false;
		Type byte_type;
		byte_type.integer_rank = IntegerRank::Char;
		byte_type.is_unsigned = true;
		AnalyzedNode address;
		address.source_token = position;
		address.kind = SyntaxKind::PtrAdd;
		address.source_type = byte_type;
		address.has_object_type = true;
		address.type = clover::Type::I8;
		address.has_result = true;
		address.result = NewValue(clover::Type::Ptr);
		if (!address.operands.Append(object.value) || !address.operands.Append(offset.value) ||
			!CurrentBlock().nodes.Append(address))
			return Error("not enough memory while adjusting to base subobject", DiagnosticStage::Lowering);
		object.value = address.result;
	}
	Type base_type;
	base_type.kind = TypeKind::Record;
	base_type.record_id = base_record_id;
	if (derived_type.IsConst()) base_type.AddConst();
	if (derived_type.IsVolatile()) base_type.AddVolatile();
	if (pointer) {
		stduint pointee_alignment = TypeAlignmentBytes(base_type);
		if (!base_type.AddPointer()) return Error("not enough memory while forming base pointer", DiagnosticStage::Lowering);
		object.type = base_type;
		object.is_lvalue = false;
		object.alignment = 0;
		object.pointee_alignment = pointee_alignment;
	}
	else object.type = base_type;
	object.is_null_pointer_constant = false;
	return true;
}

bool Parser::LowerMember(Value base, const uni::String& name, Value& result, stduint member_index) {
	if (!base.valid || !base.is_lvalue || !base.type.IsRecord())
		return Error("member access requires a record object", DiagnosticStage::Semantic);
	if (!CheckObjectType(base.type)) return false;
	const RecordSymbol& record = records[base.type.record_id - 1];
	NameLookup found;
	if (member_index == stduint(-1)) {
		found = LookupRecordName(name.reference(), base.type.record_id);
		if (found.kind == NameKind::LookupFailure) return Error("not enough memory while resolving member path");
		if (found.inherited_base) {
			if (!record.bases.Count() || !AdjustToBase(base, record.bases.begin()[0].record_id)) return false;
			return LowerMember(base, name, result);
		}
		if (found.kind == NameKind::Member) {
			for (stduint step : found.member_path) {
				Value child;
				if (!LowerMember(base, name, child, step)) return false;
				base = child;
			}
			if (found.member_path.Count()) return LowerMember(base, name, result, found.index);
			member_index = found.index;
		}
	}
	const RecordMember* member = member_index < record.members.Count() ? &record.members.begin()[member_index] : nullptr;
	if (!member) {
		result = Value();
		for (stduint index = symbols.Count(); index; index--) {
			const FunctionSymbol& method = symbols.begin()[index - 1];
			if (method.function_kind != FunctionKind::Ordinary || method.owner_record_id != base.type.record_id ||
				StrCompare(method.source_name.reference(), name.reference())) continue;
			if (!result.function_candidates.Append(index - 1))
				return Error("not enough memory while collecting member overloads");
			result.type = method.type;
			result.valid = true;
			result.is_lvalue = true;
			result.direct_function = index;
		}
		if (result.function_candidates.Count()) {
			if (result.function_candidates.Count() == 1) {
				const FunctionSymbol& method = symbols[result.direct_function - 1];
				stduint caller = active_method_owner;
				stduint context = caller;
				while (context && context != method.owner_record_id) context = records[context - 1].owner_record_id;
				bool accessible = context || (method.access == MemberAccess::Protected &&
					IsDerivedFrom(caller, method.owner_record_id));
				if (method.access != MemberAccess::Public && !accessible)
					return Error(method.access == MemberAccess::Private ? "member function is private" :
						"member function is protected", DiagnosticStage::Semantic);
			}
			result.method_receiver = base.value;
			result.method_receiver_type = base.type;
			result.has_method_receiver = result.function_candidates.Count() > 1 ||
				!symbols[result.direct_function - 1].is_static_member;
			result.under_aligned = base.under_aligned;
			return true;
		}
		return Error("record has no such member", DiagnosticStage::Semantic);
	}
	stduint caller = active_method_owner;
	stduint context = caller;
	while (context && context != base.type.record_id) context = records[context - 1].owner_record_id;
	bool accessible = context || (member->access == MemberAccess::Protected &&
		IsDerivedFrom(caller, base.type.record_id));
	if (member->access != MemberAccess::Public && !accessible)
		return Error(member->access == MemberAccess::Private ?
			"data member is private" : "data member is protected", DiagnosticStage::Semantic);
	ExpressionReference address = base.value;
	stduint offset = member->offset_bits / target.byte_bits;
	{
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = SyntaxKind::MemberAddr;
		instruction.source_type = base.type;
		instruction.member_index = (stduint)(member - record.members.begin());
		instruction.type = clover::Type::I8;
		instruction.immediate = (stdsint)offset;
		instruction.has_result = true;
		instruction.result = NewValue(clover::Type::Ptr);
		if (!instruction.operands.Append(base.value) ||
			!CurrentBlock().nodes.Append(instruction))
			return Error("not enough memory while addressing member", DiagnosticStage::Lowering);
		address = instruction.result;
	}
	result = base;
	result.constant = ConstantValue();
	result.type = member->type;
	result.type.bit_field_width = member->is_bit_field ? (unsigned)minof(member->bit_width,
		frontend_c_detail::IntegerTypeBits(member->type.CArithmeticType(), data_layout)) : 0;
	result.bit_offset = member->is_bit_field ? (unsigned)(member->offset_bits % target.byte_bits) : 0;
	if (member->is_bit_field && target.byte_bits != 8)
		return Error("bit-field access requires 8-bit bytes", DiagnosticStage::Semantic);
	result.discarded_read = true;
	if (base.type.IsConst()) result.type.AddConst();
	if (base.type.IsVolatile()) result.type.AddVolatile();
	result.value = address;
	stduint effective_alignment = base.alignment;
	if (!base.under_aligned && effective_alignment < TypeAlignmentBytes(base.type)) effective_alignment = TypeAlignmentBytes(base.type);
	while (effective_alignment > 1 && offset % effective_alignment) effective_alignment >>= 1;
	result.under_aligned = effective_alignment < TypeAlignmentBytes(result.type);
	while (result.alignment > 1 && offset % result.alignment) result.alignment >>= 1;
	if (result.alignment > TypeAlignmentBytes(result.type)) result.alignment = TypeAlignmentBytes(result.type);
	return true;
}

bool Parser::LowerPointerMember(Value pointer, const uni::String& name, Value& result) {
	if (!pointer.type.IsPointer())
		return Error("operator '->' requires a pointer", DiagnosticStage::Semantic);
	Type record_type;
	if (!pointer.type.RemovePointer(record_type) || !record_type.IsRecord())
		return Error("operator '->' requires a pointer to a record", DiagnosticStage::Semantic);
	if (!ToRValue(pointer)) return false;
	Value object;
	object.type = record_type;
	object.value = pointer.value;
	object.valid = true;
	object.is_lvalue = true;
	object.alignment = pointer.pointee_under_aligned ?
		(pointer.pointee_alignment ? pointer.pointee_alignment : 1) :
		active_method_owner == record_type.record_id ?
		TypeAlignmentBytes(record_type) :
		pointer.pointee_alignment ? pointer.pointee_alignment : 1;
	object.under_aligned = pointer.pointee_under_aligned;
	return LowerMember(object, name, result);
}

bool Parser::ConvertToInt(Value& value) {
	if (!ToRValue(value)) return false;
	if (value.type.scoped_enum)
		return Error("scoped enum requires an explicit integer conversion", DiagnosticStage::Semantic);
	if (!value.type.IsInteger())
		return Error("integer conversion requires an integer operand",
			DiagnosticStage::Semantic);
	Type promoted = Type::FromCArithmeticType(frontend_c_detail::PromoteIntegerType(
		value.type.CArithmeticType(), data_layout));
	return ConvertInteger(value, promoted);
}

bool Parser::ConvertInteger(Value& value, const Type& destination) {
	if (!ToRValue(value)) return false;
	if (!value.type.IsInteger() || !destination.IsInteger())
		return Error("integer conversion requires integer types", DiagnosticStage::Semantic);
	if (destination.kind == TypeKind::Bool) {
		if (!ToCondition(value)) return false;
		value.type = destination;
		value.type.RemoveTopLevelCV();
		return true;
	}
	clover::Type result_type = ValueType(destination);
	if (value.value.type == result_type) {
		value.type = destination;
		value.type.RemoveTopLevelCV();
		return true;
	}
	unsigned source_bits = frontend_c_detail::IntegerTypeBits(value.type.CArithmeticType(), data_layout);
	unsigned destination_bits = frontend_c_detail::IntegerTypeBits(destination.CArithmeticType(), data_layout);
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = source_bits > destination_bits ? SyntaxKind::Trunc :
		(value.type.kind == TypeKind::Bool || value.type.is_unsigned) ?
		SyntaxKind::ZExt : SyntaxKind::SExt;
	instruction.source_type = destination;
	instruction.type = result_type;
	instruction.has_result = true;
	instruction.result = NewValue(result_type);
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while converting integer",
			DiagnosticStage::Lowering);
	value.type = destination;
	value.type.RemoveTopLevelCV();
	value.value = instruction.result;
	value.is_lvalue = false;
	value.alignment = 0;
	value.is_null_pointer_constant = false;
	return true;
}

bool Parser::ConvertIntegers(Value& left, Value& right) {
	if (!ConvertToInt(left) || !ConvertToInt(right)) return false;
	Type common = Type::FromCArithmeticType(frontend_c_detail::CommonIntegerType(
		left.type.CArithmeticType(), right.type.CArithmeticType(), data_layout));
	return ConvertInteger(left, common) && ConvertInteger(right, common);
}

bool Parser::ConvertArithmetic(Value& value, const Type& destination) {
	if (!ToRValue(value)) return false;
	if (!value.type.IsArithmetic() || !destination.IsArithmetic())
		return Error("arithmetic conversion requires arithmetic types", DiagnosticStage::Semantic);
	if (value.type.IsInteger() && destination.IsInteger()) return ConvertInteger(value, destination);
	if (destination.kind == TypeKind::Bool) return ToCondition(value);
	if (value.type.IsInteger() && !ConvertToInt(value)) return false;
	Type converted_type = destination.IsInteger() ? ABIType(destination) : destination;
	clover::Type result_type = ValueType(converted_type);
	if (result_type != value.value.type) {
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = value.type.IsInteger() ?
			(value.type.is_unsigned ? SyntaxKind::UIToFP : SyntaxKind::SIToFP) :
			destination.IsInteger() ?
			(destination.is_unsigned ? SyntaxKind::FPToUI : SyntaxKind::FPToSI) :
			(TypeSizeBits(value.type) < TypeSizeBits(destination) ?
				SyntaxKind::FPExt : SyntaxKind::FPTrunc);
		instruction.source_type = destination;
		instruction.type = result_type;
		instruction.has_result = true;
		instruction.result = NewValue(result_type);
		if (!instruction.operands.Append(value.value) || !CurrentBlock().nodes.Append(instruction))
			return Error("not enough memory while converting arithmetic value", DiagnosticStage::Lowering);
		value.value = instruction.result;
	}
	value.type = converted_type;
	value.type.RemoveTopLevelCV();
	value.is_lvalue = false;
	value.is_null_pointer_constant = false;
	return !destination.IsInteger() || ConvertInteger(value, destination);
}

bool Parser::ConvertArithmeticOperands(Value& left, Value& right) {
	if (left.type.IsInteger() && right.type.IsInteger()) return ConvertIntegers(left, right);
	if (!left.type.IsArithmetic() || !right.type.IsArithmetic())
		return Error("arithmetic operands required", DiagnosticStage::Semantic);
	Type common = Type::FromCArithmeticType(frontend_c_detail::CommonArithmeticType(
		left.type.CArithmeticType(), right.type.CArithmeticType(), data_layout));
	return ConvertArithmetic(left, common) && ConvertArithmetic(right, common);
}

bool Parser::ConvertExplicitCast(Value& value, const Type& destination) {
	if (destination.IsReference() || destination.IsArray() || destination.IsFunction() ||
		destination.IsRecord())
		return Error("unsupported C-style cast target", DiagnosticStage::Semantic);
	if (destination.IsVoid()) {
		if (!DiscardValue(value)) return false;
		value.type = destination;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = 0;
		return true;
	}
	if (destination.kind == TypeKind::Enum && !destination.layers.Count() &&
		(value.type.IsArithmetic() || value.type.IsInteger())) {
		Type underlying = destination;
		underlying.kind = TypeKind::Int;
		underlying.enum_id = 0;
		underlying.scoped_enum = false;
		if (value.type.kind == TypeKind::Enum) {
			if (!ToRValue(value)) return false;
			value.type.kind = TypeKind::Int;
			value.type.enum_id = 0;
			value.type.scoped_enum = false;
		}
		if (!ConvertArithmetic(value, underlying)) return false;
		value.type = destination;
		value.type.RemoveTopLevelCV();
		return true;
	}
	if (value.type.IsInteger() && value.type.scoped_enum && destination.IsArithmetic()) {
		if (!ToRValue(value)) return false;
		value.type.kind = TypeKind::Int;
		value.type.enum_id = 0;
		value.type.scoped_enum = false;
	}
	if (destination.IsArithmetic() && value.type.IsArithmetic())
		return ConvertArithmetic(value, destination);
	if (destination.kind == TypeKind::Bool && value.type.IsPointer())
		return ToCondition(value) && (value.type = destination, true);
	if (destination.IsPointer() && value.type.IsPointer()) {
		Type from, to;
		value.type.RemovePointer(from);
		destination.RemovePointer(to);
		from.is_const = to.is_const = from.is_volatile = to.is_volatile = false;
		for (TypeLayer& layer : from.layers) layer.is_const = layer.is_volatile = false;
		for (TypeLayer& layer : to.layers) layer.is_const = layer.is_volatile = false;
		if (!from.IsSame(to) && !to.IsVoid()) {
			AnalyzedBlock empty;
			stduint block = function.blocks.Count();
			if (!function.blocks.Append(empty)) return Error("not enough memory for cast check");
			AnalyzedNode check;
			check.kind = SyntaxKind::Block;
			check.source_token = position;
			check.then_block = block;
			check.forbidden_constant_cast = true;
			if (!CurrentBlock().nodes.Append(check)) return Error("not enough memory for cast check");
		}
		if (!ToRValue(value)) return false;
		value.type = destination;
		value.is_lvalue = false;
		value.pointee_alignment = 1;
		return true;
	}
	if (destination.IsPointer() && value.type.IsInteger()) {
		bool null_conversion = value.is_null_pointer_constant;
		if (!ToRValue(value)) return false;
		Type pointer_integer = Type::FromCArithmeticType(frontend_c_detail::PointerIntegerType(
			data_layout, !value.type.is_unsigned));
		if (!ConvertInteger(value, pointer_integer)) return false;
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = SyntaxKind::IntToPtr;
		instruction.forbidden_constant_cast = !null_conversion;
		instruction.source_type = destination;
		instruction.type = clover::Type::Ptr;
		instruction.has_result = true;
		instruction.result = NewValue(clover::Type::Ptr);
		if (!instruction.operands.Append(value.value) || !CurrentBlock().nodes.Append(instruction))
			return Error("not enough memory while converting integer to pointer",
				DiagnosticStage::Lowering);
		value.type = destination;
		value.value = instruction.result;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = 1;
		value.is_null_pointer_constant = false;
		return true;
	}
	if (destination.IsInteger() && value.type.IsPointer()) {
		if (!ToRValue(value)) return false;
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = SyntaxKind::PtrToInt;
		instruction.source_type = destination;
		instruction.type = ValueType(destination);
		instruction.has_result = true;
		instruction.result = NewValue(instruction.type);
		if (!instruction.operands.Append(value.value) || !CurrentBlock().nodes.Append(instruction))
			return Error("not enough memory while converting pointer to integer",
				DiagnosticStage::Lowering);
		value.type = destination;
		value.value = instruction.result;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = 0;
		value.is_null_pointer_constant = false;
		return true;
	}
	return Error("invalid C-style cast", DiagnosticStage::Semantic);
}

bool Parser::ConvertExplicitCast(Value& value, const Type& destination, CastKind kind) {
	if (destination.IsArray() || destination.IsFunction() || destination.IsRecord() ||
		destination.kind == TypeKind::AutoReturn || destination.kind == TypeKind::TemplateParameter)
		return Error("unsupported named cast target", DiagnosticStage::Semantic);
	if (kind == CastKind::Static && destination.IsVoid()) {
		if (value.has_method_receiver || value.function_candidates.Count() > 1 || value.template_candidates.Count())
			return Error("static_cast<void> requires a resolved expression", DiagnosticStage::Semantic);
		return ConvertExplicitCast(value, destination);
	}
	if (!value.valid || value.type.IsVoid() || value.has_method_receiver)
		return Error("named cast requires an object or function expression", DiagnosticStage::Semantic);

	// C++17 [expr.const.cast]: function signatures are not cv-qualification components.
	auto similar = [](Type from, Type to) {
		stduint from_function = 0, to_function = 0;
		for (stduint index = 0; index < from.layers.Count(); index++)
			if (from.layers[index].kind == TypeLayerKind::Function) from_function = index + 1;
		for (stduint index = 0; index < to.layers.Count(); index++)
			if (to.layers[index].kind == TypeLayerKind::Function) to_function = index + 1;
		if (!from_function) from.is_const = from.is_volatile = false;
		if (!to_function) to.is_const = to.is_volatile = false;
		for (stduint index = from_function; index < from.layers.Count(); index++)
			from.layers[index].is_const = from.layers[index].is_volatile = false;
		for (stduint index = to_function; index < to.layers.Count(); index++)
			to.layers[index].is_const = to.layers[index].is_volatile = false;
		return from.IsSame(to);
	};
	// C++17 [conv.qual]: check corresponding levels even when reinterpretation changes the base type.
	auto preserves_qualification = [](Type from, Type to) {
		bool intermediate_const = true;
		for (;;) {
			if ((from.IsConst() && !to.IsConst()) || (from.IsVolatile() && !to.IsVolatile())) return false;
			if (((!from.IsConst() && to.IsConst()) || (!from.IsVolatile() && to.IsVolatile())) &&
				!intermediate_const) return false;
			Type from_inner, to_inner;
			if (from.IsPointer() && to.IsPointer()) {
				intermediate_const = intermediate_const && to.IsConst();
				from.RemovePointer(from_inner);
				to.RemovePointer(to_inner);
			}
			else if (from.IsArray() && to.IsArray()) {
				from.RemoveArray(from_inner);
				to.RemoveArray(to_inner);
			}
			else return true;
			from = from_inner;
			to = to_inner;
		}
	};
	auto constant_check = [&]() {
		AnalyzedBlock empty;
		stduint block = function.blocks.Count();
		if (!function.blocks.Append(empty)) return Error("not enough memory for named cast check");
		AnalyzedNode check;
		check.kind = SyntaxKind::Block;
		check.source_token = position;
		check.then_block = block;
		check.forbidden_constant_cast = true;
		return CurrentBlock().nodes.Append(check) || Error("not enough memory for named cast check");
	};
	if (destination.IsReference()) {
		Type referred;
		if (!destination.RemoveReference(referred) || !value.is_lvalue || value.is_temporary || value.type.bit_field_width ||
			value.type.IsFunction() || referred.IsFunction())
			return Error("named reference cast requires a non-bit-field object lvalue", DiagnosticStage::Semantic);
		if (kind == CastKind::Const) {
			if (!similar(value.type, referred))
				return Error("const_cast requires similar object types", DiagnosticStage::Semantic);
		}
		else {
			if (!preserves_qualification(value.type, referred))
				return Error("named cast cannot discard cv-qualification", DiagnosticStage::Semantic);
			if (kind == CastKind::Dynamic) {
				if (!value.type.IsRecord() || !referred.IsRecord() ||
					!CheckObjectType(value.type) || !CheckObjectType(referred))
					return Error("dynamic_cast requires complete record types", DiagnosticStage::Semantic);
				if (!similar(value.type, referred))
					return Error("this dynamic_cast requires inheritance and runtime type information", DiagnosticStage::Semantic);
			}
			else if (kind == CastKind::Static && !similar(value.type, referred) &&
				!(value.type.IsRecord() && referred.IsRecord() &&
					IsDerivedFrom(value.type.record_id, referred.record_id)))
				return Error("invalid static_cast reference conversion", DiagnosticStage::Semantic);
		}
		if (kind == CastKind::Reinterpret && !constant_check()) return false;
		if (kind != CastKind::Reinterpret && value.under_aligned)
			return Error("reference cannot bind to an under-aligned object", DiagnosticStage::Semantic);
		if (kind == CastKind::Static && value.type.IsRecord() && referred.IsRecord() &&
			value.type.record_id != referred.record_id &&
			!AdjustToBase(value, referred.record_id)) return false;
		value.type = referred;
		value.is_null_pointer_constant = false;
		value.discarded_read = true;
		value.under_aligned = value.under_aligned || (value.alignment &&
			value.alignment < TypeAlignmentBytes(referred));
		return true;
	}
	Type target_type = destination;
	target_type.RemoveTopLevelCV();
	if (kind == CastKind::Static && value.function_candidates.Count() > 1 && target_type.IsPointer()) {
		Type signature;
		target_type.RemovePointer(signature);
		stduint selected = stduint(-1);
		for (stduint candidate : value.function_candidates)
			if (symbols[candidate].type.IsSame(signature)) {
				if (selected != stduint(-1))
					return Error("ambiguous function address in static_cast", DiagnosticStage::Semantic);
				selected = candidate;
			}
		if (selected == stduint(-1))
			return Error("no matching function address in static_cast", DiagnosticStage::Semantic);
		value.function_candidates.Clear();
		if (!value.function_candidates.Append(selected)) return Error("not enough memory for cast function address");
	}
	if (!ToRValue(value)) return false;
	if (kind == CastKind::Static) {
		if ((target_type.IsInteger() || target_type.IsFloating()) && value.type.IsInteger())
			return ConvertExplicitCast(value, target_type);
		if (target_type.IsArithmetic() && value.type.IsArithmetic())
			return ConvertExplicitCast(value, target_type);
		if (target_type.kind == TypeKind::Enum && !target_type.layers.Count() && value.type.IsArithmetic())
			return ConvertExplicitCast(value, target_type);
		if (target_type.kind == TypeKind::Bool && !target_type.layers.Count() && value.type.IsPointer())
			return ToCondition(value);
		if (target_type.IsPointer()) {
			if ((value.type.IsInteger() && value.is_null_pointer_constant) ||
				value.type.CanConvertPointerTo(target_type) ||
				CanConvertDerivedPointerTo(value.type, target_type))
				return ConvertForAssignment(value, target_type);
			Type from, to;
			if (value.type.RemovePointer(from) && target_type.RemovePointer(to) && from.IsVoid() &&
				!to.IsFunction() && preserves_qualification(from, to)) {
				if (!constant_check()) return false;
				value.type = target_type;
				value.pointee_alignment = 1;
				return true;
			}
		}
		return Error("invalid static_cast conversion", DiagnosticStage::Semantic);
	}
	if (kind == CastKind::Reinterpret &&
		((target_type.IsPointer() && value.type.IsInteger()) ||
		(target_type.kind == TypeKind::Int && !target_type.layers.Count() && value.type.IsPointer()))) {
		if (!target_type.IsPointer() && TypeSizeBits(target_type) < target.pointer_bits)
			return Error("reinterpret_cast integer type cannot represent the target pointer", DiagnosticStage::Semantic);
		if (!ConvertExplicitCast(value, target_type)) return false;
		// Even a zero integer reinterpreted as a pointer is not a core constant expression.
		CurrentBlock().nodes[CurrentBlock().nodes.Count() - 1].forbidden_constant_cast = true;
		return true;
	}
	if (kind == CastKind::Reinterpret && value.type.IsInteger() && target_type.IsInteger() &&
		value.type.IsSame(target_type)) {
		value.is_null_pointer_constant = false;
		return constant_check();
	}
	Type from, to;
	if (!value.type.RemovePointer(from) || !target_type.RemovePointer(to))
		return Error("named cast requires compatible pointer or reference types", DiagnosticStage::Semantic);
	if (kind == CastKind::Const) {
		if (from.IsFunction() || to.IsFunction() || !similar(value.type, target_type))
			return Error("const_cast requires similar object pointer types", DiagnosticStage::Semantic);
	}
	else {
		if (!preserves_qualification(from, to))
			return Error("named cast cannot discard cv-qualification", DiagnosticStage::Semantic);
		if (kind == CastKind::Dynamic) {
			if (!from.IsRecord() || !to.IsRecord() || !CheckObjectType(from) || !CheckObjectType(to))
				return Error("dynamic_cast requires pointers to complete record types", DiagnosticStage::Semantic);
			if (!similar(from, to))
				return Error("this dynamic_cast requires inheritance and runtime type information", DiagnosticStage::Semantic);
		}
		else {
			if (from.IsFunction() != to.IsFunction())
				return Error("reinterpret_cast between object and function pointers is not supported", DiagnosticStage::Semantic);
			if (!constant_check()) return false;
			value.pointee_alignment = 1;
		}
	}
	value.type = target_type;
	value.is_null_pointer_constant = false;
	return true;
}

bool Parser::ToCondition(Value& value) {
	if (!ToRValue(value)) return false;
	if (value.type.IsInteger() && value.type.kind == TypeKind::Bool) return true;
	if (value.type.IsPointer()) {
		Value zero, result;
		if (!EmitConstant(0, zero)) return false;
		zero.is_null_pointer_constant = true;
		if (!ConvertForAssignment(zero, value.type) ||
			!EmitComparison(clover::ICmpPredicate::NE, value, zero, result)) return false;
		value = result;
		return true;
	}
	if (!value.type.IsArithmetic())
		return Error("condition requires a scalar expression",
			DiagnosticStage::Semantic);
	Value zero, result;
	if (!EmitConstant(0, zero, value.type) ||
		!EmitComparison(clover::ICmpPredicate::NE, value, zero, result))
		return false;
	value = result;
	return true;
}

bool Parser::EmitUnary(char operation, Value operand, Value& result) {
	if (operand.type.IsRecord()) {
		char spelling[2] = { operation, 0 };
		return EmitCall(spelling, operand, nullptr, result);
	}
	if (operation == '!') {
		Value zero;
		return ToCondition(operand) && EmitConstant(0, zero, operand.type) &&
			EmitComparison(clover::ICmpPredicate::EQ, operand, zero, result);
	}
	if (operation == '~') {
		Value mask;
		return ConvertToInt(operand) && EmitConstant(-1, mask, operand.type) &&
			EmitBinary("^", operand, mask, result);
	}
	if (operand.type.IsFloating()) {
		if (!ToRValue(operand)) return false;
		result = operand;
		if (operation == '+') return true;
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = SyntaxKind::FNeg;
		instruction.source_type = operand.type;
		instruction.type = operand.value.type;
		instruction.has_result = true;
		instruction.result = NewValue(instruction.type);
		if (!instruction.operands.Append(operand.value) || !CurrentBlock().nodes.Append(instruction))
			return Error("not enough memory while negating floating value", DiagnosticStage::Lowering);
		result.value = instruction.result;
		return true;
	}
	if (!ConvertToInt(operand)) return false;
	if (operation == '+') {
		result = operand;
		return true;
	}
	Value zero;
	if (!EmitConstant(0, zero, operand.type)) return false;
	return EmitBinary("-", zero, operand, result);
}

bool Parser::EmitBinary(const char* operation, Value left, Value right, Value& result) {
	if (left.type.IsRecord()) return EmitCall(operation, left, &right, result);
	bool shift_left = !StrCompare(operation, "<<");
	bool shift_right = !StrCompare(operation, ">>");
	bool remainder = !StrCompare(operation, "%");
	bool bit_and = !StrCompare(operation, "&");
	bool bit_xor = !StrCompare(operation, "^");
	bool bit_or = !StrCompare(operation, "|");
	bool add = !StrCompare(operation, "+");
	bool subtract = !StrCompare(operation, "-");
	bool multiply = !StrCompare(operation, "*");
	bool divide = !StrCompare(operation, "/");
	if ((add || subtract) && (left.type.IsPointer() || left.type.IsArray() ||
		right.type.IsPointer() || right.type.IsArray())) {
		if (!ToRValue(left) || !ToRValue(right)) return false;
		if (left.type.IsPointer() && right.type.IsInteger())
			return EmitPointerOffset(left, right, subtract, result);
		if (add && right.type.IsPointer() && left.type.IsInteger())
			return EmitPointerOffset(right, left, false, result);
		Type element, other;
		if (!subtract || !left.type.RemovePointer(element) || !right.type.RemovePointer(other))
			return Error("invalid operands to pointer arithmetic", DiagnosticStage::Semantic);
		element.RemoveTopLevelCV();
		other.RemoveTopLevelCV();
		if (!element.IsSame(other) || !CheckObjectType(element))
			return Error("pointer subtraction requires compatible complete object types", DiagnosticStage::Semantic);
		AnalyzedNode difference;
		difference.kind = SyntaxKind::PtrDiff;
		difference.source_token = position;
		difference.source_type = element;
		difference.type = ValueType(Type::FromCArithmeticType(frontend_c_detail::PointerIntegerType(data_layout, true)));
		difference.has_result = true;
		difference.result = NewValue(difference.type);
		if (!difference.operands.Append(left.value) || !difference.operands.Append(right.value) ||
			!CurrentBlock().nodes.Append(difference)) return Error("not enough memory while subtracting pointers");
		result = Value();
		result.type = Type::FromCArithmeticType(frontend_c_detail::PointerIntegerType(data_layout, true));
		result.value = difference.result;
		result.valid = true;
		return true;
	}
	if (!shift_left && !shift_right && !remainder && !bit_and && !bit_xor &&
		!bit_or && !add && !subtract && !multiply && !divide)
		return Error("unsupported binary operator", DiagnosticStage::Semantic);
	if (shift_left || shift_right || remainder || bit_and || bit_xor || bit_or) {
		if (!left.type.IsInteger() || !right.type.IsInteger())
			return Error("operator requires integer operands", DiagnosticStage::Semantic);
		// C++17 [expr.shift]: each operand is promoted independently; the left determines the result.
		if (shift_left || shift_right) {
			if (!ConvertToInt(left) || !ConvertToInt(right)) return false;
		}
		else if (!ConvertIntegers(left, right)) return false;
	}
	else if (!ConvertArithmeticOperands(left, right)) return false;
	AnalyzedNode instruction;
	instruction.source_token = position;
	if (shift_left) instruction.kind = SyntaxKind::Shl;
	else if (shift_right) instruction.kind = left.type.is_unsigned ? SyntaxKind::LShr : SyntaxKind::AShr;
	else if (remainder) instruction.kind = left.type.is_unsigned ? SyntaxKind::URem : SyntaxKind::SRem;
	else if (bit_and) instruction.kind = SyntaxKind::And;
	else if (bit_xor) instruction.kind = SyntaxKind::Xor;
	else if (bit_or) instruction.kind = SyntaxKind::Or;
	else if (left.type.IsFloating()) instruction.kind = add ? SyntaxKind::FAdd :
		subtract ? SyntaxKind::FSub : multiply ? SyntaxKind::FMul : SyntaxKind::FDiv;
	else instruction.kind = add ? SyntaxKind::Add : subtract ? SyntaxKind::Sub :
		multiply ? SyntaxKind::Mul : left.type.is_unsigned ? SyntaxKind::UDiv : SyntaxKind::SDiv;
	instruction.source_type = left.type;
	instruction.type = left.value.type;
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	if (!instruction.operands.Append(left.value) ||
		!instruction.operands.Append(right.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building arithmetic expression",
			DiagnosticStage::Lowering);
	result = Value();
	result.type = left.type;
	result.value = instruction.result;
	result.valid = true;
	result.is_lvalue = false;
	result.alignment = 0;
	return true;
}

bool Parser::EmitPointerOffset(Value pointer, Value index, bool subtract, Value& result) {
	Type element_type;
	if (!pointer.type.RemovePointer(element_type) ||
		element_type.IsVoid() || element_type.IsFunction())
		return Error("pointer arithmetic requires a pointer to a complete object type",
			DiagnosticStage::Semantic);
	if (!CheckObjectType(element_type) || !ToRValue(pointer) || !ConvertToInt(index))
		return false;
	Type offset_type = Type::FromCArithmeticType(frontend_c_detail::PointerIntegerType(data_layout, true));
	if (!ConvertInteger(index, offset_type)) return false;
	if (subtract) {
		// Negate at pointer width so unsigned narrow indices do not wrap before addressing.
		Value zero, negative;
		if (!EmitConstant(0, zero, offset_type) ||
			!EmitBinary("-", zero, index, negative)) return false;
		index = negative;
	}
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::PtrAdd;
	instruction.source_type = element_type;
	instruction.has_object_type = true;
	instruction.type = element_type.IsArray() || element_type.IsRecord() ?
		clover::Type::I8 : ValueType(element_type);
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	if (!instruction.operands.Append(pointer.value) || !instruction.operands.Append(index.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building pointer offset", DiagnosticStage::Lowering);
	result = pointer;
	result.value = instruction.result;
	stduint stride = TypeSizeBits(element_type) / target.byte_bits;
	while (result.pointee_alignment > 1 && stride % result.pointee_alignment)
		result.pointee_alignment >>= 1;
	result.is_null_pointer_constant = false;
	return true;
}

bool Parser::EmitIncrement(Value operand, bool increment, bool return_updated, Value& result) {
	if (!operand.valid || !operand.is_lvalue || operand.type.IsConst() ||
		(!operand.type.IsArithmetic() && !operand.type.IsPointer()))
		return Error("increment or decrement requires a modifiable arithmetic or pointer lvalue",
			DiagnosticStage::Semantic);
	if (operand.type.IsInteger() && operand.type.kind == TypeKind::Bool)
		return Error("increment or decrement of bool is not allowed in C++17",
			DiagnosticStage::Semantic);
	Value previous = operand, one, updated;
	if (!ToRValue(previous)) return false;
	if (operand.type.IsFloating()) {
		stdsint bits = 0, high_bits = 0;
		FrontendCType literal_type;
		if (operand.type.kind == TypeKind::LongDouble) {
			if (!frontend_c_detail::ParseLongDoubleLiteral("1.0L", bits, high_bits))
				return Error("cannot create floating increment constant", DiagnosticStage::Lowering);
			literal_type.scalar_kind = FrontendCScalarKind::LongDouble;
		}
		else if (!frontend_c_detail::ParseFloatingLiteral(operand.type.kind == TypeKind::Float ?
			"1.0f" : "1.0", bits, literal_type))
			return Error("cannot create floating increment constant", DiagnosticStage::Lowering);
		if (!EmitConstant(bits, one, Type::FromCArithmeticType(literal_type), high_bits)) return false;
	}
	else if (!EmitConstant(1, one)) return false;
	if (operand.type.IsPointer()) {
		if (!EmitPointerOffset(previous, one, !increment, updated)) return false;
	}
	else if (!EmitBinary(increment ? "+" : "-", previous, one, updated)) return false;
	if (!EmitStore(updated, operand)) return false;
	// C++17 [expr.pre.incr], [expr.post.incr]: prefix yields the object; postfix yields its old value.
	result = return_updated ? operand : previous;
	if (!return_updated) {
		result.type.bit_field_width = 0;
		result.bit_offset = 0;
	}
	result.discarded_read = false;
	return true;
}

bool Parser::EmitComparison(clover::ICmpPredicate predicate,
	Value left, Value right, Value& result) {
	if (left.type.IsRecord()) {
		const char* operation;
		switch (predicate) {
		case clover::ICmpPredicate::EQ: operation = "=="; break;
		case clover::ICmpPredicate::NE: operation = "!="; break;
		case clover::ICmpPredicate::SLT: operation = "<"; break;
		case clover::ICmpPredicate::SLE: operation = "<="; break;
		case clover::ICmpPredicate::SGT: operation = ">"; break;
		case clover::ICmpPredicate::SGE: operation = ">="; break;
		default: return Error("invalid overloaded comparison", DiagnosticStage::Semantic);
		}
		return EmitCall(operation, left, &right, result);
	}
	if (!ToRValue(left) || !ToRValue(right)) return false;
	if ((left.type.IsInteger() && left.type.scoped_enum) || (right.type.IsInteger() && right.type.scoped_enum)) {
		if (!left.type.IsInteger() || !right.type.IsInteger() ||
			left.type.kind != TypeKind::Enum || right.type.kind != TypeKind::Enum ||
			left.type.enum_id != right.type.enum_id)
			return Error("scoped enum comparison requires the same enum type", DiagnosticStage::Semantic);
		left.type.kind = right.type.kind = TypeKind::Int;
		left.type.enum_id = right.type.enum_id = 0;
		left.type.scoped_enum = right.type.scoped_enum = false;
	}
	if (left.type.IsPointer() || right.type.IsPointer()) {
		bool relational = predicate != clover::ICmpPredicate::EQ && predicate != clover::ICmpPredicate::NE;
		if (relational) {
			Type left_object, right_object;
			if (!left.type.RemovePointer(left_object) || !right.type.RemovePointer(right_object) ||
				left_object.IsFunction() || right_object.IsFunction())
				return Error("relational comparison requires compatible object pointers", DiagnosticStage::Semantic);
		}
		if (left.type.IsPointer() && right.type.IsInteger()) {
			if (!ConvertForAssignment(right, left.type)) return false;
		}
		else if (right.type.IsPointer() && left.type.IsInteger()) {
			if (!ConvertForAssignment(left, right.type)) return false;
		}
		else if (right.type.CanConvertPointerTo(left.type) ||
			CanConvertDerivedPointerTo(right.type, left.type)) {
			if (!ConvertForAssignment(right, left.type)) return false;
		}
		else if (left.type.CanConvertPointerTo(right.type) ||
			CanConvertDerivedPointerTo(left.type, right.type)) {
			if (!ConvertForAssignment(left, right.type)) return false;
		}
		else return Error("incompatible pointer comparison", DiagnosticStage::Semantic);
		if (relational) switch (predicate) {
		case clover::ICmpPredicate::SLT: predicate = clover::ICmpPredicate::ULT; break;
		case clover::ICmpPredicate::SLE: predicate = clover::ICmpPredicate::ULE; break;
		case clover::ICmpPredicate::SGT: predicate = clover::ICmpPredicate::UGT; break;
		case clover::ICmpPredicate::SGE: predicate = clover::ICmpPredicate::UGE; break;
		default: break;
		}
	}
	else {
		if (!ConvertArithmeticOperands(left, right)) return false;
		if (left.type.IsInteger() && left.type.is_unsigned) switch (predicate) {
		case clover::ICmpPredicate::SLT: predicate = clover::ICmpPredicate::ULT; break;
		case clover::ICmpPredicate::SLE: predicate = clover::ICmpPredicate::ULE; break;
		case clover::ICmpPredicate::SGT: predicate = clover::ICmpPredicate::UGT; break;
		case clover::ICmpPredicate::SGE: predicate = clover::ICmpPredicate::UGE; break;
		default: break;
		}
	}
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::ICmp;
	instruction.source_type = left.type;
	instruction.type = left.value.type;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I1);
	instruction.predicate = predicate;
	if (left.type.IsFloating()) {
		instruction.kind = SyntaxKind::FCmp;
		switch (predicate) {
		case clover::ICmpPredicate::EQ: instruction.float_predicate = clover::FCmpPredicate::EQ; break;
		case clover::ICmpPredicate::NE: instruction.float_predicate = clover::FCmpPredicate::NE; break;
		case clover::ICmpPredicate::SLT: instruction.float_predicate = clover::FCmpPredicate::LT; break;
		case clover::ICmpPredicate::SLE: instruction.float_predicate = clover::FCmpPredicate::LE; break;
		case clover::ICmpPredicate::SGT: instruction.float_predicate = clover::FCmpPredicate::GT; break;
		case clover::ICmpPredicate::SGE: instruction.float_predicate = clover::FCmpPredicate::GE; break;
		default: return Error("invalid floating comparison", DiagnosticStage::Semantic);
		}
	}
	if (!instruction.operands.Append(left.value) ||
		!instruction.operands.Append(right.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building comparison",
			DiagnosticStage::Lowering);
	result = Value();
	result.type.kind = TypeKind::Bool;
	result.type.is_unsigned = true;
	result.value = instruction.result;
	result.valid = true;
	result.is_lvalue = false;
	result.alignment = 0;
	return true;
}

bool Parser::AnalyzeDefaultArgument(stduint argument_id) {
	if (!argument_id || argument_id > default_arguments.Count())
		return Error("invalid default argument", DiagnosticStage::Semantic);
	if (default_arguments[argument_id - 1].analyzed) return true;
	if (default_arguments[argument_id - 1].analyzing)
		return Error("recursive default argument analysis", DiagnosticStage::Semantic);
	DefaultArgument argument = default_arguments[argument_id - 1];
	default_arguments[argument_id - 1].analyzing = true;
	AnalyzedFunction saved_function = function;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	uni::Vector<stduint> saved_namespaces = namespace_stack;
	stduint saved_position = position, saved_block = current_block;
	stduint saved_owner = current_method_owner, saved_active = active_method_owner;
	unsigned saved_next = next_value;
	bool saved_static = active_method_is_static, saved_default = analyzing_default_argument;
	bool saved_unevaluated = unevaluated_operand;
	function = AnalyzedFunction();
	AnalyzedBlock root;
	bool parsed = function.blocks.Append(root);
	if (!parsed) Error("not enough memory while analyzing default argument", DiagnosticStage::Semantic);
	current_block = 0;
	next_value = 0;
	position = argument.begin;
	locals = argument.declaration_locals;
	scope_begins = argument.declaration_scopes;
	namespace_stack = argument.declaration_namespaces;
	current_method_owner = active_method_owner = argument.owner_record_id;
	active_method_is_static = false;
	analyzing_default_argument = true;
	unevaluated_operand = false;
	if (parsed) parsed = ParseAssignment(argument.result);
	if (parsed && position != argument.end) parsed = Error("unexpected token in default argument");
	if (parsed) parsed = ConvertForAssignment(argument.result, argument.parameter_type);
	function.value_count = next_value;
	if (parsed) {
		argument.expression = function;
		argument.analyzed = true;
		argument.analyzing = false;
		argument.declaration_locals.Clear();
		argument.declaration_scopes.Clear();
		argument.declaration_namespaces.Clear();
		default_arguments[argument_id - 1] = argument;
	}
	function = saved_function;
	locals = saved_locals;
	scope_begins = saved_scopes;
	namespace_stack = saved_namespaces;
	position = saved_position;
	current_block = saved_block;
	next_value = saved_next;
	current_method_owner = saved_owner;
	active_method_owner = saved_active;
	active_method_is_static = saved_static;
	analyzing_default_argument = saved_default;
	unevaluated_operand = saved_unevaluated;
	return parsed;
}

bool Parser::EmitDefaultArguments(stduint symbol_index, uni::Vector<Value>& arguments, bool namespace_only) {
	FunctionType signature = *FunctionSignature(symbols[symbol_index].type);
	if (arguments.Count() >= signature.parameter_types.Count()) return true;
	if (!HasDefaultArguments(symbol_index, arguments.Count(), namespace_only))
		return Error("function argument count mismatch", DiagnosticStage::Semantic);
	uni::Vector<stduint> defaults = default_bindings[FindDefaultBinding(symbol_index, namespace_only) - 1].arguments;
	while (arguments.Count() < signature.parameter_types.Count()) {
		stduint argument_id = defaults[arguments.Count()];
		if (!AnalyzeDefaultArgument(argument_id)) return false;
		DefaultArgument argument = default_arguments[argument_id - 1];
		stduint first_block = function.blocks.Count();
		unsigned first_value = next_value;
		if (argument.expression.value_count > unsigned(-1) - next_value)
			return Error("too many values while expanding default argument", DiagnosticStage::Lowering);
		next_value += argument.expression.value_count;
		// Clone the bound expression graph; caller names never participate in lookup again.
		for (AnalyzedBlock block : argument.expression.blocks) {
			for (AnalyzedNode& node : block.nodes) {
				if (node.has_result) node.result.id += first_value;
				for (ExpressionReference& operand : node.operands) operand.id += first_value;
				for (AnalyzedCallArgument& passed : node.call_arguments) passed.value.id += first_value;
				if (node.has_callee_value) node.callee_value.id += first_value;
				if (node.kind == SyntaxKind::Block || node.kind == SyntaxKind::If) node.then_block += first_block;
				if (node.kind == SyntaxKind::If) node.else_block += first_block;
				if (node.init_block != stduint(-1)) node.init_block += first_block;
				if (node.condition_block != stduint(-1)) node.condition_block += first_block;
				if (node.body_block != stduint(-1)) node.body_block += first_block;
				if (node.step_block != stduint(-1)) node.step_block += first_block;
			}
			if (!function.blocks.Append(block)) return Error("not enough memory while expanding default argument");
		}
		AnalyzedNode evaluation;
		evaluation.kind = SyntaxKind::Block;
		evaluation.source_token = argument.begin;
		evaluation.then_block = first_block;
		if (!CurrentBlock().nodes.Append(evaluation)) return Error("not enough memory for default argument evaluation");
		Value result = argument.result;
		result.value.id += first_value;
		if (result.has_method_receiver) result.method_receiver.id += first_value;
		if (result.initializer_block != stduint(-1)) result.initializer_block += first_block;
		if (argument.parameter_type.IsReference()) {
			argument.parameter_type.RemoveReference(result.type);
			result.is_lvalue = true;
			result.alignment = TypeAlignmentBytes(result.type);
		}
		if (!arguments.Append(result)) return Error("not enough memory for default call arguments");
	}
	return true;
}

bool Parser::EmitCall(const char* operation, Value receiver, const Value* argument, Value& result) {
	uni::String name = "operator";
	name += operation;
	Value callee;
	if (!LowerMember(receiver, name, callee)) return false;
	uni::Vector<Value> arguments;
	if (argument && !arguments.Append(*argument))
		return Error("not enough memory for operator argument", DiagnosticStage::Semantic);
	return EmitCall(callee, arguments, result);
}

bool Parser::EmitDelete(Value operand, bool array, Value& result) {
	if (!ToRValue(operand)) return false;
	Type element;
	if (!operand.type.RemovePointer(element) || element.IsFunction())
		return Error("delete requires a pointer to an object", DiagnosticStage::Semantic);
	if (element.IsRecord())
		return Error("delete of a record pointer is not supported yet", DiagnosticStage::Semantic);
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Call;
	instruction.source_type.kind = TypeKind::Void;
	instruction.type = clover::Type::Void;
	instruction.callee = array ? "_ZdaPv" : "_ZdlPv";
	AnalyzedCallArgument argument;
	argument.value = operand.value;
	if (!instruction.operands.Append(operand.value) ||
		!instruction.call_arguments.Append(argument) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while lowering delete expression", DiagnosticStage::Lowering);
	result = Value();
	result.type.kind = TypeKind::Void;
	result.valid = true;
	return true;
}

bool Parser::EmitCall(Value callee, Value& result) {
	// C++17 [expr.call]: evaluate an indirect callee before its arguments.
	if (!callee.has_method_receiver && !callee.template_candidates.Count() &&
		callee.function_candidates.Count() <= 1 && !callee.type.IsFunction() && !ToRValue(callee)) return false;
	if (!Require("(", "expected '(' before call arguments")) return false;
	bool saved_template_argument = parsing_template_argument;
	parsing_template_argument = false;
	uni::Vector<Value> arguments;
	bool parsed = [&]() {
		if (!Is(")")) {
			for (;;) {
				Value argument;
				if (!ParseAssignment(argument)) return false;
				if (!arguments.Append(argument)) return Error("not enough memory while parsing arguments");
				if (!Match(",")) break;
			}
		}
		return Require(")", "expected ')' after function arguments");
	}();
	parsing_template_argument = saved_template_argument;
	return parsed && EmitCall(callee, arguments, result);
}

bool Parser::EmitCall(Value callee, uni::Vector<Value>& arguments, Value& result) {
	if (callee.has_method_receiver && !callee.direct_function)
		return Error("invalid member function call", DiagnosticStage::Semantic);
	bool overloaded = callee.function_candidates.Count() > 1 || callee.has_method_receiver ||
		callee.template_candidates.Count() != 0;
	Type function_type = callee.type;
	FunctionType signature;
	if (!overloaded) {
		if (!function_type.IsFunction()) {
			if (!ToRValue(callee) || !callee.type.RemovePointer(function_type) || !function_type.IsFunction())
				return Error("called expression is not a function or function pointer", DiagnosticStage::Semantic);
		}
		const FunctionType* found = FunctionSignature(function_type);
		if (!found) return Error("invalid function signature", DiagnosticStage::Semantic);
		signature = *found;
	}
	for (stduint index = 0; index < callee.template_candidates.Count(); index++) {
		stduint specialization;
		bool viable;
		if (!TryTemplateInstance(callee.template_candidates.begin()[index],
			arguments, callee.explicit_template_arguments, specialization, viable)) return false;
		if (viable && !callee.function_candidates.Append(specialization))
			return Error("not enough memory while collecting instantiated overloads",
				DiagnosticStage::Semantic);
	}
	if (overloaded) {
		stduint selected;
		if (!SelectFunctionOverload(callee.function_candidates, arguments, selected, callee.namespace_defaults,
			callee.has_method_receiver ? &callee.method_receiver_type : nullptr)) return false;
		callee.direct_function = selected + 1;
		callee.type = symbols[selected].type;
		if (symbols[selected].is_template_instance &&
			!AnalyzeTemplateInstance(selected)) return false;
		callee.type = symbols[selected].type;
		function_type = callee.type;
		const FunctionType* found = FunctionSignature(function_type);
		if (!found) return Error("invalid selected function signature", DiagnosticStage::Semantic);
		signature = *found;
	}
	if (callee.direct_function) {
		const FunctionSymbol& method = symbols[callee.direct_function - 1];
		if (method.owner_record_id) {
			stduint caller = active_method_owner;
			stduint context = caller;
			while (context && context != method.owner_record_id) context = records[context - 1].owner_record_id;
			bool accessible = context || (method.access == MemberAccess::Protected &&
				IsDerivedFrom(caller, method.owner_record_id));
			if (method.access != MemberAccess::Public && !accessible)
				return Error(method.access == MemberAccess::Private ? "member function is private" :
					"member function is protected", DiagnosticStage::Semantic);
			if (method.is_static_member) callee.has_method_receiver = false;
			else if (!callee.has_method_receiver)
				return Error("non-static member function requires an object", DiagnosticStage::Semantic);
			else if (callee.under_aligned)
				return Error("member function receiver is under-aligned", DiagnosticStage::Semantic);
			if (callee.has_method_receiver && callee.method_receiver_type.IsRecord() &&
				callee.method_receiver_type.record_id != method.owner_record_id) {
				Value receiver;
				receiver.type = callee.method_receiver_type;
				receiver.value = callee.method_receiver;
				receiver.valid = receiver.is_lvalue = true;
				receiver.alignment = TypeAlignmentBytes(receiver.type);
				receiver.under_aligned = callee.under_aligned;
				if (!AdjustToBase(receiver, method.owner_record_id)) return false;
				callee.method_receiver = receiver.value;
				callee.method_receiver_type = receiver.type;
				callee.under_aligned = receiver.under_aligned;
			}
		}
	}
	bool virtual_call = false;
	ExpressionReference virtual_target;
	if (callee.direct_function && callee.has_method_receiver &&
		symbols[callee.direct_function - 1].is_virtual) {
		if (!EmitVirtualCallTarget(callee.method_receiver, callee.method_receiver_type,
			callee.direct_function, virtual_target)) return false;
		virtual_call = true;
	}
	if (callee.direct_function && symbols[callee.direct_function - 1].is_deleted)
		return Error("use of deleted function", DiagnosticStage::Semantic);
	if (callee.direct_function && !EmitDefaultArguments(callee.direct_function - 1, arguments, callee.namespace_defaults)) return false;
	Type return_type;
	if (!function_type.RemoveFunction(return_type))
		return Error("invalid called function type", DiagnosticStage::Semantic);
	if (return_type.kind == TypeKind::AutoReturn)
		return Error("function with undeduced auto return type cannot be called yet", DiagnosticStage::Semantic);
	if (return_type.IsRecord() && !CheckTrivialRecordCopy(return_type)) return false;
	for (const Type& parameter : signature.parameter_types)
		if (parameter.IsRecord() && !parameter.IsReference()) return Error("record parameters are not supported", DiagnosticStage::Semantic);
	if (arguments.Count() < signature.parameter_types.Count())
		return Error("function argument count mismatch", DiagnosticStage::Semantic);
	for (stduint index = 0; index < arguments.Count(); index++) {
		Value& argument = arguments[index];
		if (index < signature.parameter_types.Count()) {
			const Type& parameter = signature.parameter_types[index];
			if (!ConvertForAssignment(argument, parameter)) return false;
			if (!parameter.IsReference() && argument.type.IsInteger() &&
				!ConvertInteger(argument, ABIType(parameter))) return false;
		}
		else {
			if (!signature.is_variadic)
				return Error("function argument count mismatch", DiagnosticStage::Semantic);
			if (!ToRValue(argument)) return false;
			// C++17 [expr.call]: default promotions apply only after the fixed parameters.
			if (argument.type.IsInteger()) {
				if (argument.type.scoped_enum) {
					if (!ConvertInteger(argument, ABIType(argument.type))) return false;
				}
				else if (!ConvertToInt(argument)) return false;
			}
			else if (argument.type.IsFloating() && argument.type.kind == TypeKind::Float) {
				Type promoted;
				promoted.kind = TypeKind::Double;
				if (!ConvertArithmetic(argument, promoted)) return false;
			}
			else if (!argument.type.IsFloating() && !argument.type.IsPointer())
				return Error("unsupported variadic argument type", DiagnosticStage::Semantic);
		}
	}
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Call;
	instruction.source_type = return_type;
	instruction.type = return_type.IsRecord() ? clover::Type::Ptr : ValueType(ABIType(return_type));
	instruction.has_object_type = return_type.IsRecord();
	if (return_type.IsRecord()) instruction.alignment = TypeAlignmentBytes(return_type);
	instruction.is_variadic_call = signature.is_variadic;
	if (signature.is_variadic) instruction.fixed_argument_count =
		signature.parameter_types.Count() + (callee.has_method_receiver ? 1 : 0);
	if (callee.direct_function && !virtual_call) instruction.callee = symbols[callee.direct_function - 1].linkage_name;
	else {
		instruction.has_callee_value = true;
		instruction.callee_value = virtual_call ? virtual_target : callee.value;
	}
	instruction.has_result = instruction.type != clover::Type::Void;
	if (instruction.has_result) instruction.result = NewValue(instruction.type);
	if (callee.has_method_receiver) {
		AnalyzedCallArgument receiver;
		receiver.value = callee.method_receiver;
		if (!instruction.operands.Append(receiver.value) ||
			!instruction.call_arguments.Append(receiver))
			return Error("not enough memory while passing this argument",
				DiagnosticStage::Lowering);
	}
	for (const Value& argument : arguments) {
		AnalyzedCallArgument call_argument;
		call_argument.value = argument.value;
		if (!instruction.operands.Append(argument.value) || !instruction.call_arguments.Append(call_argument))
			return Error("not enough memory while building function call", DiagnosticStage::Lowering);
	}
	if (!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building function call", DiagnosticStage::Lowering);
	result = Value();
	result.type = ABIType(return_type);
	result.value = instruction.result;
	result.valid = true;
	if (return_type.IsRecord()) {
		result.type = return_type;
		result.is_lvalue = result.is_temporary = true;
		result.alignment = TypeAlignmentBytes(return_type);
		return true;
	}
	if (return_type.IsReference()) {
		if (!return_type.RemoveReference(result.type)) return Error("invalid reference return type", DiagnosticStage::Lowering);
		result.is_lvalue = true;
		result.alignment = TypeAlignmentBytes(result.type);
		return true;
	}
	result.pointee_alignment = return_type.IsPointer() ? 1 : 0;
	return !return_type.IsInteger() || ConvertInteger(result, return_type);
}

bool Parser::ParsePrimary(Value& value) {
	value = Value();
	const frontend_c_preprocessor::Token* token = Current();
	if (!token) return Error("expected expression");
	if (Is("static_cast") || Is("const_cast") || Is("reinterpret_cast") || Is("dynamic_cast")) {
		CastKind kind = Is("static_cast") ? CastKind::Static : Is("const_cast") ? CastKind::Const :
			Is("reinterpret_cast") ? CastKind::Reinterpret : CastKind::Dynamic;
		position++;
		if (!Require("<", "expected '<' after named cast")) return false;
		Type base;
		Declarator type_name;
		if (!ParseType(base) || !ParseDeclarator(base, type_name, true)) return false;
		if (type_name.name.getByteCount()) return Error("named cast requires a type-id");
		if (!MatchTemplateClose()) return Error("expected '>' after named cast type");
		if (!Require("(", "expected '(' before named cast operand")) return false;
		bool saved_template_argument = parsing_template_argument;
		parsing_template_argument = false;
		bool parsed = ParseExpression(value) && Require(")", "expected ')' after named cast operand");
		parsing_template_argument = saved_template_argument;
		return parsed && ConvertExplicitCast(value, type_name.type, kind);
	}
	if (Is("para_ento") || Is("para_next") || Is("para_endo")) {
		bool start = Is("para_ento"), next = Is("para_next");
		stduint builtin_token = position++;
		const FunctionType* signature = function.symbol_index < symbols.Count() ?
			FunctionSignature(symbols[function.symbol_index].type) : nullptr;
		if (!scope_begins.Count() || !signature || !signature->is_variadic || analyzing_default_argument)
			return Error("variadic builtin used outside a variadic function", DiagnosticStage::Semantic);
		if (!Require("(", "expected '(' after variadic builtin")) return false;
		Value cursor;
		if (!ParseAssignment(cursor)) return false;
		if (!cursor.valid || !cursor.type.IsVaList() || !cursor.is_lvalue ||
			cursor.type.IsConst() || cursor.type.IsVolatile() || cursor.under_aligned)
			return Error("variadic builtin requires an aligned modifiable para_list object", DiagnosticStage::Semantic);
		AnalyzedNode instruction;
		instruction.source_token = builtin_token;
		instruction.kind = start ? SyntaxKind::VaStart : next ? SyntaxKind::VaArg : SyntaxKind::VaEnd;
		instruction.type = clover::Type::Void;
		instruction.source_type.kind = TypeKind::Void;
		if (!instruction.operands.Append(cursor.value)) return Error("not enough memory for variadic cursor");
		if (start || next) {
			if (!Require(",", "expected ',' in variadic builtin")) return false;
			if (start) {
				uni::String last;
				if (!ReadIdentifier(last, "para_ento requires the final named parameter")) return false;
				if (!function.parameters.Count() || !signature->parameter_types.Count() ||
					StrCompare(last.reference(), function.parameters[function.parameters.Count() - 1].name.reference()))
					return Error("para_ento requires the final named parameter", DiagnosticStage::Semantic);
				NameLookup named = LookupName(last.reference());
				if (named.kind != NameKind::Local || !scope_begins.Count() ||
					named.index >= (scope_begins.Count() > 1 ? scope_begins[1].local_begin : locals.Count()))
					return Error("para_ento requires the unshadowed final named parameter", DiagnosticStage::Semantic);
			}
			else {
				Type base;
				Declarator argument;
				if (!ParseType(base) || !ParseDeclarator(base, argument, true) || argument.name.getByteCount())
					return Error("para_next requires a type-id");
				const Type& type = argument.type;
				if ((!type.IsInteger() && !type.IsPointer()) || !CheckObjectType(type))
					return Error("para_next currently requires a complete integer or pointer type", DiagnosticStage::Semantic);
				// C++17 [support.runtime]: variadic arguments have already undergone default promotions.
				if (type.IsInteger() && (type.kind == TypeKind::Bool ||
					(!type.scoped_enum && TypeSizeBits(type) < data_layout.int_bits)))
					return Error("para_next requires the promoted integer type", DiagnosticStage::Semantic);
				if (TypeSizeBits(type) > target.pointer_bits)
					return Error("para_next type wider than one target word is not supported yet", DiagnosticStage::Semantic);
				instruction.source_type = type;
				instruction.source_type.RemoveTopLevelCV();
				instruction.type = ValueType(type);
				instruction.has_result = true;
				instruction.result = NewValue(instruction.type);
			}
		}
		if (!Require(")", "expected ')' after variadic builtin")) return false;
		if (!CurrentBlock().nodes.Append(instruction)) return Error("not enough memory for variadic builtin");
		value.type = instruction.source_type;
		value.value = instruction.result;
		value.valid = true;
		value.pointee_alignment = value.type.IsPointer() ? 1 : 0;
		return true;
	}
	if (Match("(")) {
		bool saved_template_argument = parsing_template_argument;
		parsing_template_argument = false;
		if (IsTypeStart()) {
			Type base_type;
			Declarator type_name;
			if (!ParseType(base_type) || !ParseDeclarator(base_type, type_name, true) ||
				type_name.name.getByteCount() ||
				!Require(")", "expected ')' after cast type")) return false;
			parsing_template_argument = saved_template_argument;
			if (!ParseUnary(value)) return false;
			return ConvertExplicitCast(value, type_name.type);
		}
		bool parsed = ParseExpression(value) && Require(")", "expected ')' after expression");
		parsing_template_argument = saved_template_argument;
		return parsed;
	}
	if (token->kind == frontend_c_preprocessor::TokenKind::PPNumber ||
		token->kind == frontend_c_preprocessor::TokenKind::CharacterConstant ||
		Is("true") || Is("false")) {
		stdsint immediate, immediate_high;
		Type literal_type;
		bool numeric = token->kind == frontend_c_preprocessor::TokenKind::PPNumber;
		if (!ParseLiteral(immediate, literal_type, immediate_high) ||
			!EmitConstant(immediate, value, literal_type, immediate_high)) return false;
		value.is_null_pointer_constant = numeric && literal_type.IsInteger() && immediate == 0;
		return true;
	}
	if (Is("this")) {
		if (analyzing_default_argument) return Error("this cannot appear in a default argument", DiagnosticStage::Semantic);
		if (!active_method_owner)
			return Error("this is only available in a member function",
				DiagnosticStage::Semantic);
		if (active_method_is_static)
			return Error("this is unavailable in a static member function",
				DiagnosticStage::Semantic);
		NameLookup this_name = LookupName("this");
		if (this_name.kind != NameKind::Local)
			return Error("member function has no this parameter", DiagnosticStage::Lowering);
		const Local& local = locals[this_name.index];
		value.type = local.type;
		value.value = local.address;
		value.valid = true;
		value.is_lvalue = true;
		value.alignment = local.alignment;
		value.discarded_read = true;
		position++;
		if (!ToRValue(value)) return false;
		Type object_type;
		object_type.kind = TypeKind::Record;
		object_type.record_id = active_method_owner;
		value.pointee_alignment = TypeAlignmentBytes(object_type);
		return true;
	}
	if (Is("nullptr")) {
		position++;
		if (!EmitConstant(0, value)) return false;
		value.is_null_pointer_constant = true;
		return true;
	}
	if (token->kind != frontend_c_preprocessor::TokenKind::Identifier && !Is(":"))
		return Error("expected literal, object, or function");

	QualifiedName name;
	if (!ReadQualifiedName(name, true)) return false;
	value.namespace_defaults = name.explicitly_qualified;
	if (!name.explicitly_qualified)
		for (stduint index = 0; index < active_template_parameters.Count(); index++) {
			const TemplateParameterSymbol& parameter = active_template_parameters[index];
			if (!parameter.is_value || StrCompare(parameter.name.reference(), name.source_name.reference())) continue;
			if (active_template_arguments.Count() != active_template_parameters.Count())
				return Error("non-type template parameter requires a concrete argument here", DiagnosticStage::Semantic);
			const TemplateArgument& argument = active_template_arguments[index];
			return EmitConstant((stdsint)argument.bits, value, argument.type);
		}
	NameLookup enumeration = LookupQualifiedName(name);
	if (enumeration.kind == NameKind::Enumerator) {
		const EnumeratorSymbol& item = enumerators[enumeration.index];
		return EmitConstant((stdsint)item.bits, value, item.type);
	}
	if (name.owner_enum_id)
		return Error("enum has no such enumerator", DiagnosticStage::Semantic);
	if (AliasType(LookupQualifiedName(name)))
		return Error("typedef name cannot be used as a value", DiagnosticStage::Semantic);
	if (name.owner_record_id) {
		for (stduint index = 0; index < symbols.Count(); index++) {
			const FunctionSymbol& method = symbols.begin()[index];
			if (method.function_kind != FunctionKind::Ordinary || method.owner_record_id != name.owner_record_id ||
				StrCompare(method.source_name.reference(), name.source_name.reference()))
				continue;
			if (!method.is_static_member)
				return Error("non-static member function requires an object",
					DiagnosticStage::Semantic);
			if (method.access != MemberAccess::Public &&
				active_method_owner != method.owner_record_id)
				return Error(method.access == MemberAccess::Private ?
					"member function is private" : "member function is protected",
					DiagnosticStage::Semantic);
			if (!value.function_candidates.Append(index))
				return Error("not enough memory while collecting member functions");
		}
		if (!value.function_candidates.Count())
			return Error("record has no such static member function", DiagnosticStage::Semantic);
		value.type = symbols[value.function_candidates[0]].type;
		value.valid = true;
		value.is_lvalue = true;
		if (value.function_candidates.Count() == 1)
			value.direct_function = value.function_candidates[0] + 1;
		return true;
	}
	NameLookup found = name.explicitly_qualified ?
		LookupName(name.source_name.reference(), name.namespace_id) :
		LookupName(name.source_name.reference());
	if (!name.explicitly_qualified && active_method_owner &&
		found.kind != NameKind::Local && found.kind != NameKind::TypeAlias &&
		found.kind != NameKind::RecordTypeAlias) {
		NameLookup member_name = LookupRecordName(name.source_name.reference(), active_method_owner);
		bool is_member = member_name.kind == NameKind::Member;
		stduint static_method_index = stduint(-1);
		for (stduint method_index = 0; method_index < symbols.Count(); method_index++) {
			const FunctionSymbol& method = symbols.begin()[method_index];
			if (method.function_kind == FunctionKind::Ordinary && method.owner_record_id == active_method_owner &&
				!StrCompare(method.source_name.reference(), name.source_name.reference())) {
				is_member = true;
				if (method.is_static_member) static_method_index = method_index;
				break;
			}
		}
		if (is_member) {
			if (static_method_index != stduint(-1)) {
				const FunctionSymbol& method = symbols[static_method_index];
				if (method.access != MemberAccess::Public &&
					active_method_owner != method.owner_record_id)
					return Error(method.access == MemberAccess::Private ?
						"member function is private" : "member function is protected",
						DiagnosticStage::Semantic);
				value.type = method.type;
				value.valid = true;
				value.is_lvalue = true;
				value.direct_function = static_method_index + 1;
				return true;
			}
			if (analyzing_default_argument) {
				if (!unevaluated_operand || member_name.kind != NameKind::Member)
					return Error("non-static member requires an object in a default argument", DiagnosticStage::Semantic);
				Value object;
				object.type.kind = TypeKind::Record;
				object.type.record_id = active_method_owner;
				object.valid = object.is_lvalue = true;
				object.value.type = clover::Type::Ptr;
				return LowerMember(object, name.source_name, value);
			}
			NameLookup this_name = LookupName("this");
			if (this_name.kind != NameKind::Local)
				return Error("member function has no this parameter", DiagnosticStage::Lowering);
			const Local& local = locals[this_name.index];
			Value this_value;
			this_value.type = local.type;
			this_value.value = local.address;
			this_value.valid = true;
			this_value.is_lvalue = true;
			this_value.alignment = local.alignment;
			if (!ToRValue(this_value)) return false;
			Type object_type;
			object_type.kind = TypeKind::Record;
			object_type.record_id = active_method_owner;
			this_value.pointee_alignment = TypeAlignmentBytes(object_type);
			return LowerPointerMember(this_value, name.source_name, value);
		}
	}
	if (found.kind == NameKind::Ambiguous)
		return Error("ambiguous name in expression", DiagnosticStage::Semantic);
	if (found.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up expression", DiagnosticStage::Semantic);
	if (found.kind == NameKind::TypeAlias)
		return Error("typedef name cannot be used as a value", DiagnosticStage::Semantic);
	if (found.kind == NameKind::Function || found.kind == NameKind::FunctionTemplate) {
		for (stduint index : found.function_candidates)
			if (!value.function_candidates.Append(index))
				return Error("not enough memory while collecting function overloads");
		for (stduint index : found.template_candidates)
			if (!value.template_candidates.Append(index))
				return Error("not enough memory while collecting function templates");
		if (Is("<") && value.template_candidates.Count()) {
			if (!ParseTemplateTypeArguments(value.explicit_template_arguments)) return false;
			value.function_candidates.Clear();
		}
		if (!value.function_candidates.Count() && !value.template_candidates.Count())
			return Error("function name has no visible declaration", DiagnosticStage::Semantic);
		if (value.function_candidates.Count())
			value.type = symbols[value.function_candidates[0]].type;
		else value.type = function_templates[value.template_candidates[0]].declaration.type;
		value.valid = true;
		value.is_lvalue = true;
		if (value.function_candidates.Count() == 1)
			value.direct_function = value.function_candidates[0] + 1;
		return true;
	}

	if (analyzing_default_argument && found.kind == NameKind::Local && locals[found.index].external_object_id) {
		found.index = locals[found.index].external_object_id - 1;
		found.kind = NameKind::Object;
	}
	if (found.kind == NameKind::Local) {
		const Local& local = locals[found.index];
		if (analyzing_default_argument && !unevaluated_operand && !local.function_index)
			return Error("local variable or parameter cannot be evaluated in a default argument", DiagnosticStage::Semantic);
		value.type = local.type;
		value.constant = local.constant;
		if (local.external_object_id) {
			value.type = objects[local.external_object_id - 1].type;
			value.constant = objects[local.external_object_id - 1].constant;
		}
		value.value = local.address;
		value.valid = true;
		value.is_lvalue = true;
		value.alignment = local.alignment;
		value.direct_function = local.function_index;
		value.discarded_read = true;
		return true;
	}
	if (found.kind != NameKind::Object)
		return Error(Is("(") ? "call to undeclared function" : "unknown identifier in expression", DiagnosticStage::Semantic);
	const ObjectSymbol& object = objects[found.index];
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::GlobalAddr;
	instruction.source_type = object.type;
	instruction.type = clover::Type::Ptr;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.name = object.linkage_name;
	if (!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while reading global object",
			DiagnosticStage::Lowering);
	value.type = object.type;
	value.constant = object.constant;
	value.value = instruction.result;
	value.valid = true;
	value.is_lvalue = true;
	value.alignment = object.alignment;
	value.discarded_read = true;
	value.pointee_alignment = 0;
	return true;
}

bool Parser::ParsePostfix(Value& value) {
	if (!ParsePrimary(value)) return false;
	while (Is(".") || Is("->") || Is("[") || Is("(") || Is("++") || Is("--")) {
		if (Is("++") || Is("--")) {
			bool increment = Is("++");
			position++;
			if (!EmitIncrement(value, increment, false, value)) return false;
			continue;
		}
		if (Is("(")) {
			if (!EmitCall(value, value)) return false;
			continue;
		}
		if (Match("[")) {
			if (value.type.IsRecord()) {
				Value callee, index;
				uni::String name = "operator[]";
				if (!LowerMember(value, name, callee)) return false;
				bool saved_template_argument = parsing_template_argument;
				parsing_template_argument = false;
				bool parsed = ParseExpression(index) && Require("]", "expected ']' after array subscript");
				parsing_template_argument = saved_template_argument;
				if (!parsed) return false;
				uni::Vector<Value> arguments;
				if (!arguments.Append(index)) return Error("not enough memory for operator[] argument");
				if (!EmitCall(callee, arguments, value)) return false;
				continue;
			}
			Type element_type;
			stduint alignment = value.alignment;
			bool under_aligned = value.under_aligned;
			if (value.type.IsArray() && value.is_lvalue) value.type.RemoveArray(element_type);
			else {
				if (!ToRValue(value) || !value.type.RemovePointer(element_type))
					return Error("subscript requires an array or object pointer", DiagnosticStage::Semantic);
				alignment = value.pointee_alignment;
				under_aligned = value.pointee_under_aligned;
			}
			if (!CheckObjectType(element_type)) return false;
			Value index;
			bool saved_template_argument = parsing_template_argument;
			parsing_template_argument = false;
			bool parsed = ParseExpression(index) && Require("]", "expected ']' after array subscript");
			parsing_template_argument = saved_template_argument;
			if (!parsed || !ConvertToInt(index)) return false;
			AnalyzedNode instruction;
			instruction.source_token = position;
			instruction.kind = SyntaxKind::PtrAdd;
			instruction.source_type = element_type;
			instruction.has_object_type = true;
			instruction.type = element_type.IsArray() || element_type.IsRecord() ?
				clover::Type::I8 : ValueType(element_type);
			instruction.has_result = true;
			instruction.result = NewValue(clover::Type::Ptr);
			if (!instruction.operands.Append(value.value) ||
				!instruction.operands.Append(index.value) ||
				!CurrentBlock().nodes.Append(instruction))
				return Error("not enough memory while lowering array subscript",
					DiagnosticStage::Lowering);
			value.type = element_type;
			value.value = instruction.result;
			value.valid = true;
			value.is_lvalue = true;
			stduint element_alignment = TypeAlignmentBytes(element_type);
			value.discarded_read = true;
			value.alignment = alignment && alignment < element_alignment ? alignment :
				alignment ? element_alignment : 1;
			value.pointee_alignment = 0;
			value.under_aligned = under_aligned;
			value.direct_function = 0;
			continue;
		}
		bool through_pointer = Match("->");
		if (!through_pointer) Match(".");
		uni::String name;
		OperatorKind operator_kind;
		if (!ReadIdentifier(name, "expected member name after member operator", &operator_kind)) return false;
		if (through_pointer) {
			if (!LowerPointerMember(value, name, value)) return false;
		}
		else if (!LowerMember(value, name, value)) return false;
	}
	if (value.direct_function && value.function_candidates.Count() <= 1 &&
		!value.template_candidates.Count() && symbols[value.direct_function - 1].is_deleted)
		return Error("use of deleted function", DiagnosticStage::Semantic);
	return true;
}

bool Parser::ParseSizeof(Value& value) {
	position++;
	if (Match("...")) {
		if (!Require("(", "expected '(' after sizeof...")) return false;
		uni::String name;
		if (!ReadIdentifier(name, "expected parameter pack name") ||
			!Require(")", "expected ')' after parameter pack name")) return false;
		stduint pack_id = 0;
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (parameter.is_pack && !StrCompare(parameter.name.reference(), name.reference())) pack_id = parameter.id;
		if (!pack_id && active_template_instance_symbol < symbols.Count()) {
			const FunctionSymbol& symbol = symbols.begin()[active_template_instance_symbol];
			if (symbol.template_index && symbol.template_index <= function_templates.Count()) {
				const Declarator& declaration = function_templates.begin()[symbol.template_index - 1].declaration;
				for (stduint index = 0; index < declaration.parameter_names.Count(); index++)
					if (declaration.parameter_types.begin()[index].is_pack_expansion &&
						!StrCompare(declaration.parameter_names.begin()[index].reference(), name.reference()))
						pack_id = declaration.parameter_types.begin()[index].template_parameter_id;
			}
		}
		if (!pack_id || pack_id > active_template_arguments.Count() ||
			!active_template_arguments[pack_id - 1].is_pack)
			return Error("sizeof... requires a bound parameter pack", DiagnosticStage::Semantic);
		Type size_type = Type::FromCArithmeticType(frontend_c_detail::SizeType(data_layout));
		return EmitConstant((stdsint)active_template_arguments[pack_id - 1].pack_types.Count(), value, size_type);
	}

	if (!function.blocks.Count()) {
		AnalyzedBlock root;
		if (!function.blocks.Append(root)) return Error("not enough memory while analyzing sizeof");
		current_block = 0;
	}
	stduint parent = current_block, begin = function.blocks.Count();
	unsigned saved_next = next_value;
	bool saved_unevaluated = unevaluated_operand;
	unevaluated_operand = true;
	AnalyzedBlock unevaluated;
	if (!function.blocks.Append(unevaluated)) return Error("not enough memory while analyzing sizeof");
	current_block = begin;
	Type operand_type;
	bool parsed;
	bool saved_template_argument = parsing_template_argument;
	if (Match("(")) {
		parsing_template_argument = false;
		if (IsTypeStart()) {
			Type base;
			Declarator declaration;
			parsed = ParseType(base) && ParseDeclarator(base, declaration, true);
			if (parsed && declaration.name.getByteCount()) parsed = Error("sizeof type-id cannot declare a name");
			operand_type = declaration.type;
		}
		else {
			Value operand;
			parsed = ParseExpression(operand);
			if (parsed && operand.type.bit_field_width)
				parsed = Error("sizeof cannot be applied to a bit-field", DiagnosticStage::Semantic);
			operand_type = operand.type;
		}
		parsed = parsed && Require(")", "expected ')' after sizeof operand");
	}
	else {
		Value operand;
		parsed = ParseUnary(operand);
		if (parsed && operand.type.bit_field_width)
			parsed = Error("sizeof cannot be applied to a bit-field", DiagnosticStage::Semantic);
		operand_type = operand.type;
	}
	// C++17 [expr.sizeof]: type-check the operand but discard its entire evaluation block.
	current_block = parent;
	function.blocks.Remove(begin, function.blocks.Count() - begin);
	next_value = saved_next;
	unevaluated_operand = saved_unevaluated;
	parsing_template_argument = saved_template_argument;
	if (!parsed) return false;
	Type referred;
	if (operand_type.RemoveReference(referred)) operand_type = referred;
	if (!CheckObjectType(operand_type)) return false;
	return EmitConstant((stdsint)(TypeSizeBits(operand_type) / target.byte_bits), value,
		Type::FromCArithmeticType(frontend_c_detail::SizeType(data_layout)));
}

bool Parser::ParseUnary(Value& value) {
	if (Is("sizeof")) return ParseSizeof(value);
	if (Match("delete")) {
		bool array = false;
		if (Match("[")) {
			if (!Require("]", "expected ']' after delete")) return false;
			array = true;
		}
		Value operand;
		return ParseUnary(operand) && EmitDelete(operand, array, value);
	}
	if (Is("++") || Is("--")) {
		bool increment = Is("++");
		position++;
		Value operand;
		return ParseUnary(operand) && EmitIncrement(operand, increment, true, value);
	}
	if (Match("&")) {
		Value operand;
		if (!ParseUnary(operand) || !operand.valid || !operand.is_lvalue)
			return Error("address-of requires an lvalue", DiagnosticStage::Semantic);
		if (operand.is_temporary) return Error("cannot take the address of a temporary", DiagnosticStage::Semantic);
		if (operand.type.bit_field_width)
			return Error("cannot take the address of a bit-field", DiagnosticStage::Semantic);
		if (operand.type.IsFunction()) {
			if (!ToRValue(operand)) return false;
			value = operand;
			return true;
		}
		if (!operand.type.AddPointer())
			return Error("not enough memory while forming pointer type", DiagnosticStage::Semantic);
		value = operand;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = operand.alignment;
		value.pointee_under_aligned = operand.under_aligned;
		value.is_null_pointer_constant = false;
		value.direct_function = 0;
		return true;
	}
	if (Match("*")) {
		Value pointer;
		if (!ParseUnary(pointer)) return false;
		if (pointer.type.IsRecord()) return EmitUnary('*', pointer, value);
		if (!ToRValue(pointer)) return false;
		Type object_type;
		if (!pointer.type.RemovePointer(object_type))
			return Error("dereference requires a pointer", DiagnosticStage::Semantic);
		if (object_type.IsVoid())
			return Error("cannot dereference a void pointer", DiagnosticStage::Semantic);
		value = Value();
		value.type = object_type;
		value.value = pointer.value;
		value.valid = true;
		value.is_lvalue = true;
		value.alignment = pointer.pointee_alignment ? pointer.pointee_alignment : 1;
		value.under_aligned = pointer.pointee_under_aligned;
		value.discarded_read = true;
		return true;
	}
	if (Is("+") || Is("-") || Is("!") || Is("~")) {
		char operation = Current()->spelling[0];
		position++;
		Value operand;
		return ParseUnary(operand) && EmitUnary(operation, operand, value);
	}
	return ParsePostfix(value);
}

bool Parser::ParseMultiplicative(Value& value) {
	if (!ParseUnary(value)) return false;
	while (Is("*") || Is("/") || Is("%")) {
		uni::String operation = Current()->spelling;
		position++;
		Value right, result;
		if (!ParseUnary(right) || !EmitBinary(operation.reference(), value, right, result))
			return false;
		value = result;
	}
	return true;
}

bool Parser::ParseAdditive(Value& value) {
	if (!ParseMultiplicative(value)) return false;
	while (Is("+") || Is("-")) {
		uni::String operation = Current()->spelling;
		position++;
		Value right, result;
		if (!ParseMultiplicative(right) ||
			!EmitBinary(operation.reference(), value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseShift(Value& value) {
	if (!ParseAdditive(value)) return false;
	while (Is("<<") || (!parsing_template_argument && Is(">>"))) {
		uni::String operation = Current()->spelling;
		position++;
		// C++17 [expr.shift]: the left operand is sequenced before the right operand.
		if (!value.type.IsRecord() && !ConvertToInt(value)) return false;
		Value right, result;
		if (!ParseAdditive(right) || !EmitBinary(operation.reference(), value, right, result))
			return false;
		value = result;
	}
	return true;
}

bool Parser::ParseRelational(Value& value) {
	if (!ParseShift(value)) return false;
	while (Is("<") || Is("<=") || Is(">=") || (!parsing_template_argument && Is(">"))) {
		uni::String operation = Current()->spelling;
		position++;
		Value right, result;
		if (!ParseShift(right)) return false;
		clover::ICmpPredicate predicate = !StrCompare(operation.reference(), "<") ?
			clover::ICmpPredicate::SLT : !StrCompare(operation.reference(), "<=") ?
			clover::ICmpPredicate::SLE : !StrCompare(operation.reference(), ">") ?
			clover::ICmpPredicate::SGT : clover::ICmpPredicate::SGE;
		if (!EmitComparison(predicate, value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseEquality(Value& value) {
	if (!ParseRelational(value)) return false;
	while (Is("==") || Is("!=")) {
		bool is_equal = Is("==");
		position++;
		Value right, result;
		if (!ParseRelational(right) ||
			!EmitComparison(is_equal ? clover::ICmpPredicate::EQ :
				clover::ICmpPredicate::NE, value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseBitwiseAnd(Value& value) {
	if (!ParseEquality(value)) return false;
	while (Match("&")) {
		Value right, result;
		if (!ParseEquality(right) || !EmitBinary("&", value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseBitwiseXor(Value& value) {
	if (!ParseBitwiseAnd(value)) return false;
	while (Match("^")) {
		Value right, result;
		if (!ParseBitwiseAnd(right) || !EmitBinary("^", value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseBitwiseOr(Value& value) {
	if (!ParseBitwiseXor(value)) return false;
	while (Match("|")) {
		Value right, result;
		if (!ParseBitwiseXor(right) || !EmitBinary("|", value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseLogicalAnd(Value& value) {
	if (!ParseBitwiseOr(value)) return false;
	while (Is("&&")) {
		stduint operator_token = position++;
		if (!ToCondition(value)) return false;
		AnalyzedNode storage;
		storage.source_token = operator_token;
		storage.kind = SyntaxKind::Local;
		storage.source_type = value.type;
		storage.type = clover::Type::I8;
		storage.has_object_type = true;
		storage.has_result = true;
		storage.result = NewValue(clover::Type::Ptr);
		storage.immediate = 1;
		storage.alignment = TypeAlignmentBytes(value.type);
		if (!CurrentBlock().nodes.Append(storage))
			return Error("not enough memory while recording logical result", DiagnosticStage::Semantic);
		Value temporary;
		temporary.type = value.type;
		temporary.value = storage.result;
		temporary.valid = temporary.is_lvalue = true;
		temporary.alignment = storage.alignment;
		if (!EmitStore(value, temporary, true)) return false;
		stduint parent_block = current_block;
		AnalyzedBlock branch;
		stduint right_block = function.blocks.Count();
		if (!function.blocks.Append(branch) || !function.blocks.Append(branch))
			return Error("not enough memory while recording logical branches", DiagnosticStage::Semantic);
		AnalyzedNode selection;
		selection.kind = SyntaxKind::If;
		selection.source_token = operator_token;
		selection.then_block = right_block;
		selection.else_block = right_block + 1;
		if (!selection.operands.Append(value.value) || !CurrentBlock().nodes.Append(selection))
			return Error("not enough memory while recording logical selection", DiagnosticStage::Semantic);
		// C++17 [expr.log.and]: only the true branch evaluates the right operand.
		current_block = right_block;
		Value right;
		if (!ParseBitwiseOr(right) || !ToCondition(right) || !EmitStore(right, temporary))
			return false;
		current_block = parent_block;
		value = temporary;
		if (!ToRValue(value)) return false;
	}
	return true;
}

bool Parser::ParseLogicalOr(Value& value) {
	if (!ParseLogicalAnd(value)) return false;
	while (Is("||")) {
		stduint operator_token = position++;
		if (!ToCondition(value)) return false;
		AnalyzedNode storage;
		storage.source_token = operator_token;
		storage.kind = SyntaxKind::Local;
		storage.source_type = value.type;
		storage.type = clover::Type::I8;
		storage.has_object_type = true;
		storage.has_result = true;
		storage.result = NewValue(clover::Type::Ptr);
		storage.immediate = 1;
		storage.alignment = TypeAlignmentBytes(value.type);
		if (!CurrentBlock().nodes.Append(storage))
			return Error("not enough memory while recording logical result", DiagnosticStage::Semantic);
		Value temporary;
		temporary.type = value.type;
		temporary.value = storage.result;
		temporary.valid = temporary.is_lvalue = true;
		temporary.alignment = storage.alignment;
		if (!EmitStore(value, temporary, true)) return false;
		stduint parent_block = current_block;
		AnalyzedBlock branch;
		stduint right_block = function.blocks.Count();
		if (!function.blocks.Append(branch) || !function.blocks.Append(branch))
			return Error("not enough memory while recording logical branches", DiagnosticStage::Semantic);
		AnalyzedNode selection;
		selection.kind = SyntaxKind::If;
		selection.source_token = operator_token;
		selection.then_block = right_block + 1;
		selection.else_block = right_block;
		if (!selection.operands.Append(value.value) || !CurrentBlock().nodes.Append(selection))
			return Error("not enough memory while recording logical selection", DiagnosticStage::Semantic);
		// C++17 [expr.log.or]: only the false branch evaluates the right operand.
		current_block = right_block;
		Value right;
		if (!ParseLogicalAnd(right) || !ToCondition(right) || !EmitStore(right, temporary))
			return false;
		current_block = parent_block;
		value = temporary;
		if (!ToRValue(value)) return false;
	}
	return true;
}

bool Parser::ParseConditional(Value& value) {
	if (!ParseLogicalOr(value)) return false;
	if (!Is("?")) return true;
	stduint operator_token = position++;
	if (!ToCondition(value)) return false;
	Value condition = value;
	stduint parent_block = current_block;
	AnalyzedBlock branch;
	stduint then_block = function.blocks.Count();
	if (!function.blocks.Append(branch) || !function.blocks.Append(branch))
		return Error("not enough memory while recording conditional branches",
			DiagnosticStage::Semantic);

	current_block = then_block;
	Value then_value;
	if (!ParseExpression(then_value) ||
		!Require(":", "expected ':' in conditional expression")) return false;
	if (then_value.type.IsArray() || then_value.type.IsFunction())
		if (!ToRValue(then_value)) return false;
	stduint then_end = current_block;
	current_block = then_block + 1;
	Value else_value;
	if (!ParseAssignment(else_value)) return false;
	if (else_value.type.IsArray() || else_value.type.IsFunction())
		if (!ToRValue(else_value)) return false;
	stduint else_end = current_block;

	bool lvalue_result = then_value.is_lvalue && else_value.is_lvalue &&
		then_value.type.IsSame(else_value.type);
	if (lvalue_result && (then_value.type.bit_field_width || else_value.type.bit_field_width))
		return Error("conditional bit-field lvalues are not supported", DiagnosticStage::Semantic);
	Type common_type;
	if (lvalue_result) common_type = then_value.type;
	else if (then_value.type.kind == TypeKind::Enum && then_value.type.IsInteger() &&
		else_value.type.IsInteger() && then_value.type.IsSame(else_value.type)) common_type = then_value.type;
	else if (then_value.type.IsArithmetic() && else_value.type.IsArithmetic())
		common_type = Type::FromCArithmeticType(frontend_c_detail::CommonArithmeticType(
			then_value.type.CArithmeticType(), else_value.type.CArithmeticType(), data_layout));
	else if (then_value.type.IsPointer() && else_value.type.IsPointer()) {
		if (then_value.type.CanConvertPointerTo(else_value.type) ||
			CanConvertDerivedPointerTo(then_value.type, else_value.type)) common_type = else_value.type;
		else if (else_value.type.CanConvertPointerTo(then_value.type) ||
			CanConvertDerivedPointerTo(else_value.type, then_value.type)) common_type = then_value.type;
		else return Error("conditional operands have incompatible pointer types",
			DiagnosticStage::Semantic);
	}
	else if (then_value.type.IsPointer() && else_value.is_null_pointer_constant)
		common_type = then_value.type;
	else if (else_value.type.IsPointer() && then_value.is_null_pointer_constant)
		common_type = else_value.type;
	else if (then_value.type.IsVoid() && else_value.type.IsVoid())
		common_type = then_value.type;
	else return Error("conditional operands do not have a supported common type",
		DiagnosticStage::Semantic);

	current_block = parent_block;
	AnalyzedNode selection;
	selection.kind = SyntaxKind::If;
	selection.source_token = operator_token;
	selection.then_block = then_block;
	selection.else_block = then_block + 1;
	if (!selection.operands.Append(condition.value))
		return Error("not enough memory while recording conditional expression",
			DiagnosticStage::Semantic);

	Value temporary;
	Type storage_type = common_type;
	if (lvalue_result && !storage_type.AddPointer())
		return Error("not enough memory for conditional address type");
	if (!common_type.IsVoid()) {
		AnalyzedNode storage;
		storage.kind = SyntaxKind::Local;
		storage.source_token = operator_token;
		storage.source_type = storage_type;
		storage.type = storage_type.IsInteger() && storage_type.kind == TypeKind::Bool ? clover::Type::I8 :
			ValueType(storage_type);
		storage.has_object_type = true;
		storage.has_result = true;
		storage.result = NewValue(clover::Type::Ptr);
		storage.immediate = 1;
		storage.alignment = TypeAlignmentBytes(storage_type);
		if (!CurrentBlock().nodes.Append(storage))
			return Error("not enough memory while recording conditional result",
				DiagnosticStage::Semantic);
		temporary.type = storage_type;
		temporary.value = storage.result;
		temporary.valid = temporary.is_lvalue = true;
		temporary.alignment = storage.alignment;
	}
	if (!CurrentBlock().nodes.Append(selection))
		return Error("not enough memory while recording conditional selection",
			DiagnosticStage::Semantic);

	if (!common_type.IsVoid()) {
		if (lvalue_result) {
			// C++17 [expr.cond]: select the designated object without reading either operand's value.
			then_value.pointee_alignment = then_value.alignment;
			else_value.pointee_alignment = else_value.alignment;
			then_value.pointee_under_aligned = then_value.under_aligned;
			else_value.pointee_under_aligned = else_value.under_aligned;
			then_value.type = else_value.type = storage_type;
			then_value.is_lvalue = else_value.is_lvalue = false;
			then_value.alignment = else_value.alignment = 0;
		}
		current_block = then_end;
		if (!ConvertForAssignment(then_value, storage_type) ||
			!EmitStore(then_value, temporary, true)) return false;
		current_block = else_end;
		if (!ConvertForAssignment(else_value, storage_type) ||
			!EmitStore(else_value, temporary, true)) return false;
	}
	else {
		current_block = then_end;
		if (!ToRValue(then_value) || !then_value.type.IsVoid())
			return Error("void conditional branch must have void type",
				DiagnosticStage::Semantic);
		current_block = else_end;
		if (!ToRValue(else_value) || !else_value.type.IsVoid())
			return Error("void conditional branch must have void type",
				DiagnosticStage::Semantic);
	}
	current_block = parent_block;
	value = common_type.IsVoid() ? Value() : temporary;
	if (common_type.IsVoid()) {
		value.type = common_type;
		value.valid = true;
	}
	else if (!ToRValue(value)) return false;
	if (lvalue_result) {
		value.type = common_type;
		value.is_lvalue = true;
		value.is_temporary = then_value.is_temporary || else_value.is_temporary;
		value.discarded_read = then_value.discarded_read && else_value.discarded_read;
		value.under_aligned = then_value.pointee_under_aligned || else_value.pointee_under_aligned;
		stduint left_alignment = then_value.pointee_alignment;
		stduint right_alignment = else_value.pointee_alignment;
		value.alignment = left_alignment && right_alignment ?
			(left_alignment < right_alignment ? left_alignment : right_alignment) : 1;
		value.pointee_alignment = 0;
	}
	return true;
}

bool Parser::ParseAssignment(Value& value) {
	stduint parent_block = current_block;
	AnalyzedBlock operand_block;
	if (!function.blocks.Append(operand_block))
		return Error("not enough memory while recording expression evaluation", DiagnosticStage::Semantic);
	stduint left_block = function.blocks.Count() - 1;
	current_block = left_block;
	if (!ParseConditional(value)) return false;
	current_block = parent_block;
	AnalyzedNode left_evaluation;
	left_evaluation.kind = SyntaxKind::Block;
	left_evaluation.source_token = position;
	left_evaluation.then_block = left_block;
	if (!Is("=") && !Is("+=") && !Is("-=") && !Is("*=") && !Is("/=") &&
		!Is("%=") && !Is("<<=") && !Is(">>=") && !Is("&=") && !Is("^=") && !Is("|=")) {
		if (!CurrentBlock().nodes.Append(left_evaluation))
			return Error("not enough memory while recording expression evaluation", DiagnosticStage::Semantic);
		return true;
	}
	if (!value.is_lvalue)
		return Error("left operand of assignment is not assignable",
			DiagnosticStage::Semantic);
	uni::String operation = Current()->spelling;
	position++;
	Value right;
	if (!ParseAssignment(right)) return false;
	bool simple = !StrCompare(operation.reference(), "=");
	if (simple ? !ConvertForAssignment(right, value.type) : !ToRValue(right)) return false;
	// C++17 [expr.ass]: evaluate the right operand before evaluating the left operand's address.
	if (!CurrentBlock().nodes.Append(left_evaluation))
		return Error("not enough memory while sequencing assignment", DiagnosticStage::Semantic);
	value.discarded_read = false;
	if (simple) return EmitStore(right, value);
	Value left = value;
	if (!ToRValue(left)) return false;
	Value result;
	if (left.type.IsPointer()) {
		if (StrCompare(operation.reference(), "+=") && StrCompare(operation.reference(), "-="))
			return Error("pointer compound assignment requires += or -=", DiagnosticStage::Semantic);
		if (!EmitPointerOffset(left, right, operation[0] == '-', result)) return false;
	}
	else {
		char binary[3] = { operation[0], 0, 0 };
		if (operation.getByteCount() == 3) binary[1] = operation[1];
		if (!EmitBinary(binary, left, right, result)) return false;
	}
	return EmitStore(result, value);
}

bool Parser::ParseExpression(Value& value) {
	if (!ParseAssignment(value)) return false;
	while (Match(",")) {
		// C++17 [expr.comma]: discard the left operand first; the right retains its type and value category.
		if (!DiscardValue(value)) return false;
		if (!ParseAssignment(value)) return false;
	}
	return true;
}

}
