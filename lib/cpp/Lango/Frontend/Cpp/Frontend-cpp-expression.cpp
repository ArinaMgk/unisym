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
	clover::Instruction instruction;
	instruction.opcode = type.IsFloating() ? clover::Opcode::FConst : clover::Opcode::Const;
	instruction.type = ValueType(type);
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	instruction.immediate = immediate;
	instruction.immediate_high = immediate_high;
	if (!CurrentBlock().instructions.Append(instruction))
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
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Load;
	instruction.type = value.type.kind == TypeKind::Bool && !value.type.IsPointer() ?
		clover::Type::I8 : ValueType(value.type);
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
	if (value.type.IsArithmetic()) value.type.is_const = false;
	if (value.type.IsInteger() && value.type.kind == TypeKind::Bool) {
		Value zero;
		Type byte_type;
		byte_type.integer_rank = IntegerRank::Char;
		byte_type.is_unsigned = true;
		if (!EmitConstant(0, zero, byte_type)) return false;
		clover::Instruction comparison;
		comparison.opcode = clover::Opcode::ICmp;
		comparison.type = clover::Type::I8;
		comparison.has_result = true;
		comparison.result = NewValue(clover::Type::I1);
		comparison.predicate = clover::ICmpPredicate::NE;
		if (!comparison.operands.Append(value.value) || !comparison.operands.Append(zero.value) ||
			!CurrentBlock().instructions.Append(comparison)) return Error("not enough memory while loading bool");
		value.value = comparison.result;
	}
	return true;
}

