// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Function Templates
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

	void RemoveTopLevelCV(Type& type) {
		type.RemoveTopLevelCV();
	}

	bool DecayArgumentType(Type& type) {
		if (type.IsArray()) {
			Type element;
			if (!type.RemoveArray(element) || !element.AddPointer()) return false;
			type = element;
		}
		else if (type.IsFunction() && !type.AddPointer()) return false;
		RemoveTopLevelCV(type);
		return true;
	}

	bool MatchPatternLayers(const Type& pattern, Type& argument) {
		if (pattern.layers.Count() > argument.layers.Count()) return false;
		for (stduint offset = 0; offset < pattern.layers.Count(); offset++) {
			const TypeLayer& pattern_layer =
				pattern.layers.begin()[pattern.layers.Count() - offset - 1];
			const TypeLayer& argument_layer =
				argument.layers.begin()[argument.layers.Count() - offset - 1];
			if (pattern_layer.kind != argument_layer.kind ||
				(pattern_layer.kind == TypeLayerKind::Array &&
					pattern_layer.array_count &&
					pattern_layer.array_count != argument_layer.array_count) ||
				(pattern_layer.kind == TypeLayerKind::Function &&
					pattern_layer.function_type_id != argument_layer.function_type_id)) return false;
		}
		for (stduint count = 0; count < pattern.layers.Count(); count++)
			argument.layers.Remove(argument.layers.Count() - 1);
		return true;
	}

	bool DeduceRecordPatternType(Type pattern, Type argument,
		uni::Vector<Type>& deduced, uni::Vector<unsigned char>& bound) {
		if (pattern.kind != TypeKind::TemplateParameter)
			return pattern.IsSame(argument);
		stduint parameter = pattern.template_parameter_id;
		if (!parameter || parameter > deduced.Count() ||
			pattern.layers.Count() > argument.layers.Count()) return false;
		for (stduint offset = 0; offset < pattern.layers.Count(); offset++) {
			const TypeLayer& pattern_layer =
				pattern.layers.begin()[pattern.layers.Count() - offset - 1];
			const TypeLayer& argument_layer =
				argument.layers.begin()[argument.layers.Count() - offset - 1];
			if ((pattern_layer.is_const && !argument_layer.is_const) ||
				(pattern_layer.is_volatile && !argument_layer.is_volatile)) return false;
		}
		if (!MatchPatternLayers(pattern, argument)) return false;
		if (pattern.is_const && !argument.is_const) return false;
		if (pattern.is_volatile && !argument.is_volatile) return false;
		if (pattern.is_const) argument.is_const = false;
		if (pattern.is_volatile) argument.is_volatile = false;
		if (bound[parameter - 1]) return deduced[parameter - 1].IsSame(argument);
		deduced[parameter - 1] = argument;
		bound[parameter - 1] = 1;
		return true;
	}

	bool DeduceRecordPatternList(const uni::Vector<Type>& patterns,
		stduint parameter_count, const uni::Vector<Type>& arguments,
		uni::Vector<Type>& deduced) {
		if (patterns.Count() != arguments.Count()) return false;
		uni::Vector<unsigned char> bound;
		for (stduint index = 0; index < parameter_count; index++) {
			Type empty;
			if (!deduced.Append(empty) || !bound.Append(0)) return false;
		}
		for (stduint index = 0; index < patterns.Count(); index++)
			if (!DeduceRecordPatternType(patterns.begin()[index], arguments.begin()[index],
				deduced, bound)) return false;
		for (unsigned char value : bound) if (!value) return false;
		return true;
	}

	bool DeduceType(Type pattern, const Value& value,
		uni::Vector<Type>& deduced, uni::Vector<unsigned char>& bound) {
		Type argument = value.type;
		argument.bit_field_width = 0;
		bool reference = pattern.IsReference();
		if (reference) {
			pattern.RemoveReference(pattern);
			if (!value.is_lvalue && !pattern.IsConst()) return false;
		}
		else {
			if (!DecayArgumentType(argument)) return false;
			RemoveTopLevelCV(pattern);
		}
		if (pattern.kind == TypeKind::TemplateParameter) {
			stduint parameter = pattern.template_parameter_id;
			if (!parameter || parameter > deduced.Count() ||
				!MatchPatternLayers(pattern, argument)) return false;
			stduint qualified_layer = argument.layers.Count();
			while (qualified_layer && argument.layers.begin()[qualified_layer - 1].kind == TypeLayerKind::Array)
				--qualified_layer;
			if (pattern.is_const) {
				if (qualified_layer) argument.layers[qualified_layer - 1].is_const = false;
				else argument.is_const = false;
			}
			if (pattern.is_volatile) {
				if (qualified_layer) argument.layers[qualified_layer - 1].is_volatile = false;
				else argument.is_volatile = false;
			}
			if (bound[parameter - 1]) return deduced[parameter - 1].IsSame(argument);
			deduced[parameter - 1] = argument;
			bound[parameter - 1] = 1;
			return true;
		}
		Type expected = pattern;
		if (reference) {
			if (argument.IsConst() && !expected.IsConst()) return false;
			if (argument.IsVolatile() && !expected.IsVolatile()) return false;
			RemoveTopLevelCV(argument);
		}
		RemoveTopLevelCV(expected);
		return expected.IsSame(argument);
	}

}

