// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Record Types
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
#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace uni::lango::frontend_cpp_internal {

FrontendCType Type::CArithmeticType() const {
	FrontendCType result;
	result.is_signed = !is_unsigned;
	result.bit_field_width = bit_field_width;
	if (kind == TypeKind::VaList) {
		result.is_va_list = true;
		result.scalar_kind = FrontendCScalarKind::VaList;
	}
	else if (kind == TypeKind::Float) result.scalar_kind = FrontendCScalarKind::Float;
	else if (kind == TypeKind::Double) result.scalar_kind = FrontendCScalarKind::Double;
	else if (kind == TypeKind::LongDouble) result.scalar_kind = FrontendCScalarKind::LongDouble;
	else if (kind == TypeKind::Bool) {
		result.integer_rank = FrontendCIntegerRank::Bool;
		result.is_signed = false;
	}
	else switch (integer_rank) {
	case IntegerRank::Char: result.integer_rank = FrontendCIntegerRank::Char; break;
	case IntegerRank::Short: result.integer_rank = FrontendCIntegerRank::Short; break;
	case IntegerRank::Int: result.integer_rank = FrontendCIntegerRank::Int; break;
	case IntegerRank::Long: result.integer_rank = FrontendCIntegerRank::Long; break;
	case IntegerRank::LongLong: result.integer_rank = FrontendCIntegerRank::LongLong; break;
	}
	return result;
}

Type Type::FromCArithmeticType(const FrontendCType& type) {
	Type result;
	if (type.scalar_kind == FrontendCScalarKind::Float ||
		type.scalar_kind == FrontendCScalarKind::Double ||
		type.scalar_kind == FrontendCScalarKind::LongDouble) {
		result.kind = type.scalar_kind == FrontendCScalarKind::Float ? TypeKind::Float :
			type.scalar_kind == FrontendCScalarKind::Double ? TypeKind::Double : TypeKind::LongDouble;
		return result;
	}
	result.is_unsigned = !type.is_signed;
	switch (type.integer_rank) {
	case FrontendCIntegerRank::Bool: result.kind = TypeKind::Bool; break;
	case FrontendCIntegerRank::Char: result.integer_rank = IntegerRank::Char; break;
	case FrontendCIntegerRank::Short: result.integer_rank = IntegerRank::Short; break;
	case FrontendCIntegerRank::Int: result.integer_rank = IntegerRank::Int; break;
	case FrontendCIntegerRank::Long: result.integer_rank = IntegerRank::Long; break;
	case FrontendCIntegerRank::LongLong: result.integer_rank = IntegerRank::LongLong; break;
	}
	return result;
}

bool Type::CanConvertPointerTo(const Type& destination) const {
	if (!IsPointer() || !destination.IsPointer()) return false;
	Type source_object, target_object;
	RemovePointer(source_object);
	destination.RemovePointer(target_object);
	// C++17 [conv.ptr]: object pointers convert to cv void*, not in the reverse direction.
	if (target_object.IsVoid()) {
		if (source_object.IsFunction()) return false;
		return (!source_object.IsConst() || target_object.IsConst()) &&
			(!source_object.IsVolatile() || target_object.IsVolatile());
	}
	if (layers.Count() != destination.layers.Count()) return false;
	Type unqualified = *this, target_unqualified = destination;
	stduint function_end = 0;
	for (stduint index = 0; index < layers.Count(); index++)
		if (layers.begin()[index].kind == TypeLayerKind::Function) function_end = index + 1;
	if (!function_end) unqualified.is_const = target_unqualified.is_const = false;
	if (!function_end) unqualified.is_volatile = target_unqualified.is_volatile = false;
	for (stduint index = function_end; index < layers.Count(); index++) {
		unqualified.layers[index].is_const = false;
		target_unqualified.layers[index].is_const = false;
		unqualified.layers[index].is_volatile = target_unqualified.layers[index].is_volatile = false;
	}
	if (!unqualified.IsSame(target_unqualified)) return false;
	// C++17 [conv.qual]: adding deep const requires const at every intervening pointer.
	for (stduint level = function_end; level < layers.Count(); level++) {
		bool source_const = level ? layers.begin()[level - 1].is_const : is_const;
		bool target_const = level ? destination.layers.begin()[level - 1].is_const :
			destination.is_const;
		bool source_volatile = level ? layers.begin()[level - 1].is_volatile : is_volatile;
		bool target_volatile = level ? destination.layers.begin()[level - 1].is_volatile : destination.is_volatile;
		if ((source_const && !target_const) || (source_volatile && !target_volatile)) return false;
		if ((!source_const && target_const) || (!source_volatile && target_volatile))
			for (stduint inner = level; inner + 1 < layers.Count(); inner++)
				if (destination.layers.begin()[inner].kind == TypeLayerKind::Pointer &&
					!destination.layers.begin()[inner].is_const) return false;
	}
	return true;
}

stdint Parser::FindRecord(const char* name, stduint namespace_id, stduint owner_record_id) const {
	stduint count = !owner_record_id && restrict_template_lookup && active_record_lookup_limit < records.Count() ?
		active_record_lookup_limit : records.Count();
	for (stduint index = count; index; index--) {
		const RecordSymbol& record = records.begin()[index - 1];
		if (!record.is_unnamed && !record.is_template_instance && record.namespace_id == namespace_id &&
			record.owner_record_id == owner_record_id &&
			!StrCompare(record.source_name.reference(), name)) return (stdint)(index - 1);
	}
	return -1;
}

stdint Parser::FindRecord(const char* name) const {
	NameLookup found = LookupName(name);
	return found.kind == NameKind::Record ? (stdint)found.index : -1;
}

