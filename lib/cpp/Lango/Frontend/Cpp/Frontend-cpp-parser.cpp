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

	bool AppendItaniumSubstitution(const uni::String& key,
		const uni::Vector<uni::String>* substitutions, uni::String& output) {
		if (!substitutions) return false;
		for (stduint index = 0; index < substitutions->Count(); index++) {
			if (StrCompare(substitutions->begin()[index].reference(), key.reference())) continue;
			output << 'S';
			if (index) {
				stduint number = index - 1, count = 0;
				char digits[32];
				do {
					unsigned digit = number % 36;
					digits[count++] = digit < 10 ? '0' + digit : 'A' + digit - 10;
					number /= 36;
				} while (number);
				while (count) output << digits[--count];
			}
			output << '_';
			return true;
		}
		return false;
	}

	bool AppendItaniumType(const Type& type,
		const uni::Vector<RecordSymbol>& records,
		const uni::Vector<NamespaceSymbol>& namespaces,
		const uni::Vector<FunctionType>& function_types, uni::String& output,
		uni::Vector<uni::String>* substitutions) {
		bool qualified = type.layers.Count() ?
			type.layers.begin()[type.layers.Count() - 1].is_const : type.is_const;
		bool candidate = qualified || type.layers.Count() || type.kind == TypeKind::Record;
		uni::String key;
		if (substitutions && candidate) {
			if (!AppendItaniumType(type, records, namespaces, function_types, key, nullptr)) return false;
			if (AppendItaniumSubstitution(key, substitutions, output)) return true;
		}
		if (qualified || type.layers.Count()) {
			Type inner = type;
			if (qualified) {
				if (inner.layers.Count()) inner.layers[inner.layers.Count() - 1].is_const = false;
				else inner.is_const = false;
				output << 'K';
				if (!AppendItaniumType(inner, records, namespaces, function_types, output, substitutions)) return false;
			}
			else {
				TypeLayer layer = inner.layers[inner.layers.Count() - 1];
				inner.layers.Remove(inner.layers.Count() - 1);
				if (layer.kind == TypeLayerKind::Pointer) output << 'P';
				else if (layer.kind == TypeLayerKind::Array) {
					output << 'A';
					if (layer.array_count) AppendUnsigned(output, layer.array_count);
					output << '_';
				}
				else output << 'F';
				if (!AppendItaniumType(inner, records, namespaces, function_types, output, substitutions)) return false;
				if (layer.kind == TypeLayerKind::Function) {
					if (!layer.function_type_id || layer.function_type_id > function_types.Count()) return false;
					const FunctionType& signature = function_types.begin()[layer.function_type_id - 1];
					if (!signature.parameter_types.Count() && !signature.is_variadic) output << 'v';
					for (const Type& parameter : signature.parameter_types)
						if (!AppendItaniumType(parameter, records, namespaces, function_types, output, substitutions)) return false;
					if (signature.is_variadic) output << 'z';
					output << 'E';
				}
			}
			return !substitutions || substitutions->Append(key);
		}
		switch (type.kind) {
		case TypeKind::Void: output << 'v'; return true;
		case TypeKind::Bool: output << 'b'; return true;
		case TypeKind::Float: output << 'f'; return true;
		case TypeKind::Double: output << 'd'; return true;
		case TypeKind::LongDouble: output << 'e'; return true;
		case TypeKind::Int:
			switch (type.integer_rank) {
			case IntegerRank::Char:
				output << (type.plain_char ? 'c' : type.is_unsigned ? 'h' : 'a'); break;
			case IntegerRank::Short: output << (type.is_unsigned ? 't' : 's'); break;
			case IntegerRank::Int: output << (type.is_unsigned ? 'j' : 'i'); break;
			case IntegerRank::Long: output << (type.is_unsigned ? 'm' : 'l'); break;
			case IntegerRank::LongLong: output << (type.is_unsigned ? 'y' : 'x'); break;
			}
			return true;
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
				uni::Vector<uni::String> prefix_keys;
				uni::String prefix = "N";
				for (stduint index = path.Count(); index; index--) {
					AppendItaniumComponent(path[index - 1], prefix);
					uni::String prefix_key = prefix;
					prefix_key << 'E';
					if (!prefix_keys.Append(prefix_key)) return false;
				}
				stduint prefix_count = 0;
				for (stduint index = prefix_keys.Count(); index; index--)
					if (AppendItaniumSubstitution(prefix_keys[index - 1], substitutions, output)) {
						prefix_count = index;
						break;
					}
				for (stduint index = prefix_count; index < path.Count(); index++) {
					AppendItaniumComponent(path[path.Count() - index - 1], output);
					if (substitutions && !substitutions->Append(prefix_keys[index])) return false;
				}
				AppendItaniumComponent(record.source_name, output);
				output << 'E';
			}
			return !substitutions || substitutions->Append(key);
		}
		}
		return false;
	}

	bool BuildItaniumPrefix(const uni::String& source_name,
		const uni::Vector<NamespaceSymbol>& namespaces, stduint namespace_id,
		uni::String& linkage_name, uni::Vector<uni::String>* substitutions = nullptr) {
		uni::Vector<uni::String> path;
		while (namespace_id) {
			if (namespace_id >= namespaces.Count() ||
				!path.Append(namespaces.begin()[namespace_id].name)) return false;
			namespace_id = namespaces.begin()[namespace_id].parent;
		}
		linkage_name = "_Z";
		if (path.Count()) linkage_name << 'N';
		uni::String prefix = "N";
		for (stduint index = path.Count(); index; index--) {
			AppendItaniumComponent(path[index - 1], linkage_name);
			AppendItaniumComponent(path[index - 1], prefix);
			uni::String key = prefix;
			key << 'E';
			if (substitutions && !substitutions->Append(key)) return false;
		}
		AppendItaniumComponent(source_name, linkage_name);
		if (path.Count()) linkage_name << 'E';
		return true;
	}

	bool BuildFunctionLinkageName(const uni::String& source_name,
		const FunctionType& signature, NameMangleStyle style,
		const uni::Vector<NamespaceSymbol>& namespaces, stduint namespace_id,
		const uni::Vector<RecordSymbol>& records,
		const uni::Vector<FunctionType>& function_types, stduint owner_record_id,
		uni::String& linkage_name) {
		if (style == NameMangleStyle::None) {
			linkage_name = source_name;
			return true;
		}
		if (style != NameMangleStyle::Itanium) return false;
		uni::Vector<uni::String> substitutions;
		if (owner_record_id) {
			if (owner_record_id > records.Count()) return false;
			uni::Vector<uni::String> path;
			for (stduint id = namespace_id; id; id = namespaces.begin()[id].parent)
				if (!path.Append(namespaces.begin()[id].name)) return false;
			linkage_name = "_ZN";
			for (stduint index = path.Count(); index; index--)
				AppendItaniumComponent(path[index - 1], linkage_name);
			AppendItaniumComponent(records.begin()[owner_record_id - 1].source_name,
				linkage_name);
			AppendItaniumComponent(source_name, linkage_name);
			linkage_name << 'E';
		}
		else if (!BuildItaniumPrefix(source_name, namespaces, namespace_id,
			linkage_name, &substitutions)) return false;
		if (!signature.parameter_types.Count() && !signature.is_variadic) linkage_name << 'v';
		for (const Type& type : signature.parameter_types)
			if (!AppendItaniumType(type, records, namespaces, function_types, linkage_name, &substitutions)) return false;
		if (signature.is_variadic) linkage_name << 'z';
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
		tokens.begin()[position].kind == frontend_c_preprocessor::TokenKind::Newline)
		position++;
}