bool Parser::MatchRecordTemplatePattern(const RecordTemplateSpecialization& specialization,
	const uni::Vector<Type>& arguments, uni::Vector<Type>& deduced) const {
	deduced.Clear();
	return DeduceRecordPatternList(specialization.argument_patterns,
		specialization.parameters.Count(), arguments, deduced);
}

bool Parser::IsRecordTemplateMoreSpecialized(const RecordTemplateSpecialization& left,
	const RecordTemplateSpecialization& right, bool& result) const {
	uni::Vector<Type> right_deduced, left_deduced;
	bool right_accepts_left = DeduceRecordPatternList(right.argument_patterns,
		right.parameters.Count(), left.argument_patterns, right_deduced);
	bool left_accepts_right = DeduceRecordPatternList(left.argument_patterns,
		left.parameters.Count(), right.argument_patterns, left_deduced);
	result = right_accepts_left && !left_accepts_right;
	return true;
}

bool Parser::SubstituteTemplateType(const Type& pattern,
	const uni::Vector<Type>& arguments, Type& result) const {
	if (pattern.kind != TypeKind::TemplateParameter) {
		result = pattern;
		return true;
	}
	stduint parameter = pattern.template_parameter_id;
	if (!parameter || parameter > arguments.Count()) return false;
	result = arguments.begin()[parameter - 1];
	if (pattern.is_const) result.AddConst();
	if (pattern.is_volatile) result.AddVolatile();
	for (const TypeLayer& layer : pattern.layers)
		if (layer.kind == TypeLayerKind::LValueReference && result.IsReference()) continue;
		else if (!result.layers.Append(layer)) return false;
	if (result.IsReference()) {
		Type referred;
		result.RemoveReference(referred);
		if (referred.IsVoid() || referred.IsFunction()) return false;
	}
	return true;
}

