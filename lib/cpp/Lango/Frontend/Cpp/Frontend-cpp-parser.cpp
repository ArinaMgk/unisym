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

	struct OperatorDefinition {
		OperatorKind kind;
		const char* spelling;
		const char* unary_encoding; // Null means that zero explicit parameters are invalid.
		const char* binary_encoding; // Null means that one explicit parameter is invalid.
	};

	// C++17 [over.oper] and Itanium ABI 5.1.3 share this declaration and linkage table.
	const OperatorDefinition operator_definitions[] = {
		{ OperatorKind::Subscript, "[]", nullptr, "ix" },
		{ OperatorKind::Add, "+", "ps", "pl" },
		{ OperatorKind::Subtract, "-", "ng", "mi" },
		{ OperatorKind::Multiply, "*", "de", "ml" },
		{ OperatorKind::LogicalNot, "!", "nt", nullptr },
		{ OperatorKind::Complement, "~", "co", nullptr },
		{ OperatorKind::Divide, "/", nullptr, "dv" },
		{ OperatorKind::Remainder, "%", nullptr, "rm" },
		{ OperatorKind::BitAnd, "&", nullptr, "an" },
		{ OperatorKind::BitOr, "|", nullptr, "or" },
		{ OperatorKind::BitXor, "^", nullptr, "eo" },
		{ OperatorKind::ShiftLeft, "<<", nullptr, "ls" },
		{ OperatorKind::ShiftRight, ">>", nullptr, "rs" },
		{ OperatorKind::Equal, "==", nullptr, "eq" },
		{ OperatorKind::NotEqual, "!=", nullptr, "ne" },
		{ OperatorKind::Less, "<", nullptr, "lt" },
		{ OperatorKind::LessEqual, "<=", nullptr, "le" },
		{ OperatorKind::Greater, ">", nullptr, "gt" },
		{ OperatorKind::GreaterEqual, ">=", nullptr, "ge" }
	};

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
		uni::String& output, const RecordSymbol* record = nullptr) {
		if (record && record->is_unnamed) {
			if (record->typedef_name.getByteCount()) {
				AppendUnsigned(output, record->typedef_name.getByteCount());
				output += record->typedef_name;
			}
			else {
				// Itanium ABI 5.1.8: an unnamed type without a linkage typedef uses Ut[n]_.
				output += "Ut";
				if (record->unnamed_index) AppendUnsigned(output, record->unnamed_index - 1);
				output << '_';
			}
			return;
		}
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
		const uni::Vector<EnumSymbol>& enums,
		const uni::Vector<NamespaceSymbol>& namespaces,
		const uni::Vector<FunctionType>& function_types, uni::String& output,
		uni::Vector<uni::String>* substitutions);

	bool AppendItaniumType(const TemplateArgument& argument,
		const uni::Vector<RecordSymbol>& records,
		const uni::Vector<EnumSymbol>& enums,
		const uni::Vector<NamespaceSymbol>& namespaces,
		const uni::Vector<FunctionType>& function_types, uni::String& output,
		uni::Vector<uni::String>* substitutions) {
		if (argument.is_pack) {
			output << 'J';
			for (const Type& element : argument.pack_types)
				if (!AppendItaniumType(element, records, enums, namespaces, function_types, output, substitutions)) return false;
			output << 'E';
			return true;
		}
		if (!argument.is_value)
			return AppendItaniumType(argument.type, records, enums, namespaces, function_types, output, substitutions);
		if (argument.parameter_id) return false;
		// Itanium ABI 5.1.6: integral arguments use L <type> [n] <decimal> E.
		output << 'L';
		if (!AppendItaniumType(argument.type, records, enums, namespaces, function_types, output, nullptr)) return false;
		uint64 magnitude = argument.bits;
		if (argument.type.kind != TypeKind::Bool && !argument.type.is_unsigned && (magnitude >> 63)) {
			output << 'n';
			magnitude = uint64(0) - magnitude;
		}
		char digits[32];
		unsigned count = 0;
		do {
			digits[count++] = '0' + magnitude % 10;
			magnitude /= 10;
		} while (magnitude);
		while (count) output << digits[--count];
		output << 'E';
		return true;
	}

	bool AppendItaniumType(const Type& type,
		const uni::Vector<RecordSymbol>& records,
		const uni::Vector<EnumSymbol>& enums,
		const uni::Vector<NamespaceSymbol>& namespaces,
		const uni::Vector<FunctionType>& function_types, uni::String& output,
		uni::Vector<uni::String>* substitutions) {
		bool constant = type.layers.Count() ? type.layers.begin()[type.layers.Count() - 1].is_const : type.is_const;
		bool volatile_type = type.layers.Count() ? type.layers.begin()[type.layers.Count() - 1].is_volatile : type.is_volatile;
		bool qualified = constant || volatile_type;
		bool candidate = qualified || type.layers.Count() || type.kind == TypeKind::Record || type.kind == TypeKind::Enum;
		uni::String key;
		if (substitutions && candidate) {
			if (!AppendItaniumType(type, records, enums, namespaces, function_types, key, nullptr)) return false;
			if (AppendItaniumSubstitution(key, substitutions, output)) return true;
		}
		if (qualified || type.layers.Count()) {
			Type inner = type;
			if (qualified) {
				if (inner.layers.Count()) inner.layers[inner.layers.Count() - 1].is_const =
					inner.layers[inner.layers.Count() - 1].is_volatile = false;
				else inner.is_const = inner.is_volatile = false;
				if (volatile_type) output << 'V';
				if (constant) output << 'K';
				if (!AppendItaniumType(inner, records, enums, namespaces, function_types, output, substitutions)) return false;
			}
			else {
				TypeLayer layer = inner.layers[inner.layers.Count() - 1];
				inner.layers.Remove(inner.layers.Count() - 1);
				if (layer.kind == TypeLayerKind::Pointer) output << 'P';
				else if (layer.kind == TypeLayerKind::LValueReference) output << 'R';
				else if (layer.kind == TypeLayerKind::Array) {
					output << 'A';
					if (layer.array_count) AppendUnsigned(output, layer.array_count);
					output << '_';
				}
				else output << 'F';
				if (!AppendItaniumType(inner, records, enums, namespaces, function_types, output, substitutions)) return false;
				if (layer.kind == TypeLayerKind::Function) {
					if (!layer.function_type_id || layer.function_type_id > function_types.Count()) return false;
					const FunctionType& signature = function_types.begin()[layer.function_type_id - 1];
					if (!signature.parameter_types.Count() && !signature.is_variadic) output << 'v';
					for (const Type& parameter : signature.parameter_types)
						if (!AppendItaniumType(parameter, records, enums, namespaces, function_types, output, substitutions)) return false;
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
		case TypeKind::VaList: output += "u9para_list"; return true;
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
		case TypeKind::Enum:
		case TypeKind::Record: {
			const RecordSymbol* record = nullptr;
			if (type.kind == TypeKind::Record) {
				if (!type.record_id || type.record_id > records.Count()) return false;
				record = &records.begin()[type.record_id - 1];
			}
			else if (!type.enum_id || type.enum_id > enums.Count()) return false;
			const uni::String& source_name = record ? record->source_name : enums.begin()[type.enum_id - 1].name;
			stduint owner_namespace = record ? record->namespace_id : enums.begin()[type.enum_id - 1].namespace_id;
			uni::Vector<uni::String> path;
			for (stduint owner = record ? record->owner_record_id : 0; owner;
				owner = records.begin()[owner - 1].owner_record_id) {
				const RecordSymbol& enclosing = records.begin()[owner - 1];
				uni::String component;
				AppendItaniumComponent(enclosing.source_name, component, &enclosing);
				if (enclosing.is_template_instance) {
					component << 'I';
					for (const TemplateArgument& argument : enclosing.template_arguments)
						if (!AppendItaniumType(argument, records, enums, namespaces, function_types, component, substitutions)) return false;
					component << 'E';
				}
				if (!path.Append(component)) return false;
			}
			for (stduint namespace_id = owner_namespace; namespace_id;
				namespace_id = namespaces.begin()[namespace_id].parent) {
				uni::String component;
				AppendItaniumComponent(namespaces.begin()[namespace_id].name, component);
				if (!path.Append(component)) return false;
			}
			if (!path.Count()) {
				AppendItaniumComponent(source_name, output, record);
				if (record && record->is_template_instance) {
					output << 'I';
					for (const TemplateArgument& argument : record->template_arguments)
						if (!AppendItaniumType(argument, records, enums, namespaces, function_types,
							output, substitutions)) return false;
					output << 'E';
				}
			}
			else {
				output << 'N';
				uni::Vector<uni::String> prefix_keys;
				uni::String prefix = "N";
				for (stduint index = path.Count(); index; index--) {
					prefix += path[index - 1];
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
					output += path[path.Count() - index - 1];
					if (substitutions && !substitutions->Append(prefix_keys[index])) return false;
				}
				AppendItaniumComponent(source_name, output, record);
				if (record && record->is_template_instance) {
					output << 'I';
					for (const TemplateArgument& argument : record->template_arguments)
						if (!AppendItaniumType(argument, records, enums, namespaces, function_types,
							output, substitutions)) return false;
					output << 'E';
				}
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
		const uni::Vector<EnumSymbol>& enums,
		const uni::Vector<FunctionType>& function_types, stduint owner_record_id,
		uni::String& linkage_name, FunctionKind kind = FunctionKind::Ordinary,
		OperatorKind operator_kind = OperatorKind::None) {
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
			// Itanium ABI 5.1.2: member cv-qualifiers precede the nested name.
			if (signature.is_const_member) linkage_name << 'K';
			uni::String prefix = "N";
			for (stduint index = path.Count(); index; index--) {
				AppendItaniumComponent(path[index - 1], linkage_name);
				AppendItaniumComponent(path[index - 1], prefix);
				uni::String key = prefix;
				key << 'E';
				if (!substitutions.Append(key)) return false;
			}
			uni::Vector<stduint> owners;
			for (stduint owner = owner_record_id; owner; owner = records.begin()[owner - 1].owner_record_id)
				if (!owners.Append(owner)) return false;
			for (stduint index = owners.Count(); index; index--) {
				const RecordSymbol& owner = records.begin()[owners[index - 1] - 1];
				uni::String component;
				AppendItaniumComponent(owner.source_name, component, &owner);
				if (owner.is_template_instance) {
					component << 'I';
					for (const TemplateArgument& argument : owner.template_arguments)
						if (!AppendItaniumType(argument, records, enums, namespaces, function_types, component, &substitutions)) return false;
					component << 'E';
				}
				linkage_name += component;
				prefix += component;
				uni::String key = prefix;
				key << 'E';
				if (!substitutions.Append(key)) return false;
			}
			if (kind == FunctionKind::Constructor) linkage_name += "C1";
			else if (kind == FunctionKind::Destructor) linkage_name += "D1";
			else if (operator_kind != OperatorKind::None) {
				const char* encoding = nullptr;
				for (const OperatorDefinition& definition : operator_definitions)
					if (definition.kind == operator_kind)
						encoding = signature.parameter_types.Count() ? definition.binary_encoding : definition.unary_encoding;
				if (!encoding) return false;
				linkage_name += encoding;
			}
			else AppendItaniumComponent(source_name, linkage_name);
			linkage_name << 'E';
		}
		else if (!BuildItaniumPrefix(source_name, namespaces, namespace_id,
			linkage_name, &substitutions)) return false;
		if (!signature.parameter_types.Count() && !signature.is_variadic) linkage_name << 'v';
		for (const Type& type : signature.parameter_types)
			if (!AppendItaniumType(type, records, enums, namespaces, function_types, linkage_name, &substitutions)) return false;
		if (signature.is_variadic) linkage_name << 'z';
		return true;
	}

	bool BuildObjectLinkageName(const uni::String& source_name,
		NameMangleStyle style, const uni::Vector<NamespaceSymbol>& namespaces,
		stduint namespace_id, uni::String& linkage_name) {
		// Itanium ABI: global-namespace data names have no _Z prefix.
		if (style == NameMangleStyle::None || (style == NameMangleStyle::Itanium && !namespace_id)) {
			linkage_name = source_name;
			return true;
		}
		if (style != NameMangleStyle::Itanium) return false;
		return BuildItaniumPrefix(source_name, namespaces, namespace_id,
			linkage_name);
	}

}

bool Parser::BuildTemplateLinkageName(const FunctionTemplateSymbol& function_template,
	const uni::Vector<TemplateArgument>& arguments, const FunctionType& signature,
	uni::String& linkage_name) {
	(void)signature;
	const FunctionType* pattern_signature =
		FunctionSignature(function_template.declaration.type);
	Type pattern_return;
	if (!pattern_signature ||
		!function_template.declaration.type.RemoveFunction(pattern_return) ||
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
	for (const TemplateArgument& argument : arguments)
		if (!AppendItaniumType(argument, records, enums, namespaces, function_types,
			linkage_name, &substitutions)) return false;
	linkage_name << 'E';
	if (namespace_path.Count()) linkage_name << 'E';
	auto append_pattern = [&](auto&& append, const Type& pattern) -> bool {
		if (pattern.is_pack_expansion) {
			Type element = pattern;
			element.is_pack_expansion = false;
			linkage_name += "Dp";
			if (!append(append, element)) return false;
			uni::String expansion_key = "pack-expansion";
			return substitutions.Append(expansion_key);
		}
		if (pattern.kind != TypeKind::TemplateParameter)
			return AppendItaniumType(pattern, records, enums, namespaces, function_types,
				linkage_name, nullptr);
		if (!pattern.template_parameter_id ||
			pattern.template_parameter_id > arguments.Count()) return false;
		uni::String encoded;
		for (stduint index = pattern.layers.Count(); index; index--) {
			const TypeLayer& layer = pattern.layers.begin()[index - 1];
			if (layer.is_volatile) encoded << 'V';
			if (layer.is_const) encoded << 'K';
			if (layer.kind == TypeLayerKind::Pointer) encoded << 'P';
			else if (layer.kind == TypeLayerKind::LValueReference) encoded << 'R';
			else if (layer.kind == TypeLayerKind::Array) {
				encoded << 'A';
				AppendUnsigned(encoded, layer.array_count);
				encoded << '_';
			}
			else return false;
		}
		if (pattern.is_volatile) encoded << 'V';
		if (pattern.is_const) encoded << 'K';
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
		// Itanium ABI 5.1.5: register inner dependent types before their reference/pointer wrappers.
		if (pattern.layers.Count() || pattern.is_const || pattern.is_volatile) {
			Type inner = pattern;
			bool constant = pattern.layers.Count() ? pattern.layers.begin()[pattern.layers.Count() - 1].is_const : pattern.is_const;
			bool volatile_type = pattern.layers.Count() ? pattern.layers.begin()[pattern.layers.Count() - 1].is_volatile : pattern.is_volatile;
			if (constant || volatile_type) {
				inner.RemoveTopLevelCV();
				if (volatile_type) linkage_name << 'V';
				if (constant) linkage_name << 'K';
			}
			else if (pattern.layers.Count()) {
				const TypeLayer layer = inner.layers.begin()[inner.layers.Count() - 1];
				inner.layers.Remove(inner.layers.Count() - 1);
				if (layer.kind == TypeLayerKind::Pointer) linkage_name << 'P';
				else if (layer.kind == TypeLayerKind::LValueReference) linkage_name << 'R';
				else if (layer.kind == TypeLayerKind::Array) {
					linkage_name << 'A';
					AppendUnsigned(linkage_name, layer.array_count);
					linkage_name << '_';
				}
				else return false;
			}
			else return false;
			if (!append(append, inner)) return false;
		}
		else linkage_name += encoded;
		return substitutions.Append(encoded);
	};
	if (pattern_return.kind != TypeKind::AutoReturn &&
		!append_pattern(append_pattern, pattern_return)) return false;
	if (!pattern_signature->parameter_types.Count() && !pattern_signature->is_variadic)
		linkage_name << 'v';
	for (const Type& parameter : pattern_signature->parameter_types)
		if (!append_pattern(append_pattern, parameter)) return false;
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
	while (Is("static") || Is("extern") || Is("inline") || Is("constexpr") || Is("virtual") ||
		Is("alignb") || Is("packed")) {
		if (Match("static")) {
			if (specifiers.is_static)
				return Error("duplicate static specifier", DiagnosticStage::Semantic);
			specifiers.is_static = true;
		}
		else if (Match("extern")) {
			if (specifiers.is_extern) return Error("duplicate extern specifier", DiagnosticStage::Semantic);
			specifiers.is_extern = true;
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
		else if (Match("virtual")) {
			if (specifiers.is_virtual)
				return Error("duplicate virtual specifier", DiagnosticStage::Semantic);
			specifiers.is_virtual = true;
		}
		else if (Match("packed")) {
			if (specifiers.is_packed) return Error("duplicate packed specifier");
			specifiers.is_packed = true;
		}
		else if (Match("alignb")) {
			if (!Require("(", "expected '(' after alignb")) return false;
			Value value;
			ConstantValue constant;
			if (!ParseConstantInitializer(Type(), value, constant, true, true) ||
				!Require(")", "expected ')' after alignb")) return false;
			if (constant.bits > 16 || (constant.bits & (constant.bits - 1)))
				return Error("alignb requires a power of two between 1 and 16", DiagnosticStage::Semantic);
			if (constant.bits > specifiers.alignment) specifiers.alignment = (stduint)constant.bits;
		}
	}
	if (specifiers.is_static && specifiers.is_extern)
		return Error("static and extern cannot be combined", DiagnosticStage::Semantic);
	return true;
}

bool Parser::ReadIdentifier(uni::String& name, const char* message, OperatorKind* operator_kind) {
	if (operator_kind) {
		*operator_kind = OperatorKind::None;
		if (Match("operator")) {
			for (const OperatorDefinition& definition : operator_definitions) {
				if (definition.kind == OperatorKind::Subscript) {
					if (!Match("[")) continue;
					if (!Require("]", "expected ']' in operator[] name")) return false;
				}
				else if (!Match(definition.spelling)) continue;
				name = "operator";
				name += definition.spelling;
				*operator_kind = definition.kind;
				return true;
			}
			return Error("unsupported operator function name", DiagnosticStage::Semantic);
		}
	}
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

bool Parser::MatchTemplateClose() {
	if (pending_template_closers) {
		pending_template_closers--;
		return true;
	}
	if (Is(">")) {
		position++;
		return true;
	}
	if (Is(">>")) {
		position++;
		pending_template_closers++;
		return true;
	}
	return false;
}

bool Parser::ParseTemplateTypeArguments(uni::Vector<TemplateArgument>& arguments,
	const uni::Vector<TemplateParameterSymbol>* parameters) {
	if (!Require("<", "expected '<' before template arguments")) return false;
	// Nested instantiation can reallocate the owning template table.
	uni::Vector<TemplateParameterSymbol> declared;
	if (parameters) declared = *parameters;
	if (!Is(">") && !Is(">>")) for (;;) {
		stduint index = arguments.Count();
		if (parameters && index >= declared.Count())
			return Error("too many template arguments", DiagnosticStage::Semantic);
		TemplateArgument argument;
		argument.is_value = parameters ? declared[index].is_value : !IsTypeStart();
		if (!argument.is_value) {
			Type base_type;
			Declarator declaration;
			if (!ParseType(base_type)) return false;
			if (pending_template_closers) declaration.type = base_type;
			else if (!ParseDeclarator(base_type, declaration, true)) return false;
			if (declaration.name.getByteCount()) return Error("template type argument cannot declare a name");
			argument.type = declaration.type;
		}
		else {
			Type expected = parameters ? declared[index].type : Type();
			if (expected.kind == TypeKind::TemplateParameter && parameters) {
				stduint parameter = expected.template_parameter_id;
				if (parameter && parameter <= arguments.Count() && !arguments[parameter - 1].is_value)
					expected = arguments[parameter - 1].type;
			}
			bool dependent = false;
			for (const TemplateParameterSymbol& parameter : active_template_parameters) {
				if (!parameter.is_value || !Is(parameter.name.reference()) ||
					active_template_arguments.Count() == active_template_parameters.Count()) continue;
				argument.type = parameter.type;
				argument.parameter_id = parameter.id;
				position++;
				dependent = true;
				break;
			}
			if (!dependent) {
				AnalyzedFunction saved_function = function;
				unsigned saved_next = next_value;
				stduint saved_block = current_block;
				Value value;
				ConstantValue constant;
				bool parsed = ParseConstantInitializer(Type(), value, constant, false, false, false, true,
					false, false, true);
				function = saved_function;
				next_value = saved_next;
				current_block = saved_block;
				if (!parsed) return false;
				if (!value.type.IsInteger() || !constant.available || constant.requires_static_folding)
					return Error("non-type template argument must be an integral constant expression", DiagnosticStage::Semantic);
				if (!parameters) expected = value.type;
				expected.RemoveTopLevelCV();
				if (!expected.IsInteger())
					return Error("non-type template parameter requires an integer or enum type", DiagnosticStage::Semantic);
				Type source_type = value.type;
				source_type.RemoveTopLevelCV();
				if ((expected.kind == TypeKind::Enum && !expected.IsSame(source_type)) ||
					(value.type.scoped_enum && !expected.IsSame(source_type)))
					return Error("non-type template argument has incompatible enum type", DiagnosticStage::Semantic);
				if (!CheckListInitialization(value, expected, constant)) return false;
				frontend_c_detail::NumericConstant converted;
				converted.type = value.type.CArithmeticType();
				converted.bits = constant.bits;
				if (!frontend_c_detail::ConvertNumericConstant(converted, expected.CArithmeticType(), data_layout))
					return Error("invalid non-type template argument conversion", DiagnosticStage::Semantic);
				argument.type = expected;
				argument.bits = converted.bits;
				unsigned width = frontend_c_detail::IntegerTypeBits(expected.CArithmeticType(), data_layout);
				if (expected.kind != TypeKind::Bool && !expected.is_unsigned && width < 64 &&
					(argument.bits & (uint64(1) << (width - 1))))
					argument.bits |= ~((uint64(1) << width) - 1);
			}
		}
		if (!arguments.Append(argument))
			return Error("not enough memory while parsing template arguments", DiagnosticStage::Semantic);
		if (pending_template_closers || !Match(",")) break;
	}
	return MatchTemplateClose() ? true : Error("expected '>' after template arguments");
}

bool Parser::ParseAliasTemplate(stduint alias_index,
	const uni::Vector<TemplateArgument>& arguments, Type& type) {
	if (alias_index >= alias_templates.Count())
		return Error("invalid alias template identity", DiagnosticStage::Semantic);
	const AliasTemplateSymbol alias = alias_templates.begin()[alias_index];
	if (arguments.Count() != alias.parameters.Count())
		return Error("alias template argument count does not match its parameters",
			DiagnosticStage::Semantic);
	if (alias_templates.begin()[alias_index].instantiating)
		return Error("recursive alias template instantiation", DiagnosticStage::Semantic);
	AnalyzedFunction saved_function = function;
	Type saved_return_type = current_return_type;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	uni::Vector<TemplateParameterSymbol> saved_parameters = active_template_parameters;
	uni::Vector<TemplateArgument> saved_arguments = active_template_arguments;
	uni::Vector<stduint> saved_namespaces = namespace_stack;
	stduint saved_position = position;
	stduint saved_pending_closers = pending_template_closers;
	stduint saved_symbol_limit = active_symbol_lookup_limit;
	stduint saved_object_limit = active_object_lookup_limit;
	stduint saved_template_limit = active_template_lookup_limit;
	stduint saved_record_template_limit = active_record_template_lookup_limit;
	stduint saved_alias_limit = active_alias_lookup_limit;
	stduint saved_alias_template_limit = active_alias_template_lookup_limit;
	stduint saved_record_limit = active_record_lookup_limit;
	stduint saved_namespace_limit = active_namespace_lookup_limit;
	stduint saved_using_limit = active_using_lookup_limit;
	bool saved_restricted_lookup = restrict_template_lookup;
	bool saved_failed = failed;
	alias_templates[alias_index].instantiating = true;
	uni::Vector<stduint> namespace_path;
	for (stduint namespace_id = alias.namespace_id; namespace_id;
		namespace_id = namespaces.begin()[namespace_id].parent)
		if (!namespace_path.Append(namespace_id)) {
			alias_templates[alias_index].instantiating = false;
			return Error("not enough memory while entering alias template namespace",
				DiagnosticStage::Semantic);
		}
	namespace_stack.Clear();
	if (!namespace_stack.Append(0)) {
		namespace_stack = saved_namespaces;
		alias_templates[alias_index].instantiating = false;
		return Error("not enough memory while entering alias template namespace",
			DiagnosticStage::Semantic);
	}
	for (stduint index = namespace_path.Count(); index; index--)
		if (!namespace_stack.Append(namespace_path.begin()[index - 1])) {
			namespace_stack = saved_namespaces;
			alias_templates[alias_index].instantiating = false;
			return Error("not enough memory while entering alias template namespace",
				DiagnosticStage::Semantic);
		}
	active_template_parameters = alias.parameters;
	active_template_arguments = arguments;
	active_symbol_lookup_limit = alias.visible_symbol_count;
	active_object_lookup_limit = alias.visible_object_count;
	active_template_lookup_limit = alias.visible_template_count;
	active_record_template_lookup_limit = alias.visible_record_template_count;
	active_alias_lookup_limit = alias.visible_alias_count;
	active_alias_template_lookup_limit = alias.visible_alias_template_count;
	active_record_lookup_limit = alias.visible_record_count;
	active_namespace_lookup_limit = alias.visible_namespace_count;
	active_using_lookup_limit = alias.visible_using_count;
	restrict_template_lookup = true;
	position = alias.rhs_begin;
	pending_template_closers = 0;
	Type alias_base;
	Declarator alias_type;
	bool parsed = ParseType(alias_base) && ParseDeclarator(alias_base, alias_type, true) &&
		!alias_type.name.getByteCount() && position == alias.rhs_end;
	if (!parsed && !failed) Error("invalid alias template type-id", DiagnosticStage::Parser);
	if (parsed) type = alias_type.type;
	bool parsing_failed = failed;
	function = saved_function;
	current_return_type = saved_return_type;
	locals = saved_locals;
	scope_begins = saved_scopes;
	active_template_parameters = saved_parameters;
	active_template_arguments = saved_arguments;
	namespace_stack = saved_namespaces;
	position = saved_position;
	pending_template_closers = saved_pending_closers;
	active_symbol_lookup_limit = saved_symbol_limit;
	active_object_lookup_limit = saved_object_limit;
	active_template_lookup_limit = saved_template_limit;
	active_record_template_lookup_limit = saved_record_template_limit;
	active_alias_lookup_limit = saved_alias_limit;
	active_alias_template_lookup_limit = saved_alias_template_limit;
	active_record_lookup_limit = saved_record_limit;
	active_namespace_lookup_limit = saved_namespace_limit;
	active_using_lookup_limit = saved_using_limit;
	restrict_template_lookup = saved_restricted_lookup;
	alias_templates[alias_index].instantiating = false;
	if (!parsed || parsing_failed) {
		failed = saved_failed || parsing_failed;
		return false;
	}
	return true;
}

bool Parser::ReadQualifiedName(QualifiedName& name, bool allow_operator) {
	name = QualifiedName();
	bool qualified = MatchScopeResolution();
	stduint namespace_id = qualified ? 0 : CurrentNamespace(), record_id = 0, enum_id = 0;
	for (;;) {
		uni::String component;
		OperatorKind operator_kind = OperatorKind::None;
		if (!ReadIdentifier(component, "expected identifier in qualified name",
			allow_operator ? &operator_kind : nullptr)) return false;
		if (!MatchScopeResolution()) {
			name.source_name = component;
			name.operator_kind = operator_kind;
			name.namespace_id = namespace_id;
			name.owner_record_id = record_id;
			name.owner_enum_id = enum_id;
			name.explicitly_qualified = qualified;
			return true;
		}
		if (operator_kind != OperatorKind::None)
			return Error("operator name cannot be used as a scope qualifier", DiagnosticStage::Semantic);
		if (enum_id) return Error("enumerator cannot be used as a scope qualifier", DiagnosticStage::Semantic);
		NameLookup found = record_id ? LookupRecordName(component.reference(), record_id) :
			qualified ? LookupName(component.reference(), namespace_id) : LookupName(component.reference());
		if (found.kind == NameKind::Ambiguous)
			return Error("ambiguous namespace or record name", DiagnosticStage::Semantic);
		if (found.kind == NameKind::LookupFailure)
			return Error("not enough memory while looking up qualified name", DiagnosticStage::Semantic);
		if (AliasType(found) || found.kind == NameKind::Record) {
			Type type;
			if (!ResolveTypeAlias(found, type)) return false;
			if (type.kind == TypeKind::Enum && !type.layers.Count()) {
				enum_id = type.enum_id;
				record_id = 0;
				qualified = true;
				continue;
			}
			if (!type.IsRecord()) return Error("scope qualifier requires a namespace or record type", DiagnosticStage::Semantic);
			found.kind = NameKind::Record;
			found.index = type.record_id - 1;
		}
		if (found.kind == NameKind::Namespace) namespace_id = found.index;
		else if (found.kind == NameKind::Record) {
			record_id = found.index + 1;
			namespace_id = records.begin()[found.index].namespace_id;
		}
		else return Error("unknown namespace or record", DiagnosticStage::Semantic);
		qualified = true;
	}
}

NameLookup Parser::LookupQualifiedName(const QualifiedName& name) const {
	if (name.owner_enum_id) {
		for (stduint index = enumerators.Count(); index; index--) {
			const EnumeratorSymbol& item = enumerators.begin()[index - 1];
			if (item.enum_id == name.owner_enum_id &&
				!StrCompare(item.name.reference(), name.source_name.reference()))
				return { NameKind::Enumerator, index - 1 };
		}
		return NameLookup();
	}
	return name.owner_record_id ? LookupRecordName(name.source_name.reference(), name.owner_record_id) :
		name.explicitly_qualified ? LookupName(name.source_name.reference(), name.namespace_id) :
		LookupName(name.source_name.reference());
}

NameLookup Parser::LookupRecordName(const char* name, stduint record_id) const {
	if (!record_id || record_id > records.Count()) return NameLookup();
	const RecordSymbol& record = records.begin()[record_id - 1];
	NameLookup found;
	found.owner_record_id = record_id;
	for (stduint index = record.type_aliases.Count(); index; index--)
		if (!StrCompare(record.type_aliases.begin()[index - 1].name.reference(), name)) {
			found.kind = NameKind::RecordTypeAlias;
			found.index = index - 1;
			return found;
		}
	for (stduint index = record.members.Count(); index; index--)
		if (record.members.begin()[index - 1].name.getByteCount() &&
			!StrCompare(record.members.begin()[index - 1].name.reference(), name)) {
			found.kind = NameKind::Member;
			found.index = index - 1;
			return found;
		}
	for (stduint index = 0; index < symbols.Count(); index++) {
		const FunctionSymbol& symbol = symbols.begin()[index];
		if (symbol.owner_record_id != record_id || symbol.function_kind != FunctionKind::Ordinary ||
			StrCompare(symbol.source_name.reference(), name)) continue;
		found.kind = NameKind::Function;
		found.index = index;
		if (!found.function_candidates.Append(index)) return { NameKind::LookupFailure, 0 };
	}
	if (found.kind != NameKind::None) return found;
	stdint nested = FindRecord(name, record.namespace_id, record_id);
	if (nested >= 0) return { NameKind::Record, (stduint)nested };
	for (const RecordBase& base : record.bases) {
		NameLookup inherited = LookupRecordName(name, base.record_id);
		if (inherited.kind == NameKind::LookupFailure) return inherited;
		if (inherited.kind != NameKind::None) {
			inherited.inherited_base = true;
			return inherited;
		}
	}
	for (stduint index = 0; index < record.members.Count(); index++) {
		const RecordMember& member = record.members.begin()[index];
		if (!member.is_anonymous_record) continue;
		NameLookup child = LookupRecordName(name, member.type.record_id);
		if (child.kind == NameKind::None) continue;
		if (child.kind == NameKind::LookupFailure || !found.member_path.Append(index))
			return { NameKind::LookupFailure, 0 };
		for (stduint step : child.member_path)
			if (!found.member_path.Append(step)) return { NameKind::LookupFailure, 0 };
		found.kind = child.kind;
		found.index = child.index;
		found.owner_record_id = child.owner_record_id;
		return found;
	}
	// The injected class name denotes this exact record, including through a class alias.
	if (!record.is_unnamed && !StrCompare(record.source_name.reference(), name)) {
		found.kind = NameKind::Record;
		found.index = record_id - 1;
	}
	return found;
}

const Type* Parser::AliasType(const NameLookup& found) const {
	if (found.kind == NameKind::TypeAlias) return &type_aliases.begin()[found.index].type;
	if (found.kind == NameKind::RecordTypeAlias)
		return &records.begin()[found.owner_record_id - 1].type_aliases.begin()[found.index].type;
	return nullptr;
}

bool Parser::ResolveTypeAlias(const NameLookup& found, Type& type) {
	if (found.kind == NameKind::Record) {
		const RecordSymbol& record = records.begin()[found.index];
		stduint context = current_method_owner ? current_method_owner : active_method_owner;
		while (context && context != record.owner_record_id) context = records[context - 1].owner_record_id;
		if (record.owner_record_id && record.access != MemberAccess::Public && !context) {
			if (defer_type_alias_access) {
				TypeAliasAccess access;
				access.record_id = record.owner_record_id;
				access.alias_index = found.index;
				access.source_token = position;
				access.is_record = true;
				if (!type_alias_accesses.Append(access)) return Error("not enough memory while checking nested type access");
			}
			else return Error("nested record type is not public", DiagnosticStage::Semantic);
		}
		type = Type();
		type.kind = TypeKind::Record;
		type.record_id = found.index + 1;
		return true;
	}
	const Type* source = AliasType(found);
	if (!source) return Error("expected a type alias", DiagnosticStage::Semantic);
	if (found.kind == NameKind::RecordTypeAlias) {
		const RecordTypeAlias& alias = records.begin()[found.owner_record_id - 1].type_aliases.begin()[found.index];
		stduint context = current_method_owner ? current_method_owner : active_method_owner;
		while (context && context != found.owner_record_id) context = records[context - 1].owner_record_id;
		if (alias.access != MemberAccess::Public && context != found.owner_record_id) {
			if (!context && defer_type_alias_access) {
				TypeAliasAccess access;
				access.record_id = found.owner_record_id;
				access.alias_index = found.index;
				access.source_token = position;
				if (!type_alias_accesses.Append(access)) return Error("not enough memory while recording type alias access");
			}
			else return Error(alias.access == MemberAccess::Private ? "type alias is private" :
				"type alias is protected", DiagnosticStage::Semantic);
		}
	}
	type = *source;
	return true;
}

bool Parser::CheckTypeAliasAccess(stduint begin, stduint record_context) {
	// C++17 [class.access]: a member's entire declaration shares its class access privileges.
	for (stduint index = begin; index < type_alias_accesses.Count(); index++) {
		const TypeAliasAccess& access = type_alias_accesses.begin()[index];
		stduint context = record_context;
		while (context && context != access.record_id) context = records[context - 1].owner_record_id;
		if (context) continue;
		position = access.source_token;
		if (access.is_record) return Error("nested record type is not public", DiagnosticStage::Semantic);
		const RecordTypeAlias& alias = records.begin()[access.record_id - 1].type_aliases.begin()[access.alias_index];
		return Error(alias.access == MemberAccess::Private ? "type alias is private" :
			"type alias is protected", DiagnosticStage::Semantic);
	}
	return true;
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
	for (stduint index = enumerators.Count(); index; index--) {
		const EnumeratorSymbol& item = enumerators.begin()[index - 1];
		if (item.active && !item.scope_depth && item.namespace_id == namespace_id &&
			!enums.begin()[item.enum_id - 1].type.scoped_enum &&
			(!restrict_template_lookup || item.declaration_token < position) &&
			!StrCompare(item.name.reference(), name)) return { NameKind::Enumerator, index - 1 };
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
	if (active_enum_id)
		for (stduint index = enumerators.Count(); index; index--) {
			const EnumeratorSymbol& item = enumerators.begin()[index - 1];
			if (item.enum_id == active_enum_id && !StrCompare(item.name.reference(), name))
				return { NameKind::Enumerator, index - 1 };
		}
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
		for (stduint index = enumerators.Count(); index > frame.enumerator_begin; index--) {
			const EnumeratorSymbol& item = enumerators.begin()[index - 1];
			if (item.active && item.scope_depth == depth &&
				!enums.begin()[item.enum_id - 1].type.scoped_enum &&
				!StrCompare(item.name.reference(), name)) return { NameKind::Enumerator, index - 1 };
		}
		local_end = frame.local_begin;
	}
	stduint record_id = current_method_owner ? current_method_owner : active_method_owner;
	while (record_id) {
		NameLookup member = LookupRecordName(name, record_id);
		if (member.kind != NameKind::None) return member;
		record_id = records.begin()[record_id - 1].owner_record_id;
	}
	return LookupNamespaceName(name, CurrentNamespace(), false);
}

bool Parser::AddTypeAlias(const uni::String& name, const Type& type,
	stduint declaration_token, stduint record_id, MemberAccess access) {
	if (record_id) {
		RecordSymbol& record = records[record_id - 1];
		if (LookupRecordName(name.reference(), record_id).kind != NameKind::None)
			return Error("class type alias conflicts with an existing member", DiagnosticStage::Semantic);
		for (const uni::String& used : record.referenced_aliases)
			if (!StrCompare(used.reference(), name.reference()))
				return Error("class type alias changes the meaning of an earlier type name", DiagnosticStage::Semantic);
		RecordTypeAlias alias;
		alias.name = name;
		alias.type = type;
		alias.access = access;
		alias.declaration_token = declaration_token;
		return record.type_aliases.Append(alias) ? true :
			Error("not enough memory while declaring class type alias", DiagnosticStage::Semantic);
	}
	NameLookup previous = LookupName(name.reference());
	bool same_scope = false;
	if (scope_begins.Count()) {
		const ScopeFrame& frame = scope_begins[scope_begins.Count() - 1];
		same_scope = (previous.kind == NameKind::Local && previous.index >= frame.declaration_begin) ||
			(previous.kind == NameKind::Enumerator && enumerators[previous.index].scope_depth >= frame.declaration_depth) ||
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

bool Parser::ParseTypedef(stduint record_id, MemberAccess access) {
	if (!Require("typedef", "expected typedef declaration")) return false;
	stduint record_begin = records.Count();
	stduint alias_begin = type_aliases.Count();
	Type base_type;
	if (!ParseType(base_type, nullptr, true)) return false;
	stduint unnamed_record = base_type.IsRecord() && base_type.record_id > record_begin &&
		records[base_type.record_id - 1].is_unnamed ? base_type.record_id : 0;
	for (;;) {
		Declarator declaration;
		stduint declaration_token = position;
		if (!ParseDeclarator(base_type, declaration) || !declaration.name.getByteCount())
			return Error("expected typedef declarator");
		if (declaration.operator_kind != OperatorKind::None)
			return Error("typedef name must be an identifier", DiagnosticStage::Semantic);
		for (stduint argument : declaration.parameter_defaults)
			if (argument) return Error("typedef cannot specify default arguments", DiagnosticStage::Semantic);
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
		if (!AddTypeAlias(declaration.name, type, declaration_token, record_id, access)) return false;
		if (unnamed_record && type.IsRecord() && !type.is_const && !type.is_volatile &&
			!records[unnamed_record - 1].typedef_name.getByteCount())
			records[unnamed_record - 1].typedef_name = declaration.name;
		if (!Match(",")) break;
	}
	if (!Require(";", "expected ';' after typedef declaration")) return false;
	if (unnamed_record) {
		// Member bodies must observe the final linkage spelling, including calls to sibling methods.
		for (FunctionSymbol& symbol : symbols) {
			stduint owner = symbol.owner_record_id;
			while (owner && owner != unnamed_record) owner = records[owner - 1].owner_record_id;
			if (!owner) continue;
			const FunctionType* signature = FunctionSignature(symbol.type);
			if (!signature || !BuildFunctionLinkageName(symbol.source_name, *signature,
				symbol.name_mangle_style, namespaces, symbol.namespace_id, records, enums,
				function_types, symbol.owner_record_id, symbol.linkage_name, symbol.function_kind, symbol.operator_kind))
				return Error("unsupported unnamed record member name mangling", DiagnosticStage::Semantic);
		}
		// Linkage naming must not make the following typedef-names visible in the earlier class body.
		uni::Vector<TypeAliasSymbol> deferred_aliases;
		for (stduint index = alias_begin; index < type_aliases.Count(); index++)
			if (!deferred_aliases.Append(type_aliases[index]))
				return Error("not enough memory while deferring typedef visibility", DiagnosticStage::Semantic);
		if (type_aliases.Count() > alias_begin)
			type_aliases.Remove(alias_begin, type_aliases.Count() - alias_begin);
		bool deferred = false;
		for (stduint owner = records[unnamed_record - 1].owner_record_id; owner; owner = records[owner - 1].owner_record_id)
			if (records[owner - 1].being_defined) deferred = true;
		if (!deferred && !AnalyzeMemberDefinitions(unnamed_record)) return false;
		for (const TypeAliasSymbol& alias : deferred_aliases)
			if (!type_aliases.Append(alias))
				return Error("not enough memory while restoring typedef visibility", DiagnosticStage::Semantic);
	}
	return true;
}

bool Parser::ParseUsing(stduint record_id, MemberAccess access) {
	stduint declaration_token = position;
	if (!Require("using", "expected using declaration")) return false;
	if (Match("namespace")) {
		if (record_id) return Error("using namespace is not permitted in class scope", DiagnosticStage::Semantic);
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
	return AddTypeAlias(alias_name, declaration.type, declaration_token, record_id, access);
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

stdint Parser::FindRecordTemplate(const char* name, stduint namespace_id) const {
	stduint count = restrict_template_lookup && active_record_template_lookup_limit < record_templates.Count() ?
		active_record_template_lookup_limit : record_templates.Count();
	for (stduint index = count; index; index--) {
		const RecordTemplateSymbol& record_template = record_templates.begin()[index - 1];
		if (record_template.namespace_id == namespace_id &&
			!StrCompare(record_template.source_name.reference(), name)) return (stdint)(index - 1);
	}
	return -1;
}

stdint Parser::FindObject(const char* name, stduint namespace_id, bool include_hidden) const {
	stduint count = restrict_template_lookup && !include_hidden && active_object_lookup_limit < objects.Count() ?
		active_object_lookup_limit : objects.Count();
	for (stduint index = count; index; index--)
		if ((include_hidden || objects.begin()[index - 1].namespace_visible) &&
			objects.begin()[index - 1].namespace_id == namespace_id &&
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
	frame.identity = ++next_scope_identity;
	frame.local_begin = locals.Count();
	frame.enumerator_begin = enumerators.Count();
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
	for (stduint index = frame.enumerator_begin; index < enumerators.Count(); index++)
		if (enumerators[index].scope_depth == scope_begins.Count()) enumerators[index].active = false;
	if (locals.Count() > frame.local_begin)
		locals.Remove(frame.local_begin, locals.Count() - frame.local_begin);
	if (type_aliases.Count() > frame.alias_begin)
		type_aliases.Remove(frame.alias_begin, type_aliases.Count() - frame.alias_begin);
	if (using_directives.Count() > frame.using_begin)
		using_directives.Remove(frame.using_begin, using_directives.Count() - frame.using_begin);
	scope_begins.Remove(scope_begins.Count() - 1);
}

bool Parser::DeclareLocal(const uni::String& name, const Type& type,
	ExpressionReference& address, stduint alignment) {
	for (const TemplateParameterSymbol& parameter : active_template_parameters)
		if (!StrCompare(parameter.name.reference(), name.reference()))
			return Error("local declaration shadows a template parameter", DiagnosticStage::Semantic);
	if (!CheckObjectType(type)) return false;
	if (alignment && alignment < TypeAlignmentBytes(type))
		return Error("alignb cannot reduce object alignment", DiagnosticStage::Semantic);
	stduint scope_begin = scope_begins.Count() ?
		scope_begins[scope_begins.Count() - 1].declaration_begin : 0;
	NameLookup previous = LookupName(name.reference());
	if (previous.kind == NameKind::Enumerator && scope_begins.Count() &&
		enumerators[previous.index].scope_depth >= scope_begins[scope_begins.Count() - 1].declaration_depth)
		return Error("local variable conflicts with enumerator", DiagnosticStage::Semantic);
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
	instruction.alignment = alignment ? alignment : TypeAlignmentBytes(type);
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

bool Parser::ParseType(Type& type, const DeclarationSpecifiers* specifiers,
	bool defer_unnamed_members) {
	type = Type();
	bool has_typename = Match("typename");
	unsigned signedness = 0, longs = 0, shorts = 0;
	bool has_base = false, has_integer = false;
	for (;;) {
		if (Match("const")) {
			if (type.is_const) return Error("duplicate const qualifier");
			type.is_const = true;
		}
		else if (Match("volatile")) {
			if (type.is_volatile) return Error("duplicate volatile qualifier");
			type.is_volatile = true;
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
		else if (Is("auto") || Is("void") || Is("bool") || Is("char") || Is("int") || Is("float") || Is("double") || Is("para_list")) {
			if (has_base) return Error("conflicting type specifiers");
			has_base = true;
			if (Match("auto")) type.kind = TypeKind::AutoReturn;
			else if (Match("void")) type.kind = TypeKind::Void;
			else if (Match("bool")) type.kind = TypeKind::Bool;
			else if (Match("char")) type.integer_rank = IntegerRank::Char;
			else if (Match("float")) type.kind = TypeKind::Float;
			else if (Match("double")) type.kind = TypeKind::Double;
			else if (Match("para_list")) type.kind = TypeKind::VaList;
			else position++;
		}
		else break;
	}
	if (has_base || has_integer) {
		if (specifiers && specifiers->is_packed)
			return Error("packed requires a record definition", DiagnosticStage::Semantic);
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
	if (Match("enum")) {
		// C++17 [dcl.enum]: the enumeration identity survives integer storage lowering.
		for (const RecordSymbol& record : records)
			if (record.being_defined && !scope_begins.Count())
				return Error("enum declarations inside records are not supported", DiagnosticStage::Semantic);
		bool prefix_const = type.is_const, prefix_volatile = type.is_volatile;
		bool scoped = Match("class") || Match("struct");
		uni::String name;
		stduint declaration_token = position;
		if (!Is("{") && !Is(":"))
			if (!ReadIdentifier(name, "expected enum name")) return false;
		if (scoped && !name.getByteCount()) return Error("scoped enum requires a name");
		Type underlying;
		bool explicit_underlying = Is(":");
		if (explicit_underlying) {
			position++;
			if (!ParseType(underlying)) return false;
			if (underlying.kind != TypeKind::Int || underlying.layers.Count() ||
				underlying.IsConst() || underlying.IsVolatile())
				return Error("enum underlying type must be an unqualified integer type", DiagnosticStage::Semantic);
		}
		bool defining = Is("{");
		stduint enum_id = 0;
		if (name.getByteCount()) {
			NameLookup previous = LookupName(name.reference());
			if (defining || Is(";")) {
				if (!scope_begins.Count()) previous = LookupDirectName(name.reference(), CurrentNamespace());
				else if (previous.kind != NameKind::TypeAlias ||
					type_aliases[previous.index].scope_depth != scope_begins.Count()) previous = NameLookup();
			}
			const Type* alias = AliasType(previous);
			if (alias && alias->kind == TypeKind::Enum && !alias->layers.Count()) enum_id = alias->enum_id;
			else if (previous.kind != NameKind::None)
				return Error("enum name conflicts with an existing declaration", DiagnosticStage::Semantic);
		}
		if (enum_id) {
			const EnumSymbol& previous = enums[enum_id - 1];
			if ((defining || scoped || explicit_underlying) && previous.type.scoped_enum != scoped)
				return Error("enum redeclaration changes scopedness", DiagnosticStage::Semantic);
			if ((defining || explicit_underlying) && previous.fixed_underlying != (scoped || explicit_underlying))
				return Error("enum redeclaration changes its underlying type", DiagnosticStage::Semantic);
			if ((scoped || explicit_underlying) &&
				(previous.type.integer_rank != underlying.integer_rank || previous.type.is_unsigned != underlying.is_unsigned))
				return Error("conflicting enum underlying type", DiagnosticStage::Semantic);
			if (defining && previous.defined) return Error("redefinition of enum", DiagnosticStage::Semantic);
		}
		else {
			if (!defining && !scoped && !explicit_underlying)
				return Error("unscoped enum forward declaration requires an underlying type", DiagnosticStage::Semantic);
			EnumSymbol symbol;
			symbol.name = name;
			symbol.namespace_id = CurrentNamespace();
			symbol.type = underlying;
			symbol.type.kind = TypeKind::Enum;
			symbol.type.enum_id = enum_id = enums.Count() + 1;
			symbol.type.scoped_enum = scoped;
			symbol.fixed_underlying = scoped || explicit_underlying;
			if (!enums.Append(symbol)) return Error("not enough memory while declaring enum");
			if (name.getByteCount() && !AddTypeAlias(name, symbol.type, declaration_token)) return false;
		}
		if (defining) {
			struct EnumEvaluationScope {
				Parser& parser;
				AnalyzedFunction saved_function;
				stduint saved_block, saved_enum;
				unsigned saved_next;
				EnumEvaluationScope(Parser& owner, stduint identity) : parser(owner), saved_function(owner.function),
					saved_block(owner.current_block), saved_enum(owner.active_enum_id), saved_next(owner.next_value) {
					// Preserve earlier local definitions while evaluating constants; discard enum-only nodes on exit.
					owner.active_enum_id = identity;
				}
				~EnumEvaluationScope() {
					parser.function = saved_function;
					parser.current_block = saved_block;
					parser.next_value = saved_next;
					parser.active_enum_id = saved_enum;
				}
			} evaluation_scope(*this, enum_id);
			position++;
			stduint first = enumerators.Count();
			uint64 next_bits = 0, maximum = 0, negative_magnitude = 0;
			Type next_type = underlying;
			bool overflow = false;
			while (!Is("}")) {
				EnumeratorSymbol item;
				item.declaration_token = position;
				if (!ReadIdentifier(item.name, "expected enumerator name")) return false;
				for (stduint index = first; index < enumerators.Count(); index++)
					if (!StrCompare(enumerators[index].name.reference(), item.name.reference()))
						return Error("duplicate enumerator", DiagnosticStage::Semantic);
				if (!scoped) {
					NameLookup previous = LookupName(item.name.reference());
					bool conflict = !scope_begins.Count() ?
						LookupDirectName(item.name.reference(), CurrentNamespace()).kind != NameKind::None :
						(previous.kind == NameKind::Local && previous.index >= scope_begins[scope_begins.Count() - 1].declaration_begin) ||
						(previous.kind == NameKind::TypeAlias && type_aliases[previous.index].scope_depth == scope_begins.Count()) ||
						(previous.kind == NameKind::Enumerator && enumerators[previous.index].scope_depth == scope_begins.Count());
					if (conflict) return Error("enumerator conflicts with an existing declaration", DiagnosticStage::Semantic);
				}
				uint64 bits = next_bits;
				Type value_type = next_type;
				if (Match("=")) {
					Value value;
					ConstantValue constant;
					if (!ParseConstantInitializer(Type(), value, constant, false, false, false, true)) return false;
					if (!constant.available || !value.type.IsInteger() || value.type.scoped_enum)
						return Error("enumerator requires an integer constant expression", DiagnosticStage::Semantic);
					bits = constant.bits;
					value_type = Type::FromCArithmeticType(value.type.CArithmeticType());
				}
				else if (overflow) return Error("enumerator value overflows its integer type", DiagnosticStage::Semantic);
				unsigned width = frontend_c_detail::IntegerTypeBits(value_type.CArithmeticType(), data_layout);
				uint64 mask = width == 64 ? ~(uint64)0 : (uint64(1) << width) - 1;
				bits &= mask;
				bool negative = !value_type.is_unsigned && (bits & (uint64(1) << (width - 1)));
				if (negative) bits |= ~mask;
				uint64 magnitude = negative ? uint64(0) - bits : 0;
				if (enums[enum_id - 1].fixed_underlying) {
					unsigned target_width = frontend_c_detail::IntegerTypeBits(underlying.CArithmeticType(), data_layout);
					uint64 limit = underlying.is_unsigned ? (target_width == 64 ? ~(uint64)0 :
						(uint64(1) << target_width) - 1) : (uint64(1) << (target_width - 1)) - 1;
					if (negative ? (underlying.is_unsigned || magnitude > limit + 1) : bits > limit)
						return Error("enumerator value is outside the underlying type range", DiagnosticStage::Semantic);
					value_type = underlying;
				}
				if (negative) { if (magnitude > negative_magnitude) negative_magnitude = magnitude; }
				else if (bits > maximum) maximum = bits;
				item.bits = bits;
				item.type = value_type;
				item.enum_id = enum_id;
				item.namespace_id = CurrentNamespace();
				item.scope_depth = scope_begins.Count();
				if (!enumerators.Append(item)) return Error("not enough memory while declaring enumerator");
				next_bits = bits + 1;
				next_type = value_type;
				overflow = !negative && bits == ~(uint64)0;
				if (!negative && !overflow) {
					next_type.integer_rank = IntegerRank::LongLong;
					next_type.is_unsigned = next_bits > ((uint64(1) << 63) - 1);
				}
				if (!Match(",")) break;
			}
			if (!Require("}", "expected '}' after enumerators")) return false;
			if (!enums[enum_id - 1].fixed_underlying) {
				bool fits = false;
				for (unsigned rank = (unsigned)IntegerRank::Int; !fits && rank <= (unsigned)IntegerRank::LongLong; rank++)
					for (unsigned sign = 0; !fits && sign < 2; sign++) {
						Type candidate;
						candidate.integer_rank = (IntegerRank)rank;
						candidate.is_unsigned = sign != 0;
						unsigned width = frontend_c_detail::IntegerTypeBits(candidate.CArithmeticType(), data_layout);
						uint64 limit = sign ? (width == 64 ? ~(uint64)0 : (uint64(1) << width) - 1) :
							(uint64(1) << (width - 1)) - 1;
						if (maximum <= limit && (!negative_magnitude || (!sign && negative_magnitude <= limit + 1))) {
							underlying = candidate;
							fits = true;
						}
					}
				if (!fits) return Error("enum values have no supported underlying integer type", DiagnosticStage::Semantic);
				enums[enum_id - 1].type.integer_rank = underlying.integer_rank;
				enums[enum_id - 1].type.is_unsigned = underlying.is_unsigned;
			}
			enums[enum_id - 1].defined = true;
			if (!name.getByteCount() && enumerators.Count() > first)
				enums[enum_id - 1].name = enumerators[first].name;
			for (stduint index = first; index < enumerators.Count(); index++) enumerators[index].type = enums[enum_id - 1].type;
			for (TypeAliasSymbol& alias : type_aliases)
				if (alias.type.kind == TypeKind::Enum && alias.type.enum_id == enum_id) {
					alias.type.integer_rank = underlying.integer_rank;
					alias.type.is_unsigned = underlying.is_unsigned;
				}
		}
		type = enums[enum_id - 1].type;
		while (Is("const") || Is("volatile")) {
			if (Match("const")) prefix_const = true;
			else { position++; prefix_volatile = true; }
		}
		type.is_const = prefix_const;
		type.is_volatile = prefix_volatile;
		return true;
	}
	if (Is("struct") || Is("class") || Is("union")) {
		bool is_const = type.is_const;
		bool is_volatile = type.is_volatile;
		if (!ParseRecordDefinition(type, specifiers, defer_unnamed_members)) return false;
		while (Is("const") || Is("volatile")) {
			if (Match("const")) is_const = true;
			else { position++; is_volatile = true; }
		}
		type.is_const = is_const;
		type.is_volatile = is_volatile;
		return true;
	}
	const frontend_c_preprocessor::Token* token = Current();
	if (specifiers && specifiers->is_packed)
		return Error("packed requires a record definition", DiagnosticStage::Semantic);
	if (token && token->kind == frontend_c_preprocessor::TokenKind::Identifier)
		for (stduint index = 0; index < active_template_parameters.Count(); index++) {
			const TemplateParameterSymbol& parameter = active_template_parameters.begin()[index];
			if (parameter.is_value || StrCompare(parameter.name.reference(), token->spelling.reference())) continue;
			bool prefix_const = type.is_const;
			bool prefix_volatile = type.is_volatile;
			position++;
			while (Is("const") || Is("volatile")) {
				if (Match("const")) prefix_const = true;
				else { position++; prefix_volatile = true; }
			}
			if (active_template_arguments.Count() == active_template_parameters.Count()) {
				if (parameter.is_pack)
					return Error("type parameter pack requires an expansion", DiagnosticStage::Semantic);
				type = active_template_arguments.begin()[index].type;
			}
			else {
				type.kind = TypeKind::TemplateParameter;
				type.template_parameter_id = parameter.id;
			}
			if (prefix_const) type.AddConst();
			if (prefix_volatile) type.AddVolatile();
			if (MatchScopeResolution()) {
				if (!has_typename)
					return Error("dependent qualified type name requires typename",
						DiagnosticStage::Parser);
				if (!type.IsRecord())
					return Error("qualified type name requires a class, struct, or union type",
						DiagnosticStage::Semantic);
				uni::String member_type;
				if (!ReadIdentifier(member_type,
					"expected type name after class, struct, or union qualifier")) return false;
				NameLookup member = LookupRecordName(member_type.reference(), type.record_id);
				if ((!AliasType(member) && member.kind != NameKind::Record) || !ResolveTypeAlias(member, type))
					return Error("class, struct, or union qualifier does not name a type alias",
						DiagnosticStage::Semantic);
			}
			else if (has_typename)
				return Error("typename requires a qualified type name", DiagnosticStage::Parser);
			return true;
		}
	if (token && token->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		stduint saved_position = position;
		bool prefix_const = type.is_const, prefix_volatile = type.is_volatile;
		uni::String template_name;
		if (ReadIdentifier(template_name, "expected template name") && Is("<")) {
			stdint template_index = FindRecordTemplate(template_name.reference(), CurrentNamespace());
			if (template_index >= 0) {
				uni::Vector<TemplateArgument> arguments;
				if (!ParseTemplateTypeArguments(arguments, &record_templates[(stduint)template_index].parameters)) return false;
				Type instantiated;
				if (!InstantiateRecordTemplate((stduint)template_index, arguments, instantiated)) return false;
				if (MatchScopeResolution()) {
					uni::String member_type;
					if (!ReadIdentifier(member_type, "expected type name after class template qualifier")) return false;
					NameLookup member = LookupRecordName(member_type.reference(), instantiated.record_id);
					if ((!AliasType(member) && member.kind != NameKind::Record) || !ResolveTypeAlias(member, type))
						return Error("class template qualifier does not name a type alias",
							DiagnosticStage::Semantic);
				}
				else type = instantiated;
				if (prefix_const) type.AddConst();
				if (prefix_volatile) type.AddVolatile();
				return true;
			}
			for (stduint alias_index = 0; alias_index < alias_templates.Count(); alias_index++) {
				const AliasTemplateSymbol& alias = alias_templates.begin()[alias_index];
				if (alias.namespace_id != CurrentNamespace() ||
					StrCompare(alias.source_name.reference(), template_name.reference()) ||
					(restrict_template_lookup && alias_index >= active_alias_template_lookup_limit)) continue;
				uni::Vector<TemplateArgument> arguments;
				if (!ParseTemplateTypeArguments(arguments, &alias.parameters) ||
					!ParseAliasTemplate(alias_index, arguments, type)) return false;
				if (prefix_const) type.AddConst();
				if (prefix_volatile) type.AddVolatile();
				return true;
			}
		}
		position = saved_position;
	}
	QualifiedName name;
	if (!ReadQualifiedName(name)) return false;
	NameLookup found = LookupQualifiedName(name);
	if (Is("<")) {
		stdint template_index = FindRecordTemplate(name.source_name.reference(), name.namespace_id);
		if (template_index < 0 && !name.explicitly_qualified) {
			stduint enclosing = CurrentNamespace();
			while (template_index < 0 && enclosing) {
				enclosing = namespaces[enclosing].parent;
				template_index = FindRecordTemplate(name.source_name.reference(), enclosing);
			}
		}
		if (template_index >= 0) {
			uni::Vector<TemplateArgument> arguments;
			if (!ParseTemplateTypeArguments(arguments, &record_templates[(stduint)template_index].parameters)) return false;
			if (arguments.Count() != record_templates[template_index].parameters.Count())
				return Error("class template argument count does not match its parameters",
					DiagnosticStage::Semantic);
			bool is_const = type.is_const, is_volatile = type.is_volatile;
			if (!InstantiateRecordTemplate((stduint)template_index, arguments, type)) return false;
			if (is_const) type.AddConst();
			if (is_volatile) type.AddVolatile();
			return true;
		}
		for (stduint alias_index = 0; alias_index < alias_templates.Count(); alias_index++) {
			const AliasTemplateSymbol& alias = alias_templates.begin()[alias_index];
			bool namespace_match = alias.namespace_id == name.namespace_id;
			if (!name.explicitly_qualified && !namespace_match) {
				stduint enclosing = CurrentNamespace();
				while (enclosing && enclosing != alias.namespace_id)
					enclosing = namespaces[enclosing].parent;
				namespace_match = enclosing == alias.namespace_id;
			}
			if (!namespace_match || StrCompare(alias.source_name.reference(), name.source_name.reference()) ||
				(restrict_template_lookup && alias_index >= active_alias_template_lookup_limit)) continue;
			uni::Vector<TemplateArgument> arguments;
			if (!ParseTemplateTypeArguments(arguments, &alias.parameters)) return false;
			bool is_const = type.is_const, is_volatile = type.is_volatile;
			if (!ParseAliasTemplate(alias_index, arguments, type)) return false;
			if (is_const) type.AddConst();
			if (is_volatile) type.AddVolatile();
			return true;
		}
	}
	if (!Is("<")) {
		stdint template_index = FindRecordTemplate(name.source_name.reference(), name.namespace_id);
		if (template_index < 0 && !name.explicitly_qualified) {
			stduint enclosing = CurrentNamespace();
			while (template_index < 0 && enclosing) {
				enclosing = namespaces[enclosing].parent;
				template_index = FindRecordTemplate(name.source_name.reference(), enclosing);
			}
		}
		if (template_index >= 0) {
			type.kind = TypeKind::Record;
			type.deduction_template_id = (stduint)template_index + 1;
			return true;
		}
	}
	if (found.kind == NameKind::Ambiguous)
		return Error("ambiguous type name", DiagnosticStage::Semantic);
	if (found.kind == NameKind::LookupFailure)
		return Error("not enough memory while looking up type", DiagnosticStage::Semantic);
	bool is_const = type.is_const;
	bool is_volatile = type.is_volatile;
	if (AliasType(found)) {
		if (!ResolveTypeAlias(found, type)) return false;
		if (!name.explicitly_qualified)
			for (RecordSymbol& record : records)
				if (record.being_defined && !record.referenced_aliases.Append(name.source_name))
					return Error("not enough memory while recording member type name");
	}
	else if (found.kind == NameKind::Record) {
		if (!ResolveTypeAlias(found, type)) return false;
	}
	else return Error("unknown type name", DiagnosticStage::Semantic);
	while (Is("const") || Is("volatile")) {
		if (Match("const")) is_const = true;
		else { position++; is_volatile = true; }
	}
	if (is_const) type.AddConst();
	if (is_volatile) type.AddVolatile();
	return true;
}

stduint Parser::InternFunctionType(const FunctionType& signature) {
	FunctionType normalized = signature;
	for (Type& parameter : normalized.parameter_types) {
		if (parameter.IsReference()) continue;
		parameter.RemoveTopLevelCV();
	}
	for (stduint index = 0; index < function_types.Count(); index++) {
		const FunctionType& previous = function_types[index];
		if (previous.is_variadic != normalized.is_variadic ||
			previous.is_const_member != normalized.is_const_member ||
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
	uni::String& name, stduint& owner_record_id, OperatorKind& operator_kind,
	bool allow_unnamed, unsigned depth, bool allow_initializer,
	bool allow_incomplete_array) {
	if (depth >= 128) return Error("declarator nesting is too deep");
	uni::Vector<DeclaratorLayer> pointers;
	while (Is("*") || Is("&") || Is("&&")) {
		if (Match("&&"))
			return Error("rvalue reference declarators are not supported", DiagnosticStage::Semantic);
		DeclaratorLayer pointer;
		pointer.type.kind = Match("&") ? TypeLayerKind::LValueReference : TypeLayerKind::Pointer;
		if (pointer.type.kind == TypeLayerKind::Pointer) {
			position++;
			while (Is("const") || Is("volatile")) {
				if (Match("const")) pointer.type.is_const = true;
				else { position++; pointer.type.is_volatile = true; }
			}
		}
		if (!pointers.Append(pointer))
			return Error("not enough memory while parsing pointer or reference type",
				DiagnosticStage::Semantic);
	}
	bool grouped = false;
	if (Is("(")) {
		stduint opening = position;
		position++;
		grouped = !allow_unnamed || Is("*") || Is("(") || Is("&") ||
			(Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier && !IsTypeStart());
		if (grouped) {
			if (!ParseDeclaratorLayers(layers, name, owner_record_id, operator_kind, allow_unnamed, depth + 1,
				false, allow_incomplete_array) ||
				!Require(")", "expected ')' after parenthesized declarator")) return false;
		}
		else position = opening;
	}
	const frontend_c_preprocessor::Token* token = Current();
	if (!grouped && token && token->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		QualifiedName qualified;
		if (!ReadQualifiedName(qualified, true)) return false;
		if (qualified.explicitly_qualified) {
			if (current_method_owner || scope_begins.Count() || !qualified.owner_record_id)
				return Error("qualified declarator requires an out-of-class member definition", DiagnosticStage::Semantic);
			owner_record_id = qualified.owner_record_id;
			current_method_owner = owner_record_id;
		}
		name = qualified.source_name;
		operator_kind = qualified.operator_kind;
	}
	else if (!grouped && !allow_unnamed) return Error("expected declarator name");
	while (Is("[") || Is("(")) {
		if (allow_initializer && Is("(") && !layers.Count() && name.getByteCount()) {
			stduint opening = position++;
			bool parameter = Is(")") || Is("...") || IsTypeStart();
			position = opening;
			if (!parameter) break;
		}
		DeclaratorLayer suffix;
		if (Match("[")) {
			suffix.type.kind = TypeLayerKind::Array;
			if (!Is("]")) {
				Value bound;
				ConstantValue count;
				if (!ParseConstantInitializer(Type(), bound, count, true, true)) return false;
				suffix.type.array_count = (stduint)count.bits;
			}
			else if (!allow_unnamed && !allow_incomplete_array)
				return Error("unspecified array bounds are only supported in parameters", DiagnosticStage::Semantic);
			if (!Require("]", "expected ']' after array bound")) return false;
		}
		else {
			suffix.type.kind = TypeLayerKind::Function;
			FunctionType signature;
			if (!ParseParameters(suffix.parameter_names, suffix.parameter_types,
				suffix.parameter_defaults, signature.is_variadic, depth + 1)) return false;
			signature.is_const_member = Match("const");
			if (Is("const")) return Error("duplicate member function const qualifier");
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
	bool allow_unnamed, unsigned depth, bool allow_initializer, bool allow_incomplete_array) {
	declaration = Declarator();
	struct DeclaratorScope {
		stduint& owner;
		stduint previous;
		DeclaratorScope(stduint& value) : owner(value), previous(value) {}
		~DeclaratorScope() { owner = previous; }
	} declarator_scope(current_method_owner);
	// Collect layers from the declared name outward, then apply them to the base in reverse.
	uni::Vector<DeclaratorLayer> layers;
	if (!ParseDeclaratorLayers(layers, declaration.name, declaration.owner_record_id, declaration.operator_kind, allow_unnamed, depth,
		allow_initializer && base_type.IsRecord(), allow_incomplete_array)) return false;
	if (layers.Count() > 128 || base_type.layers.Count() > 128 - layers.Count())
		return Error("declared type has too many derived layers", DiagnosticStage::Semantic);
	declaration.type = base_type;
	for (stduint index = layers.Count(); index; index--) {
		const DeclaratorLayer& layer = layers[index - 1];
		if (declaration.type.IsReference() && layer.type.kind != TypeLayerKind::Function &&
			layer.type.kind != TypeLayerKind::LValueReference)
			return Error("cannot form a pointer or array to a reference",
				DiagnosticStage::Semantic);
		if (layer.type.kind == TypeLayerKind::LValueReference) {
			// C++17 [dcl.ref]: references introduced through aliases collapse to a single lvalue reference.
			if (declaration.type.IsReference()) {
				if (index < layers.Count() && layers[index].type.kind == TypeLayerKind::LValueReference)
					return Error("duplicate reference declarator", DiagnosticStage::Semantic);
				continue;
			}
			if (declaration.type.IsVoid()) return Error("cannot form a reference to void", DiagnosticStage::Semantic);
			if (declaration.type.IsFunction())
				return Error("references to functions are not supported", DiagnosticStage::Semantic);
		}
		if (layer.type.kind == TypeLayerKind::Function &&
			(declaration.type.IsArray() || declaration.type.IsFunction()))
			return Error("function cannot return an array or function type", DiagnosticStage::Semantic);
		if (layer.type.kind == TypeLayerKind::Function &&
			function_types[layer.type.function_type_id - 1].is_const_member &&
			(index != 1 || !current_method_owner || !declaration.name.getByteCount()))
			return Error("trailing const requires a non-static member function", DiagnosticStage::Semantic);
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
		declaration.parameter_defaults = layers[0].parameter_defaults;
	}
	if (declaration.operator_kind != OperatorKind::None &&
		(!declaration.type.IsFunction() || !declaration.has_parameter_list))
		return Error("operator name requires a function declarator", DiagnosticStage::Semantic);
	if (declaration.operator_kind != OperatorKind::None &&
		(allow_unnamed || !current_method_owner || scope_begins.Count()))
		return Error("operator requires a non-static member function", DiagnosticStage::Semantic);
	for (stduint index = 0; index < layers.Count(); index++)
		for (stduint argument : layers[index].parameter_defaults)
			if (argument && (index || !declaration.type.IsFunction() || !declaration.name.getByteCount()))
				return Error("default arguments require a function declaration, not a function type", DiagnosticStage::Semantic);
	if (declaration.type.deduction_template_id && !allow_unnamed) {
		if (declaration.type.layers.Count())
			return Error("class template argument deduction requires a plain object declarator", DiagnosticStage::Semantic);
		Type deduced = declaration.type;
		if (!InstantiateRecordTemplate(deduced.deduction_template_id - 1, deduced)) return false;
		if (declaration.type.is_const) deduced.AddConst();
		if (declaration.type.is_volatile) deduced.AddVolatile();
		declaration.type = deduced;
	}
	return true;
}

bool Parser::ParseParameters(uni::Vector<uni::String>& names,
	uni::Vector<Type>& types, uni::Vector<stduint>& defaults, bool& is_variadic, unsigned depth) {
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
			bool pack_expansion = Match("...");
			if (!ParseDeclarator(base_type, declaration, true, depth)) return false;
			if (Match("...")) {
				if (pack_expansion) return Error("duplicate function parameter pack ellipsis");
				pack_expansion = true;
			}
			if (pack_expansion) {
				stduint id = declaration.type.template_parameter_id;
				if (declaration.type.kind != TypeKind::TemplateParameter || !id ||
					id > active_template_parameters.Count() || !active_template_parameters[id - 1].is_pack)
					return Error("function parameter pack must expand a type parameter pack", DiagnosticStage::Semantic);
				declaration.type.is_pack_expansion = true;
			}
			else if (declaration.type.kind == TypeKind::TemplateParameter && declaration.type.template_parameter_id &&
				active_template_parameters[declaration.type.template_parameter_id - 1].is_pack)
				return Error("type parameter pack requires an expansion", DiagnosticStage::Semantic);
			for (stduint argument : declaration.parameter_defaults)
				if (argument) return Error("default arguments are not allowed in a function parameter type", DiagnosticStage::Semantic);
			Type type = declaration.type;
			const uni::String& name = declaration.name;
			if (type.IsVoid()) {
				if (types.Count() || name.getByteCount() || type.is_const || type.is_volatile || !Is(")"))
					return Error("void must be the only parameter");
				return Require(")", "expected ')' after void parameter");
			}
			if (type.IsReference()) {
				Type referred;
				if (!type.RemoveReference(referred) ||
					(referred.kind != TypeKind::TemplateParameter &&
					!(referred.IsRecord() && referred.record_id == current_method_owner) &&
					(!TypeSizeBits(referred) || !TypeAlignmentBytes(referred))))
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
			stduint argument_id = 0;
			if (Match("=")) {
				if (pack_expansion) return Error("function parameter pack cannot have a default argument", DiagnosticStage::Semantic);
				if (active_template_parameters.Count() &&
					active_template_arguments.Count() != active_template_parameters.Count())
					return Error("function template default arguments are not supported", DiagnosticStage::Semantic);
				DefaultArgument argument;
				argument.begin = position;
				argument.owner_record_id = current_method_owner;
				argument.parameter_type = type;
				argument.declaration_locals = locals;
				argument.declaration_scopes = scope_begins;
				argument.declaration_namespaces = namespace_stack;
				// C++17 [dcl.fct.default]: class defaults are complete-class contexts.
				while (Current() && !Is(",") && !Is(")")) {
					if (Is("(") || Is("[") || Is("{")) {
						if (!SkipBalancedGroup()) return false;
					}
					else if (Is(";") || Is("}") || Is("]")) return Error("invalid default argument expression");
					else position++;
				}
				argument.end = position;
				if (argument.begin == argument.end) return Error("expected expression after default argument '='");
				if (!default_arguments.Append(argument)) return Error("not enough memory for default argument");
				argument_id = default_arguments.Count();
				if ((!current_method_owner || !records[current_method_owner - 1].being_defined) &&
					!AnalyzeDefaultArgument(argument_id)) return false;
			}
			if (!defaults.Append(argument_id)) return Error("not enough memory for parameter defaults");
			if (pack_expansion && !Is(")"))
				return Error("function parameter packs must be last in this parameter list", DiagnosticStage::Semantic);
			if (Is("...")) continue;
			if (!Match(",")) break;
		}
		return Require(")", "expected ')' after parameters");
	}();
	LeaveScope();
	return parsed;
}

bool Parser::RegisterDefaultArguments(Declarator& declaration, stduint symbol_index) {
	if (declaration.default_binding) return true;
	const FunctionType* signature = FunctionSignature(declaration.type);
	if (!signature) return Error("invalid default argument signature", DiagnosticStage::Semantic);
	if (declaration.operator_kind != OperatorKind::None)
		for (stduint argument : declaration.parameter_defaults)
			if (argument) return Error("operator cannot have a default argument", DiagnosticStage::Semantic);
	stduint scope = symbols[symbol_index].owner_record_id || !scope_begins.Count() ?
		0 : scope_begins[scope_begins.Count() - 1].identity;
	stduint binding_id = 0;
	for (stduint index = 0; index < default_bindings.Count(); index++)
		if (default_bindings[index].symbol_index == symbol_index && default_bindings[index].scope_identity == scope)
			binding_id = index + 1;
	DefaultArgumentBinding binding;
	if (binding_id) binding = default_bindings[binding_id - 1];
	else {
		binding.symbol_index = symbol_index;
		binding.scope_identity = scope;
		for (stduint index = 0; index < signature->parameter_types.Count(); index++)
			if (!binding.arguments.Append(0)) return Error("not enough memory for default argument binding");
	}
	bool was_default_constructor = binding.arguments.Count() && binding.arguments[0];
	for (stduint index = 0; index < declaration.parameter_defaults.Count(); index++) {
		stduint argument = declaration.parameter_defaults[index];
		if (!argument) continue;
		if (binding.arguments[index]) return Error("redefinition of default argument", DiagnosticStage::Semantic);
		binding.arguments[index] = argument;
	}
	bool preceding_default = false;
	for (stduint argument : binding.arguments) {
		if (preceding_default && !argument)
			return Error("parameter following a default argument requires a default argument", DiagnosticStage::Semantic);
		preceding_default = argument != 0;
	}
	// C++17 [dcl.fct.default]: an out-of-class default cannot create a default constructor.
	if (binding_id && declaration.function_kind == FunctionKind::Constructor &&
		!was_default_constructor && binding.arguments.Count() && binding.arguments[0])
		return Error("out-of-class default argument cannot create a default constructor", DiagnosticStage::Semantic);
	if (binding_id) default_bindings[binding_id - 1] = binding;
	else {
		if (!default_bindings.Append(binding)) return Error("not enough memory for default argument binding");
		binding_id = default_bindings.Count();
	}
	declaration.default_binding = binding_id;
	if (!scope) symbols[symbol_index].default_binding = binding_id;
	return true;
}

stduint Parser::FindDefaultBinding(stduint symbol_index, bool namespace_only) const {
	if (symbol_index >= symbols.Count()) return 0;
	if (!namespace_only && !symbols.begin()[symbol_index].owner_record_id)
		for (stduint index = locals.Count(); index; index--)
			if (locals.begin()[index - 1].function_index == symbol_index + 1)
				return locals.begin()[index - 1].default_binding;
	return symbols.begin()[symbol_index].default_binding;
}

bool Parser::HasDefaultArguments(stduint symbol_index, stduint supplied, bool namespace_only) const {
	stduint binding = FindDefaultBinding(symbol_index, namespace_only);
	if (!binding || binding > default_bindings.Count()) return false;
	const uni::Vector<stduint>& arguments = default_bindings.begin()[binding - 1].arguments;
	for (stduint index = supplied; index < arguments.Count(); index++)
		if (!arguments.begin()[index]) return false;
	return true;
}

bool Parser::AddSymbol(const uni::String& name, const Type& type,
	stduint& symbol_index, bool namespace_visible,
	const DeclarationSpecifiers& specifiers, FunctionKind function_kind, OperatorKind operator_kind) {
	if (specifiers.alignment)
		return Error("alignb requires an object or record definition", DiagnosticStage::Semantic);
	if ((specifiers.is_virtual || specifiers.is_override || specifiers.is_final ||
		specifiers.is_pure_virtual) && !current_method_owner)
		return Error("virtual function specifiers require a member function", DiagnosticStage::Semantic);
	if ((specifiers.is_virtual || specifiers.is_pure_virtual) && specifiers.is_static)
		return Error("virtual cannot be combined with static", DiagnosticStage::Semantic);
	if (specifiers.is_pure_virtual && specifiers.is_deleted)
		return Error("pure virtual function cannot be deleted", DiagnosticStage::Semantic);
	if (current_method_owner && LookupRecordName(name.reference(), current_method_owner).kind == NameKind::RecordTypeAlias)
		return Error("member function conflicts with a class type alias", DiagnosticStage::Semantic);
	Type return_type;
	const FunctionType* signature = FunctionSignature(type);
	if (!signature || !type.RemoveFunction(return_type)) return Error("invalid function type", DiagnosticStage::Semantic);
	if (operator_kind != OperatorKind::None) {
		if (!current_method_owner || specifiers.is_static)
			return Error("operator requires a non-static member function", DiagnosticStage::Semantic);
		stduint arity = signature->parameter_types.Count();
		bool valid_arity = false;
		for (const OperatorDefinition& definition : operator_definitions)
			if (definition.kind == operator_kind)
				valid_arity = (arity == 0 && definition.unary_encoding) || (arity == 1 && definition.binary_encoding);
		if (!valid_arity || signature->is_variadic)
			return Error("invalid operator parameter count or variadic declaration", DiagnosticStage::Semantic);
	}
	if (signature->is_const_member && (!current_method_owner || specifiers.is_static))
		return Error("trailing const requires a non-static member function", DiagnosticStage::Semantic);
	const uni::Vector<Type>& parameter_types = signature->parameter_types;
	if (return_type.IsRecord() && !specifiers.is_deleted && records[return_type.record_id - 1].complete &&
		!CheckTrivialRecordCopy(return_type)) return false;
	if (return_type.IsVaList() && !specifiers.is_deleted) return Error("para_list cannot be returned by value", DiagnosticStage::Semantic);
	for (const Type& type : parameter_types)
		if (type.IsRecord() && !type.IsReference() && !specifiers.is_deleted)
			return Error("record parameters are not supported", DiagnosticStage::Semantic);
	stduint namespace_id = CurrentNamespace();
	LanguageLinkage linkage = current_method_owner ? LanguageLinkage::Cpp : current_linkage;
	if (!current_method_owner &&
		LookupDirectName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("function conflicts with typedef name", DiagnosticStage::Semantic);
	if (!current_method_owner && LookupDirectName(name.reference(), namespace_id).kind == NameKind::Enumerator)
		return Error("function conflicts with enumerator", DiagnosticStage::Semantic);
	if (!current_method_owner && (FindObject(name.reference(), namespace_id, true) >= 0 ||
		FindNamespace(name.reference(), namespace_id) >= 0))
		return Error("function conflicts with another declaration", DiagnosticStage::Semantic);
	for (stduint index = symbols.Count(); index; index--) {
		FunctionSymbol& previous = symbols[index - 1];
		if (previous.is_template_instance) continue;
		if (previous.namespace_id != namespace_id ||
			previous.owner_record_id != current_method_owner ||
			StrCompare(previous.source_name.reference(), name.reference())) continue;
		if (previous.language_linkage != linkage && (current_method_owner || specifiers.explicit_language_linkage))
			return Error("conflicting language linkage for function declaration",
				DiagnosticStage::Semantic);
		linkage = previous.language_linkage;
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
			if (specifiers.is_deleted)
				return Error("deleted definition must be the first declaration of the function", DiagnosticStage::Semantic);
			if (previous.function_kind != function_kind) {
				bool special_member_pair =
					(previous.function_kind == FunctionKind::Constructor && function_kind == FunctionKind::Destructor) ||
					(previous.function_kind == FunctionKind::Destructor && function_kind == FunctionKind::Constructor);
				if (!special_member_pair) return Error("conflicting function kind", DiagnosticStage::Semantic);
				continue;
			}
			// C++17 [dcl.constexpr]: every declaration must carry the same constexpr specifier.
			if (previous.is_constexpr != specifiers.is_constexpr)
				return Error("conflicting constexpr function declaration", DiagnosticStage::Semantic);
			if (namespace_visible) previous.namespace_visible = true;
			previous.is_inline = previous.is_inline || specifiers.is_inline || specifiers.is_constexpr;
			previous.is_virtual = previous.is_virtual || specifiers.is_virtual || specifiers.is_override;
			previous.is_pure_virtual = previous.is_pure_virtual || specifiers.is_pure_virtual;
			previous.is_override = previous.is_override || specifiers.is_override;
			previous.is_final = previous.is_final || specifiers.is_final;
			symbol_index = index - 1;
			return true;
		}
		Type previous_return, current_return;
		if (previous.has_deduced_auto_return && previous.type.RemoveFunction(previous_return) &&
			type.RemoveFunction(current_return) && current_return.kind == TypeKind::AutoReturn &&
			previous.type.layers.begin()[previous.type.layers.Count() - 1].function_type_id ==
				type.layers.begin()[type.layers.Count() - 1].function_type_id) {
			if (namespace_visible) previous.namespace_visible = true;
			symbol_index = index - 1;
			return true;
		}
		const FunctionType* previous_signature = FunctionSignature(previous.type);
		if (previous_signature && previous.type.layers.begin()[previous.type.layers.Count() - 1].function_type_id ==
			type.layers.begin()[type.layers.Count() - 1].function_type_id)
			return Error("function declarations differ only in return type", DiagnosticStage::Semantic);
		if (linkage == LanguageLinkage::C ||
			previous.language_linkage == LanguageLinkage::C)
			return Error("conflicting function declaration", DiagnosticStage::Semantic);
	}

	FunctionSymbol symbol;
	symbol.source_name = name;
	symbol.operator_kind = operator_kind;
	symbol.language_linkage = linkage;
	symbol.name_mangle_style = current_method_owner ? NameMangleStyle::Itanium :
		linkage == LanguageLinkage::C ?
		NameMangleStyle::None : !namespace_id &&
		!StrCompare(name.reference(), "main") ?
		NameMangleStyle::None : NameMangleStyle::Itanium;
	symbol.type = type;
	symbol.is_deleted = specifiers.is_deleted;
	symbol.is_defined = specifiers.is_deleted;
	symbol.function_kind = function_kind;
	symbol.namespace_id = namespace_id;
	symbol.is_static = specifiers.is_static && !current_method_owner;
	symbol.is_static_member = specifiers.is_static && current_method_owner;
	symbol.is_inline = specifiers.is_inline || specifiers.is_constexpr || specifiers.is_deleted;
	symbol.is_constexpr = specifiers.is_constexpr;
	symbol.is_virtual = specifiers.is_virtual || specifiers.is_override || specifiers.is_pure_virtual;
	symbol.is_pure_virtual = specifiers.is_pure_virtual;
	symbol.is_override = specifiers.is_override;
	symbol.is_final = specifiers.is_final;
	if (!namespace_id && !current_method_owner && !StrCompare(name.reference(), "main")) {
		if (symbol.is_constexpr) return Error("main cannot be constexpr", DiagnosticStage::Semantic);
		if (symbol.is_deleted) return Error("main cannot be deleted", DiagnosticStage::Semantic);
	}
	symbol.owner_record_id = current_method_owner;
	if (current_method_owner)
		symbol.access = records.begin()[current_method_owner - 1].kind == RecordKind::Class ?
			MemberAccess::Private : MemberAccess::Public;
	symbol.namespace_visible = namespace_visible;
	if (!BuildFunctionLinkageName(symbol.source_name, *signature,
		symbol.name_mangle_style, namespaces, symbol.namespace_id,
		records, enums, function_types, symbol.owner_record_id,
		symbol.linkage_name, function_kind, operator_kind))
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

bool Parser::BuildVTableName(stduint record_id, uni::String& name) {
	if (!record_id || record_id > records.Count()) return false;
	Type type;
	type.kind = TypeKind::Record;
	type.record_id = record_id;
	name = "_ZTV";
	uni::Vector<uni::String> substitutions;
	return AppendItaniumType(type, records, enums, namespaces, function_types,
		name, &substitutions);
}

bool Parser::AddObject(const uni::String& name, const Type& type,
	stdsint initializer, const uni::String& initializer_symbol,
	stduint& object_index, stdsint initializer_high,
	const DeclarationSpecifiers& specifiers, bool namespace_visible, stduint namespace_id) {
	if (type.IsVoid() || type.IsFunction())
		return Error("object declaration requires an object type", DiagnosticStage::Semantic);
	if (!specifiers.is_extern && !CheckObjectType(type)) return false;
	if (!specifiers.is_extern && !CheckObjectMaterialization(type)) return false;
	if (!specifiers.is_extern) {
		Type materialized = type;
		while (materialized.IsArray())
			if (!materialized.RemoveArray(materialized)) return false;
		if (materialized.IsRecord() && records[materialized.record_id - 1].has_virtual_functions)
			return Error("namespace-scope polymorphic objects are not supported yet",
				DiagnosticStage::Semantic);
	}
	if (type.IsReference())
		return Error("namespace-scope references are not supported",
			DiagnosticStage::Semantic);
	if (namespace_id == stduint(-1)) namespace_id = CurrentNamespace();
	if (LookupDirectName(name.reference(), namespace_id).kind == NameKind::TypeAlias)
		return Error("object conflicts with typedef name", DiagnosticStage::Semantic);
	if (LookupDirectName(name.reference(), namespace_id).kind == NameKind::Enumerator)
		return Error("object conflicts with enumerator", DiagnosticStage::Semantic);
	stdint previous_index = FindObject(name.reference(), namespace_id, true);
	if (previous_index >= 0) {
		ObjectSymbol& previous = objects[(stduint)previous_index];
		if (specifiers.explicit_language_linkage && previous.language_linkage != current_linkage)
			return Error("conflicting language linkage for object declaration", DiagnosticStage::Semantic);
		Type previous_type = previous.type, requested_type = type;
		if (previous_type.IsArray() && requested_type.IsArray() &&
			previous_type.layers.Count() == requested_type.layers.Count()) {
			stduint outer = previous_type.layers.Count() - 1;
			if (!previous_type.layers[outer].array_count || !requested_type.layers[outer].array_count)
				previous_type.layers[outer].array_count = requested_type.layers[outer].array_count = 0;
		}
		if (!previous_type.IsSame(requested_type))
			return Error("conflicting object declaration types", DiagnosticStage::Semantic);
		if (specifiers.is_static && !previous.is_static)
			return Error("conflicting static object declaration", DiagnosticStage::Semantic);
		if (previous.type.IsArray() && !previous.type.layers[previous.type.layers.Count() - 1].array_count)
			previous.type = type;
		if (specifiers.alignment && specifiers.alignment < TypeAlignmentBytes(type))
			return Error("alignb cannot reduce object alignment", DiagnosticStage::Semantic);
		if (specifiers.alignment > previous.alignment) previous.alignment = specifiers.alignment;
		if (namespace_visible) previous.namespace_visible = true;
		object_index = (stduint)previous_index;
		return true;
	}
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
	symbol.namespace_visible = namespace_visible;
	symbol.alignment = specifiers.alignment ? specifiers.alignment : TypeAlignmentBytes(type);
	if (symbol.alignment < TypeAlignmentBytes(type))
		return Error("alignb cannot reduce object alignment", DiagnosticStage::Semantic);
	// Namespace constexpr objects have internal linkage unless explicitly made external.
	symbol.is_static = specifiers.is_static || (specifiers.is_constexpr && !specifiers.is_extern);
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
		if (types.begin()[index].IsReference() || types.begin()[index].IsVaList()) {
			Type referred;
			if (types.begin()[index].IsVaList()) referred = types.begin()[index];
			else if (!types.begin()[index].RemoveReference(referred))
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
		if (types.begin()[index].IsReference() || types.begin()[index].IsVaList()) continue;
		ExpressionReference address;
		if (!DeclareLocal(names.begin()[index], types.begin()[index], address))
			return false;
		Value source;
		source.type = ABIType(types.begin()[index]);
		source.value = function.parameters[index + parameter_offset].value;
		source.valid = true;
		// Restore enum identity after receiving its widened ABI representation.
		if (types.begin()[index].kind == TypeKind::Enum && types.begin()[index].IsInteger() &&
			!ConvertInteger(source, types.begin()[index])) return false;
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
	bool deduced_auto_return = return_type.kind == TypeKind::AutoReturn;
	DeclarationSpecifiers specifiers = declaration.specifiers;
	if (Match("=")) {
		if (!Require("delete", "expected delete after '=' in function definition")) return false;
		if (!Is(";")) return Error("expected ';' after deleted function definition");
		specifiers.is_deleted = true;
	}
	bool definition = Is("{") || (declaration.function_kind == FunctionKind::Constructor && Is(":"));
	if (!definition && !Is(";") && !Is(",")) return Error("expected ';', ',' or function body");
	if (deduced_auto_return && !definition && !specifiers.is_deleted)
		return Error("auto return type requires a function definition", DiagnosticStage::Semantic);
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
		specifiers, declaration.function_kind, declaration.operator_kind)) return false;
	if (symbol_index >= symbols.Count() || !symbols[symbol_index].type.IsSame(type))
		return Error("invalid instantiated function signature", DiagnosticStage::Semantic);
	Declarator registered = declaration;
	if (active_template_instance_symbol == stduint(-1) &&
		!RegisterDefaultArguments(registered, symbol_index)) return false;
	if (!definition) return true;
	struct FunctionExpressionContext {
		bool& default_context;
		bool& unevaluated_context;
		bool& auto_context;
		bool& deduction_context;
		bool saved_default;
		bool saved_unevaluated;
		bool saved_auto;
		bool saved_deduction;
		FunctionExpressionContext(bool& defaults, bool& unevaluated, bool& automatic, bool& deduction) :
			default_context(defaults), unevaluated_context(unevaluated),
			auto_context(automatic), deduction_context(deduction),
			saved_default(defaults), saved_unevaluated(unevaluated),
			saved_auto(automatic), saved_deduction(deduction) {
			default_context = unevaluated_context = false;
		}
		~FunctionExpressionContext() {
			default_context = saved_default;
			unevaluated_context = saved_unevaluated;
			auto_context = saved_auto;
			deduction_context = saved_deduction;
		}
	} expression_context(analyzing_default_argument, unevaluated_operand,
		current_function_auto_return, current_auto_return_deduced);
	if (symbols[symbol_index].is_deleted)
		return Error("cannot define a deleted function", DiagnosticStage::Semantic);
	if (symbols[symbol_index].is_defined)
		return Error("redefinition of function", DiagnosticStage::Semantic);
	symbols[symbol_index].is_defined = true;
	function = AnalyzedFunction();
	function.symbol_index = symbol_index;
	loop_depth = 0;
	switch_depth = 0;
	switch_types.Clear();
	current_return_type = return_type;
	current_function_auto_return = deduced_auto_return;
	current_auto_return_deduced = false;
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
		if (FunctionSignature(symbols[symbol_index].type)->is_const_member) this_type.AddConst();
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
	if (!BindParameters(declaration.parameter_names, declaration.parameter_types)) return false;
	if (declaration.function_kind == FunctionKind::Constructor &&
		!ParseConstructorInitializers(active_method_owner)) return false;
	if (!ParseBlock(false)) return false;
	if (deduced_auto_return) {
		if (!current_auto_return_deduced)
			return Error("auto return type cannot be deduced without a return value", DiagnosticStage::Semantic);
		Type resolved_type = current_return_type;
		TypeLayer function_layer = type.layers.begin()[type.layers.Count() - 1];
		if (!resolved_type.layers.Append(function_layer))
			return Error("not enough memory while completing auto return type", DiagnosticStage::Semantic);
		if (!symbols[symbol_index].type.IsSame(resolved_type)) {
			symbols[symbol_index].type = resolved_type;
			symbols[symbol_index].has_deduced_auto_return = true;
		}
	}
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
	Value inferred_value;
	ConstantValue inferred_constant;
	bool inferred = type.kind == TypeKind::AutoReturn;
	if (inferred) {
		if (type.layers.Count()) return Error("auto object deduction currently requires a plain declarator", DiagnosticStage::Semantic);
		if (!Match("=")) return Error("auto object requires an expression initializer", DiagnosticStage::Semantic);
		if (!ParseConstantInitializer(type, inferred_value, inferred_constant, true, false, false, true,
			false, !declaration.specifiers.is_constexpr)) return false;
		Type resolved = inferred_value.type;
		resolved.RemoveTopLevelCV();
		if (type.IsConst()) resolved.AddConst();
		if (type.IsVolatile()) resolved.AddVolatile();
		type = resolved;
	}
	if (!ApplyConstexprObject(type, declaration.specifiers)) return false;
	bool declaration_only = !inferred && declaration.specifiers.is_extern && !Is("=") && !Is("{") && !Is("(");
	if (declaration_only && declaration.specifiers.is_constexpr)
		return Error("constexpr object requires an initializer", DiagnosticStage::Semantic);
	const uni::String& current_name = declaration.name;
	stduint object_index;
	uni::String no_symbol;
	if (!AddObject(current_name, type, 0, no_symbol, object_index, 0,
		declaration.specifiers)) return false;
	if (declaration_only) return true;
	if (objects[object_index].is_defined)
		return Error("redefinition of global object", DiagnosticStage::Semantic);
	type = objects[object_index].type;
	if (!CheckObjectType(type)) return false;
	if (objects[object_index].alignment < TypeAlignmentBytes(type))
		objects[object_index].alignment = TypeAlignmentBytes(type);
	objects[object_index].is_constexpr = declaration.specifiers.is_constexpr;
	stdsint initializer = 0, initializer_high = 0;
	uni::String initializer_symbol;
	uni::Vector<clover::GlobalInitializerFragment> initializer_fragments;
	ConstantValue constexpr_value;
	if (inferred) {
		constexpr_value = inferred_constant;
		if (type.IsRecord()) {
			if (!AppendConstantAggregateFragments(constexpr_value, initializer_fragments)) return false;
		}
		else {
			initializer = (stdsint)constexpr_value.bits;
			initializer_high = (stdsint)constexpr_value.high_bits;
			initializer_symbol = constexpr_value.symbol;
		}
	}
	bool has_initializer = inferred || Match("=");
	if (type.IsArray() && has_initializer && !Is("{"))
		return Error("array initialization is not supported yet",
			DiagnosticStage::Semantic);
	if (!inferred && (type.IsRecord() || type.IsArray())) {
		bool list_initializer = Is("{") || Is("(");
		if (list_initializer || has_initializer ||
			RequiresConstruction(type)) {
			{
				if (!function.blocks.Count()) {
					AnalyzedBlock root;
					if (!function.blocks.Append(root)) return Error("not enough memory for global initializer");
					current_block = 0;
				}
				AnalyzedNode address;
				address.kind = SyntaxKind::GlobalAddr;
				address.source_token = position;
				address.source_type = type;
				address.name = objects[object_index].linkage_name;
				address.type = clover::Type::Ptr;
				address.has_result = true;
				address.result = NewValue(clover::Type::Ptr);
				if (!CurrentBlock().nodes.Append(address)) return Error("not enough memory for global aggregate address");
				Value destination;
				destination.type = type;
				destination.value = address.result;
				destination.valid = destination.is_lvalue = true;
				destination.alignment = TypeAlignmentBytes(type);
				if (!ParseConstantAggregateInitializer(destination, constexpr_value,
					objects[object_index].linkage_name, has_initializer, !declaration.specifiers.is_constexpr) ||
					!AppendConstantAggregateFragments(constexpr_value, initializer_fragments)) return false;
			}
		}
		else if (type.IsConst())
			return Error("const object requires an initializer", DiagnosticStage::Semantic);
	}
	else if (!inferred && has_initializer) {
		Value value;
		if (!ParseConstantInitializer(type, value, constexpr_value, true, false, false, false,
			false, !declaration.specifiers.is_constexpr)) return false;
		initializer = (stdsint)constexpr_value.bits;
		initializer_high = (stdsint)constexpr_value.high_bits;
		initializer_symbol = constexpr_value.symbol;
	}
	else if (!inferred && type.IsConst() && !type.IsRecord())
		return Error("const object requires an initializer", DiagnosticStage::Semantic);
	analyzed_globals[object_index].initializer = initializer;
	analyzed_globals[object_index].initializer_high = initializer_high;
	analyzed_globals[object_index].initializer_symbol = initializer_symbol;
	analyzed_globals[object_index].initializer_addend = constexpr_value.addend;
	objects[object_index].is_defined = true;
	for (const clover::GlobalInitializerFragment& fragment : initializer_fragments)
		if (!analyzed_globals[object_index].initializer_fragments.Append(fragment))
			return Error("not enough memory while recording global record initializer",
				DiagnosticStage::Semantic);
	if (declaration.specifiers.is_constexpr) {
		objects[object_index].constant = constexpr_value;
		analyzed_globals[object_index].initializer_addend = constexpr_value.addend;
	}
	if (type.IsInteger() && type.IsConst() && has_initializer && !constexpr_value.requires_static_folding) {
		objects[object_index].constant.available = true;
		objects[object_index].constant.bits = (uint64)initializer;
	}
	return true;
}

bool Parser::ParseNamespace() {
	if (!Require("namespace", "expected namespace declaration")) return false;
	uni::Vector<uni::String> names;
	do {
		uni::String name;
		if (!ReadIdentifier(name, "expected namespace name")) return false;
		if (!names.Append(name)) return Error("not enough memory while parsing namespace path");
	} while (MatchScopeResolution());
	if (!Require("{", "expected '{' after namespace name")) return false;
	stduint parent_depth = namespace_stack.Count();
	// C++17 [namespace.def]: A::B::C defines or reopens one namespace at each level.
	bool parsed = [&]() {
		for (const uni::String& name : names)
			if (!EnterNamespace(name)) return false;
		while (!Is("}")) {
			if (!Current()) return Error("expected '}' after namespace body");
			if (!ParseExternalDeclaration()) return false;
		}
		position++;
		return true;
	}();
	while (namespace_stack.Count() > parent_depth) LeaveNamespace();
	return parsed;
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
		TemplateParameterSymbol parameter;
		parameter.is_value = !Match("class") && !Match("typename");
		if (parameter.is_value) {
			Type base;
			Declarator declaration;
			if (!ParseType(base) || !ParseDeclarator(base, declaration, false)) return false;
			parameter.name = declaration.name;
			parameter.type = declaration.type;
			parameter.type.RemoveTopLevelCV();
			if (!parameter.type.IsInteger() && parameter.type.kind != TypeKind::TemplateParameter)
				return Error("non-type template parameter requires an integer or enum type", DiagnosticStage::Semantic);
		}
		else {
			parameter.is_pack = Match("...");
			if (!ReadIdentifier(parameter.name, "expected template parameter name")) return false;
		}
		for (const TemplateParameterSymbol& previous : active_template_parameters)
			if (!StrCompare(previous.name.reference(), parameter.name.reference()))
				return Error("duplicate function template parameter",
					DiagnosticStage::Semantic);
		parameter.id = active_template_parameters.Count() + 1;
		if (!active_template_parameters.Append(parameter))
			return Error("not enough memory while declaring template parameter",
				DiagnosticStage::Semantic);
		if (!Match(",")) break;
		if (parameter.is_pack)
			return Error("type parameter packs must be last in this template parameter list", DiagnosticStage::Semantic);
	}
	if (!MatchTemplateClose()) return Error("expected '>' after template parameters");
	if (Is("class") || Is("struct") || Is("union")) {
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (parameter.is_pack)
				return Error("class template type packs are not supported", DiagnosticStage::Semantic);
		if (current_linkage != LanguageLinkage::Cpp || current_method_owner || scope_begins.Count())
			return Error("class templates require C++ namespace scope", DiagnosticStage::Semantic);
		RecordTemplateSymbol record_template;
		if (Match("class")) record_template.kind = RecordKind::Class;
		else if (Match("union")) record_template.kind = RecordKind::Union;
		else {
			if (!Require("struct", "expected class template kind")) return false;
			record_template.kind = RecordKind::Structure;
		}
		uni::String name;
		if (!ReadIdentifier(name, "expected class template name")) return false;
		bool partial_specialization = Is("<");
		uni::Vector<TemplateArgument> argument_patterns;
		stdint previous_template = FindRecordTemplate(name.reference(), CurrentNamespace());
		if (partial_specialization && previous_template < 0)
			return Error("class template partial specialization requires a declared primary template", DiagnosticStage::Semantic);
		if (partial_specialization && !ParseTemplateTypeArguments(argument_patterns,
			&record_templates[(stduint)previous_template].parameters)) return false;
		if (!Require("{", "expected '{' after class template name")) return false;
		if (partial_specialization) {
			if (previous_template < 0)
				return Error("class template partial specialization requires a declared primary template",
					DiagnosticStage::Semantic);
			RecordTemplateSymbol& primary = record_templates[(stduint)previous_template];
			if (primary.kind != record_template.kind || argument_patterns.Count() != primary.parameters.Count())
				return Error("class template partial specialization has incompatible arguments",
					DiagnosticStage::Semantic);
			for (const RecordTemplateSpecialization& previous : primary.specializations) {
				if (previous.argument_patterns.Count() != argument_patterns.Count()) continue;
				bool identical = true;
				for (stduint index = 0; index < argument_patterns.Count(); index++)
					if (!previous.argument_patterns.begin()[index].IsSame(argument_patterns.begin()[index])) {
						identical = false;
						break;
					}
				if (identical)
					return Error("duplicate class template partial specialization",
						DiagnosticStage::Semantic);
			}
		}
		else {
			NameLookup previous = LookupDirectName(name.reference(), CurrentNamespace(), false);
			if (previous.kind != NameKind::None || FindRecord(name.reference(), CurrentNamespace()) >= 0 ||
				previous_template >= 0)
				return Error("class template conflicts with an existing declaration", DiagnosticStage::Semantic);
		}
		stduint body_token = position - 1, depth = 1, closing_token = position;
		for (; closing_token < tokens.Count(); closing_token++) {
			const char* spelling = tokens.begin()[closing_token].spelling.reference();
			if (!StrCompare(spelling, "{")) depth++;
			else if (!StrCompare(spelling, "}") && !--depth) break;
		}
		if (closing_token >= tokens.Count())
			return Error("expected '}' after class template definition", DiagnosticStage::Parser);
		if (closing_token + 1 >= tokens.Count() ||
			StrCompare(tokens.begin()[closing_token + 1].spelling.reference(), ";"))
			return Error("expected ';' after class template definition", DiagnosticStage::Parser);
		if (partial_specialization) {
			RecordTemplateSymbol& primary = record_templates[(stduint)previous_template];
			RecordTemplateSpecialization specialization;
			specialization.argument_patterns = argument_patterns;
			specialization.body_token = body_token;
			specialization.declaration_token = position;
			specialization.visible_symbol_count = symbols.Count();
			specialization.visible_object_count = objects.Count();
			specialization.visible_template_count = function_templates.Count();
			specialization.visible_record_template_count = record_templates.Count();
			specialization.visible_alias_count = type_aliases.Count();
			specialization.visible_alias_template_count = alias_templates.Count();
			specialization.visible_record_count = records.Count();
			specialization.visible_namespace_count = namespaces.Count();
			specialization.visible_using_count = using_directives.Count();
			for (const TemplateParameterSymbol& parameter : active_template_parameters)
				if (!specialization.parameters.Append(parameter))
					return Error("not enough memory while recording partial specialization parameters",
						DiagnosticStage::Semantic);
			uni::Vector<TemplateArgument> self_arguments;
			if (!MatchRecordTemplatePattern(specialization, specialization.argument_patterns, self_arguments))
				return Error("partial specialization has a template parameter that cannot be deduced", DiagnosticStage::Semantic);
			bool primary_pattern = specialization.argument_patterns.Count() == specialization.parameters.Count();
			for (stduint index = 0; primary_pattern && index < specialization.argument_patterns.Count(); index++) {
				const TemplateArgument& argument = specialization.argument_patterns[index];
				primary_pattern = argument.is_value ? argument.parameter_id == index + 1 :
					argument.type.kind == TypeKind::TemplateParameter &&
					argument.type.template_parameter_id == index + 1 && !argument.type.layers.Count() &&
					!argument.type.is_const && !argument.type.is_volatile;
			}
			if (primary_pattern)
				return Error("partial specialization must specialize the primary template", DiagnosticStage::Semantic);
			for (const RecordTemplateInstance& instance : primary.instances) {
				uni::Vector<TemplateArgument> deduced;
				if (MatchRecordTemplatePattern(specialization, instance.arguments, deduced))
					return Error("class template partial specialization follows a matching instantiation",
						DiagnosticStage::Semantic);
			}
			if (!primary.specializations.Append(specialization))
				return Error("not enough memory while recording class template partial specialization",
					DiagnosticStage::Semantic);
		}
		else {
			record_template.source_name = name;
			record_template.namespace_id = CurrentNamespace();
			record_template.body_token = body_token;
			record_template.closing_token = closing_token;
			record_template.visible_symbol_count = symbols.Count();
			record_template.visible_object_count = objects.Count();
			record_template.visible_template_count = function_templates.Count();
			record_template.visible_record_template_count = record_templates.Count();
			record_template.visible_alias_count = type_aliases.Count();
			record_template.visible_alias_template_count = alias_templates.Count();
			record_template.visible_record_count = records.Count();
			record_template.visible_namespace_count = namespaces.Count();
			record_template.visible_using_count = using_directives.Count();
			for (const TemplateParameterSymbol& parameter : active_template_parameters)
				if (!record_template.parameters.Append(parameter))
					return Error("not enough memory while recording class template parameters",
						DiagnosticStage::Semantic);
			if (!record_templates.Append(record_template))
				return Error("not enough memory while recording class template",
					DiagnosticStage::Semantic);
		}
		active_template_parameters.Clear();
		position = closing_token + 2;
		return true;
	}
	if (Is("using")) {
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (parameter.is_pack)
				return Error("alias template type packs are not supported", DiagnosticStage::Semantic);
		if (scope_begins.Count())
			return Error("alias templates require namespace scope", DiagnosticStage::Semantic);
		position++;
		AliasTemplateSymbol alias;
		if (!ReadIdentifier(alias.source_name, "expected alias template name")) return false;
		alias.namespace_id = CurrentNamespace();
		NameLookup previous = LookupDirectName(alias.source_name.reference(), alias.namespace_id);
		if (previous.kind != NameKind::None ||
			FindRecordTemplate(alias.source_name.reference(), alias.namespace_id) >= 0 ||
			FindFunctionTemplate(alias.source_name.reference(), alias.namespace_id) >= 0)
			return Error("alias template conflicts with an existing declaration", DiagnosticStage::Semantic);
		for (const AliasTemplateSymbol& existing_alias : alias_templates)
			if (existing_alias.namespace_id == alias.namespace_id &&
				!StrCompare(existing_alias.source_name.reference(), alias.source_name.reference()))
				return Error("duplicate alias template declaration", DiagnosticStage::Semantic);
		if (!Require("=", "expected '=' in alias template")) return false;
		alias.rhs_begin = position;
		while (Current() && !Is(";")) position++;
		if (!Current() || alias.rhs_begin == position)
			return Error("expected type-id in alias template", DiagnosticStage::Parser);
		alias.rhs_end = position;
		alias.declaration_token = alias.rhs_begin;
		alias.visible_symbol_count = symbols.Count();
		alias.visible_object_count = objects.Count();
		alias.visible_template_count = function_templates.Count();
		alias.visible_record_template_count = record_templates.Count();
		alias.visible_alias_count = type_aliases.Count();
		alias.visible_alias_template_count = alias_templates.Count();
		alias.visible_record_count = records.Count();
		alias.visible_namespace_count = namespaces.Count();
		alias.visible_using_count = using_directives.Count();
		for (const TemplateParameterSymbol& parameter : active_template_parameters)
			if (!alias.parameters.Append(parameter))
				return Error("not enough memory while recording alias template parameters",
					DiagnosticStage::Semantic);
		if (!alias_templates.Append(alias))
			return Error("not enough memory while recording alias template",
				DiagnosticStage::Semantic);
		position++;
		active_template_parameters.Clear();
		active_template_arguments.Clear();
		return true;
	}
	stduint guide_begin = position;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier) {
		uni::String guide_name = Current()->spelling;
		stdint target_index = FindRecordTemplate(guide_name.reference(), CurrentNamespace());
		position++;
		bool guide_declaration = target_index >= 0 && Is("(");
		position = guide_begin;
		if (guide_declaration) {
			DeductionGuideSymbol guide;
			guide.target_template_id = (stduint)target_index + 1;
			guide.pattern.source_name = guide_name;
			guide.pattern.namespace_id = CurrentNamespace();
			guide.pattern.parameters = active_template_parameters;
			guide.pattern.declaration.name = guide_name;
			position++;
			bool variadic = false;
			if (!ParseParameters(guide.pattern.declaration.parameter_names,
				guide.pattern.declaration.parameter_types, guide.pattern.declaration.parameter_defaults,
				variadic, 0) || !Require("->", "expected '->' in deduction guide")) return false;
			for (stduint argument : guide.pattern.declaration.parameter_defaults)
				if (argument) return Error("deduction guide defaults are not supported", DiagnosticStage::Semantic);
			FunctionType signature;
			signature.parameter_types = guide.pattern.declaration.parameter_types;
			signature.is_variadic = variadic;
			TypeLayer function_layer;
			function_layer.kind = TypeLayerKind::Function;
			function_layer.function_type_id = InternFunctionType(signature);
			guide.pattern.declaration.type.kind = TypeKind::Void;
			if (!function_layer.function_type_id || !guide.pattern.declaration.type.layers.Append(function_layer))
				return Error("not enough memory for deduction guide signature", DiagnosticStage::Semantic);
			guide.result.rhs_begin = position;
			QualifiedName result_name;
			if (!ReadQualifiedName(result_name) || !Is("<"))
				return Error("deduction guide must return a class template specialization", DiagnosticStage::Semantic);
			if (result_name.namespace_id != CurrentNamespace() ||
				StrCompare(result_name.source_name.reference(), guide_name.reference()))
				return Error("deduction guide must return a specialization of its own class template", DiagnosticStage::Semantic);
			// C++17 [temp.deduct.guide]: retain the dependent result type for substitution, never as a function symbol.
			stduint angle_depth = 0;
			do {
				if (Is("<")) { angle_depth++; position++; }
				else if (Is(">")) { angle_depth--; position++; }
				else if (Is(">>")) {
					if (angle_depth < 2) return Error("unexpected '>>' in deduction guide result");
					angle_depth -= 2; position++;
				}
				else if (Is("(") || Is("[")) {
					if (!SkipBalancedGroup()) return false;
				}
				else if (!Current() || Is(";") || Is("{") || Is("}"))
					return Error("expected '>' after deduction guide result");
				else position++;
			} while (angle_depth);
			guide.result.rhs_end = position;
			if (!Require(";", "expected ';' after deduction guide")) return false;
			guide.result.namespace_id = CurrentNamespace();
			guide.result.parameters = active_template_parameters;
			guide.result.declaration_token = guide_begin;
			guide.result.visible_symbol_count = symbols.Count();
			guide.result.visible_object_count = objects.Count();
			guide.result.visible_template_count = function_templates.Count();
			guide.result.visible_record_template_count = record_templates.Count();
			guide.result.visible_alias_count = type_aliases.Count();
			guide.result.visible_alias_template_count = alias_templates.Count();
			guide.result.visible_record_count = records.Count();
			guide.result.visible_namespace_count = namespaces.Count();
			guide.result.visible_using_count = using_directives.Count();
			for (const DeductionGuideSymbol& previous : deduction_guides)
				if (previous.target_template_id == guide.target_template_id &&
					previous.pattern.declaration.type.IsSame(guide.pattern.declaration.type))
					return Error("duplicate deduction guide", DiagnosticStage::Semantic);
			if (!deduction_guides.Append(guide))
				return Error("not enough memory while recording deduction guide", DiagnosticStage::Semantic);
			active_template_parameters.Clear();
			active_template_arguments.Clear();
			return true;
		}
	}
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
	bool deleted_definition = Match("=");
	if (deleted_definition) {
		if (!Require("delete", "expected delete after '=' in function template definition") || !Is(";"))
			return Error("expected ';' after deleted function template definition");
		declaration.specifiers.is_deleted = true;
	}
	if (!declaration.type.IsFunction() || !declaration.has_parameter_list || (!Is("{") && !deleted_definition))
		return Error("function template requires a function definition",
			DiagnosticStage::Semantic);
	for (const uni::String& parameter_name : declaration.parameter_names)
		if (!deleted_definition && !parameter_name.getByteCount())
			return Error("function template definition requires parameter names",
				DiagnosticStage::Semantic);
	stduint body_token = position, depth = 0, closing_token = position;
	for (; !deleted_definition && closing_token < tokens.Count(); closing_token++) {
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
	function_template.visible_record_template_count = record_templates.Count();
	function_template.visible_alias_count = type_aliases.Count();
	function_template.visible_alias_template_count = alias_templates.Count();
	function_template.visible_record_count = records.Count();
	function_template.visible_namespace_count = namespaces.Count();
	function_template.visible_using_count = using_directives.Count();
	for (const FunctionTemplateSymbol& previous_template : function_templates)
		if (previous_template.namespace_id == function_template.namespace_id &&
			!StrCompare(previous_template.source_name.reference(), function_template.source_name.reference()) &&
			previous_template.declaration.type.IsSame(declaration.type))
			return Error("redefinition of function template", DiagnosticStage::Semantic);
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

bool Parser::InstantiateRecordTemplate(stduint template_index,
	const uni::Vector<TemplateArgument>& arguments, Type& type) {
	if (template_index >= record_templates.Count())
		return Error("invalid class template identity", DiagnosticStage::Semantic);
	RecordTemplateSymbol record_template = record_templates.begin()[template_index];
	if (arguments.Count() != record_template.parameters.Count())
		return Error("class template argument count does not match its parameters",
			DiagnosticStage::Semantic);
	stduint use_token = position;
	for (const RecordTemplateInstance& instance : record_templates.begin()[template_index].instances) {
		if (instance.arguments.Count() != arguments.Count()) continue;
		bool same = true;
		for (stduint index = 0; index < arguments.Count(); index++)
			if (!instance.arguments.begin()[index].IsSame(arguments.begin()[index])) {
				same = false;
				break;
			}
		if (same) {
			type = Type();
			type.kind = TypeKind::Record;
			type.record_id = instance.record_id;
			return true;
		}
	}

	uni::Vector<stduint> viable_specializations;
	for (stduint index = 0; index < record_template.specializations.Count(); index++) {
		const RecordTemplateSpecialization& specialization =
			record_template.specializations.begin()[index];
		if (specialization.declaration_token >= use_token) continue;
		uni::Vector<TemplateArgument> deduced;
		if (MatchRecordTemplatePattern(specialization, arguments, deduced) &&
			!viable_specializations.Append(index))
			return Error("not enough memory while selecting class template specialization",
				DiagnosticStage::Semantic);
	}
	stduint selected_specialization = 0;
	if (viable_specializations.Count() > 1) {
		stduint winners = 0;
		for (stduint candidate = 0; candidate < viable_specializations.Count(); candidate++) {
			bool dominates = true;
			const RecordTemplateSpecialization& left = record_template.specializations.begin()[
				viable_specializations.begin()[candidate]];
			for (stduint other = 0; other < viable_specializations.Count(); other++) {
				if (candidate == other) continue;
				bool more_specialized = false;
				if (!IsRecordTemplateMoreSpecialized(left,
					record_template.specializations.begin()[viable_specializations.begin()[other]],
					more_specialized))
					return Error("failed to compare class template partial specializations",
						DiagnosticStage::Semantic);
				if (!more_specialized) { dominates = false; break; }
			}
			if (dominates) {
				selected_specialization = viable_specializations.begin()[candidate] + 1;
				winners++;
			}
		}
		if (winners != 1)
			return Error("ambiguous class template partial specialization",
				DiagnosticStage::Semantic);
	}
	else if (viable_specializations.Count())
		selected_specialization = viable_specializations.begin()[0] + 1;

	uni::Vector<TemplateArgument> selected_arguments;
	stduint selected_body_token = record_template.body_token;
	stduint selected_symbol_count = record_template.visible_symbol_count;
	stduint selected_object_count = record_template.visible_object_count;
	stduint selected_template_count = record_template.visible_template_count;
	stduint selected_record_template_count = record_template.visible_record_template_count;
	stduint selected_alias_count = record_template.visible_alias_count;
	stduint selected_alias_template_count = record_template.visible_alias_template_count;
	stduint selected_record_count = record_template.visible_record_count;
	stduint selected_namespace_count = record_template.visible_namespace_count;
	stduint selected_using_count = record_template.visible_using_count;
	const uni::Vector<TemplateParameterSymbol>* selected_parameters = &record_template.parameters;
	if (selected_specialization) {
		const RecordTemplateSpecialization& specialization =
			record_template.specializations.begin()[selected_specialization - 1];
		if (!MatchRecordTemplatePattern(specialization, arguments, selected_arguments))
			return Error("failed to bind class template partial specialization parameters",
				DiagnosticStage::Semantic);
		selected_body_token = specialization.body_token;
		selected_symbol_count = specialization.visible_symbol_count;
		selected_object_count = specialization.visible_object_count;
		selected_template_count = specialization.visible_template_count;
		selected_record_template_count = specialization.visible_record_template_count;
		selected_alias_count = specialization.visible_alias_count;
		selected_alias_template_count = specialization.visible_alias_template_count;
		selected_record_count = specialization.visible_record_count;
		selected_namespace_count = specialization.visible_namespace_count;
		selected_using_count = specialization.visible_using_count;
		selected_parameters = &specialization.parameters;
	}
	else selected_arguments = arguments;

	RecordSymbol record;
	record.source_name = record_template.source_name;
	record.namespace_id = record_template.namespace_id;
	record.kind = record_template.kind;
	record.is_template_instance = true;
	for (const TemplateArgument& argument : arguments)
		if (!record.template_arguments.Append(argument))
			return Error("not enough memory while recording class template arguments",
				DiagnosticStage::Semantic);
	if (!BuildRecordName(record)) return false;
	record.ir_name << 'I';
	for (const TemplateArgument& argument : arguments)
		if (!AppendItaniumType(argument, records, enums, namespaces, function_types,
			record.ir_name, nullptr))
			return Error("unsupported class template argument type", DiagnosticStage::Semantic);
	record.ir_name << 'E';
	if (!records.Append(record))
		return Error("not enough memory while creating class template instance",
			DiagnosticStage::Semantic);
	RecordTemplateInstance instance;
	instance.record_id = records.Count();
	stduint instance_record = instance.record_id;
	stduint instance_slot = record_templates[template_index].instances.Count();
	instance.specialization_index = selected_specialization;
	instance.instantiating = true;
	for (const TemplateArgument& argument : arguments)
		if (!instance.arguments.Append(argument))
			return Error("not enough memory while caching class template instance",
				DiagnosticStage::Semantic);
	if (!record_templates[template_index].instances.Append(instance))
		return Error("not enough memory while caching class template instance",
			DiagnosticStage::Semantic);

	AnalyzedFunction saved_function = function;
	Type saved_return_type = current_return_type;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	uni::Vector<UsingDirective> saved_using_directives = using_directives;
	uni::Vector<stduint> saved_namespaces = namespace_stack;
	uni::Vector<TemplateParameterSymbol> saved_template_parameters = active_template_parameters;
	uni::Vector<TemplateArgument> saved_template_arguments = active_template_arguments;
	unsigned saved_next_value = next_value, saved_loop_depth = loop_depth;
	stduint saved_block = current_block, saved_position = position;
	stduint saved_pending_closers = pending_template_closers;
	bool saved_template_argument = parsing_template_argument;
	stduint saved_method_owner = active_method_owner, saved_current_method_owner = current_method_owner;
	stduint saved_template_limit = active_template_lookup_limit;
	stduint saved_record_template_limit = active_record_template_lookup_limit;
	stduint saved_symbol_limit = active_symbol_lookup_limit;
	stduint saved_object_limit = active_object_lookup_limit;
	stduint saved_alias_limit = active_alias_lookup_limit;
	stduint saved_alias_template_limit = active_alias_template_lookup_limit;
	stduint saved_record_limit = active_record_lookup_limit;
	stduint saved_namespace_limit = active_namespace_lookup_limit;
	stduint saved_using_limit = active_using_lookup_limit;
	bool saved_restricted_lookup = restrict_template_lookup;
	LanguageLinkage saved_linkage = current_linkage;

	namespace_stack.Clear();
	bool ok = namespace_stack.Append(0);
	uni::Vector<stduint> namespace_path;
	for (stduint namespace_id = record_template.namespace_id; ok && namespace_id;
		namespace_id = namespaces[namespace_id].parent)
		ok = namespace_path.Append(namespace_id);
	for (stduint index = namespace_path.Count(); ok && index; index--)
		ok = namespace_stack.Append(namespace_path[index - 1]);
	active_template_parameters = *selected_parameters;
	active_template_arguments = selected_arguments;
	active_template_lookup_limit = selected_template_count;
	active_record_template_lookup_limit = selected_record_template_count;
	active_symbol_lookup_limit = selected_symbol_count;
	active_object_lookup_limit = selected_object_count;
	active_alias_lookup_limit = selected_alias_count;
	active_alias_template_lookup_limit = selected_alias_template_count;
	active_record_lookup_limit = selected_record_count;
	active_namespace_lookup_limit = selected_namespace_count;
	active_using_lookup_limit = selected_using_count;
	restrict_template_lookup = true;
	current_linkage = LanguageLinkage::Cpp;
	current_method_owner = 0;
	active_method_owner = 0;
	scope_begins.Clear();
	locals.Clear();
	position = selected_body_token + 1;
	pending_template_closers = 0;
	parsing_template_argument = false;
	records[instance_record - 1].being_defined = true;
	if (ok) ok = ParseRecordMembers(instance_record);
	if (ok) ok = LayoutRecord(instance_record);
	if (ok) {
		records[instance_record - 1].being_defined = false;
		records[instance_record - 1].complete = true;
		ok = AnalyzeMemberDefinitions(instance_record);
	}
	if (ok) {
		record_templates[template_index].instances[instance_slot].complete = true;
		record_templates[template_index].instances[instance_slot].instantiating = false;
	}
	else {
		record_templates[template_index].instances[instance_slot].instantiating = false;
	}

	function = saved_function;
	current_return_type = saved_return_type;
	locals = saved_locals;
	scope_begins = saved_scopes;
	using_directives = saved_using_directives;
	namespace_stack = saved_namespaces;
	active_template_parameters = saved_template_parameters;
	active_template_arguments = saved_template_arguments;
	next_value = saved_next_value;
	loop_depth = saved_loop_depth;
	current_block = saved_block;
	position = saved_position;
	pending_template_closers = saved_pending_closers;
	parsing_template_argument = saved_template_argument;
	active_method_owner = saved_method_owner;
	current_method_owner = saved_current_method_owner;
	active_template_lookup_limit = saved_template_limit;
	active_record_template_lookup_limit = saved_record_template_limit;
	active_symbol_lookup_limit = saved_symbol_limit;
	active_object_lookup_limit = saved_object_limit;
	active_alias_lookup_limit = saved_alias_limit;
	active_alias_template_lookup_limit = saved_alias_template_limit;
	active_record_lookup_limit = saved_record_limit;
	active_namespace_lookup_limit = saved_namespace_limit;
	active_using_lookup_limit = saved_using_limit;
	restrict_template_lookup = saved_restricted_lookup;
	current_linkage = saved_linkage;
	if (!ok) return false;
	type = Type();
	type.kind = TypeKind::Record;
	type.record_id = instance_record;
	return true;
}

bool Parser::ParseExternalDeclaration(bool implicit_extern) {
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
			struct LanguageLinkageScope {
				Parser& parser;
				LanguageLinkage previous;
				LanguageLinkageScope(Parser& owner, LanguageLinkage linkage) : parser(owner), previous(owner.current_linkage) {
					owner.current_linkage = linkage;
					owner.language_linkage_depth++;
				}
				~LanguageLinkageScope() {
					parser.current_linkage = previous;
					parser.language_linkage_depth--;
				}
			} linkage_scope(*this, requested_linkage);
			if (Match("{")) {
				while (!Is("}")) {
					if (!Current()) {
						return Error("expected '}' after language linkage block");
					}
					if (!ParseExternalDeclaration()) {
						return false;
					}
				}
				position++;
				return true;
			}
			return ParseExternalDeclaration(true);
		}
		position = extern_position;
	}
	if (Is("namespace")) return ParseNamespace();
	if (Is("typedef")) return ParseTypedef();
	if (Is("using")) return ParseUsing();
	DeclarationSpecifiers specifiers;
	if (!ParseDeclarationSpecifiers(specifiers)) return false;
	if (implicit_extern && specifiers.is_static)
		return Error("static cannot appear directly in a language linkage declaration", DiagnosticStage::Semantic);
	specifiers.is_extern = specifiers.is_extern || implicit_extern;
	specifiers.explicit_language_linkage = language_linkage_depth != 0;
	struct AliasAccessScope {
		bool& deferred;
		bool previous;
		uni::Vector<TypeAliasAccess>& accesses;
		stduint begin;
		AliasAccessScope(bool& state, uni::Vector<TypeAliasAccess>& pending) :
			deferred(state), previous(state), accesses(pending), begin(pending.Count()) { deferred = true; }
		~AliasAccessScope() {
			deferred = previous;
			if (accesses.Count() > begin) accesses.Remove(begin, accesses.Count() - begin);
		}
	} alias_access_scope(defer_type_alias_access, type_alias_accesses);
	bool destructor_definition = false;
	if (!ParseOutOfClassDestructor(specifiers, destructor_definition)) return false;
	if (destructor_definition) return true;
	if (Current() && Current()->kind == frontend_c_preprocessor::TokenKind::Identifier &&
		position + 1 < tokens.Count() && !StrCompare(tokens.begin()[position + 1].spelling.reference(), ":")) {
		stduint opening = position;
		QualifiedName constructor_name;
		if (!ReadQualifiedName(constructor_name)) return false;
		if (constructor_name.owner_record_id &&
			!StrCompare(constructor_name.source_name.reference(),
				records.begin()[constructor_name.owner_record_id - 1].source_name.reference())) {
			if (!CheckTypeAliasAccess(alias_access_scope.begin, constructor_name.owner_record_id)) return false;
			defer_type_alias_access = false;
			if (records.begin()[constructor_name.owner_record_id - 1].namespace_id != CurrentNamespace())
				return Error("define the constructor inside its enclosing namespace", DiagnosticStage::Semantic);
			while (position > opening && StrCompare(tokens.begin()[position - 1].spelling.reference(),
				constructor_name.source_name.reference())) --position;
			--position;
			return ParseConstructor(constructor_name.owner_record_id, MemberAccess::Public, specifiers, true);
		}
		position = opening;
	}
	Type type;
	if (!ParseType(type, &specifiers)) return false;
	if ((type.IsRecord() || type.kind == TypeKind::Enum) && Is(";")) {
		if (type.IsRecord() && records[type.record_id - 1].is_unnamed)
			return Error("unnamed record definition requires an object or typedef declarator",
				DiagnosticStage::Semantic);
		position++;
		if (!CheckTypeAliasAccess(alias_access_scope.begin, 0)) return false;
		if (specifiers.is_static || specifiers.is_extern || specifiers.is_inline || specifiers.is_constexpr)
			return Error("declaration specifier requires a function or object declarator",
				DiagnosticStage::Semantic);
		return true;
	}
	bool first = true;
	for (;;) {
		Declarator declaration;
		defer_type_alias_access = true;
		if (!ParseDeclarator(type, declaration, false, 0, true, specifiers.is_extern)) return false;
		defer_type_alias_access = false;
		if (!CheckTypeAliasAccess(alias_access_scope.begin, declaration.owner_record_id)) return false;
		declaration.specifiers = specifiers;
		if (declaration.owner_record_id) {
			if (!first || !declaration.type.IsFunction() || !Is("{"))
				return Error("out-of-class member declaration requires a function definition", DiagnosticStage::Semantic);
			if (records.begin()[declaration.owner_record_id - 1].namespace_id != CurrentNamespace())
				return Error("define the member function inside its enclosing namespace", DiagnosticStage::Semantic);
			bool declared = false;
			for (const FunctionSymbol& symbol : symbols)
				if (symbol.owner_record_id == declaration.owner_record_id &&
					!StrCompare(symbol.source_name.reference(), declaration.name.reference()) &&
					symbol.type.IsSame(declaration.type)) declared = true;
			if (!declared) return Error("out-of-class member requires a matching declaration", DiagnosticStage::Semantic);
			stduint previous_owner = current_method_owner;
			current_method_owner = declaration.owner_record_id;
			bool parsed = ParseFunction(declaration);
			current_method_owner = previous_owner;
			return parsed;
		}
		if (!declaration.name.getByteCount()) return Error("expected function or object name");
		if (declaration.type.IsFunction()) {
			bool deleted_definition = Is("=");
			bool definition = Is("{") || deleted_definition;
			if (definition && !first) return Error("function definition cannot share a declaration");
			if (!ParseFunction(declaration)) return false;
			if (definition) return !deleted_definition || Require(";", "expected ';' after deleted function definition");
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
	while (Current()) {
		if (!ParseExternalDeclaration())
			return failed ? false : Error("C++ declaration analysis failed without a diagnostic",
				DiagnosticStage::Parser);
	}
	analysis_complete = !failed;
	return analysis_complete;
}

bool Parser::Lower() {
	if (!analysis_complete || failed)
		return Error("C++ translation unit must be analyzed before lowering",
			DiagnosticStage::Lowering);
	generated = clover::Module();
	uni::Vector<stduint> emitted_records;
	for (stduint index = 0; index < records.Count(); index++)
		if (!emitted_records.Append(records.begin()[index].complete ? 0 : 1))
			return Error("not enough memory while ordering record layouts");
	for (;;) {
		bool remaining = false, progress = false;
		for (stduint index = 0; index < records.Count(); index++) {
			if (emitted_records[index]) continue;
			remaining = true;
			bool ready = true;
			for (const RecordBase& base : records.begin()[index].bases)
				if (!emitted_records[base.record_id - 1]) ready = false;
			for (const RecordMember& member : records.begin()[index].members) {
				Type type = member.type;
				while (type.IsArray()) type.RemoveArray(type);
				if (type.IsRecord() && !emitted_records[type.record_id - 1]) ready = false;
			}
			if (!ready) continue;
			if (!AppendCloverTypeDefinition(index + 1)) return false;
			emitted_records[index] = 1;
			progress = true;
		}
		if (!remaining) break;
		if (!progress) return Error("record layouts contain an incomplete value dependency", DiagnosticStage::Lowering);
	}
	for (stduint index = 0; index < records.Count(); index++)
		if (records[index].complete && !AppendCloverVTable(index + 1)) return false;
	for (stduint index = 0; index < analyzed_globals.Count(); index++) {
		ObjectSymbol& symbol = objects[index];
		const AnalyzedGlobal& initializer = analyzed_globals.begin()[index];
		clover::Global global;
		global.name = symbol.linkage_name;
		global.type = CloverObjectType(symbol.type);
		global.is_declaration = !symbol.is_defined;
		if (global.is_declaration && symbol.type.IsRecord() && !TypeSizeBits(symbol.type)) {
			// An external incomplete object exposes an address but no storage layout.
			global.type = clover::Type::I8;
			global.type.array_depth = 1;
			global.type.array_counts[0] = 0;
			global.type.has_unsized_array = true;
		}
		global.alignment = symbol.alignment;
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
		global.alignment = source.alignment;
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
		if (symbol.is_deleted || (symbol.is_template_instance && !symbol.is_defined)) {
			symbols[index].module_index = stduint(-1);
			continue;
		}
		Type return_type;
		if (!symbol.type.RemoveFunction(return_type))
			return Error("invalid analyzed function type", DiagnosticStage::Lowering);
		const FunctionType* signature = FunctionSignature(symbol.type);
		if (!signature) return Error("missing analyzed function signature", DiagnosticStage::Lowering);
		bool type_local = false;
		uni::Vector<Type> pending_types;
		if (!pending_types.Append(symbol.type)) return Error("not enough memory while checking function linkage");
		if (symbol.owner_record_id) {
			Type owner;
			owner.kind = TypeKind::Record;
			owner.record_id = symbol.owner_record_id;
			if (!pending_types.Append(owner)) return Error("not enough memory while checking member linkage");
		}
		for (stduint pending = 0; pending < pending_types.Count() && !type_local; pending++) {
			Type type = pending_types[pending];
			if (type.kind == TypeKind::Record) {
				const RecordSymbol& record = records.begin()[type.record_id - 1];
				type_local = record.is_unnamed && !record.typedef_name.getByteCount();
				if (record.owner_record_id) {
					Type owner;
					owner.kind = TypeKind::Record;
					owner.record_id = record.owner_record_id;
					if (!pending_types.Append(owner)) return Error("not enough memory while checking enclosing record linkage");
				}
				for (const TemplateArgument& argument : record.template_arguments)
					if (!pending_types.Append(argument.type)) return Error("not enough memory while checking template linkage");
			}
			for (const TypeLayer& layer : type.layers) {
				if (layer.kind != TypeLayerKind::Function) continue;
				const FunctionType& nested = function_types.begin()[layer.function_type_id - 1];
				for (const Type& parameter : nested.parameter_types)
					if (!pending_types.Append(parameter)) return Error("not enough memory while checking parameter linkage");
			}
		}
		clover::Function declaration;
		declaration.name = symbol.linkage_name;
		declaration.returns_by_value = return_type.IsRecord();
		declaration.return_type = declaration.returns_by_value ? clover::Type::Ptr : ValueType(ABIType(return_type));
		if (declaration.returns_by_value) declaration.return_object_type = CloverObjectType(return_type);
		declaration.is_variadic = signature->is_variadic;
		declaration.is_declaration = !symbol.is_defined;
		// Unnamed types without a direct linkage typedef remain local to this translation unit.
		declaration.linkage = symbol.is_static || (type_local && symbol.name_mangle_style == NameMangleStyle::Itanium) ? clover::Linkage::Internal :
			clover::Linkage::External;
		if (declaration.linkage != clover::Linkage::Internal && (symbol.is_template_instance || symbol.is_inline))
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
		lower_switch_contexts.Clear();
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
