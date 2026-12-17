// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Parser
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

namespace {

	void AppendUnsigned(uni::String& output, stduint value) {
		char digits[32];
		stduint count = 0;
		do {
			digits[count++] = (char)('0' + value % 10);
			value /= 10;
		} while (value);
		while (count) output << digits[--count];
	}

	bool AppendItaniumType(const Type& type, uni::String& output) {
		switch (type.kind) {
		case TypeKind::Void: output << 'v'; return true;
		case TypeKind::Bool: output << 'b'; return true;
		case TypeKind::Int: output << 'i'; return true;
		}
		return false;
	}

	bool BuildFunctionLinkageName(const uni::String& source_name,
		const uni::Vector<Type>& parameter_types, NameMangleStyle style,
		uni::String& linkage_name) {
		if (style == NameMangleStyle::None) {
			linkage_name = source_name;
			return true;
		}
		if (style != NameMangleStyle::Itanium) return false;
		linkage_name = "_Z";
		AppendUnsigned(linkage_name, source_name.getByteCount());
		linkage_name += source_name;
		if (!parameter_types.Count()) linkage_name << 'v';
		for (const Type& type : parameter_types)
			if (!AppendItaniumType(type, linkage_name)) return false;
		return true;
	}

}

void Parser::SkipNewlines() {
	while (position < tokens.Count() &&
		tokens[position].kind == frontend_c_preprocessor::TokenKind::Newline)
		position++;
}

const frontend_c_preprocessor::Token* Parser::Current() {
	SkipNewlines();
	return position < tokens.Count() ? &tokens[position] : nullptr;
}

bool Parser::Is(const char* spelling) {
	const frontend_c_preprocessor::Token* token = Current();
	return token && !StrCompare(token->spelling.reference(), spelling);
}

bool Parser::Match(const char* spelling) {
	if (!Is(spelling)) return false;
	position++;
	return true;
}

bool Parser::Require(const char* spelling, const char* message) {
	return Match(spelling) ? true : Error(message);
}

bool Parser::ReadIdentifier(uni::String& name, const char* message) {
	const frontend_c_preprocessor::Token* token = Current();
	if (!token || token->kind != frontend_c_preprocessor::TokenKind::Identifier)
		return Error(message);
	name = token->spelling;
	position++;
	return true;
}

bool Parser::Error(const char* message, DiagnosticStage stage) {
	if (failed) return false;
	const frontend_c_preprocessor::Token* token = Current();
	diagnostics.Report(stage, message, diagnostics.source_id,
		token ? token->row : 1, token ? token->column : 1);
	failed = true;
	return false;
}

stdint Parser::FindFunction(const char* name) const {
	for (stduint index = symbols.Count(); index; index--)
		if (!StrCompare(symbols.begin()[index - 1].source_name.reference(), name))
			return (stdint)(index - 1);
	return -1;
}

Local* Parser::FindLocal(const char* name) {
	for (stduint index = locals.Count(); index; index--)
		if (!StrCompare(locals[index - 1].name.reference(), name))
			return &locals[index - 1];
	return nullptr;
}

bool Parser::EnterScope() {
	return scope_begins.Append(locals.Count()) ? true :
		Error("not enough memory while entering scope", DiagnosticStage::Semantic);
}

void Parser::LeaveScope() {
	if (!scope_begins.Count()) return;
	stduint begin = scope_begins[scope_begins.Count() - 1];
	if (locals.Count() > begin) locals.Remove(begin, locals.Count() - begin);
	scope_begins.Remove(scope_begins.Count() - 1);
}

bool Parser::DeclareLocal(const uni::String& name, const Type& type,
	clover::Value& address) {
	stduint scope_begin = scope_begins.Count() ?
		scope_begins[scope_begins.Count() - 1] : 0;
	for (stduint index = scope_begin; index < locals.Count(); index++)
		if (!StrCompare(locals[index].name.reference(), name.reference()))
			return Error("redefinition of local variable", DiagnosticStage::Semantic);

	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Local;
	instruction.type = clover::Type::I32;
	instruction.object_type = clover::TypeReference(clover::Type::I32);
	instruction.has_object_type = true;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.immediate = 1;
	instruction.alignment = 4;
	instruction.name = name;
	if (!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while declaring local variable",
			DiagnosticStage::Lowering);

	Local local;
	local.name = name;
	local.type = type;
	local.address = address = instruction.result;
	local.alignment = instruction.alignment;
	return locals.Append(local) ? true :
		Error("not enough memory while recording local variable",
			DiagnosticStage::Lowering);
}