bool Parser::TryTemplateInstance(stduint template_index,
	const uni::Vector<Value>& call_arguments, stduint& symbol_index, bool& viable) {
	viable = false;
	if (template_index >= function_templates.Count())
		return Error("invalid function template candidate", DiagnosticStage::Semantic);
	FunctionTemplateSymbol& function_template = function_templates[template_index];
	const FunctionType* pattern_signature = FunctionSignature(function_template.declaration.type);
	if (!pattern_signature || pattern_signature->is_variadic ||
		call_arguments.Count() != pattern_signature->parameter_types.Count()) return true;
	uni::Vector<Type> deduced;
	uni::Vector<unsigned char> bound;
	for (stduint index = 0; index < function_template.parameters.Count(); index++) {
		Type empty;
		if (!deduced.Append(empty) || !bound.Append(0))
			return Error("not enough memory while deducing function template arguments",
				DiagnosticStage::Semantic);
	}
	for (stduint index = 0; index < call_arguments.Count(); index++)
		if (!DeduceType(pattern_signature->parameter_types.begin()[index],
			call_arguments.begin()[index], deduced, bound)) return true;
	for (unsigned char is_bound : bound)
		if (!is_bound) return true;
	for (const FunctionTemplateInstance& instance : function_template.instances) {
		if (instance.arguments.Count() != deduced.Count()) continue;
		bool same = true;
		for (stduint index = 0; index < deduced.Count(); index++)
			if (!instance.arguments.begin()[index].IsSame(deduced.begin()[index])) {
				same = false;
				break;
			}
		if (same) {
			symbol_index = instance.symbol_index;
			viable = true;
			return true;
		}
	}
	Declarator declaration = function_template.declaration;
	Type return_pattern;
	if (!declaration.type.RemoveFunction(return_pattern))
		return Error("invalid function template return type", DiagnosticStage::Semantic);
	Type return_type;
	if (!SubstituteTemplateType(return_pattern, deduced, return_type)) return true;
	FunctionType signature;
	signature.is_variadic = pattern_signature->is_variadic;
	for (const Type& parameter : pattern_signature->parameter_types) {
		Type substituted;
		if (!SubstituteTemplateType(parameter, deduced, substituted) ||
			!signature.parameter_types.Append(substituted))
			return Error("not enough memory while substituting function template type",
				DiagnosticStage::Semantic);
	}
	stduint signature_id = InternFunctionType(signature);
	if (!signature_id) return false;
	Type function_type = return_type;
	TypeLayer function_layer =
		function_template.declaration.type.layers.begin()[
			function_template.declaration.type.layers.Count() - 1];
	function_layer.function_type_id = signature_id;
	if (!function_type.layers.Append(function_layer))
		return Error("not enough memory while building instantiated function type",
			DiagnosticStage::Semantic);
	declaration.type = function_type;
	declaration.parameter_types.Clear();
	for (const Type& parameter : function_template.declaration.parameter_types) {
		Type substituted;
		if (!SubstituteTemplateType(parameter, deduced, substituted) ||
			!declaration.parameter_types.Append(substituted))
			return Error("not enough memory while recording instantiated parameters",
				DiagnosticStage::Semantic);
	}
	uni::String linkage_name;
	if (!BuildTemplateLinkageName(function_template, deduced, signature, linkage_name))
		return Error("unsupported function template linkage type", DiagnosticStage::Semantic);
	for (const FunctionSymbol& previous : symbols)
		if (!StrCompare(previous.linkage_name.reference(), linkage_name.reference()))
			return Error("duplicate function template specialization symbol",
				DiagnosticStage::Semantic);
	FunctionSymbol symbol;
	symbol.source_name = function_template.source_name;
	symbol.linkage_name = linkage_name;
	symbol.language_linkage = LanguageLinkage::Cpp;
	symbol.name_mangle_style = NameMangleStyle::Itanium;
	symbol.type = function_type;
	symbol.namespace_id = function_template.namespace_id;
	symbol.is_static = function_template.declaration.specifiers.is_static;
	symbol.is_constexpr = function_template.declaration.specifiers.is_constexpr;
	symbol.is_deleted = function_template.declaration.specifiers.is_deleted;
	symbol.is_defined = symbol.is_deleted;
	symbol.is_inline = function_template.declaration.specifiers.is_inline || symbol.is_constexpr || symbol.is_deleted;
	symbol.namespace_visible = false;
	symbol.is_template_instance = true;
	symbol.template_index = template_index + 1;
	symbol.template_instance_index = function_template.instances.Count() + 1;
	if (!symbols.Append(symbol))
		return Error("not enough memory while recording function template specialization",
			DiagnosticStage::Semantic);
	FunctionTemplateInstance instance;
	instance.symbol_index = symbols.Count() - 1;
	for (const Type& argument : deduced)
		if (!instance.arguments.Append(argument))
			return Error("not enough memory while caching function template specialization",
				DiagnosticStage::Semantic);
	if (!function_template.instances.Append(instance))
		return Error("not enough memory while caching function template specialization",
			DiagnosticStage::Semantic);
	symbol_index = symbols.Count() - 1;
	viable = true;
	return true;
}

