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
	return true;
}

bool Parser::EmitLoad(Value& value) {
	if (!value.valid || !value.is_lvalue)
		return Error("invalid object read", DiagnosticStage::Lowering);
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Load;
	instruction.type = clover::Type::I32;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::I32);
	instruction.alignment = value.alignment;
	if (!instruction.operands.Append(value.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while reading local variable",
			DiagnosticStage::Lowering);
	value.value = instruction.result;
	value.is_lvalue = false;
	value.alignment = 0;
	return true;
}

bool Parser::EmitStore(Value source, const Value& destination) {
	if (destination.type.kind == TypeKind::Int && !ConvertToInt(source))
		return false;
	if (!source.valid || source.is_lvalue || !destination.valid ||
		!destination.is_lvalue)
		return Error("invalid local variable store", DiagnosticStage::Lowering);
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Store;
	instruction.type = clover::Type::I32;
	instruction.alignment = destination.alignment;
	if (!instruction.operands.Append(source.value) ||
		!instruction.operands.Append(destination.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while storing local variable",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ToRValue(Value& value) {
	return value.is_lvalue ? EmitLoad(value) : value.valid;
}

bool Parser::ConvertToInt(Value& value) {
	if (!ToRValue(value)) return false;
	if (value.type.kind == TypeKind::Int) return true;
	if (value.type.kind != TypeKind::Bool)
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
		return EmitConstant((stdsint)magnitude, value);
	}
	if (token->kind != frontend_c_preprocessor::TokenKind::Identifier)
		return Error("expected integer, local variable, or function call");

	uni::String name = token->spelling;
	position++;
	if (Match("(")) {
		stdint symbol_index = FindFunction(name.reference());
		if (symbol_index < 0)
			return Error("call to undeclared function", DiagnosticStage::Semantic);
		const FunctionSymbol& symbol = symbols[(stduint)symbol_index];
		uni::Vector<Value> arguments;
		if (!Is(")")) {
			for (;;) {
				Value argument;
				if (!ParseAssignment(argument) || !ConvertToInt(argument)) return false;
				if (!arguments.Append(argument))
					return Error("not enough memory while parsing arguments");
				if (!Match(",")) break;
			}
		}
		if (!Require(")", "expected ')' after function arguments")) return false;
		if (arguments.Count() != symbol.parameter_types.Count())
			return Error("function argument count mismatch", DiagnosticStage::Semantic);

		clover::Instruction instruction;
		instruction.opcode = clover::Opcode::Call;
		instruction.type = clover::Type::I32;
		instruction.callee = symbol.linkage_name;
		instruction.has_result = true;
		instruction.result = NewValue(clover::Type::I32);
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
		return true;
	}

	Local* local = FindLocal(name.reference());
	if (!local)
		return Error("unknown identifier in expression", DiagnosticStage::Semantic);
	value.type = local->type;
	value.value = local->address;
	value.valid = true;
	value.is_lvalue = true;
	value.alignment = local->alignment;
	return true;
}

bool Parser::ParseUnary(Value& value) {
	if (Is("+") || Is("-")) {
		char operation = Current()->spelling[0];
		position++;
		Value operand;
		return ParseUnary(operand) && EmitUnary(operation, operand, value);
	}
	return ParsePrimary(value);
}

bool Parser::ParseMultiplicative(Value& value) {
	if (!ParseUnary(value)) return false;
	while (Is("*") || Is("/")) {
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
	if (!ParseAssignment(right) || !ToRValue(right)) return false;
	if (!StrCompare(operation.reference(), "=")) {
		if (!EmitStore(right, value)) return false;
		return true;
	}
	Value left = value;
	if (!ToRValue(left)) return false;
	Value result;
	if (!EmitBinary(operation[0], left, right, result) ||
		!EmitStore(result, value)) return false;
	return true;
}

bool Parser::ParseExpression(Value& value) {
	return ParseAssignment(value);
}

}