const frontend_c_preprocessor::Token* Parser::Current() {
	SkipNewlines();
	return position < tokens.Count() ? &tokens.begin()[position] : nullptr;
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
	// The shared preprocessing lexer leaves C++ keywords as identifier tokens.
	static const char* keywords[] = {
		"alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break",
		"case", "catch", "char", "char16_t", "char32_t", "class", "compl", "const", "constexpr",
		"const_cast", "continue", "decltype", "default", "delete", "do", "double", "dynamic_cast",
		"else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend", "goto",
		"if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq",
		"nullptr", "operator", "or", "or_eq", "private", "protected", "public", "register",
		"reinterpret_cast", "return", "short", "signed", "sizeof", "static", "static_assert",
		"static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true",
		"try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
		"volatile", "wchar_t", "while", "xor", "xor_eq"
	};
	for (const char* keyword : keywords)
		if (!StrCompare(token->spelling.reference(), keyword)) return Error(message);
	name = token->spelling;
	position++;
	return true;
}

bool Parser::MatchScopeResolution() {
	if (!Is(":")) return false;
	// The reused C lexer emits two ':' tokens; whitespace must not join them.
	if (position + 1 >= tokens.Count() || tokens.begin()[position + 1].leading_space ||
		StrCompare(tokens.begin()[position + 1].spelling.reference(), ":")) return false;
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
	NameLookup qualifier = global ? LookupName(component.reference(), 0) :
		LookupName(component.reference());
	if (qualifier.kind != NameKind::Namespace)
		return Error("unknown namespace", DiagnosticStage::Semantic);
	stduint namespace_id = qualifier.index;
	for (;;) {
		if (!ReadIdentifier(component, "expected identifier after '::'"))
			return false;
		if (!MatchScopeResolution()) {
			name.source_name = component;
			name.namespace_id = namespace_id;
			return true;
		}
		qualifier = LookupName(component.reference(), namespace_id);
		if (qualifier.kind != NameKind::Namespace)
			return Error("unknown namespace", DiagnosticStage::Semantic);
		namespace_id = qualifier.index;
	}
}

NameLookup Parser::LookupName(const char* name, stduint namespace_id) const {
	for (stduint index = type_aliases.Count(); index; index--) {
		const TypeAliasSymbol& alias = type_aliases.begin()[index - 1];
		if (!alias.scope_depth && alias.namespace_id == namespace_id &&
			!StrCompare(alias.name.reference(), name)) return { NameKind::TypeAlias, index - 1 };
	}
	stdint index = FindObject(name, namespace_id);
	if (index >= 0) return { NameKind::Object, (stduint)index };
	index = FindFunction(name, namespace_id);
	if (index >= 0) return { NameKind::Function, (stduint)index };
	index = FindNamespace(name, namespace_id);
	if (index >= 0) return { NameKind::Namespace, (stduint)index };
	index = FindRecord(name, namespace_id);
	return index >= 0 ? NameLookup{ NameKind::Record, (stduint)index } : NameLookup();
}

NameLookup Parser::LookupName(const char* name) const {
	// Stop at the nearest declaration of any kind; a separate alias-only search loses hiding.
	stduint local_end = locals.Count();
	for (stduint depth = scope_begins.Count(); depth; depth--) {
		const ScopeFrame& frame = scope_begins.begin()[depth - 1];
		for (stduint index = local_end; index > frame.local_begin; index--)
			if (!StrCompare(locals.begin()[index - 1].name.reference(), name))
				return { NameKind::Local, index - 1 };
		for (stduint index = type_aliases.Count(); index > frame.alias_begin; index--) {
			const TypeAliasSymbol& alias = type_aliases.begin()[index - 1];
			if (alias.scope_depth == depth && !StrCompare(alias.name.reference(), name))
				return { NameKind::TypeAlias, index - 1 };
		}
		local_end = frame.local_begin;
	}
	for (const RecordSymbol& record : records)
		if (record.being_defined)
			for (stduint index = record.members.Count(); index; index--)
				if (!StrCompare(record.members.begin()[index - 1].name.reference(), name))
					return { NameKind::Member, index - 1 };
	stduint namespace_id = CurrentNamespace();
	for (;;) {
		NameLookup found = LookupName(name, namespace_id);
		if (found.kind != NameKind::None || !namespace_id) return found;
		namespace_id = namespaces.begin()[namespace_id].parent;
	}
}

