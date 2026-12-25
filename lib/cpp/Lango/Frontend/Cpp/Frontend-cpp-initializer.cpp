// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Object Initialization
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

bool Parser::CheckTrivialRecordCopy(const Type& type, unsigned depth) {
	if (depth >= 128) return Error("record copy type nesting limit exceeded", DiagnosticStage::Semantic);
	if (type.IsVolatile()) return Error("volatile aggregate copy is not supported", DiagnosticStage::Semantic);
	if (type.IsArray()) {
		Type element;
		return type.RemoveArray(element) && CheckTrivialRecordCopy(element, depth + 1);
	}
	if (!type.IsRecord()) return type.IsArithmetic() || type.IsInteger() || type.IsPointer();
	const RecordSymbol& record = records.begin()[type.record_id - 1];
	if (record.bases.Count() || record.has_virtual_functions)
		return Error("derived or polymorphic record copy is not supported yet",
			DiagnosticStage::Semantic);
	if (!CheckObjectType(type)) return false;
	for (const RecordMember& member : record.members)
		if (!CheckTrivialRecordCopy(member.type, depth + 1)) return false;
	return true;
}

bool Parser::EmitRecordCopy(Value source, const Value& destination) {
	if (!source.valid || !source.is_lvalue || !destination.valid || !destination.is_lvalue ||
		!source.type.IsRecord() || !destination.type.IsRecord() ||
		source.type.record_id != destination.type.record_id)
		return Error("record copy initialization requires the same record type", DiagnosticStage::Semantic);
	if (!CheckTrivialRecordCopy(source.type) || !CheckTrivialRecordCopy(destination.type)) return false;
	AnalyzedNode copy;
	copy.kind = SyntaxKind::RecordCopy;
	copy.source_token = position;
	copy.source_type = destination.type;
	copy.is_initialization = true;
	copy.immediate = (stdsint)(TypeSizeBits(destination.type) / target.byte_bits);
	copy.alignment = destination.alignment;
	copy.source_alignment = source.alignment;
	if (!copy.operands.Append(destination.value) || !copy.operands.Append(source.value) ||
		!CurrentBlock().nodes.Append(copy)) return Error("not enough memory while recording record copy");
	return true;
}

bool Parser::ParseObjectInitializer(Value& destination, bool zero_initialize, bool copy_initialization) {
	const Type& type = destination.type;
	if (!zero_initialize && (Is(";") || Is(",") || Is("}")) && RequiresConstruction(type))
		return DefaultInitializeObject(destination);
	if (!type.IsRecord()) return ParseLocalAggregateInitializer(type, destination, zero_initialize);
	if (!CheckObjectMaterialization(type)) return false;
	const RecordSymbol& record = records.begin()[type.record_id - 1];
	if (record.bases.Count() && Is("{")) {
		stduint saved_position = position;
		Match("{");
		if (Match("}")) return DefaultInitializeObject(destination);
		position = saved_position;
	}
	bool aggregate = !record.has_user_provided_constructor;
	for (const RecordMember& member : record.members)
		if ((member.name.getByteCount() || member.is_anonymous_record) && member.access != MemberAccess::Public) aggregate = false;
	// C++17 [dcl.init.aggr]: a deleted constructor alone does not prevent brace aggregate initialization.
	if (records.begin()[type.record_id - 1].has_constructor &&
		((zero_initialize && !aggregate) || (Is("{") && !aggregate) ||
		(!zero_initialize && ((!copy_initialization && Is("(")) || Is(";") || Is(",")))))
		return ParseConstructorCall(destination, Is("{"));
	if (zero_initialize) return ParseLocalAggregateInitializer(type, destination, true);
	bool braces = Match("{");
	if (braces && (Is("}") || Is("{")))
		return ParseLocalAggregateInitializer(type, destination, false, nullptr, nullptr, true);
	Value source;
	ConstantValue constant;
	Type inferred;
	inferred.kind = TypeKind::Void;
	if (!ParseConstantInitializer(inferred, source, constant, false, false, false, true)) return false;
	if (source.type.IsRecord() && source.type.record_id == type.record_id) {
		if (!EmitRecordCopy(source, destination)) return false;
		if (braces) { Match(","); return Require("}", "expected '}' after record copy initializer"); }
		return true;
	}
	if (!braces) {
		if (records.begin()[type.record_id - 1].has_constructor) {
			uni::Vector<Value> arguments;
			source.constant = constant;
			if (!arguments.Append(source)) return Error("not enough memory for converting constructor");
			return EmitConstructorCall(destination, arguments, false);
		}
		return Error("record copy initialization requires the same record type", DiagnosticStage::Semantic);
	}
	return ParseLocalAggregateInitializer(type, destination, false, &source, &constant, true);
}

