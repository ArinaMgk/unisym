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
		if (type.is_reference) {
			Type referred = type;
			referred.is_reference = false;
			output << 'R';
			return AppendItaniumType(referred, records, namespaces, function_types,
				output, substitutions);
		}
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

bool Parser::BuildTemplateLinkageName(const FunctionTemplateSymbol& function_template,
	const uni::Vector<Type>& arguments, const FunctionType& signature,
	uni::String& linkage_name) {
	const FunctionType* pattern_signature =
		FunctionSignature(function_template.declaration.type);
	Type pattern_return;
	if (!pattern_signature ||
		!function_template.declaration.type.RemoveFunction(pattern_return) ||
		pattern_signature->parameter_types.Count() != signature.parameter_types.Count() ||
		arguments.Count() != function_template.parameters.Count()) return false;
	uni::Vector<uni::String> namespace_path;
	for (stduint namespace_id = function_template.namespace_id; namespace_id;
		namespace_id = namespaces.begin()[namespace_id].parent)
		if (!namespace_path.Append(namespaces.begin()[namespace_id].name)) return false;
	linkage_name = "_Z";
	if (namespace_path.Count()) linkage_name << 'N';
	for (stduint index = namespace_path.Count(); index; index--)
		AppendItaniumComponent(namespace_path.begin()[index - 1], linkage_name);
	AppendItaniumComponent(function_template.source_name, linkage_name);
	linkage_name << 'I';
	uni::Vector<uni::String> substitutions;
	for (stduint index = 0; index < namespace_path.Count(); index++) {
		uni::String namespace_key = "namespace-prefix";
		if (!substitutions.Append(namespace_key)) return false;
	}
	uni::String template_name_key = "template-name";
	if (!substitutions.Append(template_name_key)) return false;
	for (const Type& argument : arguments)
		if (!AppendItaniumType(argument, records, namespaces, function_types,
			linkage_name, &substitutions)) return false;
	linkage_name << 'E';
	if (namespace_path.Count()) linkage_name << 'E';
	auto append_pattern = [&](const Type& pattern) -> bool {
		if (pattern.kind != TypeKind::TemplateParameter)
			return AppendItaniumType(pattern, records, namespaces, function_types,
				linkage_name, nullptr);
		if (!pattern.template_parameter_id ||
			pattern.template_parameter_id > arguments.Count()) return false;
		uni::String encoded;
		for (const TypeLayer& layer : pattern.layers) {
			if (layer.kind == TypeLayerKind::Pointer) encoded << 'P';
			else if (layer.kind == TypeLayerKind::Array) {
				encoded << 'A';
				AppendUnsigned(encoded, layer.array_count);
				encoded << '_';
			}
			else return false;
		}
		encoded << 'T';
		stduint parameter_index = pattern.template_parameter_id - 1;
		if (parameter_index) {
			stduint value = parameter_index - 1;
			char digits[32];
			stduint count = 0;
			do {
				stduint digit = value % 36;
				digits[count++] = digit < 10 ? '0' + digit : 'A' + digit - 10;
				value /= 36;
			} while (value);
			while (count) encoded << digits[--count];
		}
		encoded << '_';
		if (AppendItaniumSubstitution(encoded, &substitutions, linkage_name)) return true;
		linkage_name += encoded;
		return substitutions.Append(encoded);
	};
	if (!append_pattern(pattern_return)) return false;
	for (const Type& parameter : pattern_signature->parameter_types)
		if (!append_pattern(parameter)) return false;
	if (pattern_signature->is_variadic) linkage_name << 'z';
	return true;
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

bool Parser::ParseDeclarationSpecifiers(DeclarationSpecifiers& specifiers) {
	specifiers = DeclarationSpecifiers();
	while (Is("static") || Is("inline") || Is("constexpr")) {
		if (Match("static")) {
			if (specifiers.is_static)
				return Error("duplicate static specifier", DiagnosticStage::Semantic);
			specifiers.is_static = true;
		}
		else if (Match("inline")) {
			if (specifiers.is_inline)
				return Error("duplicate inline specifier", DiagnosticStage::Semantic);
			specifiers.is_inline = true;
		}
		else if (Match("constexpr")) {
			if (specifiers.is_constexpr)
				return Error("duplicate constexpr specifier", DiagnosticStage::Semantic);
			specifiers.is_constexpr = true;
		}
	}
	return true;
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
	if (qualifier.kind == NameKind::Ambiguous)
		return Error("ambiguous namespace or record name", DiagnosticStage::Semantic);
	if (qualifier.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up qualified name", DiagnosticStage::Semantic);
	if (qualifier.kind == NameKind::TypeAlias && type_aliases[qualifier.index].type.IsRecord() &&
		!type_aliases[qualifier.index].type.IsReference()) {
		qualifier.index = type_aliases[qualifier.index].type.record_id - 1;
		qualifier.kind = NameKind::Record;
	}
	if (qualifier.kind != NameKind::Namespace) {
		if (qualifier.kind != NameKind::Record)
			return Error("unknown namespace or record", DiagnosticStage::Semantic);
		if (!ReadIdentifier(name.source_name, "expected member name after '::'"))
			return false;
		if (MatchScopeResolution())
			return Error("nested record qualification is not supported",
				DiagnosticStage::Semantic);
		name.owner_record_id = qualifier.index + 1;
		return true;
	}
	stduint namespace_id = qualifier.index;
	for (;;) {
		if (!ReadIdentifier(component, "expected identifier after '::'"))
			return false;
		if (!MatchScopeResolution()) {
			name.source_name = component;
			name.namespace_id = namespace_id;
			return true;
		}
		NameLookup nested = LookupName(component.reference(), namespace_id);
		if (nested.kind == NameKind::Ambiguous)
			return Error("ambiguous namespace or record name", DiagnosticStage::Semantic);
		if (nested.kind == NameKind::LookupFailure)
			return Error("not enough memory while looking up qualified name", DiagnosticStage::Semantic);
		if (nested.kind == NameKind::TypeAlias && type_aliases[nested.index].type.IsRecord() &&
			!type_aliases[nested.index].type.IsReference()) {
			nested.index = type_aliases[nested.index].type.record_id - 1;
			nested.kind = NameKind::Record;
		}
		if (nested.kind == NameKind::Namespace) {
			namespace_id = nested.index;
			continue;
		}
		if (nested.kind != NameKind::Record)
			return Error("unknown namespace or record", DiagnosticStage::Semantic);
		if (!ReadIdentifier(name.source_name, "expected member name after '::'"))
			return false;
		if (MatchScopeResolution())
			return Error("nested record qualification is not supported",
				DiagnosticStage::Semantic);
		name.namespace_id = namespace_id;
		name.owner_record_id = nested.index + 1;
		return true;
	}
}

NameLookup Parser::LookupName(const char* name, stduint namespace_id) const {
	return LookupNamespaceName(name, namespace_id, true);
}

NameLookup Parser::LookupDirectName(const char* name, stduint namespace_id,
	bool namespace_only) const {
	if (namespace_only) {
		stdint index = FindNamespace(name, namespace_id);
		return index >= 0 ? NameLookup{ NameKind::Namespace, (stduint)index } : NameLookup();
	}
	stduint alias_count = restrict_template_lookup && active_alias_lookup_limit < type_aliases.Count() ?
		active_alias_lookup_limit : type_aliases.Count();
	for (stduint index = alias_count; index; index--) {
		const TypeAliasSymbol& alias = type_aliases.begin()[index - 1];
		if (!alias.scope_depth && alias.namespace_id == namespace_id &&
			!StrCompare(alias.name.reference(), name)) return { NameKind::TypeAlias, index - 1 };
	}
	stdint index = FindObject(name, namespace_id);
	if (index >= 0) return { NameKind::Object, (stduint)index };
	NameLookup functions;
	stduint symbol_count = restrict_template_lookup ? active_symbol_lookup_limit : symbols.Count();
	for (stduint symbol_index = 0; symbol_index < symbol_count; symbol_index++) {
		const FunctionSymbol& symbol = symbols.begin()[symbol_index];
		if (symbol.owner_record_id || symbol.is_template_instance || !symbol.namespace_visible ||
			symbol.namespace_id != namespace_id || StrCompare(symbol.source_name.reference(), name)) continue;
		functions.kind = NameKind::Function;
		functions.index = symbol_index;
		if (!functions.function_candidates.Append(symbol_index)) return { NameKind::LookupFailure, 0 };
	}
	stduint template_count = restrict_template_lookup ? active_template_lookup_limit : function_templates.Count();
	for (stduint template_index = 0; template_index < template_count; template_index++) {
		const FunctionTemplateSymbol& symbol = function_templates.begin()[template_index];
		if (symbol.namespace_id != namespace_id || StrCompare(symbol.source_name.reference(), name)) continue;
		if (functions.kind == NameKind::None) {
			functions.kind = NameKind::FunctionTemplate;
			functions.index = template_index;
		}
		if (!functions.template_candidates.Append(template_index)) return { NameKind::LookupFailure, 0 };
	}
	if (functions.kind != NameKind::None) return functions;
	index = FindNamespace(name, namespace_id);
	if (index >= 0) return { NameKind::Namespace, (stduint)index };
	index = FindRecord(name, namespace_id);
	return index >= 0 ? NameLookup{ NameKind::Record, (stduint)index } : NameLookup();
}

bool Parser::MergeNameLookup(NameLookup& result, const NameLookup& candidate) const {
	if (candidate.kind == NameKind::None) return true;
	if (candidate.kind == NameKind::LookupFailure || result.kind == NameKind::LookupFailure) {
		result.kind = NameKind::LookupFailure;
		return false;
	}
	if (result.kind == NameKind::None) {
		result = candidate;
		if (result.function_candidates.Count() != candidate.function_candidates.Count() ||
			result.template_candidates.Count() != candidate.template_candidates.Count()) {
			result.kind = NameKind::LookupFailure;
			return false;
		}
		return true;
	}
	bool result_function = result.kind == NameKind::Function || result.kind == NameKind::FunctionTemplate;
	bool candidate_function = candidate.kind == NameKind::Function || candidate.kind == NameKind::FunctionTemplate;
	if (result_function && candidate_function) {
		for (stduint index : candidate.function_candidates) {
			bool duplicate = false;
			for (stduint previous : result.function_candidates) if (previous == index) duplicate = true;
			if (!duplicate && !result.function_candidates.Append(index)) {
				result.kind = NameKind::LookupFailure;
				return false;
			}
		}
		for (stduint index : candidate.template_candidates) {
			bool duplicate = false;
			for (stduint previous : result.template_candidates) if (previous == index) duplicate = true;
			if (!duplicate && !result.template_candidates.Append(index)) {
				result.kind = NameKind::LookupFailure;
				return false;
			}
		}
		return true;
	}
	if (result.kind == candidate.kind && result.index == candidate.index) return true;
	if (result.kind == NameKind::TypeAlias && candidate.kind == NameKind::TypeAlias &&
		type_aliases.begin()[result.index].type.IsSame(type_aliases.begin()[candidate.index].type)) return true;
	if ((result.kind == NameKind::TypeAlias && candidate.kind == NameKind::Record) ||
		(result.kind == NameKind::Record && candidate.kind == NameKind::TypeAlias)) {
		stduint alias_index = result.kind == NameKind::TypeAlias ? result.index : candidate.index;
		stduint record_index = result.kind == NameKind::Record ? result.index : candidate.index;
		Type record_type;
		record_type.kind = TypeKind::Record;
		record_type.record_id = record_index + 1;
		if (type_aliases.begin()[alias_index].type.IsSame(record_type)) return true;
	}
	result.kind = NameKind::Ambiguous;
	return true;
}

bool Parser::CollectNamespaceNames(const char* name, stduint namespace_id,
	NameLookup& result, uni::Vector<stduint>& visited, bool qualified,
	stduint origin_namespace, stduint lookup_namespace, bool namespace_only) const {
	uni::Vector<stduint> pending;
	if (!pending.Append(namespace_id)) return false;
	while (pending.Count()) {
		stduint current = pending[pending.Count() - 1];
		pending.Remove(pending.Count() - 1);
		bool duplicate = false;
		for (stduint previous : visited) if (previous == current) duplicate = true;
		if (duplicate) continue;
		if (current >= namespaces.Count() || !visited.Append(current)) return false;
		bool collect = qualified;
		if (!qualified) {
			// C++17 [namespace.udir]: inject at the nearest common ancestor, not at the directive's block.
			stduint common = origin_namespace;
			for (;;) {
				stduint ancestor = current;
				while (ancestor && ancestor != common) ancestor = namespaces.begin()[ancestor].parent;
				if (ancestor == common || !common) break;
				common = namespaces.begin()[common].parent;
			}
			collect = common == lookup_namespace;
		}
		if (collect) {
			NameLookup direct = LookupDirectName(name, current, namespace_only);
			if (!MergeNameLookup(result, direct)) return false;
			// Qualified namespace lookup only follows directives if direct lookup found nothing.
			if (qualified && direct.kind != NameKind::None) continue;
		}
		for (stduint index = 0; index < using_directives.Count(); index++) {
			const UsingDirective& directive = using_directives.begin()[index];
			if (directive.scope_depth || directive.namespace_id != current ||
				(restrict_template_lookup && index >= active_using_lookup_limit)) continue;
			if (!pending.Append(directive.target_namespace)) return false;
		}
	}
	return true;
}

NameLookup Parser::LookupNamespaceName(const char* name, stduint namespace_id,
	bool qualified, bool namespace_only) const {
	if (qualified) {
		NameLookup result;
		uni::Vector<stduint> visited;
		if (!CollectNamespaceNames(name, namespace_id, result, visited, true, 0, 0, namespace_only))
			result.kind = NameKind::LookupFailure;
		return result;
	}
	stduint lookup_namespace = namespace_id;
	for (;;) {
		NameLookup result = LookupDirectName(name, lookup_namespace, namespace_only);
		for (stduint index = 0; index < using_directives.Count(); index++) {
			const UsingDirective& directive = using_directives.begin()[index];
			if (!directive.scope_depth && restrict_template_lookup && index >= active_using_lookup_limit)
				continue;
			bool active = directive.scope_depth != 0;
			for (stduint enclosing = namespace_id;; enclosing = namespaces.begin()[enclosing].parent) {
				if (enclosing == directive.namespace_id) active = true;
				if (!enclosing) break;
			}
			if (!active) continue;
			uni::Vector<stduint> visited;
			if (!CollectNamespaceNames(name, directive.target_namespace, result, visited,
				false, directive.namespace_id, lookup_namespace, namespace_only)) {
				result.kind = NameKind::LookupFailure;
				return result;
			}
		}
		if (result.kind != NameKind::None || !lookup_namespace) return result;
		lookup_namespace = namespaces.begin()[lookup_namespace].parent;
	}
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
	return LookupNamespaceName(name, CurrentNamespace(), false);
}

bool Parser::AddTypeAlias(const uni::String& name, const Type& type,
	stduint declaration_token) {
	NameLookup previous = LookupName(name.reference());
	bool same_scope = false;
	if (scope_begins.Count()) {
		const ScopeFrame& frame = scope_begins[scope_begins.Count() - 1];
		same_scope = (previous.kind == NameKind::Local && previous.index >= frame.declaration_begin) ||
			(previous.kind == NameKind::TypeAlias &&
				type_aliases[previous.index].scope_depth >= frame.declaration_depth);
	}
	else {
		previous = LookupDirectName(name.reference(), CurrentNamespace());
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

bool Parser::ParseUsing() {
	stduint declaration_token = position;
	if (!Require("using", "expected using declaration")) return false;
	if (Match("namespace")) {
		bool qualified = MatchScopeResolution();
		stduint namespace_id = qualified ? 0 : CurrentNamespace();
		for (;;) {
			uni::String component;
			if (!ReadIdentifier(component, "expected namespace name after using namespace")) return false;
			NameLookup target_namespace = LookupNamespaceName(component.reference(), namespace_id,
				qualified, true);
			if (target_namespace.kind == NameKind::Ambiguous)
				return Error("ambiguous namespace name", DiagnosticStage::Semantic);
			if (target_namespace.kind == NameKind::LookupFailure)
				return Error("not enough memory while looking up namespace", DiagnosticStage::Semantic);
			if (target_namespace.kind != NameKind::Namespace)
				return Error("using namespace requires a declared namespace", DiagnosticStage::Semantic);
			namespace_id = target_namespace.index;
			if (!MatchScopeResolution()) break;
			qualified = true;
		}
		if (!Require(";", "expected ';' after using namespace")) return false;
		UsingDirective directive;
		directive.target_namespace = namespace_id;
		directive.namespace_id = CurrentNamespace();
		directive.scope_depth = scope_begins.Count();
		directive.declaration_token = declaration_token;
		return using_directives.Append(directive) ? true :
			Error("not enough memory while recording using namespace", DiagnosticStage::Semantic);
	}
	uni::String alias_name;
	if (!ReadIdentifier(alias_name, "expected type alias name after using")) return false;
	if (!Match("="))
		return Error("using-declarations are not supported; expected '=' in type alias", DiagnosticStage::Parser);
	Type base_type;
	Declarator declaration;
	if (!ParseType(base_type) || !ParseDeclarator(base_type, declaration, true)) return false;
	if (declaration.name.getByteCount())
		return Error("type alias requires a type-id without a declarator name", DiagnosticStage::Parser);
	bool pointer_seen = false;
	for (const TypeLayer& layer : declaration.type.layers) {
		if (layer.kind == TypeLayerKind::Pointer) pointer_seen = true;
		else if (layer.kind == TypeLayerKind::Array && !pointer_seen &&
			(declaration.type.IsVoid() || (declaration.type.kind == TypeKind::Record &&
			!records[declaration.type.record_id - 1].complete)))
			return Error("array alias requires a complete element type", DiagnosticStage::Semantic);
	}
	if (!Require(";", "expected ';' after type alias")) return false;
	// C++17 [dcl.typedef]: the alias enters scope only after its defining type-id.
	return AddTypeAlias(alias_name, declaration.type, declaration_token);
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
	stduint count = restrict_template_lookup && active_namespace_lookup_limit < namespaces.Count() ?
		active_namespace_lookup_limit : namespaces.Count();
	for (stduint index = count; index; index--) {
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
	NameLookup previous = LookupDirectName(name.reference(), CurrentNamespace());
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
	stduint count = restrict_template_lookup && active_symbol_lookup_limit < symbols.Count() ?
		active_symbol_lookup_limit : symbols.Count();
	for (stduint index = count; index; index--)
		if (!symbols.begin()[index - 1].owner_record_id &&
			!symbols.begin()[index - 1].is_template_instance &&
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

stdint Parser::FindFunctionTemplate(const char* name, stduint namespace_id) const {
	stduint count = restrict_template_lookup && active_template_lookup_limit < function_templates.Count() ?
		active_template_lookup_limit : function_templates.Count();
	for (stduint index = count; index; index--) {
		const FunctionTemplateSymbol& function_template = function_templates.begin()[index - 1];
		if (function_template.namespace_id == namespace_id &&
			!StrCompare(function_template.source_name.reference(), name))
			return (stdint)(index - 1);
	}
	return -1;
}

stdint Parser::FindObject(const char* name, stduint namespace_id) const {
	stduint count = restrict_template_lookup && active_object_lookup_limit < objects.Count() ?
		active_object_lookup_limit : objects.Count();
	for (stduint index = count; index; index--)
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
	frame.using_begin = using_directives.Count();
	frame.declaration_begin = frame.local_begin;
	frame.declaration_depth = scope_begins.Count() + 1;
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
	if (using_directives.Count() > frame.using_begin)
		using_directives.Remove(frame.using_begin, using_directives.Count() - frame.using_begin);
	scope_begins.Remove(scope_begins.Count() - 1);
}

bool Parser::DeclareLocal(const uni::String& name, const Type& type,
	ExpressionReference& address) {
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

	AnalyzedNode instruction;
	instruction.source_token = position;
	instruction.kind = SyntaxKind::Local;
	instruction.source_type = type;
	instruction.type = type.IsArray() || type.IsRecord() ?
		clover::Type::I8 : ValueType(type);
	instruction.has_object_type = true;
	instruction.has_result = true;
	instruction.result = NewValue(clover::Type::Ptr);
	instruction.immediate = 1;
	instruction.alignment = TypeAlignmentBytes(type);
	instruction.name = name;
	if (!CurrentBlock().nodes.Append(instruction))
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

AnalyzedBlock& Parser::CurrentBlock() {
	return function.blocks[current_block];
}

ExpressionReference Parser::NewValue(clover::Type type) {
	ExpressionReference value;
	value.type = type;
	value.id = next_value++;
	return value;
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
	const frontend_c_preprocessor::Token* token = Current();
	if (token && token->kind == frontend_c_preprocessor::TokenKind::Identifier)
		for (stduint index = 0; index < active_template_parameters.Count(); index++) {
			const TemplateParameterSymbol& parameter = active_template_parameters.begin()[index];
			if (StrCompare(parameter.name.reference(), token->spelling.reference())) continue;
			bool prefix_const = type.is_const;
			position++;
			bool trailing_const = Match("const");
			if (prefix_const && trailing_const) return Error("duplicate const qualifier");
			if (active_template_arguments.Count() == active_template_parameters.Count())
				type = active_template_arguments.begin()[index];
			else {
				type.kind = TypeKind::TemplateParameter;
				type.template_parameter_id = parameter.id;
			}
			if (prefix_const || trailing_const) type.AddConst();
			return true;
		}
	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	NameLookup found = name.explicitly_qualified ?
		LookupName(name.source_name.reference(), name.namespace_id) :
		LookupName(name.source_name.reference());
	if (found.kind == NameKind::Ambiguous)
		return Error("ambiguous type name", DiagnosticStage::Semantic);
	if (found.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up type", DiagnosticStage::Semantic);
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
		if (parameter.IsReference()) continue;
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
	uni::String& name, bool allow_unnamed, bool& reference, unsigned depth) {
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
	if (Match("&&"))
		return Error("rvalue reference declarators are not supported", DiagnosticStage::Semantic);
	if (Match("&")) {
		if (reference) return Error("duplicate reference declarator", DiagnosticStage::Semantic);
		reference = true;
	}
	bool grouped = false;
	if (Is("(")) {
		stduint opening = position;
		position++;
		grouped = !allow_unnamed || Is("*") || Is("(") || Is("&") ||
			(Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier && !IsTypeStart());
		if (grouped) {
			if (!ParseDeclaratorLayers(layers, name, allow_unnamed, reference, depth + 1) ||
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
				Value bound;
				ConstantValue count;
				if (!ParseConstantInitializer(Type(), bound, count, true, true)) return false;
				suffix.type.array_count = (stduint)count.bits;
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
	bool reference = false;
	if (!ParseDeclaratorLayers(layers, declaration.name, allow_unnamed, reference, depth)) return false;
	if (layers.Count() > 128 || base_type.layers.Count() > 128 - layers.Count())
		return Error("declared type has too many derived layers", DiagnosticStage::Semantic);
	declaration.type = base_type;
	for (stduint index = layers.Count(); index; index--) {
		const DeclaratorLayer& layer = layers[index - 1];
		if (declaration.type.IsReference())
			return Error(layer.type.kind == TypeLayerKind::Function ?
				"reference return types are not supported" : "cannot form a pointer or array to a reference",
				DiagnosticStage::Semantic);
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
	declaration.type.is_reference = reference || base_type.is_reference;
	if (declaration.type.IsReference() && declaration.type.IsVoid())
		return Error("cannot form a reference to void", DiagnosticStage::Semantic);
	if (declaration.type.IsReference() && (declaration.type.IsArray() || declaration.type.IsFunction()))
		return Error("references to arrays and functions are not supported",
			DiagnosticStage::Semantic);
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
			if (type.IsReference()) {
				Type referred;
				if (!type.RemoveReference(referred) || !CheckObjectType(referred))
					return Error("reference parameter requires a complete object type",
						DiagnosticStage::Semantic);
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
	stduint& symbol_index, bool namespace_visible,
	const DeclarationSpecifiers& specifiers) {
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
		LookupDirectName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("function conflicts with typedef name", DiagnosticStage::Semantic);
	if (!current_method_owner && (FindObject(name.reference(), namespace_id) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0))
		return Error("function conflicts with another declaration", DiagnosticStage::Semantic);
	for (stduint index = symbols.Count(); index; index--) {
		FunctionSymbol& previous = symbols[index - 1];
		if (previous.is_template_instance) continue;
		if (previous.namespace_id != namespace_id ||
			previous.owner_record_id != current_method_owner ||
			StrCompare(previous.source_name.reference(), name.reference())) continue;
		if (previous.language_linkage != (current_method_owner ?
			LanguageLinkage::Cpp : current_linkage))
			return Error("conflicting language linkage for function declaration",
				DiagnosticStage::Semantic);
		if (!current_method_owner && !previous.is_static && specifiers.is_static)
			return Error("conflicting static function declaration",
				DiagnosticStage::Semantic);
		if (current_method_owner && specifiers.is_static &&
			!previous.is_static_member)
			return Error("conflicting static member function declaration",
				DiagnosticStage::Semantic);
		if (current_method_owner &&
			records[current_method_owner - 1].being_defined &&
			previous.is_static_member != specifiers.is_static)
			return Error("conflicting static member function declaration",
				DiagnosticStage::Semantic);
		if (previous.type.IsSame(type)) {
			// C++17 [dcl.constexpr]: every declaration must carry the same constexpr specifier.
			if (previous.is_constexpr != specifiers.is_constexpr)
				return Error("conflicting constexpr function declaration", DiagnosticStage::Semantic);
			if (namespace_visible) previous.namespace_visible = true;
			previous.is_inline = previous.is_inline || specifiers.is_inline || specifiers.is_constexpr;
			symbol_index = index - 1;
			return true;
		}
		if (current_method_owner || current_linkage == LanguageLinkage::C ||
			previous.language_linkage == LanguageLinkage::C)
			return Error("conflicting function declaration", DiagnosticStage::Semantic);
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
	symbol.is_static = specifiers.is_static && !current_method_owner;
	symbol.is_static_member = specifiers.is_static && current_method_owner;
	symbol.is_inline = specifiers.is_inline || specifiers.is_constexpr;
	symbol.is_constexpr = specifiers.is_constexpr;
	if (symbol.is_constexpr && !namespace_id && !current_method_owner &&
		!StrCompare(name.reference(), "main"))
		return Error("main cannot be constexpr", DiagnosticStage::Semantic);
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

	if (!symbols.Append(symbol))
		return Error("not enough memory while recording function",
			DiagnosticStage::Semantic);
	symbol_index = symbols.Count() - 1;
	return true;
}

bool Parser::AddObject(const uni::String& name, const Type& type,
	stdsint initializer, const uni::String& initializer_symbol,
	stduint& object_index, stdsint initializer_high,
	const DeclarationSpecifiers& specifiers) {
	if (!CheckObjectType(type)) return false;
	if (type.IsReference())
		return Error("namespace-scope references are not supported",
			DiagnosticStage::Semantic);
	stduint namespace_id = CurrentNamespace();
	if (LookupDirectName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("object conflicts with typedef name", DiagnosticStage::Semantic);
	if (FindObject(name.reference(), namespace_id) >= 0)
		return Error("redefinition of global object", DiagnosticStage::Semantic);
	if (FindFunction(name.reference(), namespace_id, true) >= 0 ||
		FindFunctionTemplate(name.reference(), namespace_id) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0)
		return Error("object conflicts with another declaration", DiagnosticStage::Semantic);
	ObjectSymbol symbol;
	symbol.source_name = name;
	symbol.language_linkage = current_linkage;
	symbol.name_mangle_style = current_linkage == LanguageLinkage::C ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.type = type;
	symbol.namespace_id = namespace_id;
	// Namespace constexpr objects have internal linkage unless explicitly made external.
	symbol.is_static = specifiers.is_static || specifiers.is_constexpr;
	symbol.is_constexpr = specifiers.is_constexpr;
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
	AnalyzedGlobal global;
	global.initializer = initializer;
	global.initializer_high = initializer_high;
	global.initializer_symbol = initializer_symbol;
	if (!analyzed_globals.Append(global))
		return Error("not enough memory while recording global object",
			DiagnosticStage::Semantic);
	symbol.is_defined = true;
	if (!objects.Append(symbol))
		return Error("not enough memory while recording global object",
			DiagnosticStage::Semantic);
	object_index = objects.Count() - 1;
	return true;
}

bool Parser::BindParameters(const uni::Vector<uni::String>& names,
	const uni::Vector<Type>& types) {
	stduint parameter_offset = active_method_owner && !active_method_is_static ? 1 : 0;
	for (stduint index = 0; index < names.Count(); index++) {
		AnalyzedParameter parameter;
		parameter.name = names.begin()[index];
		parameter.source_type = types.begin()[index];
		parameter.value = NewValue(ValueType(ABIType(types.begin()[index])));
		if (!function.parameters.Append(parameter))
			return Error("not enough memory while binding function parameters",
				DiagnosticStage::Lowering);
		if (types.begin()[index].IsReference()) {
			Type referred;
			if (!types.begin()[index].RemoveReference(referred))
				return Error("invalid reference parameter type", DiagnosticStage::Lowering);
			Local local;
			local.name = names.begin()[index];
			local.type = referred;
			local.address = parameter.value;
			local.alignment = TypeAlignmentBytes(referred);
			if (!locals.Append(local))
				return Error("not enough memory while recording reference parameter",
					DiagnosticStage::Lowering);
			continue;
		}
	}
	for (stduint index = 0; index < names.Count(); index++) {
		if (types.begin()[index].IsReference()) continue;
		ExpressionReference address;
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
	bool definition = Is("{");
	if (!definition && !Is(";") && !Is(",")) return Error("expected ';', ',' or function body");
	if (definition) {
		if (!declaration.has_parameter_list)
			return Error("function definition requires an explicit parameter list");
		for (const uni::String& parameter : declaration.parameter_names)
			if (!parameter.getByteCount()) return Error("function definition requires parameter names");
	}
	stduint symbol_index;
	if (active_template_instance_symbol != stduint(-1))
		symbol_index = active_template_instance_symbol;
	else if (!AddSymbol(name, type, symbol_index, true,
		declaration.specifiers)) return false;
	if (symbol_index >= symbols.Count() || !symbols[symbol_index].type.IsSame(type))
		return Error("invalid instantiated function signature", DiagnosticStage::Semantic);
	if (!definition) return true;
	if (symbols[symbol_index].is_defined)
		return Error("redefinition of function", DiagnosticStage::Semantic);
	symbols[symbol_index].is_defined = true;
	function = AnalyzedFunction();
	function.symbol_index = symbol_index;
	loop_depth = 0;
	current_return_type = return_type;
	active_method_owner = symbols[symbol_index].owner_record_id;
	active_method_is_static = symbols[symbol_index].is_static_member;
	locals.Clear();
	scope_begins.Clear();
	next_value = 0;
	AnalyzedBlock entry;
	if (!function.blocks.Append(entry))
		return Error("not enough memory while starting function",
			DiagnosticStage::Lowering);
	current_block = 0;
	if (!EnterScope()) return false;
	if (active_method_owner && !active_method_is_static) {
		AnalyzedParameter parameter;
		parameter.name = "this";
		parameter.value = NewValue(clover::Type::Ptr);
		parameter.value.id = 0;
		if (!function.parameters.Append(parameter))
			return Error("not enough memory while binding this parameter", DiagnosticStage::Lowering);
		Type this_type;
		this_type.kind = TypeKind::Record;
		this_type.record_id = active_method_owner;
		if (!this_type.AddPointer()) return Error("not enough memory while forming this type");
		function.parameters[0].source_type = this_type;
		uni::String this_name = "this";
		ExpressionReference this_address;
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
	function.value_count = next_value;
	if (!analyzed_functions.Append(function))
		return Error("not enough memory while recording analyzed function",
			DiagnosticStage::Semantic);
	active_method_owner = 0;
	active_method_is_static = false;
	return true;
}

bool Parser::ParseGlobalObject(const Declarator& declaration) {
	Type type = declaration.type;
	if (!ApplyConstexprObject(type, declaration.specifiers)) return false;
	const uni::String& current_name = declaration.name;
	stdsint initializer = 0, initializer_high = 0;
	uni::String initializer_symbol;
	uni::Vector<clover::GlobalInitializerFragment> initializer_fragments;
	ConstantValue constexpr_value;
	bool has_initializer = Match("=");
	if (type.IsArray() && has_initializer)
		return Error("array initialization is not supported yet",
			DiagnosticStage::Semantic);
	if (type.IsRecord()) {
		bool list_initializer = Is("{");
		if (has_initializer && !list_initializer)
			return Error("record copy initialization is not supported",
				DiagnosticStage::Semantic);
		if (list_initializer) {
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
			stduint member_index = 0;
			while (!Is("}")) {
				if (!Current()) return Error("expected '}' after record initializer");
				if (member_index >= record.members.Count())
					return Error("too many record initializer elements",
						DiagnosticStage::Semantic);
				const RecordMember& member = record.members.begin()[member_index++];
				Value value;
				ConstantValue constant;
				if (!ParseConstantInitializer(member.type, value, constant, true)) return false;
				clover::GlobalInitializerFragment fragment;
				fragment.offset = member.offset_bits / target.byte_bits;
				fragment.type = ValueType(member.type);
				fragment.initializer = (stdsint)constant.bits;
				fragment.initializer_high = (stdsint)constant.high_bits;
				fragment.initializer_symbol = constant.symbol;
				fragment.initializer_addend = constant.addend;
				if (!initializer_fragments.Append(fragment))
					return Error("not enough memory while recording record initializer",
						DiagnosticStage::Semantic);
				if (!Match(",")) break;
				if (Is("}")) break;
			}
			if (!Require("}", "expected '}' after record initializer")) return false;
		}
		else if (type.IsConst())
			return Error("const object requires an initializer", DiagnosticStage::Semantic);
	}
	else if (has_initializer && declaration.specifiers.is_constexpr) {
		Value value;
		if (!ParseConstantInitializer(type, value, constexpr_value, true)) return false;
		initializer = (stdsint)constexpr_value.bits;
		initializer_high = (stdsint)constexpr_value.high_bits;
		initializer_symbol = constexpr_value.symbol;
	}
	else if (has_initializer && type.IsPointer()) {
		bool address_of = Match("&");
		if (address_of || (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier) || Is(":")) {
			QualifiedName symbol_name;
			if (!ReadQualifiedName(symbol_name)) return false;
			NameLookup found = symbol_name.explicitly_qualified ?
				LookupName(symbol_name.source_name.reference(), symbol_name.namespace_id) :
				LookupName(symbol_name.source_name.reference());
			if (found.kind == NameKind::Ambiguous)
				return Error("ambiguous name in global initializer", DiagnosticStage::Semantic);
			if (found.kind == NameKind::LookupFailure)
				return Error("not enough memory while looking up global initializer", DiagnosticStage::Semantic);
			if (found.function_candidates.Count() > 1 || found.template_candidates.Count())
				return Error("overloaded function address in global initializer is not supported",
					DiagnosticStage::Semantic);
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
		object_index, initializer_high, declaration.specifiers)) return false;
	for (const clover::GlobalInitializerFragment& fragment : initializer_fragments)
		if (!analyzed_globals[object_index].initializer_fragments.Append(fragment))
			return Error("not enough memory while recording global record initializer",
				DiagnosticStage::Semantic);
	if (declaration.specifiers.is_constexpr) {
		objects[object_index].constant = constexpr_value;
		analyzed_globals[object_index].initializer_addend = constexpr_value.addend;
	}
	if (type.IsInteger() && type.IsConst() && has_initializer) {
		objects[object_index].constant.available = true;
		objects[object_index].constant.bits = (uint64)initializer;
	}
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

bool Parser::ParseFunctionTemplate() {
	if (current_linkage != LanguageLinkage::Cpp || current_method_owner)
		return Error("function templates require C++ namespace scope",
			DiagnosticStage::Semantic);
	if (!Require("template", "expected function template") ||
		!Require("<", "expected '<' after template")) return false;
	active_template_parameters.Clear();
	active_template_arguments.Clear();
	for (;;) {
		if (!Match("class") && !Match("typename"))
			return Error("function template parameters must be types",
				DiagnosticStage::Semantic);
		TemplateParameterSymbol parameter;
		if (!ReadIdentifier(parameter.name, "expected template parameter name")) return false;
		for (const TemplateParameterSymbol& previous : active_template_parameters)
			if (!StrCompare(previous.name.reference(), parameter.name.reference()))
				return Error("duplicate function template parameter",
					DiagnosticStage::Semantic);
		parameter.id = active_template_parameters.Count() + 1;
		if (!active_template_parameters.Append(parameter))
			return Error("not enough memory while declaring template parameter",
				DiagnosticStage::Semantic);
		if (!Match(",")) break;
	}
	if (!Require(">", "expected '>' after function template parameters")) return false;
	if (Is("using")) return Error("alias templates are not supported", DiagnosticStage::Semantic);
	DeclarationSpecifiers specifiers;
	if (!ParseDeclarationSpecifiers(specifiers)) return false;
	Type base_type;
	Declarator declaration;
	if (!ParseType(base_type) || !ParseDeclarator(base_type, declaration) ||
		!declaration.name.getByteCount()) return false;
	declaration.specifiers = specifiers;
	if (specifiers.is_static || specifiers.is_inline) {
		if (!declaration.type.IsFunction())
			return Error("inline or static template declaration requires a function",
				DiagnosticStage::Semantic);
	}
	NameLookup previous = LookupDirectName(declaration.name.reference(), CurrentNamespace());
	if (previous.kind == NameKind::TypeAlias || previous.kind == NameKind::Object ||
		previous.kind == NameKind::Namespace || FindObject(declaration.name.reference(),
		CurrentNamespace()) >= 0)
		return Error("function template conflicts with another declaration",
			DiagnosticStage::Semantic);
	if (!declaration.type.IsFunction() || !declaration.has_parameter_list || !Is("{"))
		return Error("function template requires a function definition",
			DiagnosticStage::Semantic);
	for (const uni::String& parameter_name : declaration.parameter_names)
		if (!parameter_name.getByteCount())
			return Error("function template definition requires parameter names",
				DiagnosticStage::Semantic);
	stduint body_token = position, depth = 0, closing_token = position;
	for (; closing_token < tokens.Count(); closing_token++) {
		const char* spelling = tokens.begin()[closing_token].spelling.reference();
		if (!StrCompare(spelling, "{")) depth++;
		else if (!StrCompare(spelling, "}")) {
			if (!depth) return Error("invalid function template body", DiagnosticStage::Parser);
			if (!--depth) break;
		}
	}
	if (closing_token >= tokens.Count())
		return Error("expected '}' after function template body", DiagnosticStage::Parser);
	FunctionTemplateSymbol function_template;
	function_template.source_name = declaration.name;
	function_template.namespace_id = CurrentNamespace();
	function_template.declaration = declaration;
	function_template.body_token = body_token;
	function_template.visible_symbol_count = symbols.Count();
	function_template.visible_object_count = objects.Count();
	function_template.visible_template_count = function_templates.Count();
	function_template.visible_alias_count = type_aliases.Count();
	function_template.visible_record_count = records.Count();
	function_template.visible_namespace_count = namespaces.Count();
	function_template.visible_using_count = using_directives.Count();
	for (const TemplateParameterSymbol& parameter : active_template_parameters)
		if (!function_template.parameters.Append(parameter))
			return Error("not enough memory while recording template parameters",
				DiagnosticStage::Semantic);
	if (!function_templates.Append(function_template))
		return Error("not enough memory while recording function template",
			DiagnosticStage::Semantic);
	function_templates[function_templates.Count() - 1].visible_template_count =
		function_templates.Count();
	active_template_parameters.Clear();
	position = closing_token + 1;
	return true;
}

bool Parser::ParseExternalDeclaration() {
	if (Match(";")) return true;
	if (Is("template")) return ParseFunctionTemplate();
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
	if (Is("using")) return ParseUsing();
	DeclarationSpecifiers specifiers;
	if (!ParseDeclarationSpecifiers(specifiers)) return false;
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
		declaration.specifiers = specifiers;
		if (parsed && (!declaration.type.IsFunction() || !Is("{")))
			parsed = Error("out-of-class member declaration requires a function definition",
				DiagnosticStage::Semantic);
		if (parsed) parsed = ParseFunction(declaration);
		current_method_owner = previous_owner;
		return parsed;
	}
	if (type.IsRecord() && Match(";")) {
		if (specifiers.is_static || specifiers.is_inline || specifiers.is_constexpr)
			return Error("declaration specifier requires a function or object declarator",
				DiagnosticStage::Semantic);
		return true;
	}
	bool first = true;
	for (;;) {
		Declarator declaration;
		if (!ParseDeclarator(type, declaration)) return false;
		declaration.specifiers = specifiers;
		if (!declaration.name.getByteCount()) return Error("expected function or object name");
		if (declaration.type.IsFunction()) {
			bool definition = Is("{");
			if (definition && !first) return Error("function definition cannot share a declaration");
			if (!ParseFunction(declaration)) return false;
			if (definition) return true;
		}
		else {
			if (specifiers.is_inline)
				return Error("inline specifier requires a function declarator",
					DiagnosticStage::Semantic);
			if (!ParseGlobalObject(declaration)) return false;
		}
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
	analysis_complete = !failed;
	return analysis_complete;
}

bool Parser::Lower() {
	if (!analysis_complete || failed)
		return Error("C++ translation unit must be analyzed before lowering",
			DiagnosticStage::Lowering);
	generated = clover::Module();
	for (stduint index = 0; index < records.Count(); index++)
		if (records.begin()[index].complete &&
			!AppendCloverTypeDefinition(index + 1)) return false;
	for (stduint index = 0; index < analyzed_globals.Count(); index++) {
		ObjectSymbol& symbol = objects[index];
		const AnalyzedGlobal& initializer = analyzed_globals.begin()[index];
		clover::Global global;
		global.name = symbol.linkage_name;
		global.type = CloverObjectType(symbol.type);
		global.alignment = TypeAlignmentBytes(symbol.type);
		global.is_read_only = symbol.type.IsConst();
		global.linkage = symbol.is_static ? clover::Linkage::Internal :
			clover::Linkage::External;
		global.initializer = initializer.initializer;
		global.initializer_high = initializer.initializer_high;
		global.initializer_symbol = initializer.initializer_symbol;
		global.initializer_addend = initializer.initializer_addend;
		for (const clover::GlobalInitializerFragment& fragment : initializer.initializer_fragments)
			if (!global.initializer_fragments.Append(fragment))
				return Error("not enough memory while lowering global record initializer",
					DiagnosticStage::Lowering);
		if (!generated.globals.Append(global))
			return Error("not enough memory while lowering global object",
				DiagnosticStage::Lowering);
		symbol.module_index = generated.globals.Count() - 1;
	}
	for (const StaticLocalObject& source : static_locals) {
		clover::Global global;
		global.name = source.name;
		global.type = CloverObjectType(source.type);
		global.alignment = TypeAlignmentBytes(source.type);
		global.initializer = source.initializer;
		global.initializer_high = source.initializer_high;
		global.initializer_symbol = source.initializer_symbol;
		global.initializer_addend = source.initializer_addend;
		global.is_read_only = source.type.IsConst();
		global.linkage = clover::Linkage::Internal;
		if (!generated.globals.Append(global))
			return Error("not enough memory while lowering static local",
				DiagnosticStage::Lowering);
	}
	for (stduint index = 0; index < symbols.Count(); index++) {
		const FunctionSymbol& symbol = symbols.begin()[index];
		if (symbol.is_template_instance && !symbol.is_defined) {
			symbols[index].module_index = stduint(-1);
			continue;
		}
		Type return_type;
		if (!symbol.type.RemoveFunction(return_type))
			return Error("invalid analyzed function type", DiagnosticStage::Lowering);
		const FunctionType* signature = FunctionSignature(symbol.type);
		if (!signature) return Error("missing analyzed function signature", DiagnosticStage::Lowering);
		clover::Function declaration;
		declaration.name = symbol.linkage_name;
		declaration.return_type = ValueType(ABIType(return_type));
		declaration.is_variadic = signature->is_variadic;
		declaration.is_declaration = !symbol.is_defined;
		declaration.linkage = symbol.is_static ? clover::Linkage::Internal :
			clover::Linkage::External;
		if (symbol.is_template_instance || (symbol.is_inline && !symbol.is_static))
			declaration.binding = clover::SymbolBinding::Weak;
		if (symbol.owner_record_id && !symbol.is_static_member) {
			clover::Parameter parameter;
			parameter.name = "this";
			parameter.value.type = clover::Type::Ptr;
			parameter.value.id = 0;
			if (!declaration.parameters.Append(parameter))
				return Error("not enough memory while lowering method declaration",
					DiagnosticStage::Lowering);
		}
		for (stduint parameter_index = 0;
			parameter_index < signature->parameter_types.Count(); parameter_index++) {
			clover::Parameter parameter;
			parameter.value.type = ValueType(ABIType(
				signature->parameter_types.begin()[parameter_index]));
			parameter.value.id = (unsigned)(parameter_index +
				(symbol.owner_record_id && !symbol.is_static_member ? 1 : 0));
			if (!declaration.parameters.Append(parameter))
				return Error("not enough memory while lowering function declaration",
					DiagnosticStage::Lowering);
		}
		if (!generated.functions.Append(declaration))
			return Error("not enough memory while lowering function declaration",
				DiagnosticStage::Lowering);
		symbols[index].module_index = generated.functions.Count() - 1;
	}
	for (const AnalyzedFunction& analyzed : analyzed_functions) {
		if (analyzed.symbol_index >= symbols.Count())
			return Error("invalid analyzed function symbol", DiagnosticStage::Lowering);
		clover::Function& destination = generated.functions[
			symbols.begin()[analyzed.symbol_index].module_index];
		uni::Vector<clover::Value> lowered_values;
		for (unsigned index = 0; index < analyzed.value_count; index++) {
			clover::Value unused;
			unused.type = clover::Type::Void;
			if (!lowered_values.Append(unused))
				return Error("not enough memory while mapping analyzed values", DiagnosticStage::Lowering);
		}
		unsigned next_ir_value = 0;
		destination.parameters.Clear();
		for (const AnalyzedParameter& source : analyzed.parameters) {
			clover::Parameter parameter;
			parameter.name = source.name;
			parameter.value.type = source.value.type;
			parameter.value.id = next_ir_value++;
			if (source.value.id >= lowered_values.Count())
				return Error("invalid analyzed parameter value", DiagnosticStage::Lowering);
			lowered_values[source.value.id] = parameter.value;
			if (!destination.parameters.Append(parameter))
				return Error("not enough memory while lowering function parameters",
					DiagnosticStage::Lowering);
		}
		clover::BasicBlock entry;
		entry.name = "entry";
		if (!destination.blocks.Append(entry))
			return Error("not enough memory while lowering function entry",
				DiagnosticStage::Lowering);
		stduint destination_block = 0;
		if (!LowerBlock(analyzed, 0, destination, destination_block,
			lowered_values, next_ir_value)) return false;
	}
	return !failed;
}

}
