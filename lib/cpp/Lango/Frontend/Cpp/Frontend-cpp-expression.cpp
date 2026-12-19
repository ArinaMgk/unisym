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

bool Parser::EmitConstant(stdsint immediate, Value& value) {
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Const;
	instruction.type = clover::Type::I32;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I32);
	instruction.immediate = immediate;
	if (!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building integer constant",
			DiagnosticStage::Lowering);
	value.type.kind = TypeKind::Int;
	value.value = instruction.result;
	value.valid = true;
	value.is_lvalue = false;
	value.alignment = 0;
	value.pointee_alignment = 0;
	value.is_null_pointer_constant = false;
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
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Load;
	instruction.type = ValueType(value.type);
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	instruction.alignment = value.alignment;
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while reading local variable",
			DiagnosticStage::Lowering);
	value.value = instruction.result;
	value.is_lvalue = false;
	value.alignment = 0;
	if (value.type.IsPointer())
		value.type.layers.begin()[value.type.layers.Count() - 1].is_const = false;
	value.pointee_alignment = value.type.IsPointer() ? 1 : 0;
	return true;
}

bool Parser::EmitStore(Value source, const Value& destination) {
	if (destination.type.IsArray())
		return Error("array assignment is not supported", DiagnosticStage::Semantic);
	if (source.type.IsRecord() || destination.type.IsRecord())
		return Error("record assignment is not supported", DiagnosticStage::Semantic);
	if ((!destination.type.IsPointer() && destination.type.is_const) ||
		(destination.type.IsPointer() &&
			destination.type.layers.begin()[destination.type.layers.Count() - 1].is_const))
		return Error("assignment to const object", DiagnosticStage::Semantic);
	if (!ConvertForAssignment(source, destination.type)) return false;
	if (!source.valid || source.is_lvalue || !destination.valid ||
		!destination.is_lvalue)
		return Error("invalid local variable store", DiagnosticStage::Lowering);
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Store;
	instruction.type = ValueType(destination.type);
	instruction.alignment = destination.alignment;
	if (!instruction.operands.Append(source.value) ||
		!instruction.operands.Append(destination.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while storing local variable",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ToRValue(Value& value) {
	if (value.type.IsArray())
		return Error("array-to-pointer conversion is not supported yet",
			DiagnosticStage::Semantic);
	if (value.type.IsRecord())
		return Error("record value operations are not supported", DiagnosticStage::Semantic);
	return value.is_lvalue ? EmitLoad(value) : value.valid;
}

bool Parser::ConvertForAssignment(Value& source, const Type& destination) {
	if (destination.IsInteger()) return ConvertToInt(source);
	if (!destination.IsPointer())
		return Error("unsupported assignment target type", DiagnosticStage::Semantic);
	if (!ToRValue(source)) return false;
	if (source.type.IsInteger() && source.is_null_pointer_constant) {
		clover::Instruction conversion;
		conversion.opcode = clover::Opcode::IntToPtr;
		conversion.type = clover::Type::Ptr;
		conversion.has_result = true;
		conversion.result = NewValue(clover::Type::Ptr);
		if (!conversion.operands.Append(source.value) ||
			!CurrentBlock().instructions.Append(conversion))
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
	if (!source.type.IsPointer() || source.type.layers.Count() != destination.layers.Count() ||
		source.type.kind != destination.kind || source.type.record_id != destination.record_id)
		return Error("incompatible pointer types", DiagnosticStage::Semantic);
	if (source.type.is_const && !destination.is_const)
		return Error("conversion discards const qualifier", DiagnosticStage::Semantic);
	for (stduint index = 0; index < source.type.layers.Count(); index++)
		if (source.type.layers.begin()[index].kind != destination.layers.begin()[index].kind ||
			(source.type.layers.begin()[index].is_const &&
				!destination.layers.begin()[index].is_const))
			return Error("incompatible pointer qualifiers", DiagnosticStage::Semantic);
	source.type = destination;
	return true;
}

bool Parser::LowerMember(Value base, const uni::String& name, Value& result) {
	if (!base.valid || !base.is_lvalue || !base.type.IsRecord())
		return Error("member access requires a record object", DiagnosticStage::Semantic);
	if (!CheckObjectType(base.type)) return false;
	const RecordSymbol& record = records[base.type.record_id - 1];
	const RecordMember* member = nullptr;
	for (const RecordMember& candidate : record.members)
		if (!StrCompare(candidate.name.reference(), name.reference())) {
			member = &candidate;
			break;
		}
	if (!member) return Error("record has no such member", DiagnosticStage::Semantic);
	if (member->access != MemberAccess::Public)
		return Error(member->access == MemberAccess::Private ?
			"data member is private" : "data member is protected", DiagnosticStage::Semantic);
	clover::Value address = base.value;
	stduint offset = member->offset_bits / target.byte_bits;
	if (offset) {
		clover::Instruction constant;
		constant.opcode = clover::Opcode::Const;
		constant.type = target.pointer_bits == 32 ? clover::Type::I32 : clover::Type::I64;
		constant.has_result = true;
		constant.result = NewValue(constant.type);
		constant.immediate = (stdsint)offset;
		clover::Instruction instruction;
		instruction.opcode = clover::Opcode::PtrAdd;
		instruction.type = clover::Type::I8;
		instruction.has_result = true;
		instruction.result = NewValue(clover::Type::Ptr);
		if (!instruction.operands.Append(base.value) ||
			!instruction.operands.Append(constant.result) ||
			!CurrentBlock().instructions.Append(constant) ||
			!CurrentBlock().instructions.Append(instruction))
			return Error("not enough memory while addressing member", DiagnosticStage::Lowering);
		address = instruction.result;
	}
	result = base;
	result.type = member->type;
	result.type.is_const = result.type.is_const || base.type.is_const;
	result.value = address;
	while (result.alignment > 1 && offset % result.alignment) result.alignment >>= 1;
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
	object.alignment = pointer.pointee_alignment ? pointer.pointee_alignment : 1;
	return LowerMember(object, name, result);
}

bool Parser::ConvertToInt(Value& value) {
	if (!ToRValue(value)) return false;
	if (value.type.IsInteger() && value.type.kind == TypeKind::Int) return true;
	if (!value.type.IsInteger() || value.type.kind != TypeKind::Bool)
		return Error("integer conversion requires an integer operand",
			DiagnosticStage::Semantic);
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::ZExt;
	instruction.type = clover::Type::I32;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I32);
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while converting bool to int",
			DiagnosticStage::Lowering);
	value.type.kind = TypeKind::Int;
	value.value = instruction.result;
	value.is_lvalue = false;
	value.alignment = 0;
	return true;
}

bool Parser::ToCondition(Value& value) {
	if (!ToRValue(value)) return false;
	if (value.type.kind == TypeKind::Bool) return true;
	if (value.type.IsPointer()) {
		Value zero, result;
		if (!EmitConstant(0, zero)) return false;
		zero.is_null_pointer_constant = true;
		if (!ConvertForAssignment(zero, value.type) ||
			!EmitComparison(clover::ICmpPredicate::NE, value, zero, result)) return false;
		value = result;
		return true;
	}
	if (value.type.kind != TypeKind::Int)
		return Error("condition requires an integer expression",
			DiagnosticStage::Semantic);
	Value zero, result;
	if (!EmitConstant(0, zero) ||
		!EmitComparison(clover::ICmpPredicate::NE, value, zero, result))
		return false;
	value = result;
	return true;
}

bool Parser::EmitUnary(char operation, Value operand, Value& result) {
	if (!ConvertToInt(operand)) return false;
	if (operation == '+') {
		result = operand;
		return true;
	}
	Value zero;
	if (!EmitConstant(0, zero)) return false;
	return EmitBinary('-', zero, operand, result);
}

bool Parser::EmitBinary(char operation, Value left, Value right, Value& result) {
	if (!ConvertToInt(left) || !ConvertToInt(right)) return false;
	clover::Instruction instruction;
	instruction.opcode = operation == '+' ? clover::Opcode::Add :
		operation == '-' ? clover::Opcode::Sub :
		operation == '*' ? clover::Opcode::Mul : clover::Opcode::SDiv;
	instruction.type = clover::Type::I32;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I32);
	if (!instruction.operands.Append(left.value) ||
		!instruction.operands.Append(right.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building integer expression",
			DiagnosticStage::Lowering);
	result.type.kind = TypeKind::Int;
	result.value = instruction.result;
	result.valid = true;
	result.is_lvalue = false;
	result.alignment = 0;
	return true;
}

bool Parser::EmitComparison(clover::ICmpPredicate predicate,
	Value left, Value right, Value& result) {
	if (!ToRValue(left) || !ToRValue(right)) return false;
	if (left.type.IsPointer() || right.type.IsPointer()) {
		if (predicate != clover::ICmpPredicate::EQ && predicate != clover::ICmpPredicate::NE)
			return Error("relational comparison of pointers is not supported", DiagnosticStage::Semantic);
		if (left.type.IsPointer() && right.type.IsInteger()) {
			if (!ConvertForAssignment(right, left.type)) return false;
		}
		else if (right.type.IsPointer() && left.type.IsInteger()) {
			if (!ConvertForAssignment(left, right.type)) return false;
		}
		else if (!left.type.IsSame(right.type))
			return Error("incompatible pointer comparison", DiagnosticStage::Semantic);
	}
	if (left.type.kind != right.type.kind) {
		if (!ConvertToInt(left) || !ConvertToInt(right)) return false;
	}
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::ICmp;
	instruction.type = left.value.type;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I1);
	instruction.predicate = predicate;
	if (!instruction.operands.Append(left.value) ||
		!instruction.operands.Append(right.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building comparison",
			DiagnosticStage::Lowering);
	result.type.kind = TypeKind::Bool;
	result.value = instruction.result;
	result.valid = true;
	result.is_lvalue = false;
	result.alignment = 0;
	return true;
}

bool Parser::ParsePrimary(Value& value) {
	const frontend_c_preprocessor::Token* token = Current();
	if (!token) return Error("expected expression");
	if (Match("(")) {
		if (!ParseExpression(value)) return false;
		return Require(")", "expected ')' after expression");
	}
	if (token->kind == frontend_c_preprocessor::TokenKind::PPNumber) {
		const char* text = token->spelling.reference();
		uint64 magnitude = 0;
		if (!*text) return Error("invalid integer literal");
		for (; *text; text++) {
			if (!ascii_isdigit((unsigned char)*text))
				return Error("only decimal int literals are supported");
			unsigned digit = (unsigned)(*text - '0');
			if (magnitude > (2147483647ULL - digit) / 10)
				return Error("integer literal is outside the supported int range");
			magnitude = magnitude * 10 + digit;
		}
		position++;
		if (!EmitConstant((stdsint)magnitude, value)) return false;
		value.is_null_pointer_constant = magnitude == 0;
		return true;
	}
	if (token->kind != frontend_c_preprocessor::TokenKind::Identifier && !Is(":"))
		return Error("expected integer, object, or function call");

	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	if (Match("(")) {
		stdint symbol_index = name.explicitly_qualified ?
			FindFunction(name.source_name.reference(), name.namespace_id) :
			FindFunction(name.source_name.reference());
		if (symbol_index < 0)
			return Error("call to undeclared function", DiagnosticStage::Semantic);
		const FunctionSymbol& symbol = symbols[(stduint)symbol_index];
		uni::Vector<Value> arguments;
		if (!Is(")")) {
			stduint argument_index = 0;
			for (;;) {
				Value argument;
				if (!ParseAssignment(argument)) return false;
				if (argument_index >= symbol.parameter_types.Count())
					return Error("function argument count mismatch", DiagnosticStage::Semantic);
				if (!ConvertForAssignment(argument,
					symbol.parameter_types.begin()[argument_index])) return false;
				if (!arguments.Append(argument))
					return Error("not enough memory while parsing arguments");
				argument_index++;
				if (!Match(",")) break;
			}
		}
		if (!Require(")", "expected ')' after function arguments")) return false;
		if (arguments.Count() != symbol.parameter_types.Count())
			return Error("function argument count mismatch", DiagnosticStage::Semantic);

		clover::Instruction instruction;
		instruction.opcode = clover::Opcode::Call;
		instruction.type = ValueType(symbol.return_type);
		instruction.callee = symbol.linkage_name;
		instruction.has_result = instruction.type != clover::Type::Void;
		if (instruction.has_result) instruction.result = NewValue(instruction.type);
		for (const Value& argument : arguments) {
			clover::CallArgument call_argument;
			call_argument.value = argument.value;
			if (!instruction.operands.Append(argument.value) ||
				!instruction.call_arguments.Append(call_argument))
				return Error("not enough memory while building function call",
					DiagnosticStage::Lowering);
		}
		if (!CurrentBlock().instructions.Append(instruction))
			return Error("not enough memory while building function call",
				DiagnosticStage::Lowering);
		value.type = symbol.return_type;
		value.value = instruction.result;
		value.valid = true;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = symbol.return_type.IsPointer() ? 1 : 0;
		return true;
	}

	if (!name.explicitly_qualified) {
		const Local* local = FindLocal(name.source_name.reference());
		if (local) {
			value.type = local->type;
			value.value = local->address;
			value.valid = true;
			value.is_lvalue = true;
			value.alignment = local->alignment;
			return true;
		}
	}
	stdint object_index = name.explicitly_qualified ?
		FindObject(name.source_name.reference(), name.namespace_id) :
		FindObject(name.source_name.reference());
	if (object_index < 0)
		return Error("unknown identifier in expression", DiagnosticStage::Semantic);
	const ObjectSymbol& object = objects[(stduint)object_index];
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::GlobalAddr;
	instruction.type = clover::Type::Ptr;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.name = object.linkage_name;
	if (!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while reading global object",
			DiagnosticStage::Lowering);
	value.type = object.type;
	value.value = instruction.result;
	value.valid = true;
	value.is_lvalue = true;
	value.alignment = TypeAlignmentBytes(object.type);
	value.pointee_alignment = 0;
	return true;
}

bool Parser::ParsePostfix(Value& value) {
	if (!ParsePrimary(value)) return false;
	while (Is(".") || Is("->") || Is("[")) {
		if (Match("[")) {
			if (!value.type.IsArray() || !value.is_lvalue)
				return Error("subscript requires an array object", DiagnosticStage::Semantic);
			Type element_type;
			if (!value.type.RemoveArray(element_type))
				return Error("invalid array element type", DiagnosticStage::Semantic);
			Value index;
			if (!ParseExpression(index) || !Require("]", "expected ']' after array subscript") ||
				!ConvertToInt(index)) return false;
			clover::Instruction instruction;
			instruction.opcode = clover::Opcode::PtrAdd;
			instruction.object_type = CloverObjectType(element_type);
			instruction.has_object_type = true;
			instruction.type = instruction.object_type.IsScalar() ?
				instruction.object_type.scalar : clover::Type::I8;
			instruction.has_result = true;
			instruction.result = NewValue(clover::Type::Ptr);
			if (!instruction.operands.Append(value.value) ||
				!instruction.operands.Append(index.value) ||
				!CurrentBlock().instructions.Append(instruction))
				return Error("not enough memory while lowering array subscript",
					DiagnosticStage::Lowering);
			value.type = element_type;
			value.value = instruction.result;
			value.valid = true;
			value.is_lvalue = true;
			stduint element_alignment = TypeAlignmentBytes(element_type);
			if (element_alignment && value.alignment > element_alignment)
				value.alignment = element_alignment;
			value.pointee_alignment = 0;
			continue;
		}
		bool through_pointer = Match("->");
		if (!through_pointer) Match(".");
		uni::String name;
		if (!ReadIdentifier(name, "expected member name after member operator")) return false;
		if (through_pointer) {
			if (!LowerPointerMember(value, name, value)) return false;
		}
		else if (!LowerMember(value, name, value)) return false;
	}
	return true;
}

bool Parser::ParseUnary(Value& value) {
	if (Match("&")) {
		Value operand;
		if (!ParseUnary(operand) || !operand.valid || !operand.is_lvalue)
			return Error("address-of requires an lvalue", DiagnosticStage::Semantic);
		if (!operand.type.AddPointer())
			return Error("not enough memory while forming pointer type", DiagnosticStage::Semantic);
		value = operand;
		value.is_lvalue = false;
		value.alignment = 0;
		value.pointee_alignment = operand.alignment;
		value.is_null_pointer_constant = false;
		return true;
	}
	if (Match("*")) {
		Value pointer;
		if (!ParseUnary(pointer) || !ToRValue(pointer)) return false;
		Type object_type;
		if (!pointer.type.RemovePointer(object_type))
			return Error("dereference requires a pointer", DiagnosticStage::Semantic);
		if (object_type.IsVoid())
			return Error("cannot dereference a void pointer", DiagnosticStage::Semantic);
		value.type = object_type;
		value.value = pointer.value;
		value.valid = true;
		value.is_lvalue = true;
		value.alignment = pointer.pointee_alignment ? pointer.pointee_alignment : 1;
		return true;
	}
	if (Is("+") || Is("-")) {
		char operation = Current()->spelling[0];
		position++;
		Value operand;
		return ParseUnary(operand) && EmitUnary(operation, operand, value);
	}
	return ParsePostfix(value);
}

bool Parser::ParseMultiplicative(Value& value) {
	if (!ParseUnary(value)) return false;
	while (Is("*") || Is("/")) {
		if (value.type.IsPointer())
			return Error("pointer arithmetic is not supported", DiagnosticStage::Semantic);
		char operation = Current()->spelling[0];
		position++;
		Value right, result;
		if (!ParseUnary(right) || !EmitBinary(operation, value, right, result))
			return false;
		value = result;
	}
	return true;
}

bool Parser::ParseAdditive(Value& value) {
	if (!ParseMultiplicative(value)) return false;
	while (Is("+") || Is("-")) {
		if (value.type.IsPointer())
			return Error("pointer arithmetic is not supported", DiagnosticStage::Semantic);
		char operation = Current()->spelling[0];
		position++;
		Value right, result;
		if (!ParseMultiplicative(right) ||
			!EmitBinary(operation, value, right, result)) return false;
		value = result;
	}
	return true;
}

bool Parser::ParseRelational(Value& value) {
	if (!ParseAdditive(value)) return false;
	while (Is("<") || Is("<=") || Is(">") || Is(">=")) {
		if (value.type.IsPointer())
			return Error("relational comparison of pointers is not supported", DiagnosticStage::Semantic);
		uni::String operation = Current()->spelling;
		position++;
		Value right, result;
		if (!ParseAdditive(right) || !ConvertToInt(value) ||
			!ConvertToInt(right)) return false;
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

bool Parser::ParseAssignment(Value& value) {
	if (!ParseEquality(value)) return false;
	if (!Is("=") && !Is("+=") && !Is("-=") && !Is("*=") && !Is("/="))
		return true;
	if (!value.is_lvalue)
		return Error("left operand of assignment is not assignable",
			DiagnosticStage::Semantic);
	uni::String operation = Current()->spelling;
	position++;
	Value right;
	if (!ParseAssignment(right)) return false;
	if (!StrCompare(operation.reference(), "=")) {
		if (!EmitStore(right, value)) return false;
		return true;
	}
	Value left = value;
	if (!ToRValue(left)) return false;
	if (left.type.IsPointer())
		return Error("compound pointer assignment is not supported", DiagnosticStage::Semantic);
	if (!ToRValue(right)) return false;
	Value result;
	if (!EmitBinary(operation[0], left, right, result) ||
		!EmitStore(result, value)) return false;
	return true;
}

bool Parser::ParseExpression(Value& value) {
	return ParseAssignment(value);
}

}
