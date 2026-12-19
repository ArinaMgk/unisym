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

	void AppendItaniumComponent(const uni::String& component,
		uni::String& output) {
		AppendUnsigned(output, component.getByteCount());
		output += component;
	}

	bool AppendItaniumType(const Type& type,
		const uni::Vector<RecordSymbol>& records,
		const uni::Vector<NamespaceSymbol>& namespaces, uni::String& output) {
		for (stduint index = 0; index < type.layers.Count(); index++) {
			if (type.layers.begin()[index].kind != TypeLayerKind::Pointer) return false;
			output << 'P';
		}
		if (type.is_const) output << 'K';
		switch (type.kind) {
		case TypeKind::Void: output << 'v'; return true;
		case TypeKind::Bool: output << 'b'; return true;
		case TypeKind::Int: output << 'i'; return true;
		case TypeKind::Record: {
			if (!type.record_id || type.record_id > records.Count()) return false;
			const RecordSymbol& record = records.begin()[type.record_id - 1];
			uni::Vector<uni::String> path;
			for (stduint namespace_id = record.namespace_id; namespace_id;
				namespace_id = namespaces.begin()[namespace_id].parent)
				if (!path.Append(namespaces.begin()[namespace_id].name)) return false;
			if (!path.Count()) AppendItaniumComponent(record.source_name, output);
			else {
				output << 'N';
				for (stduint index = path.Count(); index; index--)
					AppendItaniumComponent(path[index - 1], output);
				AppendItaniumComponent(record.source_name, output);
				output << 'E';
			}
			return true;
		}
		}
		return false;
	}

	bool BuildItaniumPrefix(const uni::String& source_name,
		const uni::Vector<NamespaceSymbol>& namespaces, stduint namespace_id,
		uni::String& linkage_name) {
		uni::Vector<uni::String> path;
		while (namespace_id) {
			if (namespace_id >= namespaces.Count() ||
				!path.Append(namespaces.begin()[namespace_id].name)) return false;
			namespace_id = namespaces.begin()[namespace_id].parent;
		}
		linkage_name = "_Z";
		if (path.Count()) linkage_name << 'N';
		for (stduint index = path.Count(); index; index--)
			AppendItaniumComponent(path[index - 1], linkage_name);
		AppendItaniumComponent(source_name, linkage_name);
		if (path.Count()) linkage_name << 'E';
		return true;
	}

	bool BuildFunctionLinkageName(const uni::String& source_name,
		const uni::Vector<Type>& parameter_types, NameMangleStyle style,
		const uni::Vector<NamespaceSymbol>& namespaces, stduint namespace_id,
		const uni::Vector<RecordSymbol>& records,
		uni::String& linkage_name) {
		if (style == NameMangleStyle::None) {
			linkage_name = source_name;
			return true;
		}
		if (style != NameMangleStyle::Itanium) return false;
		if (!BuildItaniumPrefix(source_name, namespaces, namespace_id,
			linkage_name)) return false;
		if (!parameter_types.Count()) linkage_name << 'v';
		for (const Type& type : parameter_types)
			if (!AppendItaniumType(type, records, namespaces, linkage_name)) return false;
		return true;
	}

	bool BuildObjectLinkageName(const uni::String& source_name,
		NameMangleStyle style, const uni::Vector<NamespaceSymbol>& namespaces,
		stduint namespace_id, uni::String& linkage_name) {
		if (style == NameMangleStyle::None) {
			linkage_name = source_name;
			return true;
		}
		if (style != NameMangleStyle::Itanium) return false;
		return BuildItaniumPrefix(source_name, namespaces, namespace_id,
			linkage_name);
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

bool Parser::MatchScopeResolution() {
	if (!Is(":")) return false;
	// The reused C lexer emits two ':' tokens; whitespace must not join them.
	if (position + 1 >= tokens.Count() || tokens[position + 1].leading_space ||
		StrCompare(tokens[position + 1].spelling.reference(), ":")) return false;
	position += 2;
	return true;
}

bool Parser::ReadQualifiedName(QualifiedName& name) {
	bool global = MatchScopeResolution();
	uni::String component;
	if (!ReadIdentifier(component, "expected identifier")) return false;
	name.explicitly_qualified = global;
	name.namespace_id = global ? 0 : CurrentNamespace();
	if (!MatchScopeResolution()) {
		name.source_name = component;
		return true;
	}
	name.explicitly_qualified = true;
	stduint enclosing = name.namespace_id;
	stdint namespace_id = FindNamespace(component.reference(), enclosing);
	while (!global && namespace_id < 0 && enclosing) {
		enclosing = namespaces[enclosing].parent;
		namespace_id = FindNamespace(component.reference(), enclosing);
	}
	if (namespace_id < 0)
		return Error("unknown namespace", DiagnosticStage::Semantic);
	for (;;) {
		if (!ReadIdentifier(component, "expected identifier after '::'"))
			return false;
		if (!MatchScopeResolution()) {
			name.source_name = component;
			name.namespace_id = (stduint)namespace_id;
			return true;
		}
		namespace_id = FindNamespace(component.reference(), (stduint)namespace_id);
		if (namespace_id < 0)
			return Error("unknown namespace", DiagnosticStage::Semantic);
	}
}

bool Parser::Error(const char* message, DiagnosticStage stage) {
	if (failed) return false;
	const frontend_c_preprocessor::Token* token = Current();
	diagnostics.Report(stage, message, diagnostics.source_id,
		token ? token->row : 1, token ? token->column : 1);
	failed = true;
	return false;
}

stdint Parser::FindNamespace(const char* name, stduint parent) const {
	for (stduint index = namespaces.Count(); index; index--) {
		const NamespaceSymbol& symbol = namespaces.begin()[index - 1];
		if (symbol.parent == parent &&
			!StrCompare(symbol.name.reference(), name)) return (stdint)(index - 1);
	}
	return -1;
}

stduint Parser::CurrentNamespace() const {
	return namespace_stack.Count() ?
		namespace_stack.begin()[namespace_stack.Count() - 1] : 0;
}

bool Parser::EnterNamespace(const uni::String& name) {
	if (FindObject(name.reference(), CurrentNamespace()) >= 0 ||
		FindFunction(name.reference(), CurrentNamespace()) >= 0 ||
		FindRecord(name.reference(), CurrentNamespace()) >= 0)
		return Error("namespace conflicts with another declaration", DiagnosticStage::Semantic);
	stdint namespace_id = FindNamespace(name.reference(), CurrentNamespace());
	if (namespace_id < 0) {
		NamespaceSymbol symbol;
		symbol.name = name;
		symbol.parent = CurrentNamespace();
		if (!namespaces.Append(symbol))
			return Error("not enough memory while declaring namespace",
				DiagnosticStage::Semantic);
		namespace_id = (stdint)(namespaces.Count() - 1);
	}
	return namespace_stack.Append((stduint)namespace_id) ? true :
		Error("not enough memory while entering namespace", DiagnosticStage::Semantic);
}

void Parser::LeaveNamespace() {
	if (namespace_stack.Count() > 1)
		namespace_stack.Remove(namespace_stack.Count() - 1);
}

stdint Parser::FindFunction(const char* name, stduint namespace_id) const {
	for (stduint index = symbols.Count(); index; index--)
		if (symbols.begin()[index - 1].namespace_id == namespace_id &&
			!StrCompare(symbols.begin()[index - 1].source_name.reference(), name))
			return (stdint)(index - 1);
	return -1;
}

stdint Parser::FindFunction(const char* name) const {
	stduint namespace_id = CurrentNamespace();
	for (;;) {
		stdint found = FindFunction(name, namespace_id);
		if (found >= 0) return found;
		if (!namespace_id || namespace_id >= namespaces.Count()) break;
		namespace_id = namespaces.begin()[namespace_id].parent;
	}
	return -1;
}

stdint Parser::FindObject(const char* name, stduint namespace_id) const {
	for (stduint index = objects.Count(); index; index--)
		if (objects.begin()[index - 1].namespace_id == namespace_id &&
			!StrCompare(objects.begin()[index - 1].source_name.reference(), name))
			return (stdint)(index - 1);
	return -1;
}

stdint Parser::FindObject(const char* name) const {
	stduint namespace_id = CurrentNamespace();
	for (;;) {
		stdint found = FindObject(name, namespace_id);
		if (found >= 0) return found;
		if (!namespace_id || namespace_id >= namespaces.Count()) break;
		namespace_id = namespaces.begin()[namespace_id].parent;
	}
	return -1;
}

const Local* Parser::FindLocal(const char* name) const {
	for (stduint index = locals.Count(); index; index--)
		if (!StrCompare(locals.begin()[index - 1].name.reference(), name))
			return &locals.begin()[index - 1];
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
	if (!CheckObjectType(type)) return false;
	stduint scope_begin = scope_begins.Count() ?
		scope_begins[scope_begins.Count() - 1] : 0;
	for (stduint index = scope_begin; index < locals.Count(); index++)
		if (!StrCompare(locals[index].name.reference(), name.reference()))
			return Error("redefinition of local variable", DiagnosticStage::Semantic);

	clover::Instruction instruction;
	instruction.opcode = clover::Opcode::Local;
	instruction.object_type = CloverObjectType(type);
	instruction.type = instruction.object_type.IsScalar() ?
		instruction.object_type.scalar : clover::Type::I8;
	instruction.has_object_type = true;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.immediate = 1;
	instruction.alignment = TypeAlignmentBytes(type);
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
	type = Type();
	if (Match("const")) {
		type.is_const = true;
		if (Match("int")) return true;
		if (Is("struct") || Is("class") || Is("union")) {
			if (!ParseRecordDefinition(type)) return false;
			type.is_const = true;
			return true;
		}
		QualifiedName qualified;
		if (!ReadQualifiedName(qualified)) return false;
		stdint record = qualified.explicitly_qualified ?
			FindRecord(qualified.source_name.reference(), qualified.namespace_id) :
			FindRecord(qualified.source_name.reference());
		if (record < 0) return Error("unknown type name", DiagnosticStage::Semantic);
		type.kind = TypeKind::Record;
		type.record_id = (stduint)record + 1;
		return true;
	}
	if (Match("void")) {
		type.kind = TypeKind::Void;
		return true;
	}
	if (Match("int")) return true;
	if (Is("struct") || Is("class") || Is("union")) return ParseRecordDefinition(type);
	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	stdint record = name.explicitly_qualified ?
		FindRecord(name.source_name.reference(), name.namespace_id) :
		FindRecord(name.source_name.reference());
	if (name.explicitly_qualified &&
		(FindObject(name.source_name.reference(), name.namespace_id) >= 0 ||
		 FindFunction(name.source_name.reference(), name.namespace_id) >= 0)) record = -1;
	if (record < 0) return Error("unknown type name", DiagnosticStage::Semantic);
	type.kind = TypeKind::Record;
	type.record_id = (stduint)record + 1;
	return true;
}

bool Parser::ParseDeclarator(const Type& base_type, Type& declared_type,
	uni::String& name, bool allow_unnamed) {
	declared_type = base_type;
	name.Clear();
	while (Match("*")) {
		bool pointer_const = Match("const");
		if (!declared_type.AddPointer(pointer_const))
			return Error("not enough memory while parsing pointer type",
				DiagnosticStage::Semantic);
	}
	const frontend_c_preprocessor::Token* token = Current();
	if (token && token->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		name = token->spelling;
		position++;
	}
	else if (!allow_unnamed) return false;
	uni::Vector<stduint> dimensions;
	while (Match("[")) {
		const frontend_c_preprocessor::Token* bound = Current();
		if (!bound || bound->kind != frontend_c_preprocessor::TokenKind::PPNumber)
			return Error("array bound must be a positive integer constant",
				DiagnosticStage::Semantic);
		const char* text = bound->spelling.reference();
		stduint count = 0;
		if (!*text) return Error("invalid array bound", DiagnosticStage::Semantic);
		for (; *text; text++) {
			if (!ascii_isdigit((unsigned char)*text))
				return Error("array bound must be a decimal integer constant",
					DiagnosticStage::Semantic);
			unsigned digit = (unsigned)(*text - '0');
			if (count > (stduint(-1) - digit) / 10)
				return Error("array bound is too large", DiagnosticStage::Semantic);
			count = count * 10 + digit;
		}
		position++;
		if (!count) return Error("array bound must be greater than zero",
			DiagnosticStage::Semantic);
		if (dimensions.Count() >= clover::TypeReference::MaxArrayDepth ||
			!dimensions.Append(count))
			return Error("array has too many dimensions", DiagnosticStage::Semantic);
		if (!Require("]", "expected ']' after array bound")) return false;
	}
	for (stduint index = dimensions.Count(); index; index--)
		if (!declared_type.AddArray(dimensions.begin()[index - 1]))
			return Error("not enough memory while parsing array type",
				DiagnosticStage::Semantic);
	return true;
}

bool Parser::ParseParameters(uni::Vector<uni::String>& names,
	uni::Vector<Type>& types, bool& has_names) {
	has_names = true;
	if (!Require("(", "expected '(' after function name")) return false;
	if (Match(")")) return true;
	for (;;) {
		Type base_type, type;
		if (!ParseType(base_type)) return false;
		uni::String name;
		if (!ParseDeclarator(base_type, type, name, true)) return false;
		if (!name.getByteCount()) has_names = false;
		if (type.IsVoid()) {
			if (types.Count() || name.getByteCount() || !Is(")"))
				return Error("void must be the only parameter");
			return Require(")", "expected ')' after void parameter");
		}
		if (type.IsArray())
			return Error("array parameters are not supported yet", DiagnosticStage::Semantic);
		if (!names.Append(name) || !types.Append(type))
			return Error("not enough memory while parsing parameters");
		if (!Match(",")) break;
	}
	return Require(")", "expected ')' after parameters");
}

bool Parser::AddSymbol(const uni::String& name, const Type& return_type,
	const uni::Vector<Type>& parameter_types, stduint& symbol_index) {
	if (return_type.IsRecord())
		return Error("record return values are not supported", DiagnosticStage::Semantic);
	for (const Type& type : parameter_types)
		if (type.IsRecord())
			return Error("record parameters are not supported", DiagnosticStage::Semantic);
	stduint namespace_id = CurrentNamespace();
	if (FindObject(name.reference(), namespace_id) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0)
		return Error("function conflicts with another declaration", DiagnosticStage::Semantic);
	stdint previous = FindFunction(name.reference(), namespace_id);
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
	symbol.name_mangle_style = !namespace_id &&
		!StrCompare(name.reference(), "main") ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.return_type = return_type;
	symbol.namespace_id = namespace_id;
	for (const Type& type : parameter_types)
		if (!symbol.parameter_types.Append(type))
			return Error("not enough memory while recording function signature",
				DiagnosticStage::Semantic);
	if (!BuildFunctionLinkageName(symbol.source_name, symbol.parameter_types,
		symbol.name_mangle_style, namespaces, symbol.namespace_id,
		records,
		symbol.linkage_name))
		return Error("unsupported function name mangling",
			DiagnosticStage::Semantic);

	clover::Function declaration;
	declaration.name = symbol.linkage_name;
	declaration.return_type = ValueType(return_type);
	declaration.is_declaration = true;
	for (stduint index = 0; index < parameter_types.Count(); index++) {
		clover::Parameter parameter;
		parameter.value.type = ValueType(parameter_types.begin()[index]);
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

bool Parser::AddObject(const uni::String& name, const Type& type,
	stdsint initializer, const uni::String& initializer_symbol,
	stduint& object_index) {
	if (!CheckObjectType(type)) return false;
	stduint namespace_id = CurrentNamespace();
	if (FindObject(name.reference(), namespace_id) >= 0)
		return Error("redefinition of global object", DiagnosticStage::Semantic);
	if (FindFunction(name.reference(), namespace_id) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0)
		return Error("object conflicts with another declaration", DiagnosticStage::Semantic);
	ObjectSymbol symbol;
	symbol.source_name = name;
	symbol.name_mangle_style = NameMangleStyle::Itanium;
	symbol.type = type;
	symbol.namespace_id = namespace_id;
	if (!BuildObjectLinkageName(symbol.source_name, symbol.name_mangle_style,
		namespaces, symbol.namespace_id, symbol.linkage_name))
		return Error("unsupported object name mangling", DiagnosticStage::Semantic);
	clover::Global global;
	global.name = symbol.linkage_name;
	global.type = CloverObjectType(type);
	global.alignment = TypeAlignmentBytes(type);
	global.initializer = initializer;
	global.initializer_symbol = initializer_symbol;
	global.element_count = 1;
	if (!generated.globals.Append(global))
		return Error("not enough memory while declaring global object",
			DiagnosticStage::Lowering);
	symbol.module_index = generated.globals.Count() - 1;
	symbol.is_defined = true;
	if (!objects.Append(symbol))
		return Error("not enough memory while recording global object",
			DiagnosticStage::Semantic);
	object_index = objects.Count() - 1;
	return true;
}

bool Parser::BindParameters(const uni::Vector<uni::String>& names,
	const uni::Vector<Type>& types) {
	for (stduint index = 0; index < names.Count(); index++) {
		clover::Parameter parameter;
		parameter.name = names.begin()[index];
		parameter.value = NewValue(ValueType(types.begin()[index]));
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
		destination.alignment = TypeAlignmentBytes(types.begin()[index]);
		if (!EmitStore(source, destination)) return false;
	}
	return true;
}

bool Parser::ParseFunction(const Type& return_type, const uni::String& name) {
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
	function.return_type = ValueType(return_type);
	current_return_type = return_type;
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

bool Parser::ParseGlobalObject(const Type& base_type, const Type& first_type,
	const uni::String& first_name) {
	Type type = first_type;
	uni::String current_name = first_name;
	for (;;) {
		stdsint initializer = 0;
		uni::String initializer_symbol;
		bool has_initializer = Match("=");
		if (type.IsArray() && has_initializer)
			return Error("array initialization is not supported yet",
				DiagnosticStage::Semantic);
		if (type.IsRecord()) {
			if (has_initializer || Is("{"))
				return Error("record global initializers are not supported", DiagnosticStage::Semantic);
		}
		else if (has_initializer && type.IsPointer()) {
			if (Match("&")) {
				QualifiedName symbol_name;
				if (!ReadQualifiedName(symbol_name)) return false;
				stdint object_index = symbol_name.explicitly_qualified ?
					FindObject(symbol_name.source_name.reference(), symbol_name.namespace_id) :
					FindObject(symbol_name.source_name.reference());
				if (object_index < 0)
					return Error("global pointer initializer requires a declared object",
						DiagnosticStage::Semantic);
				const ObjectSymbol& object = objects[(stduint)object_index];
				Type expected = object.type;
				if (!expected.AddPointer() || !expected.IsSame(type))
					return Error("incompatible global pointer initializer",
						DiagnosticStage::Semantic);
				initializer_symbol = object.linkage_name;
			}
			else {
				bool negative = Match("-");
				const frontend_c_preprocessor::Token* token = Current();
				if (!token || token->kind != frontend_c_preprocessor::TokenKind::PPNumber ||
					StrCompare(token->spelling.reference(), "0") || negative)
					return Error("global pointer initializer must be null or an object address",
						DiagnosticStage::Semantic);
				position++;
			}
		}
		else if (has_initializer) {
			bool negative = Match("-");
			const frontend_c_preprocessor::Token* token = Current();
			if (!token || token->kind != frontend_c_preprocessor::TokenKind::PPNumber)
				return Error("global initializer must be an integer literal",
					DiagnosticStage::Semantic);
			const char* text = token->spelling.reference();
			uint64 magnitude = 0;
			if (!*text) return Error("invalid global initializer");
			for (; *text; text++) {
				if (!ascii_isdigit((unsigned char)*text))
					return Error("global initializer must be an integer literal",
						DiagnosticStage::Semantic);
				unsigned digit = (unsigned)(*text - '0');
				if (magnitude > (2147483648ULL - digit) / 10)
					return Error("global initializer is outside the supported int range",
						DiagnosticStage::Semantic);
				magnitude = magnitude * 10 + digit;
			}
			position++;
			if (negative) {
				if (magnitude > 2147483648ULL)
					return Error("global initializer is outside the supported int range",
						DiagnosticStage::Semantic);
				initializer = magnitude == 2147483648ULL ?
					(-2147483647 - 1) : -(stdsint)magnitude;
			}
			else {
				if (magnitude > 2147483647ULL)
					return Error("global initializer is outside the supported int range",
						DiagnosticStage::Semantic);
				initializer = (stdsint)magnitude;
			}
		}
		stduint object_index;
		if (!AddObject(current_name, type, initializer, initializer_symbol,
			object_index)) return false;
		if (!Match(",")) break;
		if (!ParseDeclarator(base_type, type, current_name)) return false;
	}
	return Require(";", "expected ';' after global declaration");
}

bool Parser::ParseNamespace() {
	if (!Require("namespace", "expected namespace declaration")) return false;
	uni::String name;
	if (!ReadIdentifier(name, "expected namespace name") ||
		!Require("{", "expected '{' after namespace name")) return false;
	if (!EnterNamespace(name)) return false;
	while (!Is("}")) {
		if (!Current()) {
			LeaveNamespace();
			return Error("expected '}' after namespace body");
		}
		if (!ParseExternalDeclaration()) {
			LeaveNamespace();
			return false;
		}
	}
	position++;
	LeaveNamespace();
	return true;
}

bool Parser::ParseExternalDeclaration() {
	if (Match(";")) return true;
	if (Is("namespace")) return ParseNamespace();
	Type type;
	if (!ParseType(type)) return false;
	if (type.IsRecord() && Match(";")) return true;
	Type declared_type;
	uni::String name;
	if (!ParseDeclarator(type, declared_type, name)) return false;
	if (!name.getByteCount()) return Error("expected function or object name");
	return Is("(") ? ParseFunction(declared_type, name) :
		ParseGlobalObject(type, declared_type, name);
}

bool Parser::Lex(uni::IstreamTrait& input) {
	return frontend_c_preprocessor::Lex(input, tokens, diagnostics);
}

bool Parser::ParseTranslationUnit() {
	if (target.byte_bits != 8)
		return Error("C++ object layout requires 8-bit target bytes", DiagnosticStage::Semantic);
	NamespaceSymbol global;
	if (!namespaces.Append(global) || !namespace_stack.Append(0))
		return Error("not enough memory while starting translation unit", DiagnosticStage::Semantic);
	while (Current()) if (!ParseExternalDeclaration()) return false;
	return !failed;
}

}