bool Parser::EmitStore(Value source, const Value& destination, bool initializing) {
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
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Store;
	instruction.type = ValueType(destination.type);
	if (destination.type.IsInteger() && destination.type.kind == TypeKind::Bool) {
		clover::Instruction extension;
		extension.opcode = clover::Opcode::ZExt;
		extension.type = clover::Type::I8;
		extension.has_result = true;
		extension.result = NewValue(clover::Type::I8);
		if (!extension.operands.Append(source.value) ||
			!CurrentBlock().instructions.Append(extension)) return Error("not enough memory while storing bool");
		source.value = extension.result;
		instruction.type = clover::Type::I8;
	}
	instruction.alignment = destination.alignment;
	if (!instruction.operands.Append(source.value) ||
		!instruction.operands.Append(destination.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while storing local variable",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ToRValue(Value& value) {
	if (value.has_method_receiver)
		return Error("member function must be called directly", DiagnosticStage::Semantic);
	if (value.type.IsArray() || value.type.IsFunction()) {
		if (!value.valid || !value.is_lvalue) return Error("invalid array or function expression", DiagnosticStage::Semantic);
		if (value.type.IsArray()) {
			Type element;
			value.type.RemoveArray(element);
			value.type = element;
		}
		else if (value.direct_function) {
			clover::Instruction instruction;
			instruction.opcode = clover::Opcode::FunctionAddr;
			instruction.type = clover::Type::Ptr;
			instruction.has_result = true;
			instruction.result = NewValue(clover::Type::Ptr);
			instruction.name = symbols[value.direct_function - 1].linkage_name;
			if (!CurrentBlock().instructions.Append(instruction))
				return Error("not enough memory while taking function address", DiagnosticStage::Lowering);
			value.value = instruction.result;
		}
		if (!value.type.AddPointer()) return Error("not enough memory while converting array or function to pointer");
		value.is_lvalue = false;
		value.pointee_alignment = value.alignment;
		value.alignment = 0;
		value.direct_function = 0;
		value.is_null_pointer_constant = false;
		return true;
	}
	if (value.type.IsRecord())
		return Error("record value operations are not supported", DiagnosticStage::Semantic);
	return value.is_lvalue ? EmitLoad(value) : value.valid;
}

bool Parser::ConvertForAssignment(Value& source, const Type& destination) {
	if (destination.IsArithmetic()) {
		if (destination.kind == TypeKind::Bool) return ToCondition(source);
		return ConvertArithmetic(source, destination);
	}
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
	if (!source.type.CanConvertPointerTo(destination))
		return Error("incompatible pointer types", DiagnosticStage::Semantic);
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
	if (!member) {
		for (stduint index = symbols.Count(); index; index--) {
			const FunctionSymbol& method = symbols.begin()[index - 1];
			if (method.owner_record_id != base.type.record_id ||
				StrCompare(method.source_name.reference(), name.reference())) continue;
			if (base.type.IsConst())
				return Error("non-const member function called on const object",
					DiagnosticStage::Semantic);
			if (method.access != MemberAccess::Public &&
				active_method_owner != method.owner_record_id)
				return Error(method.access == MemberAccess::Private ?
					"member function is private" : "member function is protected",
					DiagnosticStage::Semantic);
			result = Value();
			result.type = method.type;
			result.valid = true;
			result.is_lvalue = true;
			result.direct_function = index;
			result.method_receiver = base.value;
			result.has_method_receiver = true;
			return true;
		}
		return Error("record has no such member", DiagnosticStage::Semantic);
	}
	if (member->access != MemberAccess::Public &&
		active_method_owner != base.type.record_id)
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
	if (base.type.is_const) {
		if (result.type.IsPointer())
			result.type.layers[result.type.layers.Count() - 1].is_const = true;
		else result.type.is_const = true;
	}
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
	object.alignment = active_method_owner == record_type.record_id ?
		TypeAlignmentBytes(record_type) :
		pointer.pointee_alignment ? pointer.pointee_alignment : 1;
	return LowerMember(object, name, result);
}

bool Parser::ConvertToInt(Value& value) {
	if (!ToRValue(value)) return false;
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
		value.type.is_const = false;
		return true;
	}
	clover::Type result_type = ValueType(destination);
	if (value.value.type == result_type) {
		value.type = destination;
		value.type.is_const = false;
		return true;
	}
	unsigned source_bits = frontend_c_detail::IntegerTypeBits(value.type.CArithmeticType(), data_layout);
	unsigned destination_bits = frontend_c_detail::IntegerTypeBits(destination.CArithmeticType(), data_layout);
	clover::Instruction instruction;
	instruction.opcode = source_bits > destination_bits ? clover::Opcode::Trunc :
		(value.type.kind == TypeKind::Bool || value.type.is_unsigned) ?
		clover::Opcode::ZExt : clover::Opcode::SExt;
	instruction.type = result_type;
	instruction.has_result = true;
	instruction.result = NewValue(result_type);
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while converting integer",
			DiagnosticStage::Lowering);
	value.type = destination;
	value.type.is_const = false;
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
		clover::Instruction instruction;
		instruction.opcode = value.type.IsInteger() ?
			(value.type.is_unsigned ? clover::Opcode::UIToFP : clover::Opcode::SIToFP) :
			destination.IsInteger() ?
			(destination.is_unsigned ? clover::Opcode::FPToUI : clover::Opcode::FPToSI) :
			(TypeSizeBits(value.type) < TypeSizeBits(destination) ?
				clover::Opcode::FPExt : clover::Opcode::FPTrunc);
		instruction.type = result_type;
		instruction.has_result = true;
		instruction.result = NewValue(result_type);
		if (!instruction.operands.Append(value.value) || !CurrentBlock().instructions.Append(instruction))
			return Error("not enough memory while converting arithmetic value", DiagnosticStage::Lowering);
		value.value = instruction.result;
	}
	value.type = converted_type;
	value.type.is_const = false;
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
	if (operand.type.IsFloating()) {
		if (!ToRValue(operand)) return false;
		result = operand;
		if (operation == '+') return true;
		clover::Instruction instruction;
		instruction.opcode = clover::Opcode::FNeg;
		instruction.type = operand.value.type;
		instruction.has_result = true;
		instruction.result = NewValue(instruction.type);
		if (!instruction.operands.Append(operand.value) || !CurrentBlock().instructions.Append(instruction))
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
	return EmitBinary('-', zero, operand, result);
}