bool Parser::AnalyzeTemplateInstance(stduint symbol_index) {
	if (symbol_index >= symbols.Count() || !symbols.begin()[symbol_index].is_template_instance)
		return Error("invalid function template specialization", DiagnosticStage::Semantic);
	FunctionSymbol selected = symbols.begin()[symbol_index];
	if (!selected.template_index || selected.template_index > function_templates.Count())
		return Error("invalid function template identity", DiagnosticStage::Semantic);
	stduint template_index = selected.template_index - 1;
	FunctionTemplateSymbol function_template = function_templates.begin()[template_index];
	stduint instance_index = selected.template_instance_index - 1;
	if (instance_index >= function_template.instances.Count())
		return Error("invalid function template specialization identity", DiagnosticStage::Semantic);
	if (function_template.instances.begin()[instance_index].analyzed ||
		function_template.instances.begin()[instance_index].analyzing) return true;
	function_templates[template_index].instances[instance_index].analyzing = true;
	uni::Vector<Type> arguments = function_template.instances.begin()[instance_index].arguments;
	Declarator declaration = function_template.declaration;
	Type return_pattern;
	if (!declaration.type.RemoveFunction(return_pattern))
		return Error("invalid function template return type", DiagnosticStage::Semantic);
	Type return_type;
	if (!SubstituteTemplateType(return_pattern, arguments, return_type))
		return Error("failed to substitute function template return type", DiagnosticStage::Semantic);
	const FunctionType* pattern_signature = FunctionSignature(function_template.declaration.type);
	if (!pattern_signature) return Error("invalid function template signature", DiagnosticStage::Semantic);
	FunctionType signature;
	signature.is_variadic = pattern_signature->is_variadic;
	declaration.parameter_types.Clear();
	for (const Type& parameter : pattern_signature->parameter_types) {
		Type substituted;
		if (!SubstituteTemplateType(parameter, arguments, substituted) ||
			!signature.parameter_types.Append(substituted))
			return Error("failed to substitute function template parameter", DiagnosticStage::Semantic);
	}
	for (const Type& parameter : function_template.declaration.parameter_types) {
		Type substituted;
		if (!SubstituteTemplateType(parameter, arguments, substituted) ||
			!declaration.parameter_types.Append(substituted))
			return Error("failed to substitute function template parameter", DiagnosticStage::Semantic);
	}
	stduint signature_id = InternFunctionType(signature);
	if (!signature_id) return false;
	declaration.type = return_type;
	TypeLayer function_layer = function_template.declaration.type.layers.begin()[
		function_template.declaration.type.layers.Count() - 1];
	function_layer.function_type_id = signature_id;
	if (!declaration.type.layers.Append(function_layer))
		return Error("not enough memory while building instantiated function type",
			DiagnosticStage::Semantic);
	AnalyzedFunction saved_function = function;
	Type saved_return_type = current_return_type;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	uni::Vector<UsingDirective> saved_using_directives = using_directives;
	uni::Vector<stduint> saved_namespaces = namespace_stack;
	uni::Vector<TemplateParameterSymbol> saved_template_parameters = active_template_parameters;
	uni::Vector<Type> saved_template_arguments = active_template_arguments;
	unsigned saved_next_value = next_value;
	unsigned saved_loop_depth = loop_depth;
	stduint saved_block = current_block;
	stduint saved_method_owner = active_method_owner;
	stduint saved_current_method_owner = current_method_owner;
	stduint saved_position = position;
	LanguageLinkage saved_linkage = current_linkage;
	stduint saved_active_instance = active_template_instance_symbol;
	stduint saved_symbol_limit = active_symbol_lookup_limit;
	stduint saved_object_limit = active_object_lookup_limit;
	stduint saved_template_limit = active_template_lookup_limit;
	stduint saved_alias_limit = active_alias_lookup_limit;
	stduint saved_alias_template_limit = active_alias_template_lookup_limit;
	stduint saved_record_limit = active_record_lookup_limit;
	stduint saved_namespace_limit = active_namespace_lookup_limit;
	stduint saved_using_limit = active_using_lookup_limit;
	bool saved_restricted_lookup = restrict_template_lookup;
	bool saved_alias_access = defer_type_alias_access;
	uni::Vector<stduint> namespace_path;
	for (stduint namespace_id = function_template.namespace_id; namespace_id;
		namespace_id = namespaces.begin()[namespace_id].parent)
		if (!namespace_path.Append(namespace_id))
			return Error("not enough memory while restoring template namespace",
				DiagnosticStage::Semantic);
	namespace_stack.Clear();
	if (!namespace_stack.Append(0))
		return Error("not enough memory while entering template namespace",
			DiagnosticStage::Semantic);
	for (stduint index = namespace_path.Count(); index; index--)
		if (!namespace_stack.Append(namespace_path.begin()[index - 1]))
			return Error("not enough memory while entering template namespace",
				DiagnosticStage::Semantic);
	active_template_parameters = function_template.parameters;
	active_template_arguments = arguments;
	active_template_instance_symbol = symbol_index;
	active_symbol_lookup_limit = function_template.visible_symbol_count;
	active_object_lookup_limit = function_template.visible_object_count;
	active_template_lookup_limit = function_template.visible_template_count;
	active_alias_lookup_limit = function_template.visible_alias_count;
	active_alias_template_lookup_limit = function_template.visible_alias_template_count;
	active_record_lookup_limit = function_template.visible_record_count;
	active_namespace_lookup_limit = function_template.visible_namespace_count;
	active_using_lookup_limit = function_template.visible_using_count;
	restrict_template_lookup = true;
	defer_type_alias_access = false;
	current_linkage = LanguageLinkage::Cpp;
	position = function_template.body_token;
	function = AnalyzedFunction();
	locals.Clear();
	scope_begins.Clear();
	// Call-site block directives are not part of a template definition's lookup context.
	for (stduint index = using_directives.Count(); index; index--)
		if (using_directives[index - 1].scope_depth) using_directives.Remove(index - 1);
	next_value = 0;
	current_block = 0;
	active_method_owner = 0;
	current_method_owner = 0;
	bool parsed = ParseFunction(declaration);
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
	active_method_owner = saved_method_owner;
	current_method_owner = saved_current_method_owner;
	position = saved_position;
	current_linkage = saved_linkage;
	active_template_instance_symbol = saved_active_instance;
	active_symbol_lookup_limit = saved_symbol_limit;
	active_object_lookup_limit = saved_object_limit;
	active_template_lookup_limit = saved_template_limit;
	active_alias_lookup_limit = saved_alias_limit;
	active_alias_template_lookup_limit = saved_alias_template_limit;
	active_record_lookup_limit = saved_record_limit;
	active_namespace_lookup_limit = saved_namespace_limit;
	active_using_lookup_limit = saved_using_limit;
	restrict_template_lookup = saved_restricted_lookup;
	defer_type_alias_access = saved_alias_access;
	FunctionTemplateInstance& instance =
		function_templates[template_index].instances[instance_index];
	instance.analyzing = false;
	instance.analyzed = parsed;
	return parsed;
}

}
