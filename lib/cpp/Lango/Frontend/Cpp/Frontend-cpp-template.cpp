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
		uni::Vector<TemplateArgument>& deduced, uni::Vector<unsigned char>& bound) {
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
		if (bound[parameter - 1]) return !deduced[parameter - 1].is_value && deduced[parameter - 1].type.IsSame(argument);
		deduced[parameter - 1].type = argument;
		bound[parameter - 1] = 1;
		return true;
	}

	bool DeduceRecordPatternList(const uni::Vector<TemplateArgument>& patterns,
		stduint parameter_count, const uni::Vector<TemplateArgument>& arguments,
		uni::Vector<TemplateArgument>& deduced) {
		if (patterns.Count() != arguments.Count()) return false;
		uni::Vector<unsigned char> bound;
		for (stduint index = 0; index < parameter_count; index++) {
			TemplateArgument empty;
			if (!deduced.Append(empty) || !bound.Append(0)) return false;
		}
		for (stduint index = 0; index < patterns.Count(); index++) {
			const TemplateArgument& pattern = patterns.begin()[index];
			const TemplateArgument& argument = arguments.begin()[index];
			if (pattern.is_value != argument.is_value) return false;
			if (!pattern.is_value) {
				if (!DeduceRecordPatternType(pattern.type, argument.type, deduced, bound)) return false;
			}
			else if (pattern.parameter_id) {
				stduint parameter = pattern.parameter_id - 1;
				if (parameter >= deduced.Count() ||
					(bound[parameter] && !deduced[parameter].IsSame(argument))) return false;
				deduced[parameter] = argument;
				bound[parameter] = 1;
			}
			else if (!pattern.IsSame(argument)) return false;
		}
		for (unsigned char value : bound) if (!value) return false;
		return true;
	}

	bool DeduceType(Type pattern, const Value& value,
		uni::Vector<TemplateArgument>& deduced, uni::Vector<unsigned char>& bound) {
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
			if (bound[parameter - 1]) return !deduced[parameter - 1].is_value && deduced[parameter - 1].type.IsSame(argument);
			deduced[parameter - 1].type = argument;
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
	const uni::Vector<TemplateArgument>& arguments, uni::Vector<TemplateArgument>& deduced) const {
	deduced.Clear();
	return DeduceRecordPatternList(specialization.argument_patterns,
		specialization.parameters.Count(), arguments, deduced);
}

bool Parser::IsRecordTemplateMoreSpecialized(const RecordTemplateSpecialization& left,
	const RecordTemplateSpecialization& right, bool& result) const {
	uni::Vector<TemplateArgument> right_deduced, left_deduced;
	bool right_accepts_left = DeduceRecordPatternList(right.argument_patterns,
		right.parameters.Count(), left.argument_patterns, right_deduced);
	bool left_accepts_right = DeduceRecordPatternList(left.argument_patterns,
		left.parameters.Count(), right.argument_patterns, left_deduced);
	result = right_accepts_left && !left_accepts_right;
	return true;
}

