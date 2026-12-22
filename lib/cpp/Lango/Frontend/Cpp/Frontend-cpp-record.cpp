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

namespace uni::lango::frontend_cpp_internal {

FrontendCType Type::CArithmeticType() const {
	FrontendCType result;
	result.is_signed = !is_unsigned;
	if (kind == TypeKind::Float) result.scalar_kind = FrontendCScalarKind::Float;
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
		bool source_const = source_object.IsPointer() ?
			source_object.layers.begin()[source_object.layers.Count() - 1].is_const :
			source_object.is_const;
		return !source_const || target_object.is_const;
	}
	if (layers.Count() != destination.layers.Count()) return false;
	Type unqualified = *this, target_unqualified = destination;
	unqualified.is_const = target_unqualified.is_const = false;
	for (stduint index = 0; index < layers.Count(); index++) {
		unqualified.layers[index].is_const = false;
		target_unqualified.layers[index].is_const = false;
	}
	if (!unqualified.IsSame(target_unqualified)) return false;
	// C++17 [conv.qual]: adding deep const requires const at every intervening pointer.
	for (stduint level = 0; level < layers.Count(); level++) {
		bool source_const = level ? layers.begin()[level - 1].is_const : is_const;
		bool target_const = level ? destination.layers.begin()[level - 1].is_const :
			destination.is_const;
		if (source_const && !target_const) return false;
		if (!source_const && target_const)
			for (stduint inner = level; inner + 1 < layers.Count(); inner++)
				if (destination.layers.begin()[inner].kind == TypeLayerKind::Pointer &&
					!destination.layers.begin()[inner].is_const) return false;
	}
	return true;
}

stdint Parser::FindRecord(const char* name, stduint namespace_id) const {
	stduint count = restrict_template_lookup && active_record_lookup_limit < records.Count() ?
		active_record_lookup_limit : records.Count();
	for (stduint index = count; index; index--) {
		const RecordSymbol& record = records.begin()[index - 1];
		if (record.namespace_id == namespace_id &&
			!StrCompare(record.source_name.reference(), name)) return (stdint)(index - 1);
	}
	return -1;
}

stdint Parser::FindRecord(const char* name) const {
	NameLookup found = LookupName(name);
	return found.kind == NameKind::Record ? (stdint)found.index : -1;
}

bool Parser::IsTypeStart() {
	if (Is("const") || Is("void") || Is("bool") || Is("char") || Is("short") ||
		Is("int") || Is("long") || Is("signed") || Is("unsigned") ||
		Is("float") || Is("double") || Is("struct") ||
		Is("class") || Is("union"))
		return true;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier)
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (!StrCompare(parameter.name.reference(), Current()->spelling.reference()))
				return true;
	stduint saved_position = position;
	bool qualified = MatchScopeResolution();
	stduint namespace_id = qualified ? 0 : CurrentNamespace();
	bool first = true;
	bool found = false;
	for (;;) {
		const frontend_c_preprocessor::Token* token = Current();
		if (!token || token->kind != frontend_c_preprocessor::TokenKind::Identifier) break;
		uni::String component = token->spelling;
		position++;
		if (!MatchScopeResolution()) {
			NameLookup result = qualified ? LookupName(component.reference(), namespace_id) :
				LookupName(component.reference());
			found = result.kind == NameKind::TypeAlias || result.kind == NameKind::Record;
			if (result.kind == NameKind::Ambiguous || result.kind == NameKind::LookupFailure) found = true;
			break;
		}
		NameLookup qualifier = first && !qualified ? LookupName(component.reference()) :
			LookupName(component.reference(), namespace_id);
		if (qualifier.kind == NameKind::Ambiguous || qualifier.kind == NameKind::LookupFailure) {
			found = true;
			break;
		}
		if (qualifier.kind != NameKind::Namespace) break;
		namespace_id = qualifier.index;
		qualified = true;
		first = false;
	}
	position = saved_position;
	return found;
}

bool Parser::BuildRecordName(RecordSymbol& record) {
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
		if (type.layers.begin()[index].kind == TypeLayerKind::Pointer)
			pointer_end = index + 1;
	if (pointer_end) result.scalar = clover::Type::Ptr;
	else if (type.kind == TypeKind::Record && type.record_id && type.record_id <= records.Count())
		result.defined_name = records.begin()[type.record_id - 1].ir_name;
	else if (type.kind == TypeKind::Bool) result.scalar = clover::Type::I8;
	else if (type.kind == TypeKind::Int || type.kind == TypeKind::Float ||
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
			result.array_counts[result.array_depth++] = layer.array_count;
		}
	}
	return result;
}