bool Parser::AddTypeAlias(const uni::String& name, const Type& type,
	stduint declaration_token) {
	NameLookup previous = LookupName(name.reference());
	bool same_scope = false;
	if (scope_begins.Count()) {
		const ScopeFrame& frame = scope_begins[scope_begins.Count() - 1];
		same_scope = (previous.kind == NameKind::Local && previous.index >= frame.local_begin) ||
			(previous.kind == NameKind::TypeAlias &&
				type_aliases[previous.index].scope_depth == scope_begins.Count());
	}
	else {
		previous = LookupName(name.reference(), CurrentNamespace());
		same_scope = previous.kind != NameKind::None;
		if (FindFunction(name.reference(), CurrentNamespace(), true) >= 0)
			return Error("typedef name conflicts with function declaration", DiagnosticStage::Semantic);
	}
	if (same_scope) {
		if (previous.kind == NameKind::TypeAlias)
			return type_aliases[previous.index].type.IsSame(type) ? true :
				Error("conflicting typedef declaration", DiagnosticStage::Semantic);
		// A class name may be repeated as a typedef-name for that same class.
		if (previous.kind != NameKind::Record || !type.IsRecord() ||
			type.is_const || type.record_id != previous.index + 1)
			return Error("typedef name conflicts with another declaration", DiagnosticStage::Semantic);
	}
	TypeAliasSymbol alias;
	alias.name = name;
	alias.type = type;
	alias.namespace_id = CurrentNamespace();
	alias.scope_depth = scope_begins.Count();
	alias.declaration_token = declaration_token;
	return type_aliases.Append(alias) ? true :
		Error("not enough memory while declaring typedef", DiagnosticStage::Semantic);
}

bool Parser::ParseTypedef() {
	if (!Require("typedef", "expected typedef declaration")) return false;
	Type base_type;
	if (!ParseType(base_type)) return false;
	for (;;) {
		Declarator declaration;
		stduint declaration_token = position;
		if (!ParseDeclarator(base_type, declaration) || !declaration.name.getByteCount())
			return Error("expected typedef declarator");
		if (Is("=")) return Error("typedef declaration cannot have an initializer");
		if (Is("&"))
			return Error("reference typedef declarators are not supported", DiagnosticStage::Semantic);
		// Typedefs may name void or an incomplete record; they allocate no object storage.
		const Type& type = declaration.type;
		bool pointer_seen = false;
		for (stduint index = 0; index < type.layers.Count(); index++) {
			if (type.layers.begin()[index].kind == TypeLayerKind::Pointer) pointer_seen = true;
			else if (type.layers.begin()[index].kind == TypeLayerKind::Array && !pointer_seen && (type.kind == TypeKind::Void ||
				(type.kind == TypeKind::Record && !records[type.record_id - 1].complete)))
				return Error("array typedef requires a complete element type", DiagnosticStage::Semantic);
		}
		if (!AddTypeAlias(declaration.name, type, declaration_token)) return false;
		if (!Match(",")) break;
	}
	return Require(";", "expected ';' after typedef declaration");
}