bool Parser::IsTypeStart() {
	if (Is("typename") || Is("const") || Is("volatile") || Is("auto") || Is("void") || Is("bool") || Is("char") || Is("short") ||
		Is("int") || Is("long") || Is("signed") || Is("unsigned") ||
		Is("float") || Is("double") || Is("struct") ||
		Is("class") || Is("union") || Is("enum") || Is("para_list"))
		return true;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		stduint saved_position = position;
		bool qualified = MatchScopeResolution();
		stduint namespace_id = qualified ? 0 : CurrentNamespace();
		for (;;) {
			const frontend_c_preprocessor::Token* component_token = Current();
			if (!component_token || component_token->kind !=
				frontend_c_preprocessor::TokenKind::Identifier) break;
			uni::String component = component_token->spelling;
			position++;
			if (MatchScopeResolution()) {
				NameLookup target = qualified ? LookupName(component.reference(), namespace_id) :
					LookupName(component.reference());
				if (target.kind != NameKind::Namespace) break;
				namespace_id = target.index;
				qualified = true;
				continue;
			}
			if (FindRecordTemplate(component.reference(), namespace_id) >= 0) {
				position = saved_position;
				return true;
			}
			if (Is("<")) for (stduint index = 0; index < alias_templates.Count(); index++) {
				const AliasTemplateSymbol& alias = alias_templates.begin()[index];
				if (alias.namespace_id == namespace_id &&
					!StrCompare(alias.source_name.reference(), component.reference()) &&
					(!restrict_template_lookup || index < active_alias_template_lookup_limit)) {
					position = saved_position;
					return true;
				}
			}
			if (!qualified) {
				for (stduint enclosing = CurrentNamespace(); enclosing;
					enclosing = namespaces.begin()[enclosing].parent)
					for (stduint index = 0; index < alias_templates.Count(); index++) {
						const AliasTemplateSymbol& alias = alias_templates.begin()[index];
						if (alias.namespace_id == enclosing &&
							!StrCompare(alias.source_name.reference(), component.reference()) &&
							(!restrict_template_lookup || index < active_alias_template_lookup_limit)) {
							position = saved_position;
							return true;
						}
					}
			}
			break;
		}
		position = saved_position;
	}
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier)
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (!parameter.is_value && !StrCompare(parameter.name.reference(), Current()->spelling.reference()))
				return true;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		uni::String template_name = Current()->spelling;
		if (FindRecordTemplate(template_name.reference(), CurrentNamespace()) >= 0)
			return true;
	}
	stduint saved_position = position;
	bool qualified = MatchScopeResolution(), found = false;
	stduint namespace_id = qualified ? 0 : CurrentNamespace(), record_id = 0;
	for (;;) {
		const frontend_c_preprocessor::Token* token = Current();
		if (!token || token->kind != frontend_c_preprocessor::TokenKind::Identifier) break;
		uni::String component = token->spelling;
		position++;
		NameLookup result = record_id ? LookupRecordName(component.reference(), record_id) :
			qualified ? LookupName(component.reference(), namespace_id) : LookupName(component.reference());
		if (!MatchScopeResolution()) {
			found = AliasType(result) || result.kind == NameKind::Record ||
				result.kind == NameKind::Ambiguous || result.kind == NameKind::LookupFailure;
			break;
		}
		if (result.kind == NameKind::Ambiguous || result.kind == NameKind::LookupFailure) {
			found = true;
			break;
		}
		const Type* alias = AliasType(result);
		if (alias && alias->IsRecord()) {
			result.kind = NameKind::Record;
			result.index = alias->record_id - 1;
		}
		if (result.kind == NameKind::Namespace) namespace_id = result.index;
		else if (result.kind == NameKind::Record) record_id = result.index + 1;
		else break;
		qualified = true;
	}
	position = saved_position;
	return found;
}

bool Parser::BuildRecordName(RecordSymbol& record) {
	if (record.is_unnamed) {
		// Clover type identity does not depend on a later typedef or its ABI spelling.
		record.ir_name = "cpp.record.unnamed.";
		char digits[32];
		stduint count = 0, index = records.Count();
		do { digits[count++] = (char)('0' + index % 10); index /= 10; } while (index);
		while (count) record.ir_name << digits[--count];
		return true;
	}
	if (record.owner_record_id) {
		record.ir_name = records[record.owner_record_id - 1].ir_name;
		record.ir_name << '.';
		char digits[32];
		stduint count = 0, length = record.source_name.getByteCount();
		do { digits[count++] = (char)('0' + length % 10); length /= 10; } while (length);
		while (count) record.ir_name << digits[--count];
		record.ir_name += record.source_name;
		return true;
	}
	uni::Vector<uni::String> path;
	for (stduint namespace_id = record.namespace_id; namespace_id;
		namespace_id = namespaces[namespace_id].parent)
		if (!path.Append(namespaces[namespace_id].name))
			return Error("not enough memory while naming record", DiagnosticStage::Lowering);
	record.ir_name = "cpp.record.";
	if (record.namespace_id) record.ir_name << 'N';
	// Encode enclosing namespaces from outermost to innermost, then the type name.
	for (stduint index = path.Count(); index; index--) {
		const uni::String& component = path[index - 1];
		char digits[32];
		stduint count = 0, length = component.getByteCount();
		do { digits[count++] = (char)('0' + length % 10); length /= 10; } while (length);
		while (count) record.ir_name << digits[--count];
		record.ir_name += component;
	}
	char digits[32];
	stduint count = 0, length = record.source_name.getByteCount();
	do { digits[count++] = (char)('0' + length % 10); length /= 10; } while (length);
	while (count) record.ir_name << digits[--count];
	record.ir_name += record.source_name;
	if (record.namespace_id) record.ir_name << 'E';
	return true;
}

clover::TypeReference Parser::CloverObjectType(const Type& type) const {
	clover::TypeReference result;
	stduint pointer_end = 0;
	for (stduint index = 0; index < type.layers.Count(); index++)
		if (type.layers.begin()[index].kind == TypeLayerKind::Pointer ||
			type.layers.begin()[index].kind == TypeLayerKind::LValueReference)
			pointer_end = index + 1;
	if (pointer_end) result.scalar = clover::Type::Ptr;
	else if (type.kind == TypeKind::Record && type.record_id && type.record_id <= records.Count())
		result.defined_name = records.begin()[type.record_id - 1].ir_name;
	else if (type.kind == TypeKind::Bool) result.scalar = clover::Type::I8;
	else if (type.kind == TypeKind::Int || type.kind == TypeKind::Enum || type.kind == TypeKind::Float ||
		type.kind == TypeKind::Double || type.kind == TypeKind::LongDouble) {
		Type scalar = type;
		scalar.layers.Clear();
		result.scalar = ValueType(scalar);
	}
	// Only dimensions outside the outermost pointer describe this object's storage.
	for (stduint index = type.layers.Count(); index > pointer_end; index--) {
		const TypeLayer& layer = type.layers.begin()[index - 1];
		if (layer.kind == TypeLayerKind::Array) {
			if (result.array_depth >= clover::TypeReference::MaxArrayDepth)
				return clover::TypeReference();
			if (!result.array_depth && !layer.array_count) result.has_unsized_array = true;
			result.array_counts[result.array_depth++] = layer.array_count;
		}
	}
	if (!pointer_end && type.kind == TypeKind::VaList) {
		FrontendCTypeInfo type_info;
		clover::TypeReference cursor = clover::frontend_c_internal::CloverObjectTypeFor(
			type.CArithmeticType(), data_layout, type_info);
		if (result.array_depth + cursor.array_depth > clover::TypeReference::MaxArrayDepth)
			return clover::TypeReference();
		result.scalar = cursor.scalar;
		for (unsigned index = 0; index < cursor.array_depth; index++)
			result.array_counts[result.array_depth++] = cursor.array_counts[index];
	}
	return result;
}