bool Parser::EmitBinary(char operation, Value left, Value right, Value& result) {
	if (!ConvertArithmeticOperands(left, right)) return false;
	clover::Instruction instruction;
	instruction.opcode = operation == '+' ? clover::Opcode::Add :
		operation == '-' ? clover::Opcode::Sub :
		operation == '*' ? clover::Opcode::Mul :
		left.type.is_unsigned ? clover::Opcode::UDiv : clover::Opcode::SDiv;
	if (left.type.IsFloating()) instruction.opcode = operation == '+' ? clover::Opcode::FAdd :
		operation == '-' ? clover::Opcode::FSub : operation == '*' ? clover::Opcode::FMul : clover::Opcode::FDiv;
	instruction.type = left.value.type;
	instruction.has_result = true;
	instruction.result = NewValue(instruction.type);
	if (!instruction.operands.Append(left.value) ||
		!instruction.operands.Append(right.value) ||
		!CurrentBlock().instructions.Append(instruction))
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
		else if (right.type.CanConvertPointerTo(left.type)) {
			if (!ConvertForAssignment(right, left.type)) return false;
		}
		else if (left.type.CanConvertPointerTo(right.type)) {
			if (!ConvertForAssignment(left, right.type)) return false;
		}
		else return Error("incompatible pointer comparison", DiagnosticStage::Semantic);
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
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::ICmp;
	instruction.type = left.value.type;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I1);
	instruction.predicate = predicate;
	if (left.type.IsFloating()) {
		instruction.opcode = clover::Opcode::FCmp;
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
		!CurrentBlock().instructions.Append(instruction))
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