bool Parser::Error(const char* message, DiagnosticStage stage) {
	if (failed) return false;
	const frontend_c_preprocessor::Token* token = Current();
	diagnostics.Report(stage, message, token ? token->source_id : diagnostics.source_id,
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
	NameLookup previous = LookupName(name.reference(), CurrentNamespace());
	if ((previous.kind != NameKind::None && previous.kind != NameKind::Namespace) ||
		FindFunction(name.reference(), CurrentNamespace(), true) >= 0)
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

stdint Parser::FindFunction(const char* name, stduint namespace_id, bool include_hidden) const {
	for (stduint index = symbols.Count(); index; index--)
		if (!symbols.begin()[index - 1].owner_record_id &&
			(symbols.begin()[index - 1].namespace_visible || include_hidden) &&
			symbols.begin()[index - 1].namespace_id == namespace_id &&
			!StrCompare(symbols.begin()[index - 1].source_name.reference(), name))
			return (stdint)(index - 1);
	return -1;
}

stdint Parser::FindFunction(const char* name) const {
	NameLookup found = LookupName(name);
	return found.kind == NameKind::Function ? (stdint)found.index : -1;
}

stdint Parser::FindObject(const char* name, stduint namespace_id) const {
	for (stduint index = objects.Count(); index; index--)
		if (objects.begin()[index - 1].namespace_id == namespace_id &&
			!StrCompare(objects.begin()[index - 1].source_name.reference(), name))
			return (stdint)(index - 1);
	return -1;
}

stdint Parser::FindObject(const char* name) const {
	NameLookup found = LookupName(name);
	return found.kind == NameKind::Object ? (stdint)found.index : -1;
}

const Local* Parser::FindLocal(const char* name) const {
	NameLookup found = LookupName(name);
	return found.kind == NameKind::Local ? &locals.begin()[found.index] : nullptr;
}

bool Parser::EnterScope() {
	ScopeFrame frame;
	frame.local_begin = locals.Count();
	frame.alias_begin = type_aliases.Count();
	return scope_begins.Append(frame) ? true :
		Error("not enough memory while entering scope", DiagnosticStage::Semantic);
}

void Parser::LeaveScope() {
	if (!scope_begins.Count()) return;
	ScopeFrame frame = scope_begins[scope_begins.Count() - 1];
	if (locals.Count() > frame.local_begin)
		locals.Remove(frame.local_begin, locals.Count() - frame.local_begin);
	if (type_aliases.Count() > frame.alias_begin)
		type_aliases.Remove(frame.alias_begin, type_aliases.Count() - frame.alias_begin);
	scope_begins.Remove(scope_begins.Count() - 1);
}

bool Parser::DeclareLocal(const uni::String& name, const Type& type,
	clover::Value& address) {
	if (!CheckObjectType(type)) return false;
	stduint scope_begin = scope_begins.Count() ?
		scope_begins[scope_begins.Count() - 1].local_begin : 0;
	NameLookup previous = LookupName(name.reference());
	if (previous.kind == NameKind::TypeAlias &&
		type_aliases[previous.index].scope_depth == scope_begins.Count())
		return Error("local variable conflicts with typedef name", DiagnosticStage::Semantic);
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
	unsigned signedness = 0, longs = 0, shorts = 0;
	bool has_base = false, has_integer = false;
	for (;;) {
		if (Match("const")) {
			if (type.is_const) return Error("duplicate const qualifier");
			type.is_const = true;
		}
		else if (Is("signed") || Is("unsigned")) {
			if (signedness) return Error("conflicting signedness specifiers");
			signedness = Is("signed") ? 1 : 2;
			position++;
			has_integer = true;
		}
		else if (Match("short")) {
			if (++shorts > 1 || longs) return Error("conflicting integer length specifiers");
			has_integer = true;
		}
		else if (Match("long")) {
			if (++longs > 2 || shorts) return Error("conflicting integer length specifiers");
			has_integer = true;
		}
		else if (Is("void") || Is("bool") || Is("char") || Is("int") || Is("float") || Is("double")) {
			if (has_base) return Error("conflicting type specifiers");
			has_base = true;
			if (Match("void")) type.kind = TypeKind::Void;
			else if (Match("bool")) type.kind = TypeKind::Bool;
			else if (Match("char")) type.integer_rank = IntegerRank::Char;
			else if (Match("float")) type.kind = TypeKind::Float;
			else if (Match("double")) type.kind = TypeKind::Double;
			else position++;
		}
		else break;
	}
	if (has_base || has_integer) {
		if (type.kind == TypeKind::Double && longs == 1 && !shorts && !signedness) {
			type.kind = TypeKind::LongDouble;
			return true;
		}
		if (type.kind != TypeKind::Int && (has_integer || signedness))
			return Error("invalid modifiers for non-integer type");
		if (type.integer_rank == IntegerRank::Char && (shorts || longs))
			return Error("char cannot have integer length specifiers");
		if (shorts) type.integer_rank = IntegerRank::Short;
		else if (longs) type.integer_rank = longs == 1 ? IntegerRank::Long : IntegerRank::LongLong;
		type.plain_char = type.kind == TypeKind::Int &&
			type.integer_rank == IntegerRank::Char && !signedness;
		type.is_unsigned = type.kind == TypeKind::Bool || signedness == 2 ||
			(type.plain_char && !data_layout.char_is_signed);
		return true;
	}
	if (Is("struct") || Is("class") || Is("union")) {
		bool is_const = type.is_const;
		if (!ParseRecordDefinition(type)) return false;
		bool trailing_const = Match("const");
		type.is_const = is_const || trailing_const;
		return true;
	}
	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	NameLookup found = name.explicitly_qualified ?
		LookupName(name.source_name.reference(), name.namespace_id) :
		LookupName(name.source_name.reference());
	bool is_const = type.is_const;
	if (found.kind == NameKind::TypeAlias) {
		type = type_aliases[found.index].type;
		if (!name.explicitly_qualified)
			for (RecordSymbol& record : records)
				if (record.being_defined && !record.referenced_aliases.Append(name.source_name))
					return Error("not enough memory while recording member type name");
	}
	else if (found.kind == NameKind::Record) {
		type.kind = TypeKind::Record;
		type.record_id = found.index + 1;
	}
	else return Error("unknown type name", DiagnosticStage::Semantic);
	bool trailing_const = Match("const");
	if (is_const && trailing_const) return Error("duplicate const qualifier");
	if (is_const || trailing_const) type.AddConst();
	return true;
}

stduint Parser::InternFunctionType(const FunctionType& signature) {
	FunctionType normalized = signature;
	for (Type& parameter : normalized.parameter_types) {
		if (parameter.IsPointer()) parameter.layers[parameter.layers.Count() - 1].is_const = false;
		else parameter.is_const = false;
	}
	for (stduint index = 0; index < function_types.Count(); index++) {
		const FunctionType& previous = function_types[index];
		if (previous.is_variadic != normalized.is_variadic ||
			previous.parameter_types.Count() != normalized.parameter_types.Count()) continue;
		bool same = true;
		for (stduint parameter = 0; parameter < previous.parameter_types.Count(); parameter++)
			if (!previous.parameter_types.begin()[parameter].IsSame(normalized.parameter_types[parameter])) {
				same = false;
				break;
			}
		if (same) return index + 1;
	}
	if (!function_types.Append(normalized)) {
		Error("not enough memory while recording function type", DiagnosticStage::Semantic);
		return 0;
	}
	return function_types.Count();
}

const FunctionType* Parser::FunctionSignature(const Type& type) const {
	if (!type.IsFunction()) return nullptr;
	stduint index = type.layers.begin()[type.layers.Count() - 1].function_type_id;
	return index && index <= function_types.Count() ? &function_types.begin()[index - 1] : nullptr;
}

bool Parser::ParseDeclaratorLayers(uni::Vector<DeclaratorLayer>& layers,
	uni::String& name, bool allow_unnamed, unsigned depth) {
	if (depth >= 128) return Error("declarator nesting is too deep");
	uni::Vector<DeclaratorLayer> pointers;
	while (Match("*")) {
		DeclaratorLayer pointer;
		pointer.type.kind = TypeLayerKind::Pointer;
		pointer.type.is_const = Match("const");
		if (!pointers.Append(pointer))
			return Error("not enough memory while parsing pointer type",
				DiagnosticStage::Semantic);
	}
	if (Is("&") || Is("&&"))
		return Error("reference declarators are not supported", DiagnosticStage::Semantic);
	bool grouped = false;
	if (Is("(")) {
		stduint opening = position;
		position++;
		grouped = !allow_unnamed || Is("*") || Is("(") || Is("&") ||
			(Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier && !IsTypeStart());
		if (grouped) {
			if (!ParseDeclaratorLayers(layers, name, allow_unnamed, depth + 1) ||
				!Require(")", "expected ')' after parenthesized declarator")) return false;
		}
		else position = opening;
	}
	const frontend_c_preprocessor::Token* token = Current();
	if (!grouped && token && token->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		if (!ReadIdentifier(name, "expected declarator name")) return false;
	}
	else if (!grouped && !allow_unnamed) return Error("expected declarator name");
	while (Is("[") || Is("(")) {
		DeclaratorLayer suffix;
		if (Match("[")) {
			suffix.type.kind = TypeLayerKind::Array;
			if (!Is("]")) {
				const frontend_c_preprocessor::Token* bound = Current();
				if (!bound || bound->kind != frontend_c_preprocessor::TokenKind::PPNumber)
					return Error("array bound must be a positive integer constant", DiagnosticStage::Semantic);
				const char* text = bound->spelling.reference();
				stduint count = 0;
				for (; *text; text++) {
					if (!ascii_isdigit((unsigned char)*text))
						return Error("array bound must be a decimal integer constant", DiagnosticStage::Semantic);
					unsigned digit = (unsigned)(*text - '0');
					if (count > (stduint(-1) - digit) / 10)
						return Error("array bound is too large", DiagnosticStage::Semantic);
					count = count * 10 + digit;
				}
				position++;
				if (!count) return Error("array bound must be greater than zero", DiagnosticStage::Semantic);
				suffix.type.array_count = count;
			}
			else if (!allow_unnamed)
				return Error("unspecified array bounds are only supported in parameters", DiagnosticStage::Semantic);
			if (!Require("]", "expected ']' after array bound")) return false;
		}
		else {
			suffix.type.kind = TypeLayerKind::Function;
			FunctionType signature;
			if (!ParseParameters(suffix.parameter_names, suffix.parameter_types, signature.is_variadic, depth + 1)) return false;
			signature.parameter_types = suffix.parameter_types;
			suffix.type.function_type_id = InternFunctionType(signature);
			if (!suffix.type.function_type_id) return false;
		}
		if (!layers.Append(suffix)) return Error("not enough memory while parsing declarator");
	}
	for (stduint index = pointers.Count(); index; index--)
		if (!layers.Append(pointers[index - 1])) return Error("not enough memory while parsing declarator");
	return true;
}

bool Parser::ParseDeclarator(const Type& base_type, Declarator& declaration,
	bool allow_unnamed, unsigned depth) {
	declaration = Declarator();
	// Collect layers from the declared name outward, then apply them to the base in reverse.
	uni::Vector<DeclaratorLayer> layers;
	if (!ParseDeclaratorLayers(layers, declaration.name, allow_unnamed, depth)) return false;
	if (layers.Count() > 128 || base_type.layers.Count() > 128 - layers.Count())
		return Error("declared type has too many derived layers", DiagnosticStage::Semantic);
	declaration.type = base_type;
	for (stduint index = layers.Count(); index; index--) {
		const DeclaratorLayer& layer = layers[index - 1];
		if (layer.type.kind == TypeLayerKind::Function &&
			(declaration.type.IsArray() || declaration.type.IsFunction()))
			return Error("function cannot return an array or function type", DiagnosticStage::Semantic);
		if (layer.type.kind == TypeLayerKind::Array) {
			if (declaration.type.IsVoid() || declaration.type.IsFunction() ||
				(declaration.type.IsArray() && !declaration.type.layers[declaration.type.layers.Count() - 1].array_count))
				return Error("array requires a complete object element type", DiagnosticStage::Semantic);
			stduint dimensions = 1;
			for (stduint inner = declaration.type.layers.Count(); inner &&
				declaration.type.layers[inner - 1].kind == TypeLayerKind::Array; inner--) dimensions++;
			if (dimensions > clover::TypeReference::MaxArrayDepth)
				return Error("array has too many dimensions", DiagnosticStage::Semantic);
		}
		if (!declaration.type.layers.Append(layer.type)) return Error("not enough memory while forming declared type");
	}
	if (declaration.type.IsFunction() && layers.Count() && layers[0].type.kind == TypeLayerKind::Function) {
		declaration.has_parameter_list = true;
		declaration.parameter_names = layers[0].parameter_names;
		declaration.parameter_types = layers[0].parameter_types;
	}
	return true;
}

bool Parser::ParseParameters(uni::Vector<uni::String>& names,
	uni::Vector<Type>& types, bool& is_variadic, unsigned depth) {
	is_variadic = false;
	if (!Require("(", "expected '(' before parameters")) return false;
	if (!EnterScope()) return false;
	// Parameter names hide outer typedef-names after their declarators, even in prototypes.
	bool parsed = [&]() {
		if (Match(")")) return true;
		for (;;) {
			if (Match("...")) {
				is_variadic = true;
				return Require(")", "expected ')' after '...'");
			}
			Type base_type;
			if (!ParseType(base_type)) return false;
			Declarator declaration;
			if (!ParseDeclarator(base_type, declaration, true, depth)) return false;
			Type type = declaration.type;
			const uni::String& name = declaration.name;
			if (type.IsVoid()) {
				if (types.Count() || name.getByteCount() || type.is_const || !Is(")"))
					return Error("void must be the only parameter");
				return Require(")", "expected ')' after void parameter");
			}
			// C++17 [dcl.fct]: array and function parameters adjust to pointers.
			if (type.IsArray()) {
				Type element;
				type.RemoveArray(element);
				type = element;
				if (!type.AddPointer()) return Error("not enough memory while adjusting array parameter");
			}
			else if (type.IsFunction() && !type.AddPointer())
				return Error("not enough memory while adjusting function parameter");
			if (name.getByteCount()) {
				stduint begin = scope_begins[scope_begins.Count() - 1].local_begin;
				for (stduint index = begin; index < locals.Count(); index++)
					if (!StrCompare(locals[index].name.reference(), name.reference()))
						return Error("duplicate parameter name", DiagnosticStage::Semantic);
				Local parameter;
				parameter.name = name;
				parameter.type = type;
				if (!locals.Append(parameter)) return Error("not enough memory while recording parameter name");
			}
			if (!names.Append(name) || !types.Append(type))
				return Error("not enough memory while parsing parameters");
			if (Is("...")) continue;
			if (!Match(",")) break;
		}
		return Require(")", "expected ')' after parameters");
	}();
	LeaveScope();
	return parsed;
}

bool Parser::AddSymbol(const uni::String& name, const Type& type,
	stduint& symbol_index, bool namespace_visible) {
	Type return_type;
	const FunctionType* signature = FunctionSignature(type);
	if (!signature || !type.RemoveFunction(return_type)) return Error("invalid function type", DiagnosticStage::Semantic);
	const uni::Vector<Type>& parameter_types = signature->parameter_types;
	if (return_type.IsRecord())
		return Error("record return values are not supported", DiagnosticStage::Semantic);
	for (const Type& type : parameter_types)
		if (type.IsRecord())
			return Error("record parameters are not supported", DiagnosticStage::Semantic);
	stduint namespace_id = CurrentNamespace();
	if (!current_method_owner &&
		LookupName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("function conflicts with typedef name", DiagnosticStage::Semantic);
	if (!current_method_owner && (FindObject(name.reference(), namespace_id) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0))
		return Error("function conflicts with another declaration", DiagnosticStage::Semantic);
	stdint previous = -1;
	for (stduint index = symbols.Count(); index; index--)
		if (symbols.begin()[index - 1].namespace_id == namespace_id &&
			symbols.begin()[index - 1].owner_record_id == current_method_owner &&
			!StrCompare(symbols.begin()[index - 1].source_name.reference(),
				name.reference())) {
			previous = (stdint)(index - 1);
			break;
		}
	if (previous >= 0) {
		FunctionSymbol& symbol = symbols[(stduint)previous];
		if (symbol.language_linkage != (current_method_owner ?
			LanguageLinkage::Cpp : current_linkage))
			return Error("conflicting language linkage for function declaration",
				DiagnosticStage::Semantic);
		if (!symbol.type.IsSame(type))
			return Error("conflicting function declaration", DiagnosticStage::Semantic);
		if (namespace_visible) symbol.namespace_visible = true;
		symbol_index = (stduint)previous;
		return true;
	}

	FunctionSymbol symbol;
	symbol.source_name = name;
	symbol.language_linkage = current_method_owner ? LanguageLinkage::Cpp : current_linkage;
	symbol.name_mangle_style = current_method_owner ? NameMangleStyle::Itanium :
		current_linkage == LanguageLinkage::C ?
		NameMangleStyle::None : !namespace_id &&
		!StrCompare(name.reference(), "main") ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.type = type;
	symbol.namespace_id = namespace_id;
	symbol.owner_record_id = current_method_owner;
	if (current_method_owner)
		symbol.access = records.begin()[current_method_owner - 1].kind == RecordKind::Class ?
			MemberAccess::Private : MemberAccess::Public;
	symbol.namespace_visible = namespace_visible;
	if (!BuildFunctionLinkageName(symbol.source_name, *signature,
		symbol.name_mangle_style, namespaces, symbol.namespace_id,
		records, function_types, symbol.owner_record_id,
		symbol.linkage_name))
		return Error("unsupported function name mangling",
			DiagnosticStage::Semantic);
	for (const FunctionSymbol& previous_symbol : symbols)
		if (!StrCompare(previous_symbol.linkage_name.reference(),
			symbol.linkage_name.reference()))
			return Error("duplicate function linkage name",
				DiagnosticStage::Semantic);
	for (const ObjectSymbol& previous_object : objects)
		if (!StrCompare(previous_object.linkage_name.reference(),
			symbol.linkage_name.reference()))
			return Error("function linkage name conflicts with an object",
				DiagnosticStage::Semantic);

	clover::Function declaration;
	declaration.name = symbol.linkage_name;
	declaration.return_type = ValueType(ABIType(return_type));
	declaration.is_variadic = signature->is_variadic;
	declaration.is_declaration = true;
	if (symbol.owner_record_id) {
		clover::Parameter parameter;
		parameter.name = "this";
		parameter.value.type = clover::Type::Ptr;
		parameter.value.id = 0;
		if (!declaration.parameters.Append(parameter))
			return Error("not enough memory while declaring this parameter",
				DiagnosticStage::Lowering);
	}
	for (stduint index = 0; index < parameter_types.Count(); index++) {
		clover::Parameter parameter;
		parameter.value.type = ValueType(ABIType(parameter_types.begin()[index]));
		parameter.value.id = (unsigned)(index + (symbol.owner_record_id ? 1 : 0));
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
	stduint& object_index, stdsint initializer_high) {
	if (!CheckObjectType(type)) return false;
	stduint namespace_id = CurrentNamespace();
	if (LookupName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("object conflicts with typedef name", DiagnosticStage::Semantic);
	if (FindObject(name.reference(), namespace_id) >= 0)
		return Error("redefinition of global object", DiagnosticStage::Semantic);
	if (FindFunction(name.reference(), namespace_id, true) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0)
		return Error("object conflicts with another declaration", DiagnosticStage::Semantic);
	ObjectSymbol symbol;
	symbol.source_name = name;
	symbol.language_linkage = current_linkage;
	symbol.name_mangle_style = current_linkage == LanguageLinkage::C ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.type = type;
	symbol.namespace_id = namespace_id;
	if (!BuildObjectLinkageName(symbol.source_name, symbol.name_mangle_style,
		namespaces, symbol.namespace_id, symbol.linkage_name))
		return Error("unsupported object name mangling", DiagnosticStage::Semantic);
	for (const FunctionSymbol& previous_symbol : symbols)
		if (!StrCompare(previous_symbol.linkage_name.reference(),
			symbol.linkage_name.reference()))
			return Error("object linkage name conflicts with a function",
				DiagnosticStage::Semantic);
	for (const ObjectSymbol& previous_object : objects)
		if (!StrCompare(previous_object.linkage_name.reference(),
			symbol.linkage_name.reference()))
			return Error("duplicate object linkage name",
				DiagnosticStage::Semantic);
	clover::Global global;
	global.name = symbol.linkage_name;
	global.type = CloverObjectType(type);
	global.alignment = TypeAlignmentBytes(type);
	global.initializer = initializer;
	global.initializer_high = initializer_high;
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
	stduint parameter_offset = active_method_owner ? 1 : 0;
	for (stduint index = 0; index < names.Count(); index++) {
		clover::Parameter parameter;
		parameter.name = names.begin()[index];
		parameter.value = NewValue(ValueType(ABIType(types.begin()[index])));
		if (!function.parameters.Append(parameter))
			return Error("not enough memory while binding function parameters",
				DiagnosticStage::Lowering);
	}
	for (stduint index = 0; index < names.Count(); index++) {
		clover::Value address;
		if (!DeclareLocal(names.begin()[index], types.begin()[index], address))
			return false;
		Value source;
		source.type = ABIType(types.begin()[index]);
		source.value = function.parameters[index + parameter_offset].value;
		source.valid = true;
		Value destination;
		destination.type = types.begin()[index];
		destination.value = address;
		destination.valid = true;
		destination.is_lvalue = true;
		destination.alignment = TypeAlignmentBytes(types.begin()[index]);
		if (!EmitStore(source, destination, true)) return false;
	}
	return true;
}

bool Parser::ParseFunction(const Declarator& declaration) {
	const Type& type = declaration.type;
	const uni::String& name = declaration.name;
	Type return_type;
	if (!type.RemoveFunction(return_type)) return Error("expected a function type");
	FunctionType signature = *FunctionSignature(type);
	bool definition = Is("{");
	if (!definition && !Is(";") && !Is(",")) return Error("expected ';', ',' or function body");
	if (definition) {
		if (!declaration.has_parameter_list)
			return Error("function definition requires an explicit parameter list");
		for (const uni::String& parameter : declaration.parameter_names)
			if (!parameter.getByteCount()) return Error("function definition requires parameter names");
	}
	stduint symbol_index;
	if (!AddSymbol(name, type, symbol_index)) return false;
	if (!definition) return true;
	if (symbols[symbol_index].is_defined)
		return Error("redefinition of function", DiagnosticStage::Semantic);
	symbols[symbol_index].is_defined = true;
	stduint module_index = symbols[symbol_index].module_index;

	function = clover::Function();
	function.name = symbols[symbol_index].linkage_name;
	function.return_type = ValueType(ABIType(return_type));
	function.is_variadic = signature.is_variadic;
	current_return_type = return_type;
	active_method_owner = symbols[symbol_index].owner_record_id;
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
	if (!EnterScope()) return false;
	if (active_method_owner) {
		clover::Parameter parameter;
		parameter.name = "this";
		parameter.value = NewValue(clover::Type::Ptr);
		parameter.value.id = 0;
		if (!function.parameters.Append(parameter))
			return Error("not enough memory while binding this parameter", DiagnosticStage::Lowering);
		Type this_type;
		this_type.kind = TypeKind::Record;
		this_type.record_id = active_method_owner;
		if (!this_type.AddPointer()) return Error("not enough memory while forming this type");
		uni::String this_name = "this";
		clover::Value this_address;
		if (!DeclareLocal(this_name, this_type, this_address)) return false;
		Value source;
		source.type = this_type;
		source.value = function.parameters[0].value;
		source.valid = true;
		Value destination;
		destination.type = this_type;
		destination.value = this_address;
		destination.valid = true;
		destination.is_lvalue = true;
		destination.alignment = TypeAlignmentBytes(this_type);
		if (!EmitStore(source, destination, true)) return false;
	}
	if (!BindParameters(declaration.parameter_names, declaration.parameter_types) ||
		!ParseBlock(false)) return false;
	LeaveScope();
	generated.functions[module_index] = function;
	active_method_owner = 0;
	return true;
}

bool Parser::ParseGlobalObject(const Declarator& declaration) {
	const Type& type = declaration.type;
	const uni::String& current_name = declaration.name;
	stdsint initializer = 0, initializer_high = 0;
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
		bool address_of = Match("&");
		if (address_of || (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier) || Is(":")) {
			QualifiedName symbol_name;
			if (!ReadQualifiedName(symbol_name)) return false;
			NameLookup found = symbol_name.explicitly_qualified ?
				LookupName(symbol_name.source_name.reference(), symbol_name.namespace_id) :
				LookupName(symbol_name.source_name.reference());
			Type expected;
			if (found.kind == NameKind::Function) {
				expected = symbols[found.index].type;
				initializer_symbol = symbols[found.index].linkage_name;
			}
			else if (found.kind == NameKind::Object && (address_of || objects[found.index].type.IsArray())) {
				expected = objects[found.index].type;
				if (!address_of) {
					Type element;
					expected.RemoveArray(element);
					expected = element;
				}
				initializer_symbol = objects[found.index].linkage_name;
			}
			else return Error("global pointer initializer requires a declared function or object address", DiagnosticStage::Semantic);
			if (!expected.AddPointer() || !expected.CanConvertPointerTo(type))
				return Error("incompatible global pointer initializer",
					DiagnosticStage::Semantic);
		}
		else {
			const frontend_c_preprocessor::Token* token = Current();
			FrontendCType literal_type;
			stdsint literal_value;
			if (!token || token->kind != frontend_c_preprocessor::TokenKind::PPNumber ||
				!frontend_c_detail::ParseIntegerLiteral(token->spelling.reference(), data_layout,
					literal_value, literal_type) || literal_value)
				return Error("global pointer initializer must be null or a symbol address",
					DiagnosticStage::Semantic);
			position++;
		}
	}
	else if (has_initializer) {
		bool negative = Match("-");
		if (!negative) Match("+");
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
				constant.type = frontend_c_detail::PromoteIntegerType(literal_type.CArithmeticType(), data_layout);
				unsigned width = frontend_c_detail::IntegerTypeBits(constant.type, data_layout);
				if (constant.type.is_signed && constant.bits == (uint64(1) << (width - 1)))
					return Error("signed overflow in global initializer", DiagnosticStage::Semantic);
				constant.bits = uint64(0) - constant.bits;
				if (width < 64) constant.bits &= (uint64(1) << width) - 1;
			}
		}
		if (!frontend_c_detail::ConvertNumericConstant(constant, type.CArithmeticType(), data_layout))
			return Error("invalid or out-of-range numeric global initializer", DiagnosticStage::Semantic);
		initializer = type.IsFloating() ? (stdsint)constant.bits :
			frontend_c_detail::SignedConstantValue(constant, data_layout);
		initializer_high = (stdsint)constant.high_bits;
	}
	else if (type.IsConst() && !type.IsRecord())
		return Error("const object requires an initializer", DiagnosticStage::Semantic);
	stduint object_index;
	if (!AddObject(current_name, type, initializer, initializer_symbol,
		object_index, initializer_high)) return false;
	return true;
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
	if (Is("extern")) {
		stduint extern_position = position;
		position++;
		const frontend_c_preprocessor::Token* linkage_token = Current();
		if (linkage_token && linkage_token->kind ==
			frontend_c_preprocessor::TokenKind::StringLiteral) {
			LanguageLinkage requested_linkage;
			if (!StrCompare(linkage_token->spelling.reference(), "\"C\""))
				requested_linkage = LanguageLinkage::C;
			else if (!StrCompare(linkage_token->spelling.reference(), "\"C++\""))
				requested_linkage = LanguageLinkage::Cpp;
			else return Error("unsupported language linkage; expected \"C\" or \"C++\"",
				DiagnosticStage::Semantic);
			position++;
			LanguageLinkage previous_linkage = current_linkage;
			current_linkage = requested_linkage;
			if (Match("{")) {
				while (!Is("}")) {
					if (!Current()) {
						current_linkage = previous_linkage;
						return Error("expected '}' after language linkage block");
					}
					if (!ParseExternalDeclaration()) {
						current_linkage = previous_linkage;
						return false;
					}
				}
				position++;
				current_linkage = previous_linkage;
				return true;
			}
			bool parsed = ParseExternalDeclaration();
			current_linkage = previous_linkage;
			return parsed;
		}
		position = extern_position;
	}
	if (Is("namespace")) return ParseNamespace();
	if (Is("typedef")) return ParseTypedef();
	Type type;
	if (!ParseType(type)) return false;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier &&
		position + 2 < tokens.Count() &&
		!StrCompare(tokens.begin()[position + 1].spelling.reference(), ":") &&
		!tokens.begin()[position + 2].leading_space &&
		!StrCompare(tokens.begin()[position + 2].spelling.reference(), ":")) {
		uni::String owner_name;
		if (!ReadIdentifier(owner_name, "expected class name before '::'")) return false;
		if (!MatchScopeResolution()) return false;
		stdint owner = FindRecord(owner_name.reference(), CurrentNamespace());
		if (owner < 0)
			return Error("unknown class for member function definition",
				DiagnosticStage::Semantic);
		stduint previous_owner = current_method_owner;
		current_method_owner = (stduint)owner + 1;
		Declarator declaration;
		bool parsed = ParseDeclarator(type, declaration);
		if (parsed && (!declaration.type.IsFunction() || !Is("{")))
			parsed = Error("out-of-class member declaration requires a function definition",
				DiagnosticStage::Semantic);
		if (parsed) parsed = ParseFunction(declaration);
		current_method_owner = previous_owner;
		return parsed;
	}
	if (type.IsRecord() && Match(";")) return true;
	bool first = true;
	for (;;) {
		Declarator declaration;
		if (!ParseDeclarator(type, declaration)) return false;
		if (!declaration.name.getByteCount()) return Error("expected function or object name");
		if (declaration.type.IsFunction()) {
			bool definition = Is("{");
			if (definition && !first) return Error("function definition cannot share a declaration");
			if (!ParseFunction(declaration)) return false;
			if (definition) return true;
		}
		else if (!ParseGlobalObject(declaration)) return false;
		if (!Match(",")) break;
		first = false;
	}
	return Require(";", "expected ';' after declaration");
}

bool Parser::ParseTranslationUnit() {
	if (target.byte_bits != 8)
		return Error("C++ object layout requires 8-bit target bytes", DiagnosticStage::Semantic);
	if (data_layout.float_bits != 32 || data_layout.double_bits != 64 ||
		data_layout.long_double_bits != 128)
		return Error("unsupported C++ floating-point representation", DiagnosticStage::Semantic);
	NamespaceSymbol global;
	if (!namespaces.Append(global) || !namespace_stack.Append(0))
		return Error("not enough memory while starting translation unit", DiagnosticStage::Semantic);
	while (Current()) if (!ParseExternalDeclaration()) return false;
	return !failed;
}

}