stduint Parser::TypeSizeBits(const Type& type) const {
	stduint size = 0;
	if (type.kind == TypeKind::Int || (type.kind == TypeKind::Enum && type.enum_id &&
		(enums.begin()[type.enum_id - 1].defined || enums.begin()[type.enum_id - 1].fixed_underlying)))
		size = frontend_c_detail::IntegerTypeBits(type.CArithmeticType(), data_layout);
	else if (type.kind == TypeKind::Bool) size = target.byte_bits;
	else if (type.kind == TypeKind::Float) size = data_layout.float_bits;
	else if (type.kind == TypeKind::Double) size = data_layout.double_bits;
	else if (type.kind == TypeKind::LongDouble) size = data_layout.long_double_bits;
	else if (type.kind == TypeKind::VaList) {
		FrontendCTypeInfo type_info;
		size = type_info.SizeBits(type.CArithmeticType(), data_layout);
	}
	else if (type.kind == TypeKind::Record && type.record_id && type.record_id <= records.Count()) {
		const RecordSymbol& record = records.begin()[type.record_id - 1];
		if (record.complete) size = record.size_bits;
	}
	for (stduint index = 0; index < type.layers.Count(); index++) {
		const TypeLayer& layer = type.layers.begin()[index];
		if (layer.kind == TypeLayerKind::Pointer) size = target.pointer_bits;
		else if (layer.kind == TypeLayerKind::Function) size = 0;
		else if (layer.kind == TypeLayerKind::Array) {
			if (!size || !layer.array_count ||
				size > stduint(-1) / layer.array_count) {
				size = 0;
				continue;
			}
			size *= layer.array_count;
		}
	}
	return size;
}

stduint Parser::TypeAlignmentBytes(const Type& type) const {
	stduint alignment = 0;
	if (type.kind == TypeKind::Int || (type.kind == TypeKind::Enum && type.enum_id &&
		(enums.begin()[type.enum_id - 1].defined || enums.begin()[type.enum_id - 1].fixed_underlying))) {
		switch (type.integer_rank) {
		case IntegerRank::Char: alignment = data_layout.char_align_bits; break;
		case IntegerRank::Short: alignment = data_layout.short_align_bits; break;
		case IntegerRank::Int: alignment = data_layout.int_align_bits; break;
		case IntegerRank::Long: alignment = data_layout.long_align_bits; break;
		case IntegerRank::LongLong: alignment = data_layout.long_long_align_bits; break;
		}
		alignment /= target.byte_bits;
	}
	else if (type.kind == TypeKind::Bool) alignment = 1;
	else if (type.kind == TypeKind::Float) alignment = data_layout.float_align_bits / target.byte_bits;
	else if (type.kind == TypeKind::Double) alignment = data_layout.double_align_bits / target.byte_bits;
	else if (type.kind == TypeKind::LongDouble) alignment = data_layout.long_double_align_bits / target.byte_bits;
	else if (type.kind == TypeKind::VaList) {
		FrontendCTypeInfo type_info;
		alignment = type_info.AlignBits(type.CArithmeticType(), data_layout) / target.byte_bits;
	}
	else if (type.kind == TypeKind::Record && type.record_id && type.record_id <= records.Count()) {
		const RecordSymbol& record = records.begin()[type.record_id - 1];
		if (record.complete) alignment = record.alignment_bits / target.byte_bits;
	}
	for (stduint index = 0; index < type.layers.Count(); index++) {
		if (type.layers.begin()[index].kind == TypeLayerKind::Pointer)
			alignment = target.pointer_bits / target.byte_bits;
		else if (type.layers.begin()[index].kind == TypeLayerKind::Function) alignment = 0;
	}
	return alignment;
}

clover::Type Parser::ValueType(const Type& type) const {
	if (type.IsReference()) return clover::Type::Ptr;
	if (type.IsPointer()) return clover::Type::Ptr;
	if (type.IsVaList()) return clover::frontend_c_internal::CloverTypeFor(type.CArithmeticType(), data_layout);
	if (type.layers.Count()) return clover::Type::Void;
	if (type.kind == TypeKind::Int || type.kind == TypeKind::Enum) {
		switch (frontend_c_detail::IntegerTypeBits(type.CArithmeticType(), data_layout)) {
		case 8: return clover::Type::I8;
		case 16: return clover::Type::I16;
		case 32: return clover::Type::I32;
		case 64: return clover::Type::I64;
		}
	}
	if (type.kind == TypeKind::Bool) return clover::Type::I1;
	if (type.kind == TypeKind::Float) return clover::Type::F32;
	if (type.kind == TypeKind::Double) return clover::Type::F64;
	if (type.kind == TypeKind::LongDouble) return clover::Type::F128;
	return clover::Type::Void;
}

Type Parser::ABIType(const Type& type) const {
	if (type.IsReference()) {
		Type referred;
		if (!type.RemoveReference(referred) || !referred.AddPointer()) return Type();
		return referred;
	}
	if (!type.IsInteger() ||
		frontend_c_detail::IntegerTypeBits(type.CArithmeticType(), data_layout) >= data_layout.int_bits)
		return type;
	// Extend narrow scalar boundaries explicitly; object layout and C++ type identity stay unchanged.
	Type result;
	result.is_unsigned = type.kind == TypeKind::Bool || type.is_unsigned;
	return result;
}

bool Parser::CheckObjectType(const Type& type) {
	return TypeSizeBits(type) && TypeAlignmentBytes(type) ? true :
		Error("object requires a complete supported type", DiagnosticStage::Semantic);
}

bool Parser::CheckObjectMaterialization(const Type& type) {
	Type object_type = type;
	while (object_type.IsArray())
		if (!object_type.RemoveArray(object_type)) return false;
	if (!object_type.IsRecord() || object_type.record_id > records.Count()) return true;
	const RecordSymbol& record = records[object_type.record_id - 1];
	if (record.is_abstract)
		return Error("cannot create an object of an abstract class", DiagnosticStage::Semantic);
	return true;
}