clover::BasicBlock& Parser::CurrentBlock() {
	return function.blocks[current_block];
}

bool Parser::BlockTerminated() const {
	const clover::BasicBlock& block = function.blocks.begin()[current_block];
	if (!block.instructions.Count()) return false;
	clover::Opcode opcode =
		block.instructions.begin()[block.instructions.Count() - 1].opcode;
	return opcode == clover::Opcode::Jmp || opcode == clover::Opcode::Ret;
}

stduint Parser::NewBlock(const char* prefix) {
	clover::BasicBlock block;
	block.name = prefix;
	block.name << '.';
	char digits[16];
	stduint count = 0;
	unsigned value = next_block++;
	do {
		digits[count++] = (char)('0' + value % 10);
		value /= 10;
	} while (value);
	while (count) block.name << digits[--count];
	function.blocks.Append(block);
	return function.blocks.Count() - 1;
}

clover::Value Parser::NewValue(clover::Type type) {
	clover::Value value;
	value.type = type;
	value.id = next_value++;
	return value;
}

bool Parser::EmitJump(stduint target) {
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Jmp;
	instruction.target = function.blocks[target].name;
	return CurrentBlock().instructions.Append(instruction) ? true :
		Error("not enough memory while building jump",
			DiagnosticStage::Lowering);
}

bool Parser::EmitJump(clover::Value condition,
	stduint true_target, stduint false_target) {
	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Jmp;
	instruction.type = clover::Type::I1;
	instruction.target = function.blocks[true_target].name;
	instruction.target_false = function.blocks[false_target].name;
	if (!instruction.operands.Append(condition) ||
		!CurrentBlock().instructions.Append(instruction))
		return Error("not enough memory while building conditional jump",
			DiagnosticStage::Lowering);
	return true;
}

bool Parser::ParseType(Type& type) {
	if (!Match("int")) return Error("only int is supported as an object type");
	type.kind = TypeKind::Int;
	type.is_const = false;
	return true;
}

bool Parser::ParseParameters(uni::Vector<uni::String>& names,
	uni::Vector<Type>& types, bool& has_names) {
	has_names = true;
	if (!Require("(", "expected '(' after function name")) return false;
	if (Match(")")) return true;
	if (Match("void")) return Require(")", "void must be the only parameter");
	for (;;) {
		Type type;
		if (!ParseType(type)) return false;
		uni::String name;
		const frontend_c_preprocessor::Token* token = Current();
		if (token && token->kind == frontend_c_preprocessor::TokenKind::Identifier) {
			name = token->spelling;
			position++;
		}
		else has_names = false;
		if (!names.Append(name) || !types.Append(type))
			return Error("not enough memory while parsing parameters");
		if (!Match(",")) break;
	}
	return Require(")", "expected ')' after parameters");
}