bool Parser::EmitCall(Value callee, Value& result) {
	if (callee.has_method_receiver && !callee.direct_function)
		return Error("invalid member function call", DiagnosticStage::Semantic);
	Type function_type = callee.type;
	if (!function_type.IsFunction()) {
		if (!ToRValue(callee) || !callee.type.RemovePointer(function_type) || !function_type.IsFunction())
			return Error("called expression is not a function or function pointer", DiagnosticStage::Semantic);
	}
	const FunctionType* found = FunctionSignature(function_type);
	if (!found) return Error("invalid function signature", DiagnosticStage::Semantic);
	FunctionType signature = *found;
	Type return_type;
	function_type.RemoveFunction(return_type);
	if (return_type.IsRecord()) return Error("record return values are not supported", DiagnosticStage::Semantic);
	for (const Type& parameter : signature.parameter_types)
		if (parameter.IsRecord()) return Error("record parameters are not supported", DiagnosticStage::Semantic);
	if (!Require("(", "expected '(' before call arguments")) return false;
	uni::Vector<Value> arguments;
	if (!Is(")")) {
		for (;;) {
			Value argument;
			if (!ParseAssignment(argument)) return false;
			stduint index = arguments.Count();
			if (index < signature.parameter_types.Count()) {
				const Type& parameter = signature.parameter_types[index];
				if (!ConvertForAssignment(argument, parameter)) return false;
				if (argument.type.IsInteger() && !ConvertInteger(argument, ABIType(parameter))) return false;
			}
			else {
				if (!signature.is_variadic) return Error("function argument count mismatch", DiagnosticStage::Semantic);
				if (!ToRValue(argument)) return false;
				// C++17 [expr.call]: default promotions apply only after the fixed parameters.
				if (argument.type.IsInteger()) {
					if (!ConvertToInt(argument)) return false;
				}
				else if (argument.type.IsFloating() && argument.type.kind == TypeKind::Float) {
					Type promoted;
					promoted.kind = TypeKind::Double;
					if (!ConvertArithmetic(argument, promoted)) return false;
				}
				else if (!argument.type.IsFloating() && !argument.type.IsPointer())
					return Error("unsupported variadic argument type", DiagnosticStage::Semantic);
			}
			if (!arguments.Append(argument)) return Error("not enough memory while parsing arguments");
			if (!Match(",")) break;
		}
	}
	if (!Require(")", "expected ')' after function arguments")) return false;
	if (arguments.Count() < signature.parameter_types.Count())
		return Error("function argument count mismatch", DiagnosticStage::Semantic);
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Call;
	instruction.type = ValueType(ABIType(return_type));
	instruction.is_variadic_call = signature.is_variadic;
	if (signature.is_variadic) instruction.fixed_argument_count =
		signature.parameter_types.Count() + (callee.has_method_receiver ? 1 : 0);
	if (callee.direct_function) instruction.callee = symbols[callee.direct_function - 1].linkage_name;
	else {
		instruction.has_callee_value = true;
		instruction.callee_value = callee.value;
	}
	instruction.has_result = instruction.type != clover::Type::Void;
	if (instruction.has_result) instruction.result = NewValue(instruction.type);
	if (callee.has_method_receiver) {
		clover::CallArgument receiver;
		receiver.value = callee.method_receiver;
		if (!instruction.operands.Append(receiver.value) ||
			!instruction.call_arguments.Append(receiver))
			return Error("not enough memory while passing this argument",
				DiagnosticStage::Lowering);
	}
	for (const Value& argument : arguments) {
		clover::CallArgument call_argument;
		call_argument.value = argument.value;
		if (!instruction.operands.Append(argument.value) || !instruction.call_arguments.Append(call_argument))
			return Error("not enough memory while building function call", DiagnosticStage::Lowering);
	}
	if (!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building function call", DiagnosticStage::Lowering);
	result = Value();
	result.type = ABIType(return_type);
	result.value = instruction.result;
	result.valid = true;
	result.pointee_alignment = return_type.IsPointer() ? 1 : 0;
	return !return_type.IsInteger() || ConvertInteger(result, return_type);
}

bool Parser::ParsePrimary(Value& value) {
	value = Value();
	const frontend_c_preprocessor::Token* token = Current();
	if (!token) return Error("expected expression");
	if (Match("(")) {
		if (!ParseExpression(value)) return false;
		return Require(")", "expected ')' after expression");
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
		if (!active_method_owner)
			return Error("this is only available in a member function",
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
		position++;
		if (!ToRValue(value)) return false;
		Type object_type;
		object_type.kind = TypeKind::Record;
		object_type.record_id = active_method_owner;
		value.pointee_alignment = TypeAlignmentBytes(object_type);
		return true;
	}
	if (token->kind != frontend_c_preprocessor::TokenKind::Identifier && !Is(":"))
		return Error("expected literal, object, or function");

	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	NameLookup found = name.explicitly_qualified ?
		LookupName(name.source_name.reference(), name.namespace_id) :
		LookupName(name.source_name.reference());
	if (!name.explicitly_qualified && active_method_owner &&
		found.kind != NameKind::Local && found.kind != NameKind::TypeAlias) {
		const RecordSymbol& record = records[active_method_owner - 1];
		bool is_member = false;
		for (const RecordMember& member : record.members)
			if (!StrCompare(member.name.reference(), name.source_name.reference())) {
				is_member = true;
				break;
			}
		for (const FunctionSymbol& method : symbols)
			if (method.owner_record_id == active_method_owner &&
				!StrCompare(method.source_name.reference(), name.source_name.reference())) {
				is_member = true;
				break;
			}
		if (is_member) {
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
	if (found.kind == NameKind::TypeAlias)
		return Error("typedef name cannot be used as a value", DiagnosticStage::Semantic);
	if (found.kind == NameKind::Function) {
		value.type = symbols[found.index].type;
		value.valid = true;
		value.is_lvalue = true;
		value.direct_function = found.index + 1;
		return true;
	}

	if (found.kind == NameKind::Local) {
		const Local& local = locals[found.index];
		value.type = local.type;
		value.value = local.address;
		value.valid = true;
		value.is_lvalue = true;
		value.alignment = local.alignment;
		value.direct_function = local.function_index;
		return true;
	}
	if (found.kind != NameKind::Object)
		return Error(Is("(") ? "call to undeclared function" : "unknown identifier in expression", DiagnosticStage::Semantic);
	const ObjectSymbol& object = objects[found.index];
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
	while (Is(".") || Is("->") || Is("[") || Is("(")) {
		if (Is("(")) {
			if (!EmitCall(value, value)) return false;
			continue;
		}
		if (Match("[")) {
			Type element_type;
			stduint alignment = value.alignment;
			if (value.type.IsArray() && value.is_lvalue) value.type.RemoveArray(element_type);
			else {
				if (!ToRValue(value) || !value.type.RemovePointer(element_type))
					return Error("subscript requires an array or object pointer", DiagnosticStage::Semantic);
				alignment = value.pointee_alignment;
			}
			if (!CheckObjectType(element_type)) return false;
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
			value.alignment = alignment && alignment < element_alignment ? alignment :
				alignment ? element_alignment : 1;
			value.pointee_alignment = 0;
			value.direct_function = 0;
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
		value.is_null_pointer_constant = false;
		value.direct_function = 0;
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
		value = Value();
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
		if (!ParseAdditive(right)) return false;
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