bool Parser::IsDerivedFrom(stduint derived_record_id, stduint base_record_id) const {
	if (!derived_record_id || !base_record_id || derived_record_id > records.Count() ||
		base_record_id > records.Count() || derived_record_id == base_record_id) return false;
	for (unsigned depth = 0; depth < 128 && derived_record_id <= records.Count(); depth++) {
		const RecordSymbol& derived = records.begin()[derived_record_id - 1];
		if (derived.bases.Count() != 1) return false;
		derived_record_id = derived.bases.begin()[0].record_id;
		if (derived_record_id == base_record_id) return true;
	}
	return false;
}

bool Parser::ParseRecordBases(stduint record_id) {
	if (!Match(":")) return true;
	if (records[record_id - 1].kind == RecordKind::Union)
		return Error("union cannot have base classes", DiagnosticStage::Semantic);
	MemberAccess default_access = records[record_id - 1].kind == RecordKind::Class ?
		MemberAccess::Private : MemberAccess::Public;
	for (;;) {
		bool virtual_base = false;
		MemberAccess access = default_access;
		bool qualifiers = true;
		while (qualifiers) {
			if (Match("virtual")) virtual_base = true;
			else if (Is("public") || Is("protected") || Is("private")) {
				access = Is("public") ? MemberAccess::Public : Is("protected") ?
					MemberAccess::Protected : MemberAccess::Private;
				position++;
			}
			else qualifiers = false;
		}
		if (virtual_base)
			return Error("virtual base classes are not supported in this batch", DiagnosticStage::Semantic);
		Type base_type;
		if (!ParseType(base_type) || !base_type.IsRecord() || base_type.IsConst() || base_type.IsVolatile())
			return Error("base specifier requires an unqualified class or struct type", DiagnosticStage::Semantic);
		if (base_type.record_id == record_id)
			return Error("a record cannot derive from itself", DiagnosticStage::Semantic);
		const RecordSymbol& base = records[base_type.record_id - 1];
		if (base.kind == RecordKind::Union || !base.complete)
			return Error("base class must be a complete class or struct", DiagnosticStage::Semantic);
		for (const RecordBase& previous : records[record_id - 1].bases)
			if (previous.record_id == base_type.record_id)
				return Error("duplicate direct base class", DiagnosticStage::Semantic);
		if (records[record_id - 1].bases.Count())
			return Error("multiple base classes are not supported in this batch", DiagnosticStage::Semantic);
		RecordBase relation;
		relation.record_id = base_type.record_id;
		relation.access = access;
		if (!records[record_id - 1].bases.Append(relation))
			return Error("not enough memory while recording base class", DiagnosticStage::Semantic);
		if (!Match(",")) break;
	}
	return Is("{") ? true : Error("expected '{' after base specifier list");
}

bool Parser::FinalizeRecordVirtuals(stduint record_id) {
	RecordSymbol& record = records[record_id - 1];
	record.virtual_functions.Clear();
	for (const RecordBase& relation : record.bases) {
		const RecordSymbol& base = records[relation.record_id - 1];
		for (stduint function_index : base.virtual_functions)
			if (!record.virtual_functions.Append(function_index))
				return Error("not enough memory while inheriting virtual functions",
					DiagnosticStage::Semantic);
	}
	for (stduint function_index = 0; function_index < symbols.Count(); function_index++) {
		FunctionSymbol& function = symbols[function_index];
		if (function.owner_record_id != record_id ||
			(function.function_kind != FunctionKind::Ordinary &&
			function.function_kind != FunctionKind::Destructor))
			continue;
		stduint matched_slot = stduint(-1);
		for (stduint slot = 0; slot < record.virtual_functions.Count(); slot++) {
			stduint inherited_index = record.virtual_functions[slot] - 1;
			const FunctionSymbol& inherited = symbols[inherited_index];
			const FunctionType* inherited_signature = FunctionSignature(inherited.type);
			const FunctionType* current_signature = FunctionSignature(function.type);
			bool same_parameters = inherited_signature && current_signature &&
				inherited_signature->is_const_member == current_signature->is_const_member &&
				inherited_signature->is_variadic == current_signature->is_variadic &&
				inherited_signature->parameter_types.Count() == current_signature->parameter_types.Count();
			for (stduint parameter = 0; same_parameters &&
				parameter < inherited_signature->parameter_types.Count(); parameter++)
				same_parameters = inherited_signature->parameter_types.begin()[parameter].IsSame(
					current_signature->parameter_types.begin()[parameter]);
			bool same_name = function.function_kind == inherited.function_kind &&
				(function.function_kind == FunctionKind::Destructor ||
				!StrCompare(inherited.source_name.reference(), function.source_name.reference()));
			if (same_name && same_parameters) {
				matched_slot = slot;
				Type inherited_return, current_return;
				if (!inherited.type.RemoveFunction(inherited_return) ||
					!function.type.RemoveFunction(current_return) || !inherited_return.IsSame(current_return))
					return Error("covariant virtual return types are not supported in this batch",
						DiagnosticStage::Semantic);
				if (inherited.is_final)
					return Error("cannot override a final virtual function", DiagnosticStage::Semantic);
				function.overridden_function = inherited_index + 1;
				break;
			}
		}
		if (function.is_override && matched_slot == stduint(-1))
			return Error("member function marked override does not override a base function",
				DiagnosticStage::Semantic);
		if (function.is_final && !function.is_virtual && matched_slot == stduint(-1))
			return Error("final member function must be virtual", DiagnosticStage::Semantic);
		if (matched_slot != stduint(-1)) {
			function.is_virtual = true;
			record.virtual_functions[matched_slot] = function_index + 1;
		}
		else if (function.is_virtual) {
			if (!record.virtual_functions.Append(function_index + 1))
				return Error("not enough memory while recording virtual function",
					DiagnosticStage::Semantic);
		}
	}
	record.has_virtual_functions = record.virtual_functions.Count() != 0;
	record.is_abstract = false;
	for (stduint function_index : record.virtual_functions)
		if (symbols[function_index - 1].is_pure_virtual) {
			record.is_abstract = true;
			break;
		}
	return true;
}

