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
#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace uni::lango::frontend_cpp_internal {

bool Parser::ParseStaticLocal(const uni::String& name, const Type& type,
	const DeclarationSpecifiers& specifiers) {
	if (!CheckObjectType(type)) return false;
	if (!CheckObjectMaterialization(type)) return false;
	Type materialized = type;
	while (materialized.IsArray())
		if (!materialized.RemoveArray(materialized)) return false;
	if (materialized.IsRecord() && records[materialized.record_id - 1].has_virtual_functions)
		return Error("static polymorphic objects are not supported yet", DiagnosticStage::Semantic);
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
	object.alignment = specifiers.alignment ? specifiers.alignment : TypeAlignmentBytes(type);
	if (object.alignment < TypeAlignmentBytes(type)) return Error("alignb cannot reduce object alignment");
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
		Value value;
		if (!ParseConstantInitializer(type, value, constant_value, true, false, false, false,
			false, !specifiers.is_constexpr)) return false;
		object.initializer = (stdsint)constant_value.bits;
		object.initializer_high = (stdsint)constant_value.high_bits;
		object.initializer_symbol = constant_value.symbol;
		object.initializer_addend = constant_value.addend;
	}
	if (type.IsInteger() && type.IsConst() && !constant_value.requires_static_folding) {
		constant_value.available = true;
		constant_value.bits = (uint64)object.initializer;
	}
	if (specifiers.is_constexpr || (type.IsInteger() && type.IsConst() &&
		!constant_value.requires_static_folding)) object.constant = constant_value;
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
	instruction.alignment = object.alignment;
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
	if (!ParseType(base_type, &specifiers)) return false;
	if (base_type.kind == TypeKind::Enum && Match(";")) return true;
	for (;;) {
		Declarator declaration;
		if (!ParseDeclarator(base_type, declaration, false, 0, true, specifiers.is_extern) ||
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
			ConstantValue reference_constant;
			if (!ParseConstantInitializer(type, initializer, reference_constant, specifiers.is_constexpr)) return false;
			if (initializer.is_temporary)
				return Error("temporary lifetime extension is not supported", DiagnosticStage::Semantic);
			Type referred;
			if (!type.RemoveReference(referred))
				return Error("invalid reference declaration", DiagnosticStage::Semantic);
			AnalyzedNode binding;
			binding.kind = SyntaxKind::ReferenceBind;
			binding.source_token = position;
			binding.source_type = referred;
			binding.constant = reference_constant;
			binding.has_result = true;
			binding.result = NewValue(clover::Type::Ptr);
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
			local.address = binding.result;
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
			if (!RegisterDefaultArguments(declaration, symbol_index)) return false;
			Local local;
			local.name = name;
			local.type = type;
			local.function_index = symbol_index + 1;
			local.default_binding = declaration.default_binding;
			if (!locals.Append(local)) return Error("not enough memory while declaring block function");
			if (Match(",")) continue;
			break;
		}
		if (specifiers.is_inline)
			return Error("inline specifier requires a function declarator",
				DiagnosticStage::Semantic);
		if (specifiers.is_extern) {
			if (Is("=") || Is("{") || Is("("))
				return Error("block-scope extern declaration cannot have an initializer", DiagnosticStage::Semantic);
			if (specifiers.is_constexpr)
				return Error("block-scope extern declaration cannot be constexpr", DiagnosticStage::Semantic);
			stduint begin = scope_begins[scope_begins.Count() - 1].declaration_begin;
			for (stduint index = begin; index < locals.Count(); index++)
				if (!StrCompare(locals[index].name.reference(), name.reference()) && !locals[index].external_object_id)
					return Error("extern object conflicts with a local declaration", DiagnosticStage::Semantic);
			NameLookup previous = LookupName(name.reference());
			if ((previous.kind == NameKind::TypeAlias &&
				type_aliases[previous.index].scope_depth >= scope_begins[scope_begins.Count() - 1].declaration_depth) ||
				(previous.kind == NameKind::Enumerator &&
				enumerators[previous.index].scope_depth >= scope_begins[scope_begins.Count() - 1].declaration_depth))
				return Error("extern object conflicts with a local declaration", DiagnosticStage::Semantic);
			stduint namespace_id = CurrentNamespace();
			if (previous.kind == NameKind::Object) namespace_id = objects[previous.index].namespace_id;
			else if (previous.kind == NameKind::Local && locals[previous.index].external_object_id)
				namespace_id = objects[locals[previous.index].external_object_id - 1].namespace_id;
			stduint object_index;
			uni::String no_symbol;
			if (!AddObject(name, type, 0, no_symbol, object_index, 0, specifiers, false, namespace_id)) return false;
			bool already_declared = false;
			for (stduint index = begin; index < locals.Count(); index++)
				if (!StrCompare(locals[index].name.reference(), name.reference())) already_declared = true;
			if (!already_declared) {
				AnalyzedNode address;
				address.kind = SyntaxKind::GlobalAddr;
				address.source_token = position;
				address.source_type = objects[object_index].type;
				address.name = objects[object_index].linkage_name;
				address.type = clover::Type::Ptr;
				address.has_result = true;
				address.result = NewValue(clover::Type::Ptr);
				if (!CurrentBlock().nodes.Append(address)) return Error("not enough memory while binding extern object");
				Local local;
				local.name = name;
				local.type = objects[object_index].type;
				local.external_object_id = object_index + 1;
				local.address = address.result;
				local.alignment = objects[object_index].alignment;
				if (!locals.Append(local)) return Error("not enough memory while recording extern object");
			}
			if (!Match(",")) break;
			continue;
		}
		if (specifiers.is_static) {
			if (!ParseStaticLocal(name, type, specifiers)) return false;
			if (!Match(",")) break;
			continue;
		}
		if (!CheckObjectType(type)) return false;
		if (!CheckObjectMaterialization(type)) return false;
		ExpressionReference address;
		if (!DeclareLocal(name, type, address, specifiers.alignment)) return false;
		stduint local_index = locals.Count() - 1;
		locals[local_index].is_constexpr = specifiers.is_constexpr;
		bool has_initializer = Match("=");
		if ((type.IsRecord() || type.IsArray()) && (has_initializer || Is("{") || Is("(") ||
			RequiresConstruction(type))) {
			Value object;
			object.type = type;
			object.value = address;
			object.valid = object.is_lvalue = true;
			object.alignment = locals[local_index].alignment;
			if (specifiers.is_constexpr) {
				ConstantValue constant;
				if (!ParseConstantAggregateInitializer(object, constant, uni::String(), has_initializer)) return false;
				locals[local_index].constant = constant;
			}
			else if (!ParseObjectInitializer(object, false, has_initializer)) return false;
		}
		else if (has_initializer) {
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
			destination.alignment = locals[local_index].alignment;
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
		if (current_function_auto_return)
			return Error("auto return type cannot be deduced from an empty return", DiagnosticStage::Semantic);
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
	if (!ParseExpression(result)) return false;
	if (current_function_auto_return) {
		if (!result.type.IsRecord() && !ToRValue(result)) return false;
		if (result.type.IsVoid() || result.type.IsVaList())
			return Error("unsupported auto return expression type", DiagnosticStage::Semantic);
		result.type.RemoveTopLevelCV();
		if (!current_auto_return_deduced) {
			current_return_type = result.type;
			current_auto_return_deduced = true;
		}
		else if (!current_return_type.IsSame(result.type))
			return Error("auto return statements deduce different types", DiagnosticStage::Semantic);
	}
	if (current_return_type.IsRecord()) {
		if (!result.valid || !result.is_lvalue || !result.type.IsRecord() ||
			result.type.record_id != current_return_type.record_id)
			return Error("record return requires the same record type", DiagnosticStage::Semantic);
		if (!CheckTrivialRecordCopy(result.type) || !CheckTrivialRecordCopy(current_return_type)) return false;
	}
	else if (!current_function_auto_return && !ConvertForAssignment(result, current_return_type)) return false;
	if (!Require(";", "expected ';' after return expression")) return false;
	if (current_return_type.IsInteger() && !ConvertInteger(result, ABIType(current_return_type)))
		return false;
	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Ret;
	instruction.source_type = current_return_type;
	instruction.type = current_return_type.IsRecord() ? clover::Type::Ptr : ValueType(ABIType(current_return_type));
	instruction.has_object_type = current_return_type.IsRecord();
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
	stduint parent_block = current_block, condition_block = function.blocks.Count();
	AnalyzedBlock full_expression;
	full_expression.temporary_scope = true;
	if (!function.blocks.Append(full_expression)) return Error("not enough memory for condition lifetime");
	current_block = condition_block;
	Value condition;
	if (!ParseExpression(condition) || !ToCondition(condition) ||
		!Require(")", "expected ')' after if condition")) return false;
	current_block = parent_block;
	AnalyzedNode evaluation;
	evaluation.kind = SyntaxKind::Block;
	evaluation.then_block = condition_block;
	evaluation.source_token = position;
	if (!CurrentBlock().nodes.Append(evaluation)) return Error("not enough memory for condition lifetime");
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
		DiscardValue(result) &&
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
	block.temporary_scope = true;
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
	block.temporary_scope = true;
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
	block.temporary_scope = true;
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
	else if (IsTypeStart() || Is("static") || Is("extern") || Is("inline") || Is("constexpr") || Is("alignb")) {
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
		if (!ParseExpression(step) || !DiscardValue(step)) return false;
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

bool Parser::ParseSwitch() {
	stduint source_token = position;
	if (!Require("switch", "expected switch statement") ||
		!Require("(", "expected '(' after switch")) return false;
	Value condition;
	if (!ParseExpression(condition) || !ConvertToInt(condition) ||
		!Require(")", "expected ')' after switch condition")) return false;
	AnalyzedNode selection;
	selection.kind = SyntaxKind::Switch;
	selection.source_token = source_token;
	selection.source_type = condition.type;
	selection.body_block = function.blocks.Count();
	AnalyzedBlock body;
	if (!function.blocks.Append(body) || !selection.operands.Append(condition.value))
		return Error("not enough memory while recording switch statement", DiagnosticStage::Semantic);
	stduint parent_block = current_block;
	current_block = selection.body_block;
	if (!switch_types.Append(condition.type))
		return Error("not enough memory while recording switch type", DiagnosticStage::Semantic);
	switch_depth++;
	bool parsed = ParseControlledStatement(true);
	switch_depth--;
	switch_types.Remove(switch_types.Count() - 1);
	current_block = parent_block;
	if (!parsed) return false;
	return CurrentBlock().nodes.Append(selection) ? true :
		Error("not enough memory while recording switch statement", DiagnosticStage::Semantic);
}

bool Parser::ParseCase(bool is_default) {
	stduint source_token = position;
	if (!switch_depth || !switch_types.Count())
		return Error(is_default ? "default label not within a switch" :
			"case label not within a switch", DiagnosticStage::Semantic);
	AnalyzedNode label;
	label.kind = is_default ? SyntaxKind::Default : SyntaxKind::Case;
	label.source_token = source_token;
	label.source_type = switch_types[switch_types.Count() - 1];
	if (is_default) {
		position++;
	}
	else {
		position++;
		Value value;
		ConstantValue constant;
		if (!ParseConstantInitializer(Type(), value, constant, true, false, false, true) ||
			!value.type.IsInteger() || value.type.scoped_enum || !constant.available ||
			constant.requires_static_folding)
			return Error("case requires an integer constant expression", DiagnosticStage::Semantic);
		frontend_c_detail::NumericConstant converted;
		converted.type = value.type.CArithmeticType();
		converted.bits = constant.bits;
		converted.high_bits = constant.high_bits;
		if (!frontend_c_detail::ConvertNumericConstant(converted,
			label.source_type.CArithmeticType(), data_layout))
			return Error("case constant cannot be converted to the switch type", DiagnosticStage::Semantic);
		label.immediate = (stdsint)converted.bits;
		label.immediate_high = (stdsint)converted.high_bits;
	}
	if (!Require(":", "expected ':' after switch label")) return false;
	return CurrentBlock().nodes.Append(label) ? true :
		Error("not enough memory while recording switch label", DiagnosticStage::Semantic);
}

bool Parser::ParseBreak() {
	stduint source_token = position;
	if (!Require("break", "expected break statement")) return false;
	if (!loop_depth && !switch_depth)
		return Error("break statement not within a loop or switch", DiagnosticStage::Semantic);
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
	if (Is("if")) return ParseIf();
	if (Is("while")) return ParseWhile();
	if (Is("do")) return ParseDoWhile();
	if (Is("for")) return ParseFor();
	if (Is("switch")) return ParseSwitch();
	if (Is("case")) return ParseCase(false);
	if (Is("default")) return ParseCase(true);
	if (Is("break")) return ParseBreak();
	if (Is("continue")) return ParseContinue();
	if (Is("else")) return Error("else has no matching if");
	if (Match(";")) return true;
	stduint parent = current_block;
	AnalyzedBlock expression;
	expression.temporary_scope = true;
	stduint block = function.blocks.Count();
	if (!function.blocks.Append(expression)) return Error("not enough memory for full-expression lifetime");
	current_block = block;
	bool parsed = Is("return") ? ParseReturn() :
		(Is("static") || Is("extern") || Is("inline") || Is("constexpr") || Is("alignb") || Is("packed") ||
		IsTypeStart()) ? ParseDeclaration() : ParseExpressionStatement();
	current_block = parent;
	if (!parsed) return false;
	AnalyzedNode evaluation;
	evaluation.kind = SyntaxKind::Block;
	evaluation.then_block = block;
	evaluation.source_token = position;
	return CurrentBlock().nodes.Append(evaluation) || Error("not enough memory for full-expression lifetime");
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
		if (node.kind == SyntaxKind::ReferenceBind) {
			if (node.result.id >= lowered_values.Count() || node.operands.Count() != 1 ||
				node.operands.begin()[0].id >= lowered_values.Count() ||
				lowered_values[node.operands.begin()[0].id].type != clover::Type::Ptr)
				return Error("unresolved reference binding", DiagnosticStage::Lowering);
			lowered_values[node.result.id] = lowered_values[node.operands.begin()[0].id];
			continue;
		}
		if (node.kind == SyntaxKind::Case || node.kind == SyntaxKind::Default) {
			if (!lower_switch_contexts.Count())
				return Error(node.kind == SyntaxKind::Case ?
					"case label not within a switch" : "default label not within a switch",
					DiagnosticStage::Lowering);
			LowerSwitchContext& context = lower_switch_contexts[lower_switch_contexts.Count() - 1];
			if (context.source_block != source_block)
				return Error("switch label belongs to another switch", DiagnosticStage::Lowering);
			stduint target = stduint(-1);
			for (const LowerSwitchLabel& label : context.labels)
				if (label.node == &node) {
					target = label.block;
					break;
				}
			if (target == stduint(-1))
				return Error("switch label has no target block", DiagnosticStage::Lowering);
			const clover::BasicBlock& previous = destination.blocks[destination_block];
			bool terminated = previous.instructions.Count() &&
				(previous.instructions.begin()[previous.instructions.Count() - 1].opcode == clover::Opcode::Ret ||
				 previous.instructions.begin()[previous.instructions.Count() - 1].opcode == clover::Opcode::Jmp);
			if (!terminated) {
				clover::Instruction jump;
				jump.opcode = clover::Opcode::Jmp;
				jump.target = destination.blocks[target].name;
				if (!destination.blocks[destination_block].instructions.Append(jump))
					return Error("not enough memory while lowering switch label", DiagnosticStage::Lowering);
			}
			destination_block = target;
			continue;
		}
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
		if (node.kind == SyntaxKind::Switch) {
			if (node.operands.Count() != 1 || node.body_block >= source.blocks.Count())
				return Error("analyzed switch is incomplete", DiagnosticStage::Lowering);
			unsigned condition_id = node.operands.begin()[0].id;
			if (condition_id >= lowered_values.Count() ||
				lowered_values[condition_id].type == clover::Type::Void)
				return Error("invalid analyzed switch condition", DiagnosticStage::Lowering);
			clover::Value condition = lowered_values[condition_id];
			if (condition.type == clover::Type::Void)
				return Error("switch condition has no value", DiagnosticStage::Lowering);

			auto append_switch_block = [&](const char* prefix, stduint& index) -> bool {
				clover::BasicBlock block;
				block.name = prefix;
				char digits[32];
				stduint count = 0, number = destination.blocks.Count();
				do { digits[count++] = '0' + number % 10; number /= 10; } while (number);
				while (count) block.name << digits[--count];
				if (!destination.blocks.Append(block)) return false;
				index = destination.blocks.Count() - 1;
				return true;
			};

			LowerSwitchContext context;
			context.source_block = node.body_block;
			if (!append_switch_block("switch.end.", context.end_block))
				return Error("not enough memory while lowering switch blocks", DiagnosticStage::Lowering);
			const AnalyzedBlock& body = source.blocks.begin()[node.body_block];
			for (const AnalyzedNode& label_node : body.nodes) {
				if (label_node.kind != SyntaxKind::Case && label_node.kind != SyntaxKind::Default) continue;
				LowerSwitchLabel label;
				label.node = &label_node;
				label.is_default = label_node.kind == SyntaxKind::Default;
				for (const LowerSwitchLabel& previous_label : context.labels) {
					if (label.is_default && previous_label.is_default)
						return Error("multiple default labels in one switch", DiagnosticStage::Semantic);
					if (!label.is_default && !previous_label.is_default &&
						previous_label.node->immediate == label_node.immediate &&
						previous_label.node->immediate_high == label_node.immediate_high)
						return Error("duplicate case value", DiagnosticStage::Semantic);
				}
				if (!append_switch_block(label.is_default ? "switch.default." : "switch.case.", label.block) ||
					!context.labels.Append(label))
					return Error("not enough memory while recording switch targets", DiagnosticStage::Lowering);
			}
			stduint fallback = context.end_block;
			for (const LowerSwitchLabel& label : context.labels)
				if (label.is_default) { fallback = label.block; break; }
			stduint test_block = destination_block;
			bool emitted_test = false;
			for (stduint index = 0; index < context.labels.Count(); index++) {
				const LowerSwitchLabel& label = context.labels[index];
				if (label.is_default) continue;
				stduint next_test = 0;
				bool has_more = false;
				for (stduint next = index + 1; next < context.labels.Count(); next++)
					if (!context.labels[next].is_default) { has_more = true; break; }
				if (has_more && !append_switch_block("switch.test.", next_test))
					return Error("not enough memory while lowering switch tests", DiagnosticStage::Lowering);
				clover::Instruction constant;
				constant.opcode = clover::Opcode::Const;
				constant.type = condition.type;
				constant.has_result = true;
				constant.result.type = condition.type;
				constant.result.id = next_ir_value++;
				constant.immediate = label.node->immediate;
				constant.immediate_high = label.node->immediate_high;
				clover::Instruction comparison;
				comparison.opcode = clover::Opcode::ICmp;
				comparison.type = condition.type;
				comparison.has_result = true;
				comparison.result.type = clover::Type::I1;
				comparison.result.id = next_ir_value++;
				comparison.predicate = clover::ICmpPredicate::EQ;
				if (!comparison.operands.Append(condition) || !comparison.operands.Append(constant.result) ||
					!destination.blocks[test_block].instructions.Append(constant) ||
					!destination.blocks[test_block].instructions.Append(comparison))
					return Error("not enough memory while lowering switch comparison", DiagnosticStage::Lowering);
				clover::Instruction selection;
				selection.opcode = clover::Opcode::Jmp;
				selection.type = clover::Type::I1;
				selection.target = destination.blocks[label.block].name;
				selection.target_false = has_more ? destination.blocks[next_test].name :
					destination.blocks[fallback].name;
				if (!selection.operands.Append(comparison.result) ||
					!destination.blocks[test_block].instructions.Append(selection))
					return Error("not enough memory while lowering switch dispatch", DiagnosticStage::Lowering);
				emitted_test = true;
				if (has_more) test_block = next_test;
			}
			if (!emitted_test) {
				clover::Instruction jump;
				jump.opcode = clover::Opcode::Jmp;
				jump.target = destination.blocks[fallback].name;
				if (!destination.blocks[destination_block].instructions.Append(jump))
					return Error("not enough memory while lowering switch fallback", DiagnosticStage::Lowering);
			}
			stduint body_block;
			if (!append_switch_block("switch.body.", body_block))
				return Error("not enough memory while lowering switch body", DiagnosticStage::Lowering);
			if (!lower_switch_contexts.Append(context))
				return Error("not enough memory while entering switch lowering", DiagnosticStage::Lowering);
			destination_block = body_block;
			bool lowered = LowerBlock(source, node.body_block, destination, destination_block,
				lowered_values, next_ir_value, depth + 1, context.end_block, continue_block);
			lower_switch_contexts.Remove(lower_switch_contexts.Count() - 1);
			if (!lowered) return false;
			const clover::BasicBlock& tail = destination.blocks[destination_block];
			bool tail_terminated = tail.instructions.Count() &&
				(tail.instructions.begin()[tail.instructions.Count() - 1].opcode == clover::Opcode::Ret ||
				 tail.instructions.begin()[tail.instructions.Count() - 1].opcode == clover::Opcode::Jmp);
			if (!tail_terminated) {
				clover::Instruction jump;
				jump.opcode = clover::Opcode::Jmp;
				jump.target = destination.blocks[context.end_block].name;
				if (!destination.blocks[destination_block].instructions.Append(jump))
					return Error("not enough memory while leaving switch", DiagnosticStage::Lowering);
			}
			destination_block = context.end_block;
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
		if (node.kind == SyntaxKind::MemberAddr) {
			if (node.operands.Count() != 1 || node.result.id >= lowered_values.Count() ||
				node.operands.begin()[0].id >= lowered_values.Count() ||
				lowered_values[node.operands.begin()[0].id].type != clover::Type::Ptr)
				return Error("unresolved record member address", DiagnosticStage::Lowering);
			clover::Value base = lowered_values[node.operands.begin()[0].id];
			// Member identity matters to C++ evaluation even when lowering needs no address adjustment.
			if (!node.immediate) { lowered_values[node.result.id] = base; continue; }
			clover::Instruction offset;
			offset.opcode = clover::Opcode::Const;
			offset.type = target.pointer_bits == 32 ? clover::Type::I32 : clover::Type::I64;
			offset.has_result = true;
			offset.result.type = offset.type;
			offset.result.id = next_ir_value++;
			offset.immediate = node.immediate;
			clover::Instruction address;
			address.opcode = clover::Opcode::PtrAdd;
			address.type = clover::Type::I8;
			address.has_result = true;
			address.result.type = clover::Type::Ptr;
			address.result.id = next_ir_value++;
			if (!address.operands.Append(base) || !address.operands.Append(offset.result) ||
				!destination.blocks[destination_block].instructions.Append(offset) ||
				!destination.blocks[destination_block].instructions.Append(address))
				return Error("not enough memory while lowering member address", DiagnosticStage::Lowering);
			lowered_values[node.result.id] = address.result;
			continue;
		}
		if (node.kind == SyntaxKind::PtrDiff) {
			clover::Instruction addresses[2], distance, stride, quotient;
			for (unsigned index = 0; index < 2; index++) {
				if (node.operands.Count() != 2 || node.operands.begin()[index].id >= lowered_values.Count())
					return Error("unresolved pointer subtraction", DiagnosticStage::Lowering);
				addresses[index].opcode = clover::Opcode::PtrToInt;
				addresses[index].type = node.type;
				addresses[index].has_result = true;
				addresses[index].result.type = node.type;
				addresses[index].result.id = next_ir_value++;
				if (!addresses[index].operands.Append(lowered_values[node.operands.begin()[index].id]) ||
					!destination.blocks[destination_block].instructions.Append(addresses[index])) return Error("not enough memory while lowering pointer subtraction");
			}
			distance.opcode = clover::Opcode::Sub;
			distance.type = node.type;
			distance.has_result = true;
			distance.result.type = node.type;
			distance.result.id = next_ir_value++;
			stride.opcode = clover::Opcode::Const;
			stride.type = node.type;
			stride.has_result = true;
			stride.result.type = node.type;
			stride.result.id = next_ir_value++;
			stride.immediate = (stdsint)(TypeSizeBits(node.source_type) / target.byte_bits);
			quotient.opcode = clover::Opcode::SDiv;
			quotient.type = node.type;
			quotient.has_result = true;
			quotient.result.type = node.type;
			quotient.result.id = next_ir_value++;
			if (!distance.operands.Append(addresses[0].result) || !distance.operands.Append(addresses[1].result) ||
				!quotient.operands.Append(distance.result) || !quotient.operands.Append(stride.result) ||
				!destination.blocks[destination_block].instructions.Append(distance) ||
				!destination.blocks[destination_block].instructions.Append(stride) ||
				!destination.blocks[destination_block].instructions.Append(quotient)) return Error("not enough memory while lowering pointer subtraction");
			lowered_values[node.result.id] = quotient.result;
			continue;
		}
		if ((node.kind == SyntaxKind::Load || node.kind == SyntaxKind::Store) && node.source_type.bit_field_width) {
			bool store = node.kind == SyntaxKind::Store, emitted = true;
			if (node.operands.Count() != (store ? 2u : 1u))
				return Error("invalid analyzed bit-field access", DiagnosticStage::Lowering);
			for (const ExpressionReference& operand : node.operands)
				if (operand.id >= lowered_values.Count() || lowered_values[operand.id].type != operand.type)
					return Error("unresolved bit-field operand", DiagnosticStage::Lowering);
			auto emit = [&](clover::Opcode opcode, clover::Type type, clover::Value left,
				clover::Value right, stdsint immediate) {
				clover::Instruction part;
				part.opcode = opcode;
				part.type = type;
				part.immediate = immediate;
				part.has_result = opcode != clover::Opcode::Store;
				if (part.has_result) {
					part.result.type = opcode == clover::Opcode::PtrAdd ? clover::Type::Ptr : type;
					part.result.id = next_ir_value++;
				}
				if (opcode == clover::Opcode::Load || opcode == clover::Opcode::Store) {
					part.alignment = 1;
					part.is_volatile = node.is_volatile;
				}
				if (left.type != clover::Type::Void && !part.operands.Append(left)) emitted = false;
				if (right.type != clover::Type::Void && !part.operands.Append(right)) emitted = false;
				if (!destination.blocks[destination_block].instructions.Append(part)) emitted = false;
				return part.result;
			};
			clover::Value address = lowered_values[node.operands.begin()[store ? 1 : 0].id];
			clover::Type index_type = target.pointer_bits == 32 ? clover::Type::I32 : clover::Type::I64;
			if (store) clover::frontend_c_internal::WriteLValue(lowered_values[node.operands.begin()[0].id],
				address, index_type, node.source_type.bit_field_width, node.bit_offset,
				!node.source_type.is_unsigned && node.source_type.kind != TypeKind::Bool, emit);
			else {
				clover::Value loaded = clover::frontend_c_internal::ReadLValue(node.type, address, index_type,
					node.source_type.bit_field_width, node.bit_offset,
					!node.source_type.is_unsigned && node.source_type.kind != TypeKind::Bool, emit);
				if (node.result.id >= lowered_values.Count())
					return Error("invalid bit-field result", DiagnosticStage::Lowering);
				lowered_values[node.result.id] = loaded;
			}
			if (!emitted) return Error("not enough memory while lowering bit-field access", DiagnosticStage::Lowering);
			continue;
		}
		clover::Instruction instruction;
		switch (node.kind) {
		case SyntaxKind::Const: instruction.opcode = clover::Opcode::Const; break;
		case SyntaxKind::FConst: instruction.opcode = clover::Opcode::FConst; break;
		case SyntaxKind::Local: instruction.opcode = clover::Opcode::Local; break;
		case SyntaxKind::Load: instruction.opcode = clover::Opcode::Load; break;
		case SyntaxKind::Store: instruction.opcode = clover::Opcode::Store; break;
		case SyntaxKind::RecordCopy: instruction.opcode = clover::Opcode::MemCopy; break;
		case SyntaxKind::ObjectInit: continue;
		case SyntaxKind::AggregateInit: continue;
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
		case SyntaxKind::VaStart: instruction.opcode = clover::Opcode::VaStart; break;
		case SyntaxKind::VaArg: instruction.opcode = clover::Opcode::VaArg; break;
		case SyntaxKind::VaEnd: instruction.opcode = clover::Opcode::VaEnd; break;
		case SyntaxKind::Call: instruction.opcode = clover::Opcode::Call; break;
		case SyntaxKind::Ret: instruction.opcode = clover::Opcode::Ret; break;
		default: return Error("unsupported analyzed expression", DiagnosticStage::Lowering);
		}
		instruction.type = node.type;
		instruction.has_object_type = node.has_object_type;
		if (node.has_object_type) instruction.object_type = CloverObjectType(node.source_type);
		instruction.by_value_return = (node.kind == SyntaxKind::Call || node.kind == SyntaxKind::Ret) &&
			node.source_type.IsRecord();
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
		instruction.source_alignment = node.source_alignment;
		instruction.is_volatile = node.is_volatile;
		if (node.kind == SyntaxKind::VaArg) instruction.is_unsigned = node.source_type.is_unsigned;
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
