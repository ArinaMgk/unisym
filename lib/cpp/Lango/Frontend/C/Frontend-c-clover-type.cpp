// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Clover Type Lowering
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

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace clover::frontend_c_internal {
	namespace {
		void AppendUnsigned(uni::String& text, stduint value) {
			char digits[32];
			stduint count = 0;
			do {
				digits[count++] = (char)('0' + value % 10);
				value /= 10;
			} while (value);
			while (count) text << digits[--count];
		}

		uni::String CloverRecordName(stduint record_id,
			const FrontendCTypeInfo& type_info) {
			const FrontendCRecord* record = type_info.GetRecord(record_id);
			if (record && record->has_tag && record->tag.getByteCount()) {
				uni::String name = record->tag;
				unsigned matches = 0;
				for (const FrontendCRecord& candidate : type_info.records)
					if (candidate.complete && candidate.has_tag &&
						!StrCompare(candidate.tag.reference(), record->tag.reference()))
						matches++;
				if (matches > 1) {
					name << '.';
					AppendUnsigned(name, record_id);
				}
				return name;
			}
			uni::String name = ".record.";
			AppendUnsigned(name, record_id);
			return name;
		}

		bool AppendPadding(TypeDefinition& definition, stduint offset,
			stduint bit_count) {
			if (!bit_count) return true;
			TypeMember padding;
			padding.type.bit_width = bit_count;
			padding.offset_bits = offset;
			return definition.members.Append(padding);
		}

		bool ContainsRecordID(const uni::Vector<stduint>& ids, stduint id) {
			for (stduint existing : ids) if (existing == id) return true;
			return false;
		}

		const char* ComplexTypeName(FrontendCScalarKind kind) {
			return kind == FrontendCScalarKind::Float ? ".complex.f32" :
				kind == FrontendCScalarKind::Double ? ".complex.f64" : ".complex.f128";
		}

		bool RecordDependenciesReady(const FrontendCRecord& record,
			const uni::Vector<stduint>& ordered) {
			for (const FrontendCRecordMember& member : record.members) {
				FrontendCType element = member.type;
				while (element.IsArray()) element = element.RemoveOuterLayer();
				if (!element.IsPointer() && element.record_id &&
					!ContainsRecordID(ordered, element.record_id)) return false;
			}
			return true;
		}
	}

	Type CloverTypeFor(const FrontendCType& type,
		const FrontendCTargetInfo& target) {
		if (type.IsVoid()) return Type::Void;
		if (type.IsVaList()) return Type::Ptr;
		if (type.StorageElementIsPointer()) return Type::Ptr;
		if (type.scalar_kind == FrontendCScalarKind::Float) return Type::F32;
		if (type.scalar_kind == FrontendCScalarKind::Double) return Type::F64;
		if (type.scalar_kind == FrontendCScalarKind::LongDouble) return Type::F128;
		unsigned bits = target.int_bits;
		switch (type.integer_rank) {
		case FrontendCIntegerRank::Bool: return Type::I1;
		case FrontendCIntegerRank::Char: bits = target.char_bits; break;
		case FrontendCIntegerRank::Short: bits = target.short_bits; break;
		case FrontendCIntegerRank::Int: bits = target.int_bits; break;
		case FrontendCIntegerRank::Long: bits = target.long_bits; break;
		case FrontendCIntegerRank::LongLong: bits = target.long_long_bits; break;
		}
		return bits == 8 ? Type::I8 : bits == 16 ? Type::I16 :
			bits == 64 ? Type::I64 : Type::I32;
	}

	TypeReference CloverObjectTypeFor(const FrontendCType& type,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info) {
		TypeReference result;
		if (type.IsVaList()) {
			result.scalar = Type::Ptr;
			result.array_depth = 1;
			result.array_counts[0] = 3;
			return result;
		}
		FrontendCType element = type;
		while (element.IsArray()) {
			if (result.array_depth >= TypeReference::MaxArrayDepth) return TypeReference();
			if (!result.array_depth && element.layers[0].array_bound_kind ==
				FrontendCArrayBoundKind::Incomplete) result.has_unsized_array = true;
			result.array_counts[result.array_depth++] = element.ArrayDimension(0);
			element = element.RemoveOuterLayer();
		}
		if (element.IsPointer()) result.scalar = Type::Ptr;
		else if (element.record_id) {
			const FrontendCRecord* record = type_info.GetRecord(element.record_id);
			if (!record || !record->complete) return TypeReference();
			result.defined_name = CloverRecordName(element.record_id, type_info);
		}
		else if (element.IsComplex()) result.defined_name = ComplexTypeName(element.scalar_kind);
		else result.scalar = CloverTypeFor(element, target);
		return result;
	}

	bool AppendCloverTypeDefinitions(Module& module,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info) {
		module.type_definitions.Clear();
		const FrontendCScalarKind precisions[] = { FrontendCScalarKind::Float,
			FrontendCScalarKind::Double, FrontendCScalarKind::LongDouble };
		for (FrontendCScalarKind precision : precisions) {
			FrontendCType component;
			component.scalar_kind = precision;
			TypeDefinition definition;
			definition.name = ComplexTypeName(precision);
			definition.size_bits = type_info.SizeBits(component, target) * 2;
			definition.alignment_bits = type_info.AlignBits(component, target);
			for (unsigned index = 0; index < 2; index++) {
				TypeMember member;
				member.name = index ? "imag" : "real";
				member.type = CloverTypeFor(component, target);
				member.offset_bits = index * definition.size_bits / 2;
				if (!definition.members.Append(member)) return false;
			}
			if (!module.type_definitions.Append(definition)) return false;
		}
		uni::Vector<stduint> ordered_records;
		stduint remaining = 0;
		for (const FrontendCRecord& record : type_info.records)
			if (record.complete) remaining++;
		while (remaining) {
			bool progressed = false;
			for (stduint index = 0; index < type_info.records.Count(); index++) {
				const FrontendCRecord& record = type_info.records.begin()[index];
				stduint record_id = index + 1;
				if (!record.complete || ContainsRecordID(ordered_records, record_id) ||
					!RecordDependenciesReady(record, ordered_records)) continue;
				if (!ordered_records.Append(record_id)) return false;
				remaining--;
				progressed = true;
			}
			if (!progressed) return false;
		}
		for (stduint record_id : ordered_records) {
			const FrontendCRecord& record = type_info.records.begin()[record_id - 1];
			TypeDefinition definition;
			definition.name = CloverRecordName(record_id, type_info);
			definition.kind = record.is_union ? TypeDefinitionKind::Union :
				TypeDefinitionKind::Structure;
			definition.size_bits = record.size_bits;
			definition.alignment_bits = record.align_bits;
			if (!module.type_definitions.Append(definition)) return false;
		}

		for (stduint record_id : ordered_records) {
			const FrontendCRecord& record = type_info.records.begin()[record_id - 1];
			TypeDefinition* definition = FindTypeDefinition(
				module, CloverRecordName(record_id, type_info).reference());
			if (!definition) return false;
			stduint occupied = 0;
			for (const FrontendCRecordMember& source : record.members) {
				if (source.is_bit_field && !source.bit_width) continue;
				stduint member_size = source.is_bit_field ? source.bit_width :
					type_info.SizeBits(source.type, target);
				if (!member_size && !source.is_flexible_array) return false;
				if (!record.is_union) {
					if (source.offset_bits < occupied ||
						!AppendPadding(*definition, occupied,
							source.offset_bits - occupied))
						return false;
				}
				TypeMember member;
				member.name = source.name;
				if (source.is_bit_field) member.type.bit_width = source.bit_width;
				else member.type = CloverObjectTypeFor(source.type, target, type_info);
				member.offset_bits = record.is_union ? 0 : source.offset_bits;
				stduint lowered_size;
				if (!source.is_flexible_array &&
					(!TypeSizeBits(module, member.type, lowered_size) ||
					 lowered_size != member_size)) return false;
				if (!definition->members.Append(member)) return false;
				if (record.is_union) {
					if (member_size > occupied) occupied = member_size;
				}
				else occupied = source.offset_bits + member_size;
			}
			if (occupied > record.size_bits) return false;
			if (record.is_union) {
				if (occupied < record.size_bits &&
					!AppendPadding(*definition, 0, record.size_bits)) return false;
			}
			else if (!record.HasFlexibleArrayMember() && !AppendPadding(*definition, occupied,
				record.size_bits - occupied))
				return false;
		}
		return true;
	}

	unsigned FunctionBuilder::IntegerBits(const FrontendCType& type) const {
		return uni::lango::frontend_c_detail::IntegerTypeBits(type, *target);
	}

	FrontendCType FunctionBuilder::FunctionNameType() const {
		FrontendCType type;
		type.integer_rank = FrontendCIntegerRank::Char;
		type.is_signed = target->char_is_signed;
		type.base_qualifiers.is_const = true;
		type.AppendArrayDimension(StrLength(function->name.reference()) + 1);
		return type;
	}

	Type FunctionBuilder::CloverType(const FrontendCType& type) const {
		return CloverTypeFor(type, *target);
	}

	stduint FunctionBuilder::TypeAlignment(const FrontendCType& type) const {
		if (type.IsVoid()) return 0;
		stduint bits = type_info->AlignBits(type, *target);
		return bits && !(bits % target->char_bits) ?
			bits / target->char_bits : 0;
	}

	stduint FunctionBuilder::TypeSize(const FrontendCType& type) const {
		stduint bits = type_info->SizeBits(type, *target);
		return bits && !(bits % target->char_bits) ?
			bits / target->char_bits : 0;
	}

	FrontendCType FunctionBuilder::IntType() const {
		return FrontendCType();
	}

	FrontendCType FunctionBuilder::SizeType() const {
		FrontendCType type;
		type.is_signed = false;
		type.integer_rank = target->long_bits == target->pointer_bits ?
			FrontendCIntegerRank::Long : FrontendCIntegerRank::LongLong;
		return type;
	}

	FrontendCType FunctionBuilder::PointerIntegerType(bool is_signed) const {
		FrontendCType type;
		type.is_signed = is_signed;
		if (target->int_bits == target->pointer_bits)
			type.integer_rank = FrontendCIntegerRank::Int;
		else if (target->long_bits == target->pointer_bits)
			type.integer_rank = FrontendCIntegerRank::Long;
		else type.integer_rank = FrontendCIntegerRank::LongLong;
		return type;
	}

	bool FunctionBuilder::PointerDifferenceType(const FrontendCType& left,
		const FrontendCType& right, FrontendCType& result,
		const uni::Nnode* source) {
		if (!left.IsPointer() || !right.IsPointer()) return false;
		FrontendCType left_target = left.DereferenceType();
		FrontendCType right_target = right.DereferenceType();
		left_target.RemoveTopLevelQualifier();
		right_target.RemoveTopLevelQualifier();
		// C99 6.5.6: pointer subtraction requires compatible complete object types.
		if (!left_target.IsCompatible(right_target))
			return Error("pointer subtraction requires compatible pointed-to types", source).valid;
		FrontendCType* elements[] = { &left_target, &right_target };
		for (FrontendCType* element : elements) {
			while (element->IsArray()) {
				FrontendCArrayBoundKind bound = element->layers[0].array_bound_kind;
				if (bound != FrontendCArrayBoundKind::Constant &&
					bound != FrontendCArrayBoundKind::Variable)
					return Error("pointer subtraction requires complete object types", source).valid;
				*element = element->RemoveOuterLayer();
			}
			if (element->IsVoid() || element->IsFunction() || !TypeSize(*element))
				return Error("pointer subtraction requires complete object types", source).valid;
		}
		result = PointerIntegerType(true);
		return true;
	}

	Value FunctionBuilder::EmitConversion(Opcode opcode, Type destination, Value operand) {
		Instruction instruction;
		instruction.opcode = opcode;
		instruction.type = destination;
		instruction.has_result = true;
		instruction.result = NewValue(destination);
		instruction.operands.Append(operand);
		CurrentBlock().instructions.Append(instruction);
		return instruction.result;
	}

	LoweredValue FunctionBuilder::ConvertInteger(LoweredValue lowered,
		const FrontendCType& destination, const uni::Nnode* node) {
		lowered = ToRValue(lowered, node);
		if (!lowered.valid || !lowered.type.IsInteger() || !destination.IsInteger())
			return Error("integer conversion requires integer operands", node);
		if (destination.integer_rank == FrontendCIntegerRank::Bool &&
			!destination.enum_id) {
			if (lowered.value.type != Type::I1) {
				Value zero = EmitConst(0, lowered.type);
				Instruction instruction;
				instruction.opcode = Opcode::ICmp;
				instruction.type = CloverType(lowered.type);
				instruction.has_result = true;
				instruction.result = NewValue(Type::I1);
				instruction.operands.Append(lowered.value);
				instruction.operands.Append(zero);
				instruction.predicate = ICmpPredicate::NE;
				CurrentBlock().instructions.Append(instruction);
				lowered.value = instruction.result;
			}
			lowered.type = destination;
			lowered.is_lvalue = false;
			return lowered;
		}
		if (lowered.value.type == Type::I1 && CloverType(lowered.type) != Type::I1)
			lowered.value = EmitConversion(Opcode::ZExt,
				CloverType(lowered.type), lowered.value);
		unsigned source_bits = IntegerBits(lowered.type);
		unsigned destination_bits = IntegerBits(destination);
		if (source_bits < destination_bits)
			lowered.value = EmitConversion(lowered.type.is_signed ? Opcode::SExt :
				Opcode::ZExt, CloverType(destination), lowered.value);
		else if (source_bits > destination_bits)
			lowered.value = EmitConversion(Opcode::Trunc,
				CloverType(destination), lowered.value);
		lowered.type = destination;
		lowered.is_lvalue = false;
		return lowered;
	}

	LoweredValue FunctionBuilder::ConvertArithmetic(LoweredValue lowered,
		const FrontendCType& destination, const uni::Nnode* node) {
		lowered = ToRValue(lowered, node);
		if (!lowered.valid || !lowered.type.IsArithmetic() ||
			!destination.IsArithmetic())
			return Error("arithmetic conversion requires arithmetic operands", node);
		if (destination.scalar_kind == FrontendCScalarKind::Integer &&
			destination.integer_rank == FrontendCIntegerRank::Bool &&
			!destination.enum_id) {
			lowered.value = AsCondition(lowered, node);
			lowered.type = destination;
			lowered.is_lvalue = false;
			return lowered;
		}
		if (lowered.type.IsComplex() || destination.IsComplex())
			return ConvertComplex(lowered, destination, node);
		if (lowered.type.IsInteger() && destination.IsInteger())
			return ConvertInteger(lowered, destination, node);
		if (lowered.type.IsFloating() && destination.IsFloating()) {
			if (lowered.type.scalar_kind != destination.scalar_kind) {
				stduint source_bits = type_info->SizeBits(lowered.type, *target);
				stduint destination_bits = type_info->SizeBits(destination, *target);
				lowered.value = EmitConversion(source_bits < destination_bits ?
					Opcode::FPExt : Opcode::FPTrunc,
					CloverType(destination), lowered.value);
			}
		}
		else if (lowered.type.IsInteger())
			lowered.value = EmitConversion(lowered.type.is_signed ?
				Opcode::SIToFP : Opcode::UIToFP,
				CloverType(destination), lowered.value);
		else
			lowered.value = EmitConversion(destination.is_signed ?
				Opcode::FPToSI : Opcode::FPToUI,
				CloverType(destination), lowered.value);
		lowered.type = destination;
		lowered.is_lvalue = false;
		return lowered;
	}

	FrontendCType FunctionBuilder::PromoteType(FrontendCType type) const {
		return uni::lango::frontend_c_detail::PromoteIntegerType(type, *target);
	}

	FrontendCType FunctionBuilder::CommonIntegerType(FrontendCType left,
		FrontendCType right) const {
		return uni::lango::frontend_c_detail::CommonIntegerType(left, right, *target);
	}

	FrontendCType FunctionBuilder::CommonArithmeticType(FrontendCType left,
		FrontendCType right) const {
		return frontend_c_detail::CommonArithmeticType(left, right, *target);
	}

	bool FunctionBuilder::NormalizeIntegerConstant(stdsint& value,
		const FrontendCType& type) const {
		unsigned bits = IntegerBits(type);
		if (!bits || bits > sizeof(stduint) * 8) return false;
		if (type.integer_rank == FrontendCIntegerRank::Bool) {
			value = value != 0;
			return true;
		}
		stduint pattern = (stduint)value;
		if (bits < sizeof(stduint) * 8)
			pattern &= (stduint(1) << bits) - 1;
		if (type.is_signed && bits < sizeof(stduint) * 8 &&
			(pattern & (stduint(1) << (bits - 1))))
			pattern |= ~((stduint(1) << bits) - 1);
		value = (stdsint)pattern;
		return true;
	}

	bool FunctionBuilder::IsNullPointerConstant(const uni::Nnode* node) const {
		frontend_c_detail::NumericConstant constant;
		// C99 6.3.2.3: an integer constant expression with value zero is a null pointer constant.
		return frontend_c_detail::EvaluateNumericConstant(node,
			*target, *type_info, constant, nullptr, false) &&
			constant.type.IsInteger() && !constant.bits;
	}

	bool FunctionBuilder::CommonConditionalType(const FrontendCType& true_type,
		const FrontendCType& false_type, const uni::Nnode* true_node,
		const uni::Nnode* false_node, FrontendCType& result) const {
		FrontendCType true_value = true_type.DecayType();
		FrontendCType false_value = false_type.DecayType();
		// C99 6.3.2.1: conditional operands undergo array/function and lvalue conversions.
		true_value.RemoveTopLevelQualifier();
		false_value.RemoveTopLevelQualifier();
		if (true_value.IsVoid() && false_value.IsVoid()) {
			result = FrontendCType();
			result.is_void = true;
			return true;
		}
		if (true_value.IsArithmetic() && false_value.IsArithmetic()) {
			result = CommonArithmeticType(true_value, false_value);
			return true;
		}
		// C99 6.5.15: a pointer and a null pointer constant yield the pointer type.
		if (true_value.IsPointer() && false_value.IsInteger() &&
			IsNullPointerConstant(false_node)) {
			result = true_value;
			return true;
		}
		if (false_value.IsPointer() && true_value.IsInteger() &&
			IsNullPointerConstant(true_node)) {
			result = false_value;
			return true;
		}
		if (true_value.IsPointer() && false_value.IsPointer()) {
			if (true_value.CanAssignFrom(false_value)) result = true_value;
			else if (false_value.CanAssignFrom(true_value)) result = false_value;
			else return false;
			return true;
		}
		return false;
	}

	bool FunctionBuilder::ResolveRecordMemberType(const FrontendCType& record_type,
		uni::Nnode* designator, FrontendCType& type) {
		if (!designator) return false;
		if (designator->type == tok_func && designator->addr &&
			!StrCompare(designator->addr, "operator[]")) {
			uni::Nnode* base = designator->subf;
			uni::Nnode* index = base ? base->next : nullptr;
			FrontendCType index_type;
			if (!base || !index || index->next ||
				!ResolveRecordMemberType(record_type, base, type) ||
				!ResolveExpressionType(index, index_type)) return false;
			if (type.IsArray()) type = type.DecayType();
			if (!type.IsPointer() || !index_type.IsInteger()) return false;
			type = type.DereferenceType();
			return true;
		}
		if (designator->type != tok_identy || !designator->addr) return false;
		FrontendCResolvedMember resolved;
		if (!type_info->ResolveRecordMember(record_type,
			designator->addr, resolved)) return false;
		const FrontendCRecordMember* member = resolved.member;
		type = MemberType(record_type, resolved.type);
		if (member->is_bit_field) type.bit_field_width = (unsigned)member->bit_width;
		return true;
	}

	bool FunctionBuilder::IsBitFieldDesignator(uni::Nnode* node) {
		if (!node || node->type != tok_func) return false;
		if (!node->addr)
			return node->subf && !node->subf->next && IsBitFieldDesignator(node->subf);
		if (StrCompare(node->addr, "OP@SUFMEMB") &&
			StrCompare(node->addr, "OP@SUFMEMP")) return false;
		FrontendCType type;
		return ResolveExpressionType(node, type) && type.bit_field_width != 0;
	}

	bool FunctionBuilder::IsRegisterObject(uni::Nnode* node) {
		if (!node) return false;
		if (node->type == tok_identy) {
			const LocalValue* local = FindLocal(node->addr);
			return local && local->is_register_object;
		}
		if (node->type != tok_func) return false;
		if (!node->addr && node->subf && !node->subf->next)
			return IsRegisterObject(node->subf);
		if (node->addr && !StrCompare(node->addr, "OP@SUFMEMB")) {
			uni::Nnode* member = node->subf ? node->subf->next : nullptr;
			return member && member->type == tok_identy && IsRegisterObject(node->subf);
		}
		return false;
	}

	bool FunctionBuilder::CheckRegisterAddresses(uni::Nnode* node) {
		for (; node; node = node->next) {
			if (node->type == tok_func && node->addr &&
				!StrCompare(node->addr, "OP@PREADDR") && IsRegisterObject(node->subf))
				return Error("cannot take the address of a register object", node->subf).valid;
			if (node->subf && !CheckRegisterAddresses(node->subf)) return false;
		}
		return true;
	}

	bool FunctionBuilder::ResolveExpressionType(uni::Nnode* node, FrontendCType& type) {
		if (!node) return false;
		if (node->type == tok_func && IsComplexBuiltin(node->addr))
			return ResolveComplexBuiltinType(node, type);
		if (node->type == ToToken(FrontendCToken::CompoundLiteral))
			return CompleteCompoundLiteralType(node, type);
		if (node->type == ToToken(FrontendCToken::CallExpression)) {
			uni::Nnode* callee = node->subf;
			FrontendCType callee_type;
			if (callee && callee->type == tok_func && callee->addr &&
				!StrCompare(callee->addr, "OP@CAST")) {
				const FrontendCType* cast_type = type_info->Find(callee);
				if (cast_type && cast_type->IsVoid() && callee->subf &&
					!callee->subf->next && ResolveExpressionType(callee->subf, callee_type) &&
					FunctionType(callee_type, type)) {
					type = *cast_type;
					return true;
				}
			}
			return callee && ResolveExpressionType(callee, callee_type) &&
				FunctionType(callee_type, type) != nullptr;
		}
		if (node->type == tok_number) {
			stdsint value;
			stdsint high;
			if (ParseIntegerLiteral(node->addr, *target, value, type)) return true;
			if (ParseLongDoubleLiteral(node->addr, value, high)) {
				type = FrontendCType();
				type.scalar_kind = FrontendCScalarKind::LongDouble;
				return true;
			}
			return ParseFloatingLiteral(node->addr, value, type);
		}
		if (node->type == ToToken(FrontendCToken::CharacterLiteral)) {
			stdsint value;
			if (!ParseCharacterLiteral(node->addr, *target, value)) return false;
			type = IntType();
			return true;
		}
		if (node->type == tok_string) {
			uni::Vector<stdsint> bytes;
			if (!DecodeCString(node->addr, bytes)) return false;
			type = FrontendCType();
			type.integer_rank = FrontendCIntegerRank::Char;
			type.is_signed = target->char_is_signed;
			return type.AppendArrayDimension(bytes.Count() + 1);
		}
		if (node->type == tok_identy) {
			LocalValue* local = FindLocal(node->addr);
			if (!local && !StrCompare(node->addr, "__FUNCIDEN__"))
				local = FindLocal("__func__");
			if (local) type = local->type;
			else if (const FrontendCEnumerator* constant = FindConstant(node->addr))
				type = constant->type;
			else {
				const FrontendCGlobal* global = FindGlobal(node->addr);
				if (global) type = global->type;
				else {
					const FrontendCFunction* function = FindFunction(node->addr);
					if (!function) return false;
					type = function->return_type;
					FrontendCTypeLayer layer;
					layer.kind = FrontendCTypeLayerKind::Function;
					layer.function_type_id = function->function_type_id;
					type.PrependLayer(layer);
				}
			}
			return true;
		}
		if (node->type != tok_func) return false;
		if (!node->addr) {
			if (node->subf && node->subf->next &&
				node->subf->next->type == tok_func &&
				!node->subf->next->addr && !node->subf->next->next) {
				FrontendCType callee_type;
				if (!ResolveExpressionType(node->subf, callee_type)) return false;
				const FrontendCFunctionType* signature = FunctionType(callee_type, type);
				return signature != nullptr;
			}
			return ResolveExpressionType(node->subf, type);
		}
		if (!StrCompare(node->addr, "sizeof") ||
			!StrCompare(node->addr, "OP@SIZEOF")) {
			if (IsBitFieldDesignator(node->subf)) {
				Error("sizeof cannot be applied to a bit-field", node->subf);
				return false;
			}
			type = SizeType();
			return true;
		}
		if (!StrCompare(node->addr, "operator[]")) {
			uni::Nnode* left = node->subf;
			uni::Nnode* right = left ? left->next : nullptr;
			if (right && right->type == tok_func && !right->addr &&
				(!right->subf || right->subf->next)) {
				Error("invalid array subscript expression", right);
				return false;
			}
			FrontendCType left_type, right_type;
			if (!left || !right || right->next ||
				!ResolveExpressionType(left, left_type) ||
				!ResolveExpressionType(right, right_type)) return false;
			if (left_type.IsArray()) left_type = left_type.DecayType();
			if (right_type.IsArray()) right_type = right_type.DecayType();
			if (left_type.IsInteger() && right_type.IsPointer()) left_type = right_type;
			if (!left_type.IsPointer()) return false;
			type = left_type.DereferenceType();
			return true;
		}
		if (StrLength(node->addr) < 3 || node->addr[0] != 'O' ||
			node->addr[1] != 'P' || node->addr[2] != '@') {
			const FrontendCFunction* signature = FindFunction(node->addr);
			if (signature) {
				type = signature->return_type;
				return true;
			}
			FrontendCType callee_type;
			LocalValue* local = FindLocal(node->addr);
			if (local) callee_type = local->type;
			else {
				const FrontendCGlobal* global = FindGlobal(node->addr);
				if (!global) return false;
				callee_type = global->type;
			}
			return FunctionType(callee_type, type) != nullptr;
		}
		if (!StrCompare(node->addr, "OP@CAST")) {
			const FrontendCType* cast_type = type_info->Find(node);
			if (!cast_type || !node->subf || node->subf->next) return false;
			type = *cast_type;
			return true;
		}
		uni::Nnode* left = node->subf;
		uni::Nnode* right = left ? left->next : nullptr;
		FrontendCType left_type;
		if (!ResolveExpressionType(left, left_type)) return false;
		if (!StrCompare(node->addr, "OP@SUFMEMB")) {
			return right && !right->next && left_type.IsRecord() &&
				ResolveRecordMemberType(left_type, right, type);
		}
		if (!StrCompare(node->addr, "OP@SUFMEMP")) {
			if (!right || right->next || !left_type.IsPointer()) return false;
			FrontendCType record_type = left_type.DereferenceType();
			if (!record_type.IsRecord()) return false;
			return ResolveRecordMemberType(record_type, right, type);
		}
		if (!StrCompare(node->addr, "OP@PREADDR")) {
			if (IsBitFieldDesignator(left)) {
				Error("cannot take the address of a bit-field", left);
				return false;
			}
			// Constraints still apply to unevaluated operands such as sizeof(&object).
			if (IsRegisterObject(left)) {
				Error("cannot take the address of a register object", left);
				return false;
			}
			type = left_type.AddressType();
			return true;
		}
		if (!StrCompare(node->addr, "OP@PREMEMB")) {
			if (left_type.IsArray() || left_type.IsFunction())
				left_type = left_type.DecayType();
			if (!left_type.IsPointer()) return false;
			type = left_type.DereferenceType();
			return true;
		}
		if (!StrCompare(node->addr, "OP@JEQUAL") ||
			!StrCompare(node->addr, "OP@JNOTEQ") ||
			!StrCompare(node->addr, "OP@JBELOW") ||
			!StrCompare(node->addr, "OP@JBEEQU") ||
			!StrCompare(node->addr, "OP@JGREAT") ||
			!StrCompare(node->addr, "OP@JGREQU")) {
			FrontendCType right_type;
			if (right && ResolveExpressionType(right, right_type) &&
				(left_type.IsComplex() || right_type.IsComplex()) &&
				StrCompare(node->addr, "OP@JEQUAL") && StrCompare(node->addr, "OP@JNOTEQ")) {
				Error("relational comparison is not defined for complex operands", node);
				return false;
			}
			type = IntType();
			return true;
		}
		if (!StrCompare(node->addr, "OP@LOGAND") ||
			!StrCompare(node->addr, "OP@LOGIOR")) {
			type = IntType();
			return true;
		}
		if (!StrCompare(node->addr, "OP@TERNAR")) {
			uni::Nnode* false_node = right ? right->next : nullptr;
			FrontendCType true_type, false_type;
			return right && false_node && !false_node->next &&
				ResolveExpressionType(right, true_type) &&
				ResolveExpressionType(false_node, false_type) &&
				CommonConditionalType(true_type, false_type, right, false_node, type);
		}
		if (!right) {
			if (left_type.IsComplex() &&
				(!StrCompare(node->addr, "OP@BITNOT") || !StrCompare(node->addr, "OP@SUFADD") ||
				 !StrCompare(node->addr, "OP@SUFSUB") || !StrCompare(node->addr, "OP@PREADD") ||
				 !StrCompare(node->addr, "OP@PRESUB"))) {
				Error("operator is not defined for complex operands", node);
				return false;
			}
			if (!StrCompare(node->addr, "OP@SUFADD") ||
				!StrCompare(node->addr, "OP@SUFSUB") ||
				!StrCompare(node->addr, "OP@PREADD") ||
				!StrCompare(node->addr, "OP@PRESUB")) type = left_type;
			else if (!StrCompare(node->addr, "OP@LOGNOT")) type = IntType();
			else type = PromoteType(left_type);
			return true;
		}
		FrontendCType right_type;
		if (!ResolveExpressionType(right, right_type)) return false;
		if ((left_type.IsComplex() || right_type.IsComplex()) &&
			(!StrCompare(node->addr, "OP@ARIREM") || !StrCompare(node->addr, "OP@BITAND") ||
			 !StrCompare(node->addr, "OP@BITXOR") || !StrCompare(node->addr, "OP@BITWOR") ||
			 !StrCompare(node->addr, "OP@BITSHL") || !StrCompare(node->addr, "OP@BITSHR") ||
			 !StrCompare(node->addr, "OP@AGNREM") || !StrCompare(node->addr, "OP@AGNAND") ||
			 !StrCompare(node->addr, "OP@AGNXOR") || !StrCompare(node->addr, "OP@ASGNOR") ||
			 !StrCompare(node->addr, "OP@AGNSHL") || !StrCompare(node->addr, "OP@AGNSHR"))) {
			Error("integer-only operator used with complex operands", node);
			return false;
		}
		if (!StrCompare(node->addr, "OP@ASSIGN") ||
			!StrCompare(node->addr, "OP@AGNSUM") ||
			!StrCompare(node->addr, "OP@AGNDIF") ||
			!StrCompare(node->addr, "OP@AGNPRO") ||
			!StrCompare(node->addr, "OP@AGNQUO") ||
			!StrCompare(node->addr, "OP@AGNREM") ||
			!StrCompare(node->addr, "OP@AGNSHL") ||
			!StrCompare(node->addr, "OP@AGNSHR") ||
			!StrCompare(node->addr, "OP@AGNAND") ||
			!StrCompare(node->addr, "OP@AGNXOR") ||
			!StrCompare(node->addr, "OP@ASGNOR")) {
			type = left_type;
			return true;
		}
		if (!StrCompare(node->addr, "OP@COMMA")) {
			for (uni::Nnode* operand = right->next; operand; operand = operand->next)
				if (!ResolveExpressionType(operand, right_type)) return false;
			type = right_type;
			return true;
		}
		if (!StrCompare(node->addr, "OP@ARIADD") ||
			!StrCompare(node->addr, "OP@ARISUB")) {
			if (left_type.IsArray() || left_type.IsFunction())
				left_type = left_type.DecayType();
			if (right_type.IsArray() || right_type.IsFunction())
				right_type = right_type.DecayType();
			bool subtract = !StrCompare(node->addr, "OP@ARISUB");
			if (subtract && left_type.IsPointer() && right_type.IsPointer())
				return PointerDifferenceType(left_type, right_type, type, node);
			if (left_type.IsPointer() && right_type.IsInteger()) {
				type = left_type;
				return true;
			}
			if (!subtract && left_type.IsInteger() && right_type.IsPointer()) {
				type = right_type;
				return true;
			}
		}
		if (!left_type.IsArithmetic() || !right_type.IsArithmetic()) return false;
		type = CommonArithmeticType(left_type, right_type);
		return true;
	}

	stdsint FunctionBuilder::SizeOf(const FrontendCType& type) const {
			stduint bits = type_info->SizeBits(type, *target);
			return bits ? (stdsint)(bits / target->char_bits) : 0;
	}

	LoweredValue FunctionBuilder::LowerSizeof(uni::Nnode* operand) {
		if (IsBitFieldDesignator(operand))
			return Error("sizeof cannot be applied to a bit-field", operand);
		// C99 6.5.3.2 constraints also apply inside unevaluated sizeof expressions.
		if (!CheckRegisterAddresses(operand)) return LoweredValue();
		FrontendCType operand_type;
		bool is_type_name = frontend_c_detail::ParseTypeName(operand, operand_type,
			*target, *type_info);
		if (!is_type_name && !ResolveExpressionType(operand, operand_type))
			return Error("invalid sizeof operand", operand);
		if (operand_type.IsVoid()) return Error("sizeof cannot be applied to void", operand);
		if (operand_type.IsArray() && operand_type.HasVariablyModifiedType()) {
			if (!is_type_name) {
				LoweredValue lowered = LowerExpression(operand);
				if (!lowered.valid) return lowered;
				if (lowered.runtime_shape_id &&
					lowered.runtime_shape_id <= runtime_array_shapes.Count() &&
					lowered.runtime_dimension < runtime_array_shapes[
						lowered.runtime_shape_id - 1].size_count) {
					FrontendCType result_type = SizeType();
					return { RuntimeArraySize(lowered.runtime_shape_id,
						lowered.runtime_dimension), true, result_type, false };
				}
				return Error("runtime array shape is unavailable", operand);
			}
			return LowerRuntimeTypeSize(operand_type, operand);
		}
		stdsint size = SizeOf(operand_type);
		if (!size) return Error("sizeof requires a complete object type", operand);
		FrontendCType result_type = SizeType();
		return { EmitConst(size, result_type), true,
			result_type, false };
	}

	LoweredValue FunctionBuilder::LowerCast(uni::Nnode* node, uni::Nnode* operand) {
		const FrontendCType* destination = type_info->Find(node);
		if (!destination || !operand || operand->next)
			return Error("invalid cast expression", node);
		LoweredValue lowered = LowerExpression(operand);
		if (!lowered.valid) return lowered;
		if (destination->IsVoid()) {
			lowered.type = *destination;
			lowered.is_lvalue = false;
			return lowered;
		}
		lowered = ToRValue(lowered, operand);
		if (!lowered.valid) return lowered;
		if (destination->IsArithmetic() && lowered.type.IsArithmetic())
			return ConvertArithmetic(lowered, *destination, operand);
		if (destination->IsPointer() && lowered.type.IsPointer()) {
			lowered.type = *destination;
			return lowered;
		}
		if (destination->IsPointer() && lowered.type.IsInteger()) {
			FrontendCType pointer_integer =
				PointerIntegerType(lowered.type.is_signed);
			lowered = ConvertInteger(lowered, pointer_integer, operand);
			if (!lowered.valid) return lowered;
			Value value = EmitConversion(Opcode::IntToPtr,
				Type::Ptr, lowered.value);
			return { value, true, *destination, false, 1 };
		}
		if (destination->IsInteger() && lowered.type.IsPointer()) {
			Value value = EmitConversion(Opcode::PtrToInt,
				CloverType(*destination), lowered.value);
			return { value, true, *destination, false };
		}
		return Error("cast requires scalar operands", node);
	}

}