bool Parser::ParseLocalAggregateInitializer(const Type& type, Value& destination,
	bool zero_initialize, const Value* first, const ConstantValue* first_constant,
	bool opening_consumed, bool anonymous_elision) {
	bool array = type.IsArray();
	if (!array && !type.IsRecord()) {
		Value initializer;
		if (zero_initialize) {
			Type zero_type;
			if (type.kind == TypeKind::Enum && type.IsInteger()) zero_type = type;
			if (!EmitConstant(0, initializer, zero_type)) return false;
			if (type.IsPointer()) {
				initializer.is_null_pointer_constant = true;
				if (!ConvertForAssignment(initializer, type)) return false;
			}
		}
		else {
			ConstantValue constant;
			if (!ParseListInitializer(type, initializer, constant, false)) return false;
		}
		return EmitStore(initializer, destination, true);
	}

	Type element_type;
	stduint count = 0;
	stduint first_member = 0;
	const RecordSymbol* record = nullptr;
	if (array) {
		if (!type.RemoveArray(element_type))
			return Error("invalid array aggregate type", DiagnosticStage::Semantic);
		count = type.layers.begin()[type.layers.Count() - 1].array_count;
		if (!count) return Error("aggregate initialization requires a complete array",
			DiagnosticStage::Semantic);
	}
	else {
		if (!type.record_id || type.record_id > records.Count())
			return Error("invalid record aggregate type", DiagnosticStage::Semantic);
		record = &records.begin()[type.record_id - 1];
		if (!CheckAggregateInitialization(type)) return false;
		count = record->members.Count();
		while (first_member < count && !record->members.begin()[first_member].name.getByteCount() &&
			!record->members.begin()[first_member].is_anonymous_record) first_member++;
		if (record->kind == RecordKind::Union && first_member < count) count = first_member + 1;
	}

	if (!zero_initialize && !opening_consumed && !Require("{", "expected '{' for aggregate initializer"))
		return false;
	AnalyzedNode initialization;
	initialization.kind = SyntaxKind::AggregateInit;
	initialization.source_token = position;
	initialization.source_type = type;
	initialization.member_index = first_member;
	if (!initialization.operands.Append(destination.value) ||
		!CurrentBlock().nodes.Append(initialization))
		return Error("not enough memory while starting aggregate initialization");
	bool initializer_done = zero_initialize;
	for (stduint index = first_member; index < count; index++) {
		if (record && !record->members.begin()[index].name.getByteCount() &&
			!record->members.begin()[index].is_anonymous_record) continue;
		Type child_type;
		Value child;
		if (array) {
			child_type = element_type;
			Value offset;
			Type index_type;
			if (!EmitConstant((stdsint)index, offset, index_type)) return false;
			AnalyzedNode address;
			address.kind = SyntaxKind::PtrAdd;
			address.source_token = position;
			address.source_type = child_type;
			address.has_object_type = true;
			address.type = child_type.IsArray() || child_type.IsRecord() ?
				clover::Type::I8 : ValueType(child_type);
			address.has_result = true;
			address.result = NewValue(clover::Type::Ptr);
			if (!address.operands.Append(destination.value) ||
				!address.operands.Append(offset.value) ||
				!CurrentBlock().nodes.Append(address))
				return Error("not enough memory while addressing aggregate element",
					DiagnosticStage::Lowering);
			child.type = child_type;
			child.value = address.result;
			child.valid = child.is_lvalue = true;
			stduint element_alignment = TypeAlignmentBytes(child_type);
			child.alignment = destination.alignment && destination.alignment < element_alignment ?
				destination.alignment : destination.alignment ? element_alignment : 1;
		}
		else {
			const RecordMember& member = record->members.begin()[index];
			child_type = member.type;
			if (!LowerMember(destination, member.name, child, index)) return false;
		}

		if (!initializer_done && Is("}") && !(first && index == first_member)) initializer_done = true;
		if (initializer_done) {
			if (!ParseObjectInitializer(child, true)) return false;
			continue;
		}
		if (record && record->members.begin()[index].is_anonymous_record && !Is("{")) {
			if (!ParseLocalAggregateInitializer(child.type, child, false,
				index == first_member ? first : nullptr, index == first_member ? first_constant : nullptr,
				true, true)) return false;
		}
		else if (index == first_member && first) {
			if (child_type.IsRecord()) {
				if (!EmitRecordCopy(*first, child)) return false;
			}
			else {
				Value value = *first;
				if (!CheckListInitialization(value, child_type, *first_constant) ||
					!EmitStore(value, child, true)) return false;
			}
		}
		else if (child_type.IsArray() || child_type.IsRecord()) {
			if (child_type.IsArray() && !Is("{"))
				return Error("nested aggregate initializer requires braces",
					DiagnosticStage::Semantic);
			if (!ParseObjectInitializer(child, false, true)) return false;
		}
		else {
			if (Is("{"))
				return Error("scalar initializer cannot have braces", DiagnosticStage::Semantic);
			if (!ParseLocalAggregateInitializer(child_type, child)) return false;
		}
		if (anonymous_elision) {
			stduint next = index + 1;
			while (next < count && !record->members.begin()[next].name.getByteCount() &&
				!record->members.begin()[next].is_anonymous_record) next++;
			if (next == count) return true;
		}
		if (Is("}")) initializer_done = true;
		else if (!Match(","))
			return Error("expected ',' or '}' in aggregate initializer");
		else if (Is("}")) initializer_done = true;
	}
	if (zero_initialize || anonymous_elision) return true;
	if (Current() && !Is("}"))
		return Error(array ? "too many array initializer elements" :
			record->kind == RecordKind::Union ? "too many union initializer elements" :
			"too many record initializer elements", DiagnosticStage::Semantic);
	if (!Require("}", "expected '}' after aggregate initializer")) return false;
	return true;
}


