// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Statements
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

bool Parser::ParseDeclaration() {
	Type type;
	if (!ParseType(type)) return false;
	for (;;) {
		uni::String name;
		if (!ReadIdentifier(name, "expected local variable name")) return false;
		clover::Value address;
		if (!DeclareLocal(name, type, address)) return false;
		if (Match("=")) {
			Value initializer;
			if (!ParseAssignment(initializer) || !ToRValue(initializer)) return false;
			Value destination;
			destination.type = type;
			destination.value = address;
			destination.valid = true;
			destination.is_lvalue = true;
			destination.alignment = 4;
			if (!EmitStore(initializer, destination)) return false;
		}
		if (!Match(",")) break;
	}
	return Require(";", "expected ';' after local declaration");
}

bool Parser::ParseReturn() {
	if (!Require("return", "expected return statement")) return false;
	Value result;
	if (!ParseExpression(result) || !ConvertToInt(result) ||
		!Require(";", "expected ';' after return expression")) return false;
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Ret;
	instruction.type = clover::Type::I32;
	if (!instruction.operands.Append(result.value) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building return statement",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ParseControlledStatement() {
	if (Is("{")) return ParseBlock(true);
	if (!Current() || Is("}") || Is("else"))
		return Error("if requires a statement");
	if (!EnterScope()) return false;
	bool parsed = ParseStatement();
	LeaveScope();
	return parsed;
}

bool Parser::ParseIf() {
	if (!Require("if", "expected if statement") ||
		!Require("(", "expected '(' after if")) return false;
	Value condition;
	if (!ParseExpression(condition) || !ToCondition(condition) ||
		!Require(")", "expected ')' after if condition")) return false;

	stduint then_block = NewBlock("if.then");
	stduint else_block = NewBlock("if.else");
	stduint end_block = NewBlock("if.end");
	if (!EmitJump(condition.value, then_block, else_block)) return false;

	current_block = then_block;
	if (!ParseControlledStatement()) return false;
	if (!BlockTerminated() && !EmitJump(end_block)) return false;

	current_block = else_block;
	if (Match("else")) {
		if (!ParseControlledStatement()) return false;
	}
	if (!BlockTerminated() && !EmitJump(end_block)) return false;
	current_block = end_block;
	return true;
}

bool Parser::ParseExpressionStatement() {
	Value result;
	return ParseExpression(result) &&
		Require(";", "expected ';' after expression");
}

bool Parser::ParseStatement() {
	if (Is("{")) return ParseBlock(true);
	if (Is("return")) return ParseReturn();
	if (Is("if")) return ParseIf();
	if (Is("else")) return Error("else has no matching if");
	if (Is("int")) return ParseDeclaration();
	if (Match(";")) return true;
	return ParseExpressionStatement();
}

bool Parser::ParseBlock(bool create_scope) {
	if (!Require("{", "expected '{' before function body")) return false;
	if (create_scope && !EnterScope()) return false;
	while (!Is("}")) {
		if (!Current()) {
			if (create_scope) LeaveScope();
			return Error("expected '}' after compound statement");
		}
		if (!ParseStatement()) {
			if (create_scope) LeaveScope();
			return false;
		}
		if (BlockTerminated() && !Is("}")) current_block = NewBlock("unreachable");
	}
	position++;
	if (create_scope) LeaveScope();
	return true;
}

}