bool Parser::SubstituteTemplateType(const Type& pattern,
	const uni::Vector<TemplateArgument>& arguments, Type& result, stduint pack_element) const {
	if (pattern.kind != TypeKind::TemplateParameter) {
		result = pattern;
		return true;
	}
	stduint parameter = pattern.template_parameter_id;
	if (!parameter || parameter > arguments.Count()) return false;
	if (arguments.begin()[parameter - 1].is_value) return false;
	const TemplateArgument& argument = arguments.begin()[parameter - 1];
	if (argument.is_pack) {
		if (pack_element >= argument.pack_types.Count()) return false;
		result = argument.pack_types.begin()[pack_element];
	}
	else result = argument.type;
	result.is_pack_expansion = false;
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

bool Parser::SubstituteTemplateType(const Declarator& pattern,
	const uni::Vector<TemplateArgument>& arguments, Declarator& result) {
	result = pattern;
	Type return_pattern, return_type;
	if (!pattern.type.RemoveFunction(return_pattern) ||
		!SubstituteTemplateType(return_pattern, arguments, return_type))
		return Error("failed to substitute template return type", DiagnosticStage::Semantic);
	const FunctionType* pattern_signature = FunctionSignature(pattern.type);
	if (!pattern_signature) return Error("invalid function template signature", DiagnosticStage::Semantic);
	result.parameter_names.Clear();
	result.parameter_types.Clear();
	result.parameter_defaults.Clear();
	FunctionType signature;
	signature.is_variadic = pattern_signature->is_variadic;
	signature.is_const_member = pattern_signature->is_const_member;
	for (stduint index = 0; index < pattern.parameter_types.Count(); index++) {
		const Type& parameter = pattern.parameter_types.begin()[index];
		stduint count = 1;
		if (parameter.is_pack_expansion) {
			stduint id = parameter.template_parameter_id;
			if (!id || id > arguments.Count() || !arguments.begin()[id - 1].is_pack)
				return Error("invalid type pack substitution", DiagnosticStage::Semantic);
			count = arguments.begin()[id - 1].pack_types.Count();
		}
		for (stduint element = 0; element < count; element++) {
			Type substituted;
			if (!SubstituteTemplateType(parameter, arguments, substituted,
				parameter.is_pack_expansion ? element : stduint(-1)))
				return Error("failed to substitute template parameter type", DiagnosticStage::Semantic);
			uni::String name = pattern.parameter_names.begin()[index];
			if (parameter.is_pack_expansion) {
				name += ".$";
				char digits[32];
				stduint number = element, length = 0;
				do { digits[length++] = '0' + number % 10; number /= 10; } while (number);
				while (length) name << digits[--length];
			}
			stduint argument = index < pattern.parameter_defaults.Count() ? pattern.parameter_defaults.begin()[index] : 0;
			if (!signature.parameter_types.Append(substituted) ||
				!result.parameter_types.Append(substituted) || !result.parameter_names.Append(name) ||
				!result.parameter_defaults.Append(argument))
				return Error("not enough memory while expanding function parameter types", DiagnosticStage::Semantic);
		}
	}
	stduint signature_id = InternFunctionType(signature);
	TypeLayer function_layer = pattern.type.layers.begin()[pattern.type.layers.Count() - 1];
	function_layer.function_type_id = signature_id;
	result.type = return_type;
	return signature_id && result.type.layers.Append(function_layer) ? true :
		Error("not enough memory while forming template instance type", DiagnosticStage::Semantic);
}

bool Parser::TryTemplateInstance(const FunctionTemplateSymbol& function_template,
	const uni::Vector<Value>& call_arguments, const uni::Vector<TemplateArgument>& explicit_arguments,
	uni::Vector<TemplateArgument>& deduced, bool& viable) {
	viable = false;
	const FunctionType* pattern_signature = FunctionSignature(function_template.declaration.type);
	if (!pattern_signature || pattern_signature->is_variadic) return true;
	deduced.Clear();
	uni::Vector<unsigned char> bound;
	for (stduint index = 0; index < function_template.parameters.Count(); index++) {
		TemplateArgument empty;
		empty.is_pack = function_template.parameters.begin()[index].is_pack;
		if (!deduced.Append(empty) || !bound.Append(0))
			return Error("not enough memory while deducing function template arguments",
				DiagnosticStage::Semantic);
	}
	bool has_pack = function_template.parameters.Count() &&
		function_template.parameters.begin()[function_template.parameters.Count() - 1].is_pack;
	stduint explicit_fixed = has_pack ? deduced.Count() - 1 : deduced.Count();
	if (!has_pack && explicit_arguments.Count() > deduced.Count()) return true;
	for (stduint index = 0; index < explicit_arguments.Count(); index++) {
		if (index >= explicit_fixed) {
			const TemplateArgument& argument = explicit_arguments.begin()[index];
			if (argument.is_value || argument.is_pack) return true;
			if (!deduced[explicit_fixed].pack_types.Append(argument.type))
				return Error("not enough memory while binding an explicit type pack", DiagnosticStage::Semantic);
			bound[explicit_fixed] = 1;
			continue;
		}
		if (function_template.parameters.begin()[index].is_value != explicit_arguments.begin()[index].is_value) return true;
		deduced[index] = explicit_arguments.begin()[index];
		if (deduced[index].is_value) {
			Type expected;
			if (!SubstituteTemplateType(function_template.parameters.begin()[index].type, deduced, expected) ||
				!expected.IsInteger()) return true;
			expected.RemoveTopLevelCV();
			Type source = deduced[index].type;
			source.RemoveTopLevelCV();
			if ((expected.kind == TypeKind::Enum || source.scoped_enum) && !expected.IsSame(source)) return true;
			frontend_c_detail::NumericConstant converted;
			converted.type = source.CArithmeticType();
			converted.bits = deduced[index].bits;
			unsigned from_bits = frontend_c_detail::IntegerTypeBits(converted.type, data_layout);
			unsigned to_bits = frontend_c_detail::IntegerTypeBits(expected.CArithmeticType(), data_layout);
			bool negative = source.kind != TypeKind::Bool && !source.is_unsigned &&
				(converted.bits & (uint64(1) << (from_bits - 1)));
			if (!frontend_c_detail::ConvertNumericConstant(converted, expected.CArithmeticType(), data_layout)) return true;
			bool converted_negative = expected.kind != TypeKind::Bool && !expected.is_unsigned &&
				(converted.bits & (uint64(1) << (to_bits - 1)));
			uint64 normalized = converted.bits;
			if (negative != converted_negative ||
				!frontend_c_detail::ConvertNumericConstant(converted, source.CArithmeticType(), data_layout)) return true;
			uint64 mask = from_bits == 64 ? ~uint64(0) : (uint64(1) << from_bits) - 1;
			if ((converted.bits & mask) != (deduced[index].bits & mask)) return true;
			if (converted_negative && to_bits < 64) normalized |= ~((uint64(1) << to_bits) - 1);
			deduced[index].type = expected;
			deduced[index].bits = normalized;
		}
		bound[index] = 1;
	}
	stduint pattern_count = pattern_signature->parameter_types.Count();
	bool expansion = pattern_count && pattern_signature->parameter_types.begin()[pattern_count - 1].is_pack_expansion;
	stduint fixed_count = expansion ? pattern_count - 1 : pattern_count;
	if (call_arguments.Count() < fixed_count || (!expansion && call_arguments.Count() != fixed_count)) return true;
	for (stduint index = 0; index < fixed_count; index++) {
		const Type& pattern = pattern_signature->parameter_types.begin()[index];
		if (pattern.kind == TypeKind::TemplateParameter &&
			pattern.template_parameter_id <= explicit_arguments.Count()) continue;
		if (!DeduceType(pattern, call_arguments.begin()[index], deduced, bound)) return true;
	}
	if (expansion) {
		Type pattern = pattern_signature->parameter_types.begin()[fixed_count];
		pattern.is_pack_expansion = false;
		stduint id = pattern.template_parameter_id;
		if (!id || id > deduced.Count() || !deduced[id - 1].is_pack) return true;
		stduint explicit_count = deduced[id - 1].pack_types.Count();
		if (call_arguments.Count() - fixed_count < explicit_count) return true;
		for (stduint index = fixed_count; index < call_arguments.Count(); index++) {
			stduint offset = index - fixed_count;
			if (offset < explicit_count) continue;
			uni::Vector<TemplateArgument> element_arguments = deduced;
			uni::Vector<unsigned char> element_bound = bound;
			element_arguments[id - 1] = TemplateArgument();
			element_bound[id - 1] = 0;
			if (!DeduceType(pattern, call_arguments.begin()[index], element_arguments, element_bound) ||
				!element_bound[id - 1]) return true;
			if (!deduced[id - 1].pack_types.Append(element_arguments[id - 1].type))
				return Error("not enough memory while deducing a type parameter pack", DiagnosticStage::Semantic);
		}
		bound[id - 1] = 1;
	}
	if (has_pack) bound[bound.Count() - 1] = 1;
	for (unsigned char is_bound : bound)
		if (!is_bound) return true;
	viable = true;
	return true;
}

bool Parser::TryTemplateInstance(stduint template_index,
	const uni::Vector<Value>& call_arguments, const uni::Vector<TemplateArgument>& explicit_arguments,
	stduint& symbol_index, bool& viable) {
	viable = false;
	if (template_index >= function_templates.Count())
		return Error("invalid function template candidate", DiagnosticStage::Semantic);
	const FunctionTemplateSymbol function_template = function_templates.begin()[template_index];
	uni::Vector<TemplateArgument> deduced;
	if (!TryTemplateInstance(function_template, call_arguments, explicit_arguments, deduced, viable)) return false;
	if (!viable) return true;
	viable = false;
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
	Declarator declaration;
	if (!SubstituteTemplateType(function_template.declaration, deduced, declaration)) return false;
	const FunctionType* found_signature = FunctionSignature(declaration.type);
	if (!found_signature) return Error("invalid instantiated template signature", DiagnosticStage::Semantic);
	const FunctionType signature = *found_signature;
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
	symbol.type = declaration.type;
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
	for (const TemplateArgument& argument : deduced)
		if (!instance.arguments.Append(argument))
			return Error("not enough memory while caching function template specialization",
				DiagnosticStage::Semantic);
	if (!function_templates[template_index].instances.Append(instance))
		return Error("not enough memory while caching function template specialization",
			DiagnosticStage::Semantic);
	symbol_index = symbols.Count() - 1;
	viable = true;
	return true;
}

bool Parser::InstantiateRecordTemplate(stduint template_index, Type& type) {
	if (template_index >= record_templates.Count())
		return Error("invalid class template identity", DiagnosticStage::Semantic);
	stduint initializer = position;
	AnalyzedFunction saved_function = function;
	unsigned saved_next = next_value;
	stduint saved_block = current_block;
	bool saved_template_argument = parsing_template_argument;
	parsing_template_argument = false;
	if (!function.blocks.Count()) {
		AnalyzedBlock root;
		if (!function.blocks.Append(root)) return Error("not enough memory while analyzing deduction initializer");
		current_block = 0;
	}
	if (Match("=") && !Is("{")) {
		parsing_template_argument = saved_template_argument;
		return Error("class template deduction currently requires a braced initializer", DiagnosticStage::Semantic);
	}
	bool braced = Match("{");
	if (!braced && !Match("(")) {
		parsing_template_argument = saved_template_argument;
		return Error("class template argument deduction requires an initializer", DiagnosticStage::Semantic);
	}
	const char* closing = braced ? "}" : ")";
	uni::Vector<Value> values;
	bool parsed = true;
	if (!Is(closing)) for (;;) {
		Value argument;
		if (!ParseAssignment(argument) || !values.Append(argument)) { parsed = false; break; }
		if (!Match(",") || (braced && Is(closing))) break;
	}
	if (parsed) parsed = Require(closing, "expected end of class deduction initializer");
	function = saved_function;
	next_value = saved_next;
	current_block = saved_block;
	parsing_template_argument = saved_template_argument;
	position = initializer;
	if (!parsed) return false;
	stduint selected = stduint(-1);
	uni::Vector<TemplateArgument> selected_arguments;
	uni::Vector<TemplateArgument> no_explicit_arguments;
	for (stduint index = 0; index < deduction_guides.Count(); index++) {
		const DeductionGuideSymbol guide = deduction_guides.begin()[index];
		if (guide.target_template_id != template_index + 1 || guide.result.declaration_token >= initializer) continue;
		uni::Vector<TemplateArgument> arguments;
		bool viable;
		if (!TryTemplateInstance(guide.pattern, values, no_explicit_arguments, arguments, viable)) return false;
		if (!viable) continue;
		if (selected != stduint(-1))
			return Error("ambiguous class template deduction guides", DiagnosticStage::Semantic);
		selected = index;
		selected_arguments = arguments;
	}
	if (selected == stduint(-1))
		return Error("no matching explicit class template deduction guide", DiagnosticStage::Semantic);
	const DeductionGuideSymbol guide = deduction_guides.begin()[selected];
	stduint alias_index = alias_templates.Count();
	if (!alias_templates.Append(guide.result))
		return Error("not enough memory while substituting deduction guide", DiagnosticStage::Semantic);
	parsed = ParseAliasTemplate(alias_index, selected_arguments, type);
	alias_templates.Remove(alias_index);
	return parsed;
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
	uni::Vector<TemplateArgument> arguments = function_template.instances.begin()[instance_index].arguments;
	Declarator declaration;
	if (!SubstituteTemplateType(function_template.declaration, arguments, declaration)) return false;
	AnalyzedFunction saved_function = function;
	Type saved_return_type = current_return_type;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	uni::Vector<UsingDirective> saved_using_directives = using_directives;
	uni::Vector<stduint> saved_namespaces = namespace_stack;
	uni::Vector<TemplateParameterSymbol> saved_template_parameters = active_template_parameters;
	uni::Vector<TemplateArgument> saved_template_arguments = active_template_arguments;
	bool saved_template_argument = parsing_template_argument;
	parsing_template_argument = false;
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
	stduint saved_record_template_limit = active_record_template_lookup_limit;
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
	active_record_template_lookup_limit = function_template.visible_record_template_count;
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
	parsing_template_argument = saved_template_argument;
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
	active_record_template_lookup_limit = saved_record_template_limit;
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