bool Parser::ParseConstantAggregateInitializer(Value& destination, ConstantValue& constant,
	const uni::String& symbol, bool copy_initialization, bool static_initializer) {
	stduint parent = current_block, begin = function.blocks.Count();
	unsigned saved_count = function.value_count;
	AnalyzedBlock initializer;
	initializer.temporary_scope = true;
	if (!function.blocks.Append(initializer)) return Error("not enough memory for aggregate initializer");
	current_block = begin;
	bool parsed = ParseObjectInitializer(destination, false, copy_initialization);
	current_block = parent;
	if (!parsed) return false;
	function.value_count = next_value;
	ConstantFailure failure;
	bool evaluated = EvaluateConstantValue(function, begin, destination.value, constant,
		failure, &destination.type, symbol, static_initializer);
	function.value_count = saved_count;
	if (!evaluated) {
		position = failure.source_token;
		return Error(failure.message ? failure.message : "aggregate initializer is not constant",
			DiagnosticStage::Semantic);
	}
	AnalyzedNode evaluation;
	evaluation.kind = SyntaxKind::Block;
	evaluation.source_token = position;
	evaluation.then_block = begin;
	return CurrentBlock().nodes.Append(evaluation) ? true : Error("not enough memory for aggregate initialization");
}

bool Parser::AppendConstantAggregateFragments(const ConstantValue& constant,
	uni::Vector<clover::GlobalInitializerFragment>& fragments) {
	if (!constant.aggregate_id || constant.aggregate_id > constant_aggregates.Count())
		return Error("invalid constant aggregate", DiagnosticStage::Lowering);
	const ConstantAggregate& aggregate = constant_aggregates.begin()[constant.aggregate_id - 1];
	for (stduint index = 0; index < aggregate.subobjects.Count(); index++) {
		const ConstantSubobject& object = aggregate.subobjects.begin()[index];
		if (object.type.IsRecord() || object.type.IsArray() || !object.initialized) continue;
		bool active = true;
		for (stduint child = index; aggregate.subobjects.begin()[child].parent != stduint(-1);) {
			const ConstantSubobject& current = aggregate.subobjects.begin()[child];
			const ConstantSubobject& parent = aggregate.subobjects.begin()[current.parent];
			if (parent.type.IsRecord() && records.begin()[parent.type.record_id - 1].kind == RecordKind::Union &&
				parent.active_member != current.index) { active = false; break; }
			child = current.parent;
		}
		if (!active) continue;
		if (object.type.bit_field_width) {
			// Merge adjacent fields into byte fragments instead of emitting overlapping scalar objects.
			for (unsigned bit = 0; bit < object.type.bit_field_width; bit++) {
				stduint offset = object.offset + (object.bit_offset + bit) / target.byte_bits;
				stduint fragment_index = fragments.Count();
				for (stduint previous = 0; previous < fragments.Count(); previous++)
					if (fragments[previous].offset == offset && fragments[previous].type == clover::Type::I8) {
						fragment_index = previous;
						break;
					}
				if (fragment_index == fragments.Count()) {
					clover::GlobalInitializerFragment byte;
					byte.offset = offset;
					byte.type = clover::Type::I8;
					if (!fragments.Append(byte)) return Error("not enough memory for bit-field initializer");
				}
				if ((object.value.bits >> bit) & 1)
					fragments[fragment_index].initializer |= stdsint(1) << ((object.bit_offset + bit) % target.byte_bits);
			}
			continue;
		}
		clover::GlobalInitializerFragment fragment;
		fragment.offset = object.offset;
		fragment.type = object.type.kind == TypeKind::Bool && object.type.IsInteger() ?
			clover::Type::I8 : ValueType(object.type);
		fragment.initializer = (stdsint)object.value.bits;
		fragment.initializer_high = (stdsint)object.value.high_bits;
		fragment.initializer_symbol = object.value.symbol;
		fragment.initializer_addend = object.value.addend;
		if (!fragments.Append(fragment)) return Error("not enough memory for constant aggregate data");
	}
	return true;
}

}