bool Parser::ParseRecordDefinition(Type& type, const DeclarationSpecifiers* specifiers,
	bool defer_unnamed_members) {
	RecordKind kind = Is("union") ? RecordKind::Union : Is("class") ?
		RecordKind::Class : RecordKind::Structure;
	position++;
	QualifiedName name;
	bool unnamed = Is("{");
	if (!unnamed && !ReadQualifiedName(name)) return false;
	stduint owner = name.owner_record_id ? name.owner_record_id :
		!name.explicitly_qualified && current_method_owner && records[current_method_owner - 1].being_defined ?
		current_method_owner : 0;
	NameLookup visible = unnamed ? NameLookup() : name.explicitly_qualified ?
		LookupQualifiedName(name) :
		(Is("{") || Is(";") ? owner ? LookupRecordName(name.source_name.reference(), owner) :
		LookupDirectName(name.source_name.reference(), CurrentNamespace()) :
		LookupName(name.source_name.reference()));
	if (visible.kind == NameKind::Ambiguous)
		return Error("ambiguous record name", DiagnosticStage::Semantic);
	if (visible.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up record", DiagnosticStage::Semantic);
	if (visible.kind == NameKind::RecordTypeAlias)
		return Error("elaborated record specifier cannot name a class type alias", DiagnosticStage::Semantic);
	if (owner && (Is("{") || Is(";")) && visible.kind != NameKind::None && visible.kind != NameKind::Record)
		return Error("nested record conflicts with an existing member declaration", DiagnosticStage::Semantic);
	if (visible.kind == NameKind::TypeAlias) {
		const TypeAliasSymbol& alias = type_aliases[visible.index];
		const Type& alias_type = alias.type;
		stdint record = FindRecord(name.source_name.reference(),
			alias.namespace_id);
		if (alias.scope_depth || !alias_type.IsRecord() || alias_type.is_const || record < 0 ||
			alias_type.record_id != (stduint)record + 1)
			return Error("record name conflicts with typedef name", DiagnosticStage::Semantic);
	}
	stdint previous = unnamed ? -1 : name.explicitly_qualified ?
		FindRecord(name.source_name.reference(), name.namespace_id, owner) :
		FindRecord(name.source_name.reference(), CurrentNamespace(), owner);
	if (!Is("{") && !Is(";") && visible.kind == NameKind::Record)
		previous = (stdint)visible.index;
	// An elaborated type specifier can find a class hidden by an ordinary name.
	if (!unnamed && !owner && !name.explicitly_qualified && !Is("{") && !Is(";")) {
		stduint enclosing = CurrentNamespace();
		while (previous < 0 && enclosing) {
			enclosing = namespaces[enclosing].parent;
			previous = FindRecord(name.source_name.reference(), enclosing);
		}
	}
	if (Is("{")) {
		if (name.explicitly_qualified && (!owner || records[owner - 1].namespace_id != CurrentNamespace()))
			return Error("define the record inside its namespace", DiagnosticStage::Semantic);
		if (scope_begins.Count())
			return Error("block-scope record definitions are not supported", DiagnosticStage::Semantic);
		stduint depth = 0;
		for (stduint enclosing = owner; enclosing; enclosing = records[enclosing - 1].owner_record_id)
			if (++depth >= 128) return Error("record nesting limit exceeded", DiagnosticStage::Semantic);
	}
	if (previous < 0) {
		if (name.explicitly_qualified)
			return Error("unknown record type", DiagnosticStage::Semantic);
		if (!unnamed && !owner && FindNamespace(name.source_name.reference(), CurrentNamespace()) >= 0)
			return Error("record conflicts with namespace", DiagnosticStage::Semantic);
		RecordSymbol record;
		record.source_name = name.source_name;
		record.namespace_id = CurrentNamespace();
		record.owner_record_id = owner;
		record.kind = kind;
		record.is_unnamed = unnamed;
		if (unnamed)
			for (const RecordSymbol& previous_record : records)
				if (previous_record.is_unnamed) record.unnamed_index++;
		if (!BuildRecordName(record) || !records.Append(record))
			return Error("not enough memory while declaring record", DiagnosticStage::Semantic);
		previous = (stdint)(records.Count() - 1);
	}
	stduint record_id = (stduint)previous + 1;
	if ((records[record_id - 1].kind == RecordKind::Union) != (kind == RecordKind::Union))
		return Error("record redeclared with a different kind", DiagnosticStage::Semantic);
	if (specifiers && specifiers->is_virtual)
		return Error("virtual specifier requires a member function", DiagnosticStage::Semantic);
	type = Type();
	type.kind = TypeKind::Record;
	type.record_id = record_id;
	if (Is(":") && !ParseRecordBases(record_id)) return false;
	if (!Match("{")) {
		if (!ResolveTypeAlias({ NameKind::Record, record_id - 1 }, type)) return false;
		if (specifiers && specifiers->is_packed)
			return Error("packed requires a record definition", DiagnosticStage::Semantic);
		return true;
	}
	if (records[record_id - 1].complete || records[record_id - 1].being_defined)
		return Error("redefinition of record type", DiagnosticStage::Semantic);
	records[record_id - 1].kind = kind;
	if (specifiers) {
		records[record_id - 1].is_packed = specifiers->is_packed;
		records[record_id - 1].explicit_alignment = specifiers->alignment;
	}
	records[record_id - 1].being_defined = true;
	if (!ParseRecordMembers(record_id) || !FinalizeRecordVirtuals(record_id) ||
		!LayoutRecord(record_id)) return false;
	records[record_id - 1].being_defined = false;
	for (stduint enclosing = owner; enclosing; enclosing = records[enclosing - 1].owner_record_id)
		if (records[enclosing - 1].being_defined) return true;
	if (unnamed && defer_unnamed_members) return true;
	return AnalyzeMemberDefinitions(record_id);
}

bool Parser::ParseRecordMembers(stduint record_id) {
	struct RecordScope {
		stduint& owner;
		stduint previous;
		RecordScope(stduint& current, stduint record) : owner(current), previous(current) { owner = record; }
		~RecordScope() { owner = previous; }
	} record_scope(current_method_owner, record_id);
	MemberAccess access = records[record_id - 1].kind == RecordKind::Class ?
		MemberAccess::Private : MemberAccess::Public;
	while (!Match("}")) {
		if (!Current()) return Error("expected '}' after record body");
		if (Match(";")) continue;
		if (Is("public") || Is("protected") || Is("private")) {
			access = Is("public") ? MemberAccess::Public : Is("protected") ?
				MemberAccess::Protected : MemberAccess::Private;
			position++;
			if (!Require(":", "expected ':' after access specifier")) return false;
			continue;
		}
		if (Is("typedef")) {
			if (!ParseTypedef(record_id, access)) return false;
			continue;
		}
		if (Is("using")) {
			if (!ParseUsing(record_id, access)) return false;
			continue;
		}
		DeclarationSpecifiers specifiers;
		if (!ParseDeclarationSpecifiers(specifiers)) return false;
		if (specifiers.is_extern)
			return Error("extern is not permitted on a class member declaration", DiagnosticStage::Semantic);
		if (!records.begin()[record_id - 1].is_unnamed && Is("~")) {
			if (!ParseDestructor(record_id, access, specifiers)) return false;
			continue;
		}
		if (!records.begin()[record_id - 1].is_unnamed &&
			Is(records.begin()[record_id - 1].source_name.reference())) {
			stduint saved_position = position++;
			bool constructor = Is("(");
			position = saved_position;
			if (constructor) {
				if (specifiers.is_virtual || specifiers.is_override || specifiers.is_final)
					return Error("constructor cannot have virtual function specifiers", DiagnosticStage::Semantic);
				if (!ParseConstructor(record_id, access, specifiers)) return false;
				continue;
			}
		}
		Type base_type;
		stduint record_begin = records.Count();
		if (!ParseType(base_type, &specifiers)) return false;
		if (base_type.IsRecord() && base_type.record_id > record_begin &&
			records[base_type.record_id - 1].owner_record_id == record_id)
			records[base_type.record_id - 1].access = access;
		if (base_type.IsRecord() && Is(";")) {
			const RecordSymbol nested = records[base_type.record_id - 1];
			if (specifiers.is_static || specifiers.is_extern || specifiers.is_inline || specifiers.is_constexpr)
				return Error("record member declaration requires an object or function declarator", DiagnosticStage::Semantic);
			if (!nested.is_unnamed) { position++; continue; }
			if (base_type.record_id <= record_begin || nested.owner_record_id != record_id ||
				nested.kind == RecordKind::Class || base_type.IsConst() || base_type.IsVolatile())
				return Error("anonymous member requires an unqualified unnamed struct or union definition", DiagnosticStage::Semantic);
			if (nested.type_aliases.Count() || nested.has_constructor)
				return Error("anonymous record can contain only public data members", DiagnosticStage::Semantic);
			for (const RecordSymbol& child : records)
				if (child.owner_record_id == base_type.record_id && !child.is_unnamed)
					return Error("anonymous record cannot declare named nested types", DiagnosticStage::Semantic);
			for (const FunctionSymbol& method : symbols)
				if (method.owner_record_id == base_type.record_id)
					return Error("anonymous record cannot declare member functions", DiagnosticStage::Semantic);
			uni::Vector<stduint> pending;
			if (!pending.Append(base_type.record_id)) return Error("not enough memory for anonymous member lookup");
			for (stduint index = 0; index < pending.Count(); index++)
				for (const RecordMember& child : records[pending[index] - 1].members) {
					if (child.access != MemberAccess::Public)
						return Error("anonymous record can contain only public data members", DiagnosticStage::Semantic);
					if (child.is_anonymous_record && !pending.Append(child.type.record_id))
						return Error("not enough memory for anonymous member lookup");
					if (child.name.getByteCount() && LookupRecordName(child.name.reference(), record_id).kind != NameKind::None)
						return Error("anonymous member conflicts with an existing declaration", DiagnosticStage::Semantic);
				}
			RecordMember member;
			member.type = base_type;
			member.access = access;
			member.alignment = specifiers.alignment;
			member.is_anonymous_record = true;
			if (!records[record_id - 1].members.Append(member)) return Error("not enough memory for anonymous record member");
			position++;
			continue;
		}
		bool method_declaration = false;
		bool method_definition = false;
		for (;;) {
			RecordMember member;
			member.access = access;
			Declarator declaration;
			stduint declaration_owner = current_method_owner;
			current_method_owner = record_id;
			bool parsed = ParseDeclarator(base_type, declaration, Is(":"));
			current_method_owner = declaration_owner;
			if (!parsed) return false;
			declaration.specifiers = specifiers;
			member.type = declaration.type;
			member.name = declaration.name;
			while (Is("override") || Is("final")) {
				if (Match("override")) {
					if (declaration.specifiers.is_override)
						return Error("duplicate override specifier", DiagnosticStage::Semantic);
					declaration.specifiers.is_override = true;
				}
				else {
					if (declaration.specifiers.is_final)
						return Error("duplicate final specifier", DiagnosticStage::Semantic);
					declaration.specifiers.is_final = true;
				}
			}
			if (Match(":")) {
				if (!member.type.IsInteger())
					return Error("bit-field requires an integral or enumeration type", DiagnosticStage::Semantic);
				if (specifiers.alignment)
					return Error("alignb cannot be applied to a bit-field", DiagnosticStage::Semantic);
				Value width;
				ConstantValue constant;
				if (!ParseConstantInitializer(Type(), width, constant, true, true, false, false, true)) return false;
				member.is_bit_field = true;
				member.bit_width = (stduint)constant.bits;
				if (!member.bit_width && member.name.getByteCount())
					return Error("zero-width bit-field must be unnamed", DiagnosticStage::Semantic);
			}
			NameLookup previous_member = member.name.getByteCount() ?
				LookupRecordName(member.name.reference(), record_id) : NameLookup();
			if (previous_member.kind == NameKind::RecordTypeAlias)
				return Error("member declaration conflicts with a class type alias", DiagnosticStage::Semantic);
			if (member.type.IsFunction()) {
				if ((declaration.specifiers.is_override || declaration.specifiers.is_final) &&
					(declaration.specifiers.is_static || declaration.function_kind != FunctionKind::Ordinary))
					return Error("override and final require a non-static member function", DiagnosticStage::Semantic);
				if (declaration.specifiers.is_virtual && declaration.specifiers.is_static)
					return Error("virtual cannot be combined with static", DiagnosticStage::Semantic);
				if (previous_member.kind == NameKind::Member)
					return Error("member function conflicts with a data member", DiagnosticStage::Semantic);
				if (!StrCompare(member.name.reference(), records.begin()[record_id - 1].source_name.reference()))
					return Error("constructor cannot specify a return type", DiagnosticStage::Semantic);
				if (Is("{")) declaration.specifiers.is_inline = true;
				if (!member.name.getByteCount())
					return Error("member function requires a name", DiagnosticStage::Semantic);
				if (Is("volatile") || Is("&") || Is("&&"))
					return Error("volatile and ref-qualified member functions are not supported", DiagnosticStage::Semantic);
				if (Match("=")) {
					if (Match("0")) {
						if (!declaration.specifiers.is_virtual && !declaration.specifiers.is_override)
							return Error("pure-specifier requires a virtual member function", DiagnosticStage::Semantic);
						declaration.specifiers.is_virtual = true;
						declaration.specifiers.is_pure_virtual = true;
					}
					else if (!Require("delete", "expected delete or 0 after '=' in member function declaration")) return false;
					if (declaration.specifiers.is_pure_virtual) {
						if (!Is(";")) return Error("pure virtual member function cannot have a body");
					}
					else if (!Is(";")) return Error("expected ';' after deleted member function definition");
					if (!declaration.specifiers.is_pure_virtual) declaration.specifiers.is_deleted = true;
				}
				stduint previous_owner = current_method_owner;
				current_method_owner = record_id;
				stduint symbol_index;
				bool added = AddSymbol(member.name, member.type, symbol_index,
					true, declaration.specifiers, declaration.function_kind, declaration.operator_kind);
				current_method_owner = previous_owner;
				if (!added) return false;
				if (!RegisterDefaultArguments(declaration, symbol_index)) return false;
				symbols[symbol_index].access = access;
				if (Is("{")) {
					if (!DeferMemberDefinition(declaration, record_id)) return false;
					method_definition = true;
				}
				if (Match(","))
					return Error("multiple member functions in one declaration are not supported",
						DiagnosticStage::Semantic);
				method_declaration = true;
				break;
			}
			if (specifiers.is_static)
				return Error("static data members are not supported", DiagnosticStage::Semantic);
			if (specifiers.is_constexpr)
				return Error("constexpr requires a function or a supported constant object",
					DiagnosticStage::Semantic);
			if (member.type.IsReference())
				return Error("reference data members are not supported", DiagnosticStage::Semantic);
			if (specifiers.is_inline)
				return Error("inline specifier requires a member function",
					DiagnosticStage::Semantic);
			if (!CheckObjectType(member.type)) return false;
			if (previous_member.kind == NameKind::Member || previous_member.kind == NameKind::Function)
				return Error("duplicate data member", DiagnosticStage::Semantic);
			member.alignment = specifiers.alignment;
			for (const uni::String& alias : records[record_id - 1].referenced_aliases)
				if (!StrCompare(alias.reference(), member.name.reference()))
					return Error("data member changes the meaning of a typedef name", DiagnosticStage::Semantic);
			for (const RecordMember& previous : records[record_id - 1].members)
				if (member.name.getByteCount() && !StrCompare(previous.name.reference(), member.name.reference()))
					return Error("duplicate data member", DiagnosticStage::Semantic);
			if (!records[record_id - 1].is_unnamed &&
				!StrCompare(records[record_id - 1].source_name.reference(), member.name.reference()))
				return Error("data member has the same name as its record", DiagnosticStage::Semantic);
			if (!records[record_id - 1].members.Append(member))
				return Error("not enough memory while recording member", DiagnosticStage::Semantic);
			if (!Match(",")) break;
		}
		if (method_declaration) {
			if (!method_definition &&
				!Require(";", "expected ';' after member function declaration")) return false;
			continue;
		}
		if (!Require(";", "expected ';' after data member declaration")) return false;
	}
	return true;
}

bool Parser::CheckAggregateInitialization(const Type& type) {
	if (!CheckObjectType(type) || !type.IsRecord()) return false;
	const RecordSymbol& record = records.begin()[type.record_id - 1];
	if (record.bases.Count() || record.has_virtual_functions)
		return Error("derived or polymorphic record is not an aggregate", DiagnosticStage::Semantic);
	if (record.has_user_provided_constructor) return Error("record with a user-provided constructor is not an aggregate", DiagnosticStage::Semantic);
	// C++17 [dcl.init.aggr]: aggregate eligibility applies to every data member, including union alternatives.
	for (const RecordMember& member : record.members)
		if ((member.name.getByteCount() || member.is_anonymous_record) && member.access != MemberAccess::Public)
			return Error("aggregate initialization requires public members", DiagnosticStage::Semantic);
	return true;
}

bool Parser::LayoutRecord(stduint record_id) {
	RecordSymbol& record = records[record_id - 1];
	stduint size = 0, alignment = target.byte_bits;
	record.has_vptr = record.has_virtual_functions &&
		(!record.bases.Count() || !records[record.bases[0].record_id - 1].has_virtual_functions);
	record.vptr_offset_bits = 0;
	if (record.has_vptr) {
		size = target.pointer_bits;
		alignment = target.pointer_bits;
	}
	if (record.bases.Count()) {
		RecordBase& base = record.bases[0];
		const RecordSymbol& base_record = records[base.record_id - 1];
		stduint base_alignment = base_record.alignment_bits;
		// Clover embeds the base as a complete named type, so reserve its full size.
		stduint base_size = base_record.size_bits;
		if (record.has_vptr) {
			stduint padding = (base_alignment - size % base_alignment) % base_alignment;
			if (size > stduint(-1) - padding)
				return Error("record layout is too large", DiagnosticStage::Semantic);
			size += padding;
		}
		else size = 0;
		base.offset_bits = size;
		if (record.has_virtual_functions && !record.has_vptr && base_record.has_virtual_functions) {
			if (base.offset_bits > stduint(-1) - base_record.vptr_offset_bits)
				return Error("record layout is too large", DiagnosticStage::Semantic);
			record.vptr_offset_bits = base.offset_bits + base_record.vptr_offset_bits;
		}
		if (base_alignment > alignment) alignment = base_alignment;
		if (size > stduint(-1) - base_size)
			return Error("record layout is too large", DiagnosticStage::Semantic);
		size += base_size;
	}
	for (RecordMember& member : record.members) {
		stduint member_size = TypeSizeBits(member.type);
		stduint member_alignment = TypeAlignmentBytes(member.type) * target.byte_bits;
		if (record.is_packed) member_alignment = target.byte_bits;
		if (member.alignment) {
			if (member.alignment * target.byte_bits < member_alignment)
				return Error("alignb cannot reduce member alignment", DiagnosticStage::Semantic);
			member_alignment = member.alignment * target.byte_bits;
		}
		if (!member_size || !member_alignment)
			return Error("data member requires a complete type", DiagnosticStage::Semantic);
		stduint offset = record.kind == RecordKind::Union ? 0 : size;
		stduint padding = 0;
		if (member.is_bit_field) {
			// Match the C frontend's allocation units; C++ also permits widths exceeding the value type.
			stduint natural_alignment = TypeAlignmentBytes(member.type) * target.byte_bits;
			if (record.kind != RecordKind::Union &&
				(!member.bit_width || (!record.is_packed &&
				(offset % member_size > member_size - minof(member_size, member.bit_width)))))
				padding = (natural_alignment - offset % natural_alignment) % natural_alignment;
			member_size = member.bit_width;
			if (!member_size) member_alignment = 0;
			else if (!member.name.getByteCount()) member_alignment = target.byte_bits;
		}
		else padding = (member_alignment - offset % member_alignment) % member_alignment;
		if (member_alignment > alignment) alignment = member_alignment;
		if (offset > stduint(-1) - padding || offset + padding > stduint(-1) - member_size)
			return Error("record layout is too large", DiagnosticStage::Semantic);
		member.offset_bits = offset + padding;
		stduint end = member.offset_bits + member_size;
		if (end > size) size = end;
	}
	// ISO C++ [class.size]: a complete empty class object has nonzero size.
	if (!size) size = target.byte_bits;
	record.non_virtual_size_bits = size;
	if (record.explicit_alignment) {
		if (record.explicit_alignment * target.byte_bits < alignment)
			return Error("alignb cannot reduce record alignment", DiagnosticStage::Semantic);
		alignment = record.explicit_alignment * target.byte_bits;
	}
	stduint padding = (alignment - size % alignment) % alignment;
	if (size > stduint(-1) - padding)
		return Error("record layout is too large", DiagnosticStage::Semantic);
	record.size_bits = size + padding;
	record.alignment_bits = alignment;
	if (record.has_virtual_functions && !BuildVTableName(record_id, record.vtable_name))
		return Error("unsupported virtual table name", DiagnosticStage::Semantic);
	record.complete = true;
	return true;
}

bool Parser::AppendCloverTypeDefinition(stduint record_id) {
	const RecordSymbol& record = records[record_id - 1];
	clover::TypeDefinition definition;
	definition.name = record.ir_name;
	definition.kind = record.kind == RecordKind::Union ?
		clover::TypeDefinitionKind::Union : clover::TypeDefinitionKind::Structure;
	definition.size_bits = record.size_bits;
	definition.alignment_bits = record.alignment_bits;
	stduint occupied = 0;
	if (record.has_vptr) {
		clover::TypeMember vptr;
		vptr.type = clover::Type::Ptr;
		vptr.offset_bits = record.vptr_offset_bits;
		if (!definition.members.Append(vptr))
			return Error("not enough memory while emitting virtual pointer", DiagnosticStage::Lowering);
		occupied = record.vptr_offset_bits + target.pointer_bits;
	}
	if (record.bases.Count()) {
		const RecordBase& source = record.bases.begin()[0];
		if (source.offset_bits > occupied) {
			clover::TypeMember padding;
			padding.type.bit_width = source.offset_bits - occupied;
			padding.offset_bits = occupied;
			if (!definition.members.Append(padding))
				return Error("not enough memory while emitting base padding", DiagnosticStage::Lowering);
		}
		clover::TypeMember base;
		base.type.defined_name = records[source.record_id - 1].ir_name;
		base.offset_bits = source.offset_bits;
		if (!definition.members.Append(base))
			return Error("not enough memory while emitting base class", DiagnosticStage::Lowering);
		occupied = source.offset_bits + records[source.record_id - 1].size_bits;
	}
	for (const RecordMember& source : record.members) {
		if (source.is_bit_field && !source.bit_width) continue;
		if (record.kind != RecordKind::Union && source.offset_bits > occupied) {
			clover::TypeMember padding;
			padding.type.bit_width = source.offset_bits - occupied;
			padding.offset_bits = occupied;
			if (!definition.members.Append(padding))
				return Error("not enough memory while emitting padding", DiagnosticStage::Lowering);
		}
		clover::TypeMember member;
		member.name = source.name;
		if (source.is_bit_field) member.type.bit_width = source.bit_width;
		else member.type = CloverObjectType(source.type);
		member.offset_bits = source.offset_bits;
		if (!definition.members.Append(member))
			return Error("not enough memory while emitting member", DiagnosticStage::Lowering);
		stduint end = source.offset_bits + (source.is_bit_field ? source.bit_width : TypeSizeBits(source.type));
		if (end > occupied) occupied = end;
	}
	if (occupied < record.size_bits) {
		clover::TypeMember padding;
		padding.type.bit_width = record.kind == RecordKind::Union ?
			record.size_bits : record.size_bits - occupied;
		padding.offset_bits = record.kind == RecordKind::Union ? 0 : occupied;
		if (!definition.members.Append(padding))
			return Error("not enough memory while emitting padding", DiagnosticStage::Lowering);
	}
	return generated.type_definitions.Append(definition) ? true :
		Error("not enough memory while emitting record type", DiagnosticStage::Lowering);
}

bool Parser::AppendCloverVTable(stduint record_id) {
	const RecordSymbol& record = records[record_id - 1];
	if (!record.has_virtual_functions) return true;
	clover::Global global;
	global.name = record.vtable_name;
	global.type = clover::Type::Ptr;
	global.type.array_depth = 1;
	global.type.array_counts[0] = record.virtual_functions.Count() + 2;
	global.alignment = target.pointer_bits / target.byte_bits;
	global.is_read_only = true;
	global.linkage = clover::Linkage::External;
	global.binding = clover::SymbolBinding::Weak;
	clover::GlobalInitializerFragment offset_to_top;
	offset_to_top.type = target.pointer_bits == 32 ? clover::Type::I32 : clover::Type::I64;
	if (!global.initializer_fragments.Append(offset_to_top))
		return Error("not enough memory while emitting virtual table prefix", DiagnosticStage::Lowering);
	clover::GlobalInitializerFragment type_info;
	type_info.offset = target.pointer_bits / target.byte_bits;
	type_info.type = clover::Type::Ptr;
	if (!global.initializer_fragments.Append(type_info))
		return Error("not enough memory while emitting virtual table prefix", DiagnosticStage::Lowering);
	for (stduint slot = 0; slot < record.virtual_functions.Count(); slot++) {
		stduint function_index = record.virtual_functions.begin()[slot] - 1;
		if (function_index >= symbols.Count())
			return Error("virtual table contains an invalid function", DiagnosticStage::Lowering);
		clover::GlobalInitializerFragment entry;
		entry.offset = (slot + 2) * (target.pointer_bits / target.byte_bits);
		entry.type = clover::Type::Ptr;
		if (!symbols[function_index].is_pure_virtual)
			entry.initializer_symbol = symbols[function_index].linkage_name;
		if (!global.initializer_fragments.Append(entry))
			return Error("not enough memory while emitting virtual table entry", DiagnosticStage::Lowering);
	}
	return generated.globals.Append(global) ? true :
		Error("not enough memory while emitting virtual table", DiagnosticStage::Lowering);
}

}
