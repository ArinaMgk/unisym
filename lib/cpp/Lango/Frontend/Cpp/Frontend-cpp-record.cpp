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

stdint Parser::FindRecord(const char* name, stduint namespace_id) const {
	for (stduint index = records.Count(); index; index--) {
		const RecordSymbol& record = records.begin()[index - 1];
		if (record.namespace_id == namespace_id &&
			!StrCompare(record.source_name.reference(), name)) return (stdint)(index - 1);
	}
	return -1;
}

stdint Parser::FindRecord(const char* name) const {
	if (FindLocal(name)) return -1;
	stduint namespace_id = CurrentNamespace();
	for (;;) {
		if (FindObject(name, namespace_id) >= 0 || FindFunction(name, namespace_id) >= 0 ||
			FindNamespace(name, namespace_id) >= 0) return -1;
		stdint found = FindRecord(name, namespace_id);
		if (found >= 0) return found;
		if (!namespace_id) return -1;
		namespace_id = namespaces.begin()[namespace_id].parent;
	}
}

bool Parser::IsTypeStart() {
	if (Is("const") || Is("void") || Is("int") || Is("struct") ||
		Is("class") || Is("union"))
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
			found = (qualified ? FindRecord(component.reference(), namespace_id) :
				FindRecord(component.reference())) >= 0;
			if (qualified && (FindObject(component.reference(), namespace_id) >= 0 ||
				FindFunction(component.reference(), namespace_id) >= 0)) found = false;
			break;
		}
		stdint next = FindNamespace(component.reference(), namespace_id);
		if (first && !qualified) {
			while (next < 0 && namespace_id) {
				namespace_id = namespaces[namespace_id].parent;
				next = FindNamespace(component.reference(), namespace_id);
			}
		}
		if (next < 0) break;
		namespace_id = (stduint)next;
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
	bool has_pointer = false;
	for (stduint index = 0; index < type.layers.Count(); index++)
		if (type.layers.begin()[index].kind == TypeLayerKind::Pointer)
			has_pointer = true;
	if (has_pointer) result.scalar = clover::Type::Ptr;
	else if (type.kind == TypeKind::Record && type.record_id <= records.Count())
		result.defined_name = records.begin()[type.record_id - 1].ir_name;
	else if (type.kind == TypeKind::Int) result.scalar = clover::Type::I32;
	else if (type.kind == TypeKind::Bool) result.scalar = clover::Type::I1;
	bool encountered_array = false;
	for (stduint index = 0; index < type.layers.Count(); index++) {
		if (type.layers.begin()[index].kind == TypeLayerKind::Array)
			encountered_array = true;
		else if (encountered_array) return clover::TypeReference();
	}
	for (stduint index = type.layers.Count(); index; index--) {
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
	stduint size = 0;
	if (type.kind == TypeKind::Int) size = 32;
	else if (type.kind == TypeKind::Bool) size = 1;
	else if (type.kind == TypeKind::Record && type.record_id <= records.Count()) {
		const RecordSymbol& record = records.begin()[type.record_id - 1];
		if (record.complete) size = record.size_bits;
	}
	for (stduint index = 0; index < type.layers.Count(); index++) {
		const TypeLayer& layer = type.layers.begin()[index];
		if (layer.kind == TypeLayerKind::Pointer) size = target.pointer_bits;
		else {
			if (!size || !layer.array_count ||
				size > stduint(-1) / layer.array_count) return 0;
			size *= layer.array_count;
		}
	}
	return size;
}

stduint Parser::TypeAlignmentBytes(const Type& type) const {
	stduint alignment = 0;
	if (type.kind == TypeKind::Int) alignment = 4;
	else if (type.kind == TypeKind::Bool) alignment = 1;
	else if (type.kind == TypeKind::Record && type.record_id <= records.Count()) {
		const RecordSymbol& record = records.begin()[type.record_id - 1];
		if (record.complete) alignment = record.alignment_bits / target.byte_bits;
	}
	for (stduint index = 0; index < type.layers.Count(); index++)
		if (type.layers.begin()[index].kind == TypeLayerKind::Pointer)
			alignment = target.pointer_bits / target.byte_bits;
	return alignment;
}

clover::Type Parser::ValueType(const Type& type) const {
	if (type.IsPointer()) return clover::Type::Ptr;
	if (type.kind == TypeKind::Int) return clover::Type::I32;
	if (type.kind == TypeKind::Bool) return clover::Type::I1;
	return clover::Type::Void;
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
	stdint previous = name.explicitly_qualified ?
		FindRecord(name.source_name.reference(), name.namespace_id) :
		FindRecord(name.source_name.reference(), CurrentNamespace());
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
	return AppendCloverTypeDefinition(record_id);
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
		if (Is("static"))
			return Error("static data members are not supported", DiagnosticStage::Semantic);
		Type base_type;
		if (!ParseType(base_type)) return false;
		for (;;) {
			RecordMember member;
			member.access = access;
			if (!ParseDeclarator(base_type, member.type, member.name) ||
				!CheckObjectType(member.type)) return false;
			if (Is("("))
				return Error("member functions are not supported", DiagnosticStage::Semantic);
			for (const RecordMember& previous : records[record_id - 1].members)
				if (!StrCompare(previous.name.reference(), member.name.reference()))
					return Error("duplicate data member", DiagnosticStage::Semantic);
			if (!StrCompare(records[record_id - 1].source_name.reference(), member.name.reference()))
				return Error("data member has the same name as its record", DiagnosticStage::Semantic);
			if (!records[record_id - 1].members.Append(member))
				return Error("not enough memory while recording member", DiagnosticStage::Semantic);
			if (!Match(",")) break;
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