stduint Parser::TypeSizeBits(const Type& type) const {
	if (type.IsReference()) return target.pointer_bits;
	stduint size = 0;
	if (type.kind == TypeKind::Int)
		size = frontend_c_detail::IntegerTypeBits(type.CArithmeticType(), data_layout);
	else if (type.kind == TypeKind::Bool) size = target.byte_bits;
	else if (type.kind == TypeKind::Float) size = data_layout.float_bits;
	else if (type.kind == TypeKind::Double) size = data_layout.double_bits;
	else if (type.kind == TypeKind::LongDouble) size = data_layout.long_double_bits;
	else if (type.kind == TypeKind::Record && type.record_id && type.record_id <= records.Count()) {
		const RecordSymbol& record = records.begin()[type.record_id - 1];
		if (record.complete) size = record.size_bits;
	}
	for (stduint index = 0; index < type.layers.Count(); index++) {
		const TypeLayer& layer = type.layers.begin()[index];
		if (layer.kind == TypeLayerKind::Pointer) size = target.pointer_bits;
		else if (layer.kind == TypeLayerKind::Function) size = 0;
		else {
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
	if (type.IsReference()) return target.pointer_bits / target.byte_bits;
	stduint alignment = 0;
	if (type.kind == TypeKind::Int) {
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
	if (type.layers.Count()) return clover::Type::Void;
	if (type.kind == TypeKind::Int) {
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

bool Parser::ParseRecordDefinition(Type& type) {
	RecordKind kind = Is("union") ? RecordKind::Union : Is("class") ?
		RecordKind::Class : RecordKind::Structure;
	position++;
	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	NameLookup visible = name.explicitly_qualified ?
		LookupName(name.source_name.reference(), name.namespace_id) :
		(Is("{") || Is(";") ? LookupDirectName(name.source_name.reference(), CurrentNamespace()) :
		LookupName(name.source_name.reference()));
	if (visible.kind == NameKind::Ambiguous)
		return Error("ambiguous record name", DiagnosticStage::Semantic);
	if (visible.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up record", DiagnosticStage::Semantic);
	if (visible.kind == NameKind::TypeAlias) {
		const TypeAliasSymbol& alias = type_aliases[visible.index];
		const Type& alias_type = alias.type;
		stdint record = FindRecord(name.source_name.reference(),
			alias.namespace_id);
		if (alias.scope_depth || !alias_type.IsRecord() || alias_type.is_const || record < 0 ||
			alias_type.record_id != (stduint)record + 1)
			return Error("record name conflicts with typedef name", DiagnosticStage::Semantic);
	}
	stdint previous = name.explicitly_qualified ?
		FindRecord(name.source_name.reference(), name.namespace_id) :
		FindRecord(name.source_name.reference(), CurrentNamespace());
	if (!Is("{") && !Is(";") && visible.kind == NameKind::Record)
		previous = (stdint)visible.index;
	// An elaborated type specifier can find a class hidden by an ordinary name.
	if (!name.explicitly_qualified && !Is("{") && !Is(";")) {
		stduint enclosing = CurrentNamespace();
		while (previous < 0 && enclosing) {
			enclosing = namespaces[enclosing].parent;
			previous = FindRecord(name.source_name.reference(), enclosing);
		}
	}
	if (Is("{")) {
		if (name.explicitly_qualified)
			return Error("define the record inside its namespace", DiagnosticStage::Semantic);
		if (scope_begins.Count())
			return Error("block-scope record definitions are not supported", DiagnosticStage::Semantic);
		for (const RecordSymbol& record : records)
			if (record.being_defined)
				return Error("nested record definitions are not supported", DiagnosticStage::Semantic);
	}
	if (previous < 0) {
		if (name.explicitly_qualified)
			return Error("unknown record type", DiagnosticStage::Semantic);
		if (FindNamespace(name.source_name.reference(), CurrentNamespace()) >= 0)
			return Error("record conflicts with namespace", DiagnosticStage::Semantic);
		RecordSymbol record;
		record.source_name = name.source_name;
		record.namespace_id = CurrentNamespace();
		record.kind = kind;
		if (!BuildRecordName(record) || !records.Append(record))
			return Error("not enough memory while declaring record", DiagnosticStage::Semantic);
		previous = (stdint)(records.Count() - 1);
	}
	stduint record_id = (stduint)previous + 1;
	if ((records[record_id - 1].kind == RecordKind::Union) != (kind == RecordKind::Union))
		return Error("record redeclared with a different kind", DiagnosticStage::Semantic);
	type = Type();
	type.kind = TypeKind::Record;
	type.record_id = record_id;
	if (!Match("{")) return true;
	if (records[record_id - 1].complete || records[record_id - 1].being_defined)
		return Error("redefinition of record type", DiagnosticStage::Semantic);
	records[record_id - 1].kind = kind;
	records[record_id - 1].being_defined = true;
	if (!ParseRecordMembers(record_id) || !LayoutRecord(record_id)) return false;
	records[record_id - 1].being_defined = false;
	return true;
}

bool Parser::ParseRecordMembers(stduint record_id) {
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
		DeclarationSpecifiers specifiers;
		if (!ParseDeclarationSpecifiers(specifiers)) return false;
		if (Is("virtual"))
			return Error("virtual member functions are not supported", DiagnosticStage::Semantic);
		if (Is("typedef"))
			return Error("class-scope typedef declarations are not supported", DiagnosticStage::Semantic);
		if (Is("using"))
			return Error("class-scope using declarations are not supported", DiagnosticStage::Semantic);
		Type base_type;
		if (!ParseType(base_type)) return false;
		bool method_declaration = false;
		bool method_definition = false;
		for (;;) {
			RecordMember member;
			member.access = access;
			Declarator declaration;
			if (!ParseDeclarator(base_type, declaration)) return false;
			declaration.specifiers = specifiers;
			member.type = declaration.type;
			member.name = declaration.name;
			if (member.type.IsFunction()) {
				if (Is("{")) declaration.specifiers.is_inline = true;
				if (!member.name.getByteCount())
					return Error("member function requires a name", DiagnosticStage::Semantic);
				if (Is("const") || Is("volatile") || Is("&") || Is("&&"))
					return Error("qualified member functions are not supported", DiagnosticStage::Semantic);
				if (Match("="))
					return Error("pure virtual functions are not supported", DiagnosticStage::Semantic);
				stduint previous_owner = current_method_owner;
				current_method_owner = record_id;
				stduint symbol_index;
				bool added = AddSymbol(member.name, member.type, symbol_index,
					true, declaration.specifiers);
				current_method_owner = previous_owner;
				if (!added) return false;
				symbols[symbol_index].access = access;
				if (Is("{")) {
					stduint previous_owner = current_method_owner;
					current_method_owner = record_id;
					bool defined = ParseFunction(declaration);
					current_method_owner = previous_owner;
					if (!defined) return false;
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
			for (const uni::String& alias : records[record_id - 1].referenced_aliases)
				if (!StrCompare(alias.reference(), member.name.reference()))
					return Error("data member changes the meaning of a typedef name", DiagnosticStage::Semantic);
			for (const RecordMember& previous : records[record_id - 1].members)
				if (!StrCompare(previous.name.reference(), member.name.reference()))
					return Error("duplicate data member", DiagnosticStage::Semantic);
			if (!StrCompare(records[record_id - 1].source_name.reference(), member.name.reference()))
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

bool Parser::LayoutRecord(stduint record_id) {
	RecordSymbol& record = records[record_id - 1];
	stduint size = 0, alignment = target.byte_bits;
	for (RecordMember& member : record.members) {
		stduint member_size = TypeSizeBits(member.type);
		stduint member_alignment = TypeAlignmentBytes(member.type) * target.byte_bits;
		if (!member_size || !member_alignment)
			return Error("data member requires a complete type", DiagnosticStage::Semantic);
		if (member_alignment > alignment) alignment = member_alignment;
		stduint offset = record.kind == RecordKind::Union ? 0 : size;
		stduint padding = (member_alignment - offset % member_alignment) % member_alignment;
		if (offset > stduint(-1) - padding || offset + padding > stduint(-1) - member_size)
			return Error("record layout is too large", DiagnosticStage::Semantic);
		member.offset_bits = offset + padding;
		stduint end = member.offset_bits + member_size;
		if (end > size) size = end;
	}
	// ISO C++ [class.size]: a complete empty class object has nonzero size.
	if (!size) size = target.byte_bits;
	stduint padding = (alignment - size % alignment) % alignment;
	if (size > stduint(-1) - padding)
		return Error("record layout is too large", DiagnosticStage::Semantic);
	record.size_bits = size + padding;
	record.alignment_bits = alignment;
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
	for (const RecordMember& source : record.members) {
		if (record.kind != RecordKind::Union && source.offset_bits > occupied) {
			clover::TypeMember padding;
			padding.type.bit_width = source.offset_bits - occupied;
			padding.offset_bits = occupied;
			if (!definition.members.Append(padding))
				return Error("not enough memory while emitting padding", DiagnosticStage::Lowering);
		}
		clover::TypeMember member;
		member.name = source.name;
		member.type = CloverObjectType(source.type);
		member.offset_bits = source.offset_bits;
		if (!definition.members.Append(member))
			return Error("not enough memory while emitting member", DiagnosticStage::Lowering);
		stduint end = source.offset_bits + TypeSizeBits(source.type);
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

}
