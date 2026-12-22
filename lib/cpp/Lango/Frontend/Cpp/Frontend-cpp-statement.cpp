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

bool Parser::ParseStaticLocal(const uni::String& name, const Type& type,
	const DeclarationSpecifiers& specifiers) {
	if (!CheckObjectType(type)) return false;
	stduint scope_begin = scope_begins.Count() ?
		scope_begins[scope_begins.Count() - 1].declaration_begin : 0;
	NameLookup previous = LookupName(name.reference());
	if (previous.kind == NameKind::TypeAlias &&
		scope_begins.Count() && type_aliases[previous.index].scope_depth >=
			scope_begins[scope_begins.Count() - 1].declaration_depth)
		return Error("local variable conflicts with typedef name", DiagnosticStage::Semantic);
	for (stduint index = scope_begin; index < locals.Count(); index++)
		if (!StrCompare(locals[index].name.reference(), name.reference()))
			return Error("redefinition of local variable", DiagnosticStage::Semantic);
	if (type.IsConst() && !Is("="))
		return Error("const object requires an initializer", DiagnosticStage::Semantic);

	StaticLocalObject object;
	ConstantValue constant_value;
	object.type = type;
	object.name = ".L.clover.cpp.static.";
	if (function.symbol_index >= symbols.Count())
		return Error("invalid function while naming static local", DiagnosticStage::Lowering);
	object.name += symbols[function.symbol_index].linkage_name;
	object.name += ".";
	char digits[32];
	stduint count = 0, number = next_static_local++;
	do { digits[count++] = (char)('0' + number % 10); number /= 10; } while (number);
	while (count) object.name << digits[--count];

	if (Match("=")) {
		if (type.IsArray() || type.IsRecord())
			return Error("static array and record initializers are not supported",
				DiagnosticStage::Semantic);
		if (specifiers.is_constexpr) {
			Value value;
			if (!ParseConstantInitializer(type, value, constant_value, true)) return false;
			object.initializer = (stdsint)constant_value.bits;
			object.initializer_high = (stdsint)constant_value.high_bits;
			object.initializer_symbol = constant_value.symbol;
			object.initializer_addend = constant_value.addend;
		}
		else if (type.IsPointer()) {
			bool address_of = Match("&");
			if (address_of || (Current() && Current()->kind ==
				frontend_c_preprocessor::TokenKind::Identifier) || Is(":")) {
				QualifiedName symbol_name;
				if (!ReadQualifiedName(symbol_name)) return false;
				NameLookup found = symbol_name.explicitly_qualified ?
					LookupName(symbol_name.source_name.reference(), symbol_name.namespace_id) :
					LookupName(symbol_name.source_name.reference());
				if (found.kind == NameKind::Ambiguous)
					return Error("ambiguous name in static initializer", DiagnosticStage::Semantic);
				if (found.kind == NameKind::LookupFailure)
					return Error("not enough memory while looking up static initializer", DiagnosticStage::Semantic);
				if (found.function_candidates.Count() > 1 || found.template_candidates.Count())
					return Error("overloaded function address in static initializer is not supported",
						DiagnosticStage::Semantic);
				Type pointed_type;
				if (found.kind == NameKind::Function) {
					pointed_type = symbols[found.index].type;
					object.initializer_symbol = symbols[found.index].linkage_name;
				}
				else if (found.kind == NameKind::Object &&
					(address_of || objects[found.index].type.IsArray())) {
					pointed_type = objects[found.index].type;
					if (!address_of) pointed_type.RemoveArray(pointed_type);
					object.initializer_symbol = objects[found.index].linkage_name;
				}
				else return Error("static pointer initializer requires a declared function or object address",
					DiagnosticStage::Semantic);
				if (!pointed_type.AddPointer() || !pointed_type.CanConvertPointerTo(type))
					return Error("incompatible static pointer initializer",
						DiagnosticStage::Semantic);
			}
			else {
				const frontend_c_preprocessor::Token* token = Current();
				FrontendCType literal_type;
				stdsint literal_value;
				if (!token || token->kind != frontend_c_preprocessor::TokenKind::PPNumber ||
					!frontend_c_detail::ParseIntegerLiteral(token->spelling.reference(),
						data_layout, literal_value, literal_type) || literal_value)
					return Error("static pointer initializer must be null or a symbol address",
						DiagnosticStage::Semantic);
				position++;
			}
		}
		else {
			bool negative = Match("-");
			if (!negative) Match("+");
			const frontend_c_preprocessor::Token* token = Current();
			if (!token || (token->kind != frontend_c_preprocessor::TokenKind::PPNumber &&
				token->kind != frontend_c_preprocessor::TokenKind::CharacterConstant &&
				!Is("true") && !Is("false")))
				return Error("static initializer must be a supported constant expression",
					DiagnosticStage::Semantic);
			Type literal_type;
			stdsint literal_bits, literal_high;
			if (!ParseLiteral(literal_bits, literal_type, literal_high)) return false;
			frontend_c_detail::NumericConstant constant;
			constant.bits = (uint64)literal_bits;
			constant.high_bits = (uint64)literal_high;
			constant.type = literal_type.CArithmeticType();
			if (negative) {
				if (literal_type.kind == TypeKind::LongDouble)
					constant.high_bits ^= uint64(1) << 63;
				else if (literal_type.IsFloating())
					constant.bits ^= literal_type.kind == TypeKind::Float ?
						(uint64(1) << 31) : (uint64(1) << 63);
				else {
					constant.type = frontend_c_detail::PromoteIntegerType(
						literal_type.CArithmeticType(), data_layout);
					unsigned width = frontend_c_detail::IntegerTypeBits(constant.type,
						data_layout);
					if (constant.type.is_signed &&
						constant.bits == (uint64(1) << (width - 1)))
						return Error("signed overflow in static initializer",
							DiagnosticStage::Semantic);
					constant.bits = uint64(0) - constant.bits;
					if (width < 64) constant.bits &= (uint64(1) << width) - 1;
				}
			}
			if (!frontend_c_detail::ConvertNumericConstant(constant,
				type.CArithmeticType(), data_layout))
				return Error("invalid or out-of-range static initializer",
					DiagnosticStage::Semantic);
			object.initializer = type.IsFloating() ? (stdsint)constant.bits :
				frontend_c_detail::SignedConstantValue(constant, data_layout);
			object.initializer_high = (stdsint)constant.high_bits;
		}
	}
	if (type.IsInteger() && type.IsConst()) {
		constant_value.available = true;
		constant_value.bits = (uint64)object.initializer;
	}
	object.constant = constant_value;
	if (!static_locals.Append(object))
		return Error("not enough memory while recording static local", DiagnosticStage::Semantic);

	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::GlobalAddr;
	instruction.source_type = type;
	instruction.type = clover::Type::Ptr;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.name = object.name;
	instruction.alignment = TypeAlignmentBytes(type);
	if (!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while declaring static local", DiagnosticStage::Lowering);
	Local local;
	local.name = name;
	local.type = type;
	local.is_constexpr = specifiers.is_constexpr;
	if (specifiers.is_constexpr || (type.IsInteger() && type.IsConst())) local.constant = constant_value;
	local.address = instruction.result;
	local.alignment = instruction.alignment;
	return locals.Append(local) ? true :
		Error("not enough memory while recording static local", DiagnosticStage::Lowering);
}

bool Parser::ParseDeclaration() {
	DeclarationSpecifiers specifiers;
	if (!ParseDeclarationSpecifiers(specifiers)) return false;
	Type base_type;
	if (!ParseType(base_type)) return false;
	for (;;) {
		Declarator declaration;
		if (!ParseDeclarator(base_type, declaration) ||
			!declaration.name.getByteCount()) return Error("expected local declaration name");
		Type type = declaration.type;
		const uni::String& name = declaration.name;
		if (!type.IsFunction() && !ApplyConstexprObject(type, specifiers)) return false;
		bool constexpr_function = function.symbol_index < symbols.Count() &&
			symbols[function.symbol_index].is_constexpr;
		if (constexpr_function && specifiers.is_static)
			return Error("static local declarations are not permitted in a C++17 constexpr function",
				DiagnosticStage::Semantic);
		if (type.IsReference()) {
			if (specifiers.is_static)
				return Error("static references are not supported",
					DiagnosticStage::Semantic);
			if (!Match("="))
				return Error("reference requires an initializer", DiagnosticStage::Semantic);
			Value initializer;
			if (specifiers.is_constexpr) {
				ConstantValue constant;
				if (!ParseConstantInitializer(type, initializer, constant, true)) return false;
			}
			else if (!ParseAssignment(initializer) || !ConvertForAssignment(initializer, type)) return false;
			Type referred;
			if (!type.RemoveReference(referred))
				return Error("invalid reference declaration", DiagnosticStage::Semantic);
			AnalyzedNode binding;
			binding.kind = SyntaxKind::ReferenceBind;
			binding.source_token = position;
			binding.source_type = referred;
			if (!binding.operands.Append(initializer.value) || !CurrentBlock().nodes.Append(binding))
				return Error("not enough memory while recording reference binding");
			stduint scope_begin = scope_begins.Count() ?
				scope_begins[scope_begins.Count() - 1].declaration_begin : 0;
			NameLookup previous = LookupName(name.reference());
			if (previous.kind == NameKind::TypeAlias &&
				scope_begins.Count() && type_aliases[previous.index].scope_depth >=
					scope_begins[scope_begins.Count() - 1].declaration_depth)
				return Error("local variable conflicts with typedef name", DiagnosticStage::Semantic);
			for (stduint index = scope_begin; index < locals.Count(); index++)
				if (!StrCompare(locals[index].name.reference(), name.reference()))
					return Error("redefinition of local variable", DiagnosticStage::Semantic);
			Local local;
			local.name = name;
			local.type = referred;
			local.address = initializer.value;
			local.alignment = TypeAlignmentBytes(referred);
			if (!locals.Append(local))
				return Error("not enough memory while recording reference", DiagnosticStage::Lowering);
			if (!Match(",")) break;
			continue;
		}
		if (type.IsFunction()) {
			if (specifiers.is_static || specifiers.is_inline)
				return Error("block function declaration cannot use static or inline",
					DiagnosticStage::Semantic);
			if (Is("{") || Is("=")) return Error("block function declaration cannot have a body or initializer");
			stduint begin = scope_begins[scope_begins.Count() - 1].declaration_begin;
			for (stduint index = begin; index < locals.Count(); index++)
				if (!StrCompare(locals[index].name.reference(), name.reference()) &&
					(!locals[index].function_index || !locals[index].type.IsSame(type)))
					return Error("conflicting block function declaration", DiagnosticStage::Semantic);
			NameLookup previous = LookupName(name.reference());
			if (previous.kind == NameKind::TypeAlias &&
				type_aliases[previous.index].scope_depth >=
					scope_begins[scope_begins.Count() - 1].declaration_depth)
				return Error("block function conflicts with typedef name", DiagnosticStage::Semantic);
			stduint symbol_index;
			if (!AddSymbol(name, type, symbol_index, false, specifiers)) return false;
			Local local;
			local.name = name;
			local.type = type;
			local.function_index = symbol_index + 1;
			if (!locals.Append(local)) return Error("not enough memory while declaring block function");
			if (Match(",")) continue;
			break;
		}
		if (specifiers.is_inline)
			return Error("inline specifier requires a function declarator",
				DiagnosticStage::Semantic);
		if (specifiers.is_static) {
			if (!ParseStaticLocal(name, type, specifiers)) return false;
			if (!Match(",")) break;
			continue;
		}
		if (!CheckObjectType(type)) return false;
		ExpressionReference address;
		if (!DeclareLocal(name, type, address)) return false;
		stduint local_index = locals.Count() - 1;
		locals[local_index].is_constexpr = specifiers.is_constexpr;
		bool has_initializer = Match("=");
		if (type.IsRecord() && (has_initializer || Is("{"))) {
			if (has_initializer && !Is("{"))
				return Error("record copy initialization is not supported",
					DiagnosticStage::Semantic);
			const RecordSymbol& record = records[type.record_id - 1];
			if (record.kind == RecordKind::Union)
				return Error("union aggregate initialization is not supported",
					DiagnosticStage::Semantic);
			for (const RecordMember& member : record.members)
				if (member.access != MemberAccess::Public ||
					(!member.type.IsArithmetic() && !member.type.IsPointer()))
					return Error("aggregate initialization requires public scalar members",
						DiagnosticStage::Semantic);
			if (!Require("{", "expected '{' for record aggregate initialization")) return false;
			Value object;
			object.type = type;
			object.value = address;
			object.valid = object.is_lvalue = true;
			object.alignment = TypeAlignmentBytes(type);
			stduint member_index = 0;
			while (!Is("}")) {
				if (!Current()) return Error("expected '}' after record initializer");
				if (member_index >= record.members.Count())
					return Error("too many record initializer elements",
						DiagnosticStage::Semantic);
				const RecordMember& member = record.members.begin()[member_index++];
				Value initializer, destination;
				if (!ParseAssignment(initializer) ||
					!LowerMember(object, member.name, destination) ||
					!EmitStore(initializer, destination, true)) return false;
				if (!Match(",")) break;
				if (Is("}")) break;
			}
			if (!Require("}", "expected '}' after record initializer")) return false;
			while (member_index < record.members.Count()) {
				const RecordMember& member = record.members.begin()[member_index++];
				Value zero, destination;
				Type zero_type;
				if (member.type.IsPointer()) {
					if (!EmitConstant(0, zero, zero_type)) return false;
					zero.is_null_pointer_constant = true;
					if (!ConvertForAssignment(zero, member.type)) return false;
				}
				else if (!EmitConstant(0, zero, member.type)) return false;
				if (!LowerMember(object, member.name, destination) ||
					!EmitStore(zero, destination, true)) return false;
			}
		}
		else if (has_initializer) {
			if (type.IsArray())
				return Error("array initialization is not supported yet",
					DiagnosticStage::Semantic);
			if (type.IsRecord()) return Error("record initializer requires braces",
				DiagnosticStage::Semantic);
			Value initializer;
			if (specifiers.is_constexpr || (type.IsInteger() && type.IsConst())) {
				ConstantValue constant;
				if (!ParseConstantInitializer(type, initializer, constant, specifiers.is_constexpr)) return false;
				locals[local_index].constant = constant;
			}
			else if (!ParseAssignment(initializer)) return false;
			Value destination;
			destination.type = type;
			destination.value = address;
			destination.valid = true;
			destination.is_lvalue = true;
			destination.alignment = TypeAlignmentBytes(type);
			if (!EmitStore(initializer, destination, true)) return false;
		}
		else if (type.IsConst())
			return Error("const object requires an initializer", DiagnosticStage::Semantic);
		else if (constexpr_function)
			return Error("uninitialized local object in a C++17 constexpr function", DiagnosticStage::Semantic);
		if (!Match(",")) break;
	}
	return Require(";", "expected ';' after local declaration");
}

bool Parser::ParseReturn() {
	if (!Require("return", "expected return statement")) return false;
	if (Match(";")) {
		if (!current_return_type.IsVoid())
			return Error("non-void function requires a return value", DiagnosticStage::Semantic);
		AnalyzedNode instruction;
		instruction.source_token = position;
		instruction.kind = SyntaxKind::Ret;
		instruction.type = clover::Type::Void;
		return CurrentBlock().nodes.Append(instruction) ? true :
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
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Ret;
	instruction.type = ValueType(ABIType(current_return_type));
	if (!instruction.operands.Append(result.value) ||
		!CurrentBlock().nodes.Append(instruction))
		return Error("not enough memory while building return statement",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ParseControlledStatement(bool check_parent_declarations) {
	if (Is("{") && !check_parent_declarations) return ParseBlock(true);
	if (!Current() || Is("}") || Is("else"))
		return Error("control statement requires a statement");
	if (!EnterScope()) return false;
	function.blocks[current_block].object_scope = true;
	if (check_parent_declarations && scope_begins.Count() >= 2) {
		ScopeFrame& body_scope = scope_begins[scope_begins.Count() - 1];
		body_scope.declaration_begin = scope_begins[scope_begins.Count() - 2].local_begin;
		body_scope.declaration_depth = scope_begins.Count() - 1;
	}
	bool parsed = Is("{") ? ParseBlock(false) : ParseStatement();
	LeaveScope();
	return parsed;
}

bool Parser::ParseIf() {
	if (!Require("if", "expected if statement") ||
		!Require("(", "expected '(' after if")) return false;
	Value condition;
	if (!ParseExpression(condition) || !ToCondition(condition) ||
		!Require(")", "expected ')' after if condition")) return false;

	stduint parent_block = current_block;
	AnalyzedBlock branch;
	if (!function.blocks.Append(branch))
		return Error("not enough memory while recording if body", DiagnosticStage::Semantic);
	stduint then_block = function.blocks.Count() - 1;
	if (!function.blocks.Append(branch))
		return Error("not enough memory while recording else body", DiagnosticStage::Semantic);
	stduint else_block = function.blocks.Count() - 1;
	AnalyzedNode selection;
	selection.source_token = position;
	selection.kind = SyntaxKind::If;
	selection.then_block = then_block;
	selection.else_block = else_block;
	if (!selection.operands.Append(condition.value) ||
		!CurrentBlock().nodes.Append(selection))
		return Error("not enough memory while recording if statement", DiagnosticStage::Semantic);
	current_block = then_block;
	if (!ParseControlledStatement()) return false;
	current_block = else_block;
	if (Match("else")) {
		if (!ParseControlledStatement()) return false;
	}
	current_block = parent_block;
	return true;
}

bool Parser::ParseExpressionStatement() {
	Value result;
	return ParseExpression(result) &&
		Require(";", "expected ';' after expression");
}

bool Parser::ParseWhile() {
	stduint source_token = position;
	if (!Require("while", "expected while statement") ||
		!Require("(", "expected '(' after while")) return false;
	stduint parent_block = current_block;
	AnalyzedNode loop;
	loop.kind = SyntaxKind::While;
	loop.source_token = source_token;
	AnalyzedBlock block;
	loop.condition_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording loop condition", DiagnosticStage::Semantic);
	current_block = loop.condition_block;
	if (IsTypeStart()) return Error("loop condition declarations are not supported", DiagnosticStage::Semantic);
	Value condition;
	if (!ParseExpression(condition) || !ToCondition(condition) ||
		!Require(")", "expected ')' after while condition")) return false;
	if (!loop.operands.Append(condition.value))
		return Error("not enough memory while recording while condition", DiagnosticStage::Semantic);
	loop.body_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording loop body", DiagnosticStage::Semantic);
	current_block = loop.body_block;
	loop_depth++;
	bool parsed = ParseControlledStatement();
	loop_depth--;
	current_block = parent_block;
	if (!parsed) return false;
	return CurrentBlock().nodes.Append(loop) ? true :
		Error("not enough memory while recording while statement", DiagnosticStage::Semantic);
}

bool Parser::ParseDoWhile() {
	stduint source_token = position;
	if (!Require("do", "expected do statement")) return false;
	stduint parent_block = current_block;
	AnalyzedNode loop;
	loop.kind = SyntaxKind::DoWhile;
	loop.source_token = source_token;
	AnalyzedBlock block;
	loop.body_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording loop body", DiagnosticStage::Semantic);
	current_block = loop.body_block;
	loop_depth++;
	bool parsed = ParseControlledStatement();
	loop_depth--;
	if (!parsed || !Require("while", "expected 'while' after do body") ||
		!Require("(", "expected '(' after while")) return false;
	loop.condition_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording loop condition", DiagnosticStage::Semantic);
	current_block = loop.condition_block;
	Value condition;
	if (!ParseExpression(condition) || !ToCondition(condition) ||
		!Require(")", "expected ')' after do-while condition") ||
		!Require(";", "expected ';' after do-while condition")) return false;
	if (!loop.operands.Append(condition.value))
		return Error("not enough memory while recording do-while condition", DiagnosticStage::Semantic);
	current_block = parent_block;
	return CurrentBlock().nodes.Append(loop) ? true :
		Error("not enough memory while recording do-while statement", DiagnosticStage::Semantic);
}

bool Parser::ParseFor() {
	stduint source_token = position;
	if (!Require("for", "expected for statement") ||
		!Require("(", "expected '(' after for") || !EnterScope()) return false;
	stduint parent_block = current_block;
	AnalyzedNode loop;
	loop.kind = SyntaxKind::For;
	loop.source_token = source_token;
	AnalyzedBlock block;
	loop.init_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording for initializer", DiagnosticStage::Semantic);
	current_block = loop.init_block;
	if (Is("typedef")) {
		if (!ParseTypedef()) return false;
	}
	else if (Is("using")) {
		return Error("using is not permitted in a C++17 for initializer", DiagnosticStage::Parser);
	}
	else if (IsTypeStart() || Is("static") || Is("inline") || Is("constexpr")) {
		if (!ParseDeclaration()) return false;
	}
	else if (!Match(";") && !ParseExpressionStatement()) return false;
	loop.condition_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording for condition", DiagnosticStage::Semantic);
	current_block = loop.condition_block;
	Value condition;
	if (Match(";")) {
		Type bool_type;
		bool_type.kind = TypeKind::Bool;
		bool_type.is_unsigned = true;
		if (!EmitConstant(1, condition, bool_type)) return false;
	}
	else {
		if (IsTypeStart()) return Error("loop condition declarations are not supported", DiagnosticStage::Semantic);
		if (!ParseExpression(condition) || !ToCondition(condition) ||
			!Require(";", "expected ';' after for condition")) return false;
	}
	if (!loop.operands.Append(condition.value))
		return Error("not enough memory while recording for condition", DiagnosticStage::Semantic);
	loop.step_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording for iteration", DiagnosticStage::Semantic);
	current_block = loop.step_block;
	if (!Is(")")) {
		Value step;
		if (!ParseExpression(step)) return false;
	}
	if (!Require(")", "expected ')' after for iteration")) return false;
	loop.body_block = function.blocks.Count();
	if (!function.blocks.Append(block))
		return Error("not enough memory while recording loop body", DiagnosticStage::Semantic);
	current_block = loop.body_block;
	loop_depth++;
	// C++17 [stmt.for]: the initializer and outermost body cannot redeclare the same name.
	bool parsed = ParseControlledStatement(true);
	loop_depth--;
	LeaveScope();
	current_block = parent_block;
	if (!parsed) return false;
	return CurrentBlock().nodes.Append(loop) ? true :
		Error("not enough memory while recording for statement", DiagnosticStage::Semantic);
}

bool Parser::ParseBreak() {
	stduint source_token = position;
	if (!Require("break", "expected break statement")) return false;
	if (!loop_depth) return Error("break statement not within a loop", DiagnosticStage::Semantic);
	if (!Require(";", "expected ';' after break")) return false;
	AnalyzedNode statement;
	statement.kind = SyntaxKind::Break;
	statement.source_token = source_token;
	return CurrentBlock().nodes.Append(statement) ? true :
		Error("not enough memory while recording break statement", DiagnosticStage::Semantic);
}

bool Parser::ParseContinue() {
	stduint source_token = position;
	if (!Require("continue", "expected continue statement")) return false;
	if (!loop_depth) return Error("continue statement not within a loop", DiagnosticStage::Semantic);
	if (!Require(";", "expected ';' after continue")) return false;
	AnalyzedNode statement;
	statement.kind = SyntaxKind::Continue;
	statement.source_token = source_token;
	return CurrentBlock().nodes.Append(statement) ? true :
		Error("not enough memory while recording continue statement", DiagnosticStage::Semantic);
}

bool Parser::ParseStatement() {
	if (Is("{")) return ParseBlock(true);
	if (Is("typedef")) return ParseTypedef();
	if (Is("using")) return ParseUsing();
	if (Is("static") || Is("inline") || Is("constexpr")) return ParseDeclaration();
	if (Is("return")) return ParseReturn();
	if (Is("if")) return ParseIf();
	if (Is("while")) return ParseWhile();
	if (Is("do")) return ParseDoWhile();
	if (Is("for")) return ParseFor();
	if (Is("break")) return ParseBreak();
	if (Is("continue")) return ParseContinue();
	if (Is("else")) return Error("else has no matching if");
	if (IsTypeStart()) return ParseDeclaration();
	if (Match(";")) return true;
	return ParseExpressionStatement();
}

bool Parser::ParseBlock(bool create_scope) {
	if (!Require("{", "expected '{' before function body")) return false;
	stduint parent_block = current_block;
	if (create_scope) {
		if (!EnterScope()) return false;
		AnalyzedBlock compound;
		compound.object_scope = true;
		if (!function.blocks.Append(compound))
			return Error("not enough memory while recording compound statement", DiagnosticStage::Semantic);
		AnalyzedNode statement;
		statement.source_token = position;
		statement.kind = SyntaxKind::Block;
		statement.then_block = function.blocks.Count() - 1;
		if (!CurrentBlock().nodes.Append(statement))
			return Error("not enough memory while recording compound statement", DiagnosticStage::Semantic);
		current_block = statement.then_block;
	}
	while (!Is("}")) {
		if (!Current()) {
			if (create_scope) LeaveScope();
			return Error("expected '}' after compound statement");
		}
		if (!ParseStatement()) {
			if (create_scope) LeaveScope();
			return false;
		}
	}
	position++;
	if (create_scope) LeaveScope();
	current_block = parent_block;
	return true;
}

bool Parser::LowerBlock(const AnalyzedFunction& source, stduint source_block,
	clover::Function& destination, stduint& destination_block,
	uni::Vector<clover::Value>& lowered_values, unsigned& next_ir_value, unsigned depth,
	stduint break_block, stduint continue_block) {
	if (depth >= 256 || source_block >= source.blocks.Count())
		return Error("invalid or excessively nested analyzed statement block",
			DiagnosticStage::Lowering);
	for (const AnalyzedNode& node : source.blocks.begin()[source_block].nodes) {
		position = node.source_token;
		if (node.kind == SyntaxKind::ReferenceBind) continue;
		const clover::BasicBlock& previous = destination.blocks[destination_block];
		bool terminated = previous.instructions.Count() &&
			(previous.instructions.begin()[previous.instructions.Count() - 1].opcode == clover::Opcode::Ret ||
			 previous.instructions.begin()[previous.instructions.Count() - 1].opcode == clover::Opcode::Jmp);
		if (terminated) {
			clover::BasicBlock unreachable;
			unreachable.name = "unreachable.";
			char digits[32];
			stduint count = 0, number = destination.blocks.Count();
			do { digits[count++] = '0' + number % 10; number /= 10; } while (number);
			while (count) unreachable.name << digits[--count];
			if (!destination.blocks.Append(unreachable))
				return Error("not enough memory while lowering unreachable statement",
					DiagnosticStage::Lowering);
			destination_block = destination.blocks.Count() - 1;
		}
		if (node.kind == SyntaxKind::Block) {
			if (!LowerBlock(source, node.then_block, destination, destination_block,
				lowered_values, next_ir_value, depth + 1, break_block, continue_block))
				return false;
			continue;
		}
		if (node.kind == SyntaxKind::Break || node.kind == SyntaxKind::Continue) {
			stduint target_block = node.kind == SyntaxKind::Break ? break_block : continue_block;
			if (target_block >= destination.blocks.Count())
				return Error("analyzed jump has no enclosing loop target", DiagnosticStage::Lowering);
			clover::Instruction jump;
			jump.opcode = clover::Opcode::Jmp;
			jump.target = destination.blocks[target_block].name;
			if (!destination.blocks[destination_block].instructions.Append(jump))
				return Error("not enough memory while lowering loop jump", DiagnosticStage::Lowering);
			continue;
		}
		if (node.kind == SyntaxKind::While || node.kind == SyntaxKind::DoWhile ||
			node.kind == SyntaxKind::For) {
			bool is_for = node.kind == SyntaxKind::For;
			if (node.operands.Count() != 1)
				return Error("analyzed loop has no condition", DiagnosticStage::Lowering);
			if (is_for && !LowerBlock(source, node.init_block, destination, destination_block,
				lowered_values, next_ir_value, depth + 1, break_block, continue_block)) return false;
			stduint loop_begin = destination.blocks.Count();
			const char* prefix = is_for ? "for." : node.kind == SyntaxKind::While ? "while." : "do.";
			const char* suffixes[] = { "cond.", "body.", "step.", "end." };
			for (stduint index = 0; index < 4; index++) {
				if (index == 2 && !is_for) continue;
				clover::BasicBlock block;
				block.name = prefix;
				for (const char* letter = suffixes[index]; *letter; letter++) block.name << *letter;
				char digits[32];
				stduint count = 0, number = loop_begin;
				do { digits[count++] = '0' + number % 10; number /= 10; } while (number);
				while (count) block.name << digits[--count];
				if (!destination.blocks.Append(block))
					return Error("not enough memory while lowering loop blocks", DiagnosticStage::Lowering);
			}
			stduint condition_target = loop_begin;
			stduint body_target = loop_begin + 1;
			stduint step_target = is_for ? loop_begin + 2 : condition_target;
			stduint end_target = loop_begin + (is_for ? 3 : 2);
			clover::Instruction entry_jump;
			entry_jump.opcode = clover::Opcode::Jmp;
			entry_jump.target = destination.blocks[node.kind == SyntaxKind::DoWhile ?
				body_target : condition_target].name;
			if (!destination.blocks[destination_block].instructions.Append(entry_jump))
				return Error("not enough memory while entering loop", DiagnosticStage::Lowering);
			destination_block = condition_target;
			if (!LowerBlock(source, node.condition_block, destination, destination_block,
				lowered_values, next_ir_value, depth + 1, break_block, continue_block)) return false;
			unsigned condition_id = node.operands.begin()[0].id;
			if (condition_id >= lowered_values.Count() || lowered_values[condition_id].type != clover::Type::I1)
				return Error("invalid analyzed loop condition", DiagnosticStage::Lowering);
			clover::Instruction selection;
			selection.opcode = clover::Opcode::Jmp;
			selection.type = clover::Type::I1;
			selection.target = destination.blocks[body_target].name;
			selection.target_false = destination.blocks[end_target].name;
			if (!selection.operands.Append(lowered_values[condition_id]) ||
				!destination.blocks[destination_block].instructions.Append(selection))
				return Error("not enough memory while lowering loop condition", DiagnosticStage::Lowering);
			destination_block = body_target;
			if (!LowerBlock(source, node.body_block, destination, destination_block,
				lowered_values, next_ir_value, depth + 1, end_target, step_target)) return false;
			const clover::BasicBlock& body_tail = destination.blocks[destination_block];
			bool body_terminated = body_tail.instructions.Count() &&
				(body_tail.instructions.begin()[body_tail.instructions.Count() - 1].opcode == clover::Opcode::Ret ||
				 body_tail.instructions.begin()[body_tail.instructions.Count() - 1].opcode == clover::Opcode::Jmp);
			if (!body_terminated) {
				clover::Instruction jump;
				jump.opcode = clover::Opcode::Jmp;
				jump.target = destination.blocks[step_target].name;
				if (!destination.blocks[destination_block].instructions.Append(jump))
					return Error("not enough memory while continuing loop", DiagnosticStage::Lowering);
			}
			if (is_for) {
				destination_block = step_target;
				if (!LowerBlock(source, node.step_block, destination, destination_block,
					lowered_values, next_ir_value, depth + 1, break_block, continue_block)) return false;
				clover::Instruction jump;
				jump.opcode = clover::Opcode::Jmp;
				jump.target = destination.blocks[condition_target].name;
				if (!destination.blocks[destination_block].instructions.Append(jump))
					return Error("not enough memory while repeating for loop", DiagnosticStage::Lowering);
			}
			destination_block = end_target;
			continue;
		}
		if (node.kind == SyntaxKind::If) {
			if (node.operands.Count() != 1)
				return Error("analyzed if statement has no condition", DiagnosticStage::Lowering);
			stduint branch_begin = destination.blocks.Count();
			const char* prefixes[] = { "if.then.", "if.else.", "if.end." };
			for (const char* prefix : prefixes) {
				clover::BasicBlock branch;
				branch.name = prefix;
				char digits[32];
				stduint count = 0, number = branch_begin;
				do { digits[count++] = '0' + number % 10; number /= 10; } while (number);
				while (count) branch.name << digits[--count];
				if (!destination.blocks.Append(branch))
					return Error("not enough memory while lowering conditional blocks",
						DiagnosticStage::Lowering);
			}
			clover::Instruction selection;
			selection.opcode = clover::Opcode::Jmp;
			selection.type = clover::Type::I1;
			selection.target = destination.blocks[branch_begin].name;
			selection.target_false = destination.blocks[branch_begin + 1].name;
			unsigned condition_id = node.operands.begin()[0].id;
			if (condition_id >= lowered_values.Count() ||
				lowered_values[condition_id].type != clover::Type::I1)
				return Error("invalid analyzed condition value", DiagnosticStage::Lowering);
			clover::Value condition = lowered_values[condition_id];
			if (!selection.operands.Append(condition) ||
				!destination.blocks[destination_block].instructions.Append(selection))
				return Error("not enough memory while lowering conditional jump",
					DiagnosticStage::Lowering);
			for (stduint branch = 0; branch < 2; branch++) {
				destination_block = branch_begin + branch;
				if (!LowerBlock(source, branch ? node.else_block : node.then_block,
					destination, destination_block, lowered_values, next_ir_value, depth + 1,
					break_block, continue_block)) return false;
				const clover::BasicBlock& tail = destination.blocks[destination_block];
				bool tail_terminated = tail.instructions.Count() &&
					(tail.instructions.begin()[tail.instructions.Count() - 1].opcode == clover::Opcode::Ret ||
					 tail.instructions.begin()[tail.instructions.Count() - 1].opcode == clover::Opcode::Jmp);
				if (!tail_terminated) {
					clover::Instruction jump;
					jump.opcode = clover::Opcode::Jmp;
					jump.target = destination.blocks[branch_begin + 2].name;
					if (!destination.blocks[destination_block].instructions.Append(jump))
						return Error("not enough memory while lowering conditional continuation",
							DiagnosticStage::Lowering);
				}
			}
			destination_block = branch_begin + 2;
			continue;
		}
		clover::Instruction instruction;
		switch (node.kind) {
		case SyntaxKind::Const: instruction.opcode = clover::Opcode::Const; break;
		case SyntaxKind::FConst: instruction.opcode = clover::Opcode::FConst; break;
		case SyntaxKind::Local: instruction.opcode = clover::Opcode::Local; break;
		case SyntaxKind::Load: instruction.opcode = clover::Opcode::Load; break;
		case SyntaxKind::Store: instruction.opcode = clover::Opcode::Store; break;
		case SyntaxKind::Add: instruction.opcode = clover::Opcode::Add; break;
		case SyntaxKind::Sub: instruction.opcode = clover::Opcode::Sub; break;
		case SyntaxKind::Mul: instruction.opcode = clover::Opcode::Mul; break;
		case SyntaxKind::SDiv: instruction.opcode = clover::Opcode::SDiv; break;
		case SyntaxKind::UDiv: instruction.opcode = clover::Opcode::UDiv; break;
		case SyntaxKind::SRem: instruction.opcode = clover::Opcode::SRem; break;
		case SyntaxKind::URem: instruction.opcode = clover::Opcode::URem; break;
		case SyntaxKind::And: instruction.opcode = clover::Opcode::And; break;
		case SyntaxKind::Xor: instruction.opcode = clover::Opcode::Xor; break;
		case SyntaxKind::Or: instruction.opcode = clover::Opcode::Or; break;
		case SyntaxKind::Shl: instruction.opcode = clover::Opcode::Shl; break;
		case SyntaxKind::AShr: instruction.opcode = clover::Opcode::AShr; break;
		case SyntaxKind::LShr: instruction.opcode = clover::Opcode::LShr; break;
		case SyntaxKind::FAdd: instruction.opcode = clover::Opcode::FAdd; break;
		case SyntaxKind::FSub: instruction.opcode = clover::Opcode::FSub; break;
		case SyntaxKind::FMul: instruction.opcode = clover::Opcode::FMul; break;
		case SyntaxKind::FDiv: instruction.opcode = clover::Opcode::FDiv; break;
		case SyntaxKind::FNeg: instruction.opcode = clover::Opcode::FNeg; break;
		case SyntaxKind::ICmp: instruction.opcode = clover::Opcode::ICmp; break;
		case SyntaxKind::FCmp: instruction.opcode = clover::Opcode::FCmp; break;
		case SyntaxKind::Trunc: instruction.opcode = clover::Opcode::Trunc; break;
		case SyntaxKind::SExt: instruction.opcode = clover::Opcode::SExt; break;
		case SyntaxKind::ZExt: instruction.opcode = clover::Opcode::ZExt; break;
		case SyntaxKind::SIToFP: instruction.opcode = clover::Opcode::SIToFP; break;
		case SyntaxKind::UIToFP: instruction.opcode = clover::Opcode::UIToFP; break;
		case SyntaxKind::FPToSI: instruction.opcode = clover::Opcode::FPToSI; break;
		case SyntaxKind::FPToUI: instruction.opcode = clover::Opcode::FPToUI; break;
		case SyntaxKind::FPExt: instruction.opcode = clover::Opcode::FPExt; break;
		case SyntaxKind::FPTrunc: instruction.opcode = clover::Opcode::FPTrunc; break;
		case SyntaxKind::IntToPtr: instruction.opcode = clover::Opcode::IntToPtr; break;
		case SyntaxKind::PtrToInt: instruction.opcode = clover::Opcode::PtrToInt; break;
		case SyntaxKind::PtrAdd: instruction.opcode = clover::Opcode::PtrAdd; break;
		case SyntaxKind::FunctionAddr: instruction.opcode = clover::Opcode::FunctionAddr; break;
		case SyntaxKind::GlobalAddr: instruction.opcode = clover::Opcode::GlobalAddr; break;
		case SyntaxKind::Call: instruction.opcode = clover::Opcode::Call; break;
		case SyntaxKind::Ret: instruction.opcode = clover::Opcode::Ret; break;
		default: return Error("unsupported analyzed expression", DiagnosticStage::Lowering);
		}
		instruction.type = node.type;
		instruction.has_object_type = node.has_object_type;
		if (node.has_object_type) instruction.object_type = CloverObjectType(node.source_type);
		instruction.has_result = node.has_result;
		if (node.has_result) {
			if (node.result.id >= lowered_values.Count() ||
				lowered_values[node.result.id].type != clover::Type::Void)
				return Error("duplicate or invalid analyzed expression value", DiagnosticStage::Lowering);
			instruction.result.type = node.result.type;
			instruction.result.id = next_ir_value++;
			lowered_values[node.result.id] = instruction.result;
		}
		instruction.immediate = node.immediate;
		instruction.immediate_high = node.immediate_high;
		instruction.alignment = node.alignment;
		instruction.name = node.name;
		instruction.callee = node.callee;
		instruction.has_callee_value = node.has_callee_value;
		if (node.has_callee_value) {
			if (node.callee_value.id >= lowered_values.Count() ||
				lowered_values[node.callee_value.id].type != clover::Type::Ptr)
				return Error("invalid analyzed function pointer", DiagnosticStage::Lowering);
			instruction.callee_value = lowered_values[node.callee_value.id];
		}
		instruction.is_variadic_call = node.is_variadic_call;
		instruction.fixed_argument_count = node.fixed_argument_count;
		instruction.predicate = node.predicate;
		instruction.float_predicate = node.float_predicate;
		for (const ExpressionReference& operand : node.operands) {
			if (operand.id >= lowered_values.Count() ||
				lowered_values[operand.id].type != operand.type || operand.type == clover::Type::Void)
				return Error("unresolved analyzed expression operand", DiagnosticStage::Lowering);
			if (!instruction.operands.Append(lowered_values[operand.id]))
				return Error("not enough memory while lowering expression operands",
					DiagnosticStage::Lowering);
		}
		for (const AnalyzedCallArgument& source_argument : node.call_arguments) {
			clover::CallArgument argument;
			if (source_argument.value.id >= lowered_values.Count() ||
				lowered_values[source_argument.value.id].type != source_argument.value.type)
				return Error("unresolved analyzed call argument", DiagnosticStage::Lowering);
			argument.value = lowered_values[source_argument.value.id];
			if (!instruction.call_arguments.Append(argument))
				return Error("not enough memory while lowering call arguments",
					DiagnosticStage::Lowering);
		}
		if (!destination.blocks[destination_block].instructions.Append(instruction))
			return Error("not enough memory while lowering expression", DiagnosticStage::Lowering);
	}
	return true;
}

}
