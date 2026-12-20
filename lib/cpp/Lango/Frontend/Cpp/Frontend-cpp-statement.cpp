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
	Type base_type;
	if (!ParseType(base_type)) return false;
	for (;;) {
		Declarator declaration;
		if (!ParseDeclarator(base_type, declaration) ||
			!declaration.name.getByteCount()) return Error("expected local declaration name");
		const Type& type = declaration.type;
		const uni::String& name = declaration.name;
		if (type.IsFunction()) {
			if (Is("{") || Is("=")) return Error("block function declaration cannot have a body or initializer");
			stduint begin = scope_begins[scope_begins.Count() - 1].local_begin;
			for (stduint index = begin; index < locals.Count(); index++)
				if (!StrCompare(locals[index].name.reference(), name.reference()) &&
					(!locals[index].function_index || !locals[index].type.IsSame(type)))
					return Error("conflicting block function declaration", DiagnosticStage::Semantic);
			NameLookup previous = LookupName(name.reference());
			if (previous.kind == NameKind::TypeAlias &&
				type_aliases[previous.index].scope_depth == scope_begins.Count())
				return Error("block function conflicts with typedef name", DiagnosticStage::Semantic);
			stduint symbol_index;
			if (!AddSymbol(name, type, symbol_index, false)) return false;
			Local local;
			local.name = name;
			local.type = type;
			local.function_index = symbol_index + 1;
			if (!locals.Append(local)) return Error("not enough memory while declaring block function");
			if (Match(",")) continue;
			break;
		}
		if (!CheckObjectType(type)) return false;
		clover::Value address;
		if (!DeclareLocal(name, type, address)) return false;
		if (Match("=")) {
			if (type.IsArray())
				return Error("array initialization is not supported yet",
					DiagnosticStage::Semantic);
			if (type.IsRecord())
				return Error("record initializers are not supported", DiagnosticStage::Semantic);
			Value initializer;
			if (!ParseAssignment(initializer)) return false;
			Value destination;
			destination.type = type;
			destination.value = address;
			destination.valid = true;
			destination.is_lvalue = true;
			destination.alignment = TypeAlignmentBytes(type);
			if (!EmitStore(initializer, destination, true)) return false;
		}
		else if (type.IsConst() && !type.IsRecord())
			return Error("const object requires an initializer", DiagnosticStage::Semantic);
		if (!Match(",")) break;
	}
	return Require(";", "expected ';' after local declaration");
}

bool Parser::ParseReturn() {
	if (!Require("return", "expected return statement")) return false;
	if (Match(";")) {
		if (!current_return_type.IsVoid())
			return Error("non-void function requires a return value", DiagnosticStage::Semantic);
		clover::Instruction instruction;
		instruction.opcode = clover::Opcode::Ret;
		instruction.type = clover::Type::Void;
		return CurrentBlock().instructions.Append(instruction) ? true :
			Error("not enough memory while building return statement",
				DiagnosticStage::Lowering);
	}
	if (current_return_type.IsVoid())
		return Error("void function cannot return a value", DiagnosticStage::Semantic);
	Value result;
	if (!ParseExpression(result) || !ConvertForAssignment(result, current_return_type) ||
		!Require(";", "expected ';' after return expression")) return false;
	if (current_return_type.IsInteger() && !ConvertInteger(result, ABIType(current_return_type)))
		return false;
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Ret;
	instruction.type = ValueType(ABIType(current_return_type));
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
	if (Is("typedef")) return ParseTypedef();
	if (Is("return")) return ParseReturn();
	if (Is("if")) return ParseIf();
	if (Is("else")) return Error("else has no matching if");
	if (IsTypeStart()) return ParseDeclaration();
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