bool Parser::AddSymbol(const uni::String& name, const Type& return_type,
	const uni::Vector<Type>& parameter_types, stduint& symbol_index) {
	stdint previous = FindFunction(name.reference());
	if (previous >= 0) {
		FunctionSymbol& symbol = symbols[(stduint)previous];
		if (!symbol.return_type.IsSame(return_type) ||
			symbol.parameter_types.Count() != parameter_types.Count())
			return Error("conflicting function declaration", DiagnosticStage::Semantic);
		for (stduint index = 0; index < parameter_types.Count(); index++)
			if (!symbol.parameter_types[index].IsSame(parameter_types.begin()[index]))
				return Error("conflicting function declaration",
					DiagnosticStage::Semantic);
		symbol_index = (stduint)previous;
		return true;
	}

	FunctionSymbol symbol;
	symbol.source_name = name;
	symbol.name_mangle_style = !StrCompare(name.reference(), "main") ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.return_type = return_type;
	for (const Type& type : parameter_types)
		if (!symbol.parameter_types.Append(type))
			return Error("not enough memory while recording function signature",
				DiagnosticStage::Semantic);
	if (!BuildFunctionLinkageName(symbol.source_name, symbol.parameter_types,
		symbol.name_mangle_style, symbol.linkage_name))
		return Error("unsupported function name mangling",
			DiagnosticStage::Semantic);

	clover::Function declaration;
	declaration.name = symbol.linkage_name;
	declaration.return_type = clover::Type::I32;
	declaration.is_declaration = true;
	for (stduint index = 0; index < parameter_types.Count(); index++) {
		clover::Parameter parameter;
		parameter.value.type = clover::Type::I32;
		parameter.value.id = (unsigned)index;
		if (!declaration.parameters.Append(parameter))
			return Error("not enough memory while declaring function",
				DiagnosticStage::Lowering);
	}
	if (!generated.functions.Append(declaration))
		return Error("not enough memory while declaring function",
			DiagnosticStage::Lowering);
	symbol.module_index = generated.functions.Count() - 1;
	if (!symbols.Append(symbol))
		return Error("not enough memory while recording function",
			DiagnosticStage::Semantic);
	symbol_index = symbols.Count() - 1;
	return true;
}

bool Parser::BindParameters(const uni::Vector<uni::String>& names,
	const uni::Vector<Type>& types) {
	for (stduint index = 0; index < names.Count(); index++) {
		clover::Parameter parameter;
		parameter.name = names.begin()[index];
		parameter.value = NewValue(clover::Type::I32);
		if (!function.parameters.Append(parameter))
			return Error("not enough memory while binding function parameters",
				DiagnosticStage::Lowering);
	}
	for (stduint index = 0; index < names.Count(); index++) {
		clover::Value address;
		if (!DeclareLocal(names.begin()[index], types.begin()[index], address))
			return false;
		Value source;
		source.type = types.begin()[index];
		source.value = function.parameters[index].value;
		source.valid = true;
		Value destination;
		destination.type = types.begin()[index];
		destination.value = address;
		destination.valid = true;
		destination.is_lvalue = true;
		destination.alignment = 4;
		if (!EmitStore(source, destination)) return false;
	}
	return true;
}

bool Parser::ParseFunction() {
	Type return_type;
	if (!ParseType(return_type)) return false;
	uni::String name;
	if (!ReadIdentifier(name, "expected function name")) return false;
	uni::Vector<uni::String> parameter_names;
	uni::Vector<Type> parameter_types;
	bool has_parameter_names;
	if (!ParseParameters(parameter_names, parameter_types, has_parameter_names))
		return false;
	bool definition = Is("{");
	if (!definition && !Is(";")) return Error("expected ';' or function body");
	if (definition && parameter_names.Count() && !has_parameter_names)
		return Error("function definition requires parameter names");
	stduint symbol_index;
	if (!AddSymbol(name, return_type, parameter_types, symbol_index)) return false;
	FunctionSymbol& symbol = symbols[symbol_index];
	if (!definition) return Require(";", "expected ';' after function declaration");
	if (symbol.is_defined)
		return Error("redefinition of function", DiagnosticStage::Semantic);
	symbol.is_defined = true;

	function = clover::Function();
	function.name = symbol.linkage_name;
	function.return_type = clover::Type::I32;
	locals.Clear();
	scope_begins.Clear();
	next_value = 0;
	next_block = 0;
	clover::BasicBlock entry;
	entry.name = "entry";
	if (!function.blocks.Append(entry))
		return Error("not enough memory while starting function",
			DiagnosticStage::Lowering);
	current_block = 0;
	if (!EnterScope() || !BindParameters(parameter_names, parameter_types) ||
		!ParseBlock(false)) return false;
	LeaveScope();
	generated.functions[symbol.module_index] = function;
	return true;
}

bool Parser::Lex(uni::IstreamTrait& input) {
	return frontend_c_preprocessor::Lex(input, tokens, diagnostics);
}

bool Parser::ParseTranslationUnit() {
	while (Current()) if (!ParseFunction()) return false;
	return !failed;
}

}
