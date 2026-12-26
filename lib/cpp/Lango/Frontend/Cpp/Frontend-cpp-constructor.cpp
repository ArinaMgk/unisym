// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend Constructors and Deferred Member Definitions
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

bool Parser::SkipBalancedGroup() {
	uni::Vector<char> closers;
	if (!Is("(") && !Is("{") && !Is("[")) return Error("expected a parenthesized or braced group");
	do {
		if (!Current()) return Error("unterminated group in member definition");
		char opening = Is("(") ? '(' : Is("{") ? '{' : Is("[") ? '[' : 0;
		if (opening) {
			if (closers.Count() >= 256) return Error("member definition nesting limit exceeded");
			if (!closers.Append(opening == '(' ? ')' : opening == '{' ? '}' : ']'))
				return Error("not enough memory while scanning member definition");
		}
		else if (Is(")") || Is("}") || Is("]")) {
			char closing = Current()->spelling.reference()[0];
			if (!closers.Count() || closers.begin()[closers.Count() - 1] != closing)
				return Error("mismatched delimiter in member definition");
			closers.Remove(closers.Count() - 1);
		}
		position++;
	} while (closers.Count());
	return true;
}

bool Parser::DeferMemberDefinition(const Declarator& declaration, stduint record_id) {
	for (const PendingMemberDefinition& previous : pending_member_definitions)
		if (previous.record_id == record_id && previous.declaration.type.IsSame(declaration.type) &&
			previous.declaration.function_kind == declaration.function_kind &&
			!StrCompare(previous.declaration.name.reference(), declaration.name.reference()))
			return Error("redefinition of member function", DiagnosticStage::Semantic);
	PendingMemberDefinition pending;
	pending.declaration = declaration;
	pending.record_id = record_id;
	pending.body_token = position;
	if (declaration.function_kind == FunctionKind::Constructor && Match(":")) {
		do {
			uni::String member;
			if (!ReadIdentifier(member, "expected member name in constructor initializer") ||
				!SkipBalancedGroup()) return false;
		} while (Match(","));
	}
	if (!Is("{") || !SkipBalancedGroup()) return Error("expected member function body");
	if (!pending_member_definitions.Append(pending)) return Error("not enough memory for deferred member definition");
	return true;
}

bool Parser::AnalyzeMemberDefinitions(stduint record_id) {
	for (stduint index = 0; index < default_arguments.Count(); index++) {
		stduint owner = default_arguments.begin()[index].owner_record_id;
		while (owner && owner != record_id) owner = records[owner - 1].owner_record_id;
		if (owner && !AnalyzeDefaultArgument(index + 1)) return false;
	}
	AnalyzedFunction saved_function = function;
	Type saved_return = current_return_type;
	uni::Vector<Local> saved_locals = locals;
	uni::Vector<ScopeFrame> saved_scopes = scope_begins;
	unsigned saved_next = next_value, saved_loop = loop_depth;
	stduint saved_block = current_block, saved_position = position;
	stduint saved_owner = current_method_owner, saved_active = active_method_owner;
	bool saved_static = active_method_is_static;
	for (stduint index = 0; index < pending_member_definitions.Count(); index++) {
		stduint owner = pending_member_definitions.begin()[index].record_id;
		while (owner && owner != record_id) owner = records[owner - 1].owner_record_id;
		if (!owner) continue;
		PendingMemberDefinition pending = pending_member_definitions.begin()[index];
		bool analyzed = false;
		for (const FunctionSymbol& symbol : symbols)
			if (symbol.owner_record_id == pending.record_id && symbol.is_defined &&
				symbol.function_kind == pending.declaration.function_kind &&
				symbol.type.IsSame(pending.declaration.type) &&
				!StrCompare(symbol.source_name.reference(), pending.declaration.name.reference())) analyzed = true;
		if (analyzed) continue;
		position = pending.body_token;
		current_method_owner = pending.record_id;
		if (!ParseFunction(pending.declaration)) return false;
	}
	function = saved_function;
	current_return_type = saved_return;
	locals = saved_locals;
	scope_begins = saved_scopes;
	next_value = saved_next;
	loop_depth = saved_loop;
	current_block = saved_block;
	position = saved_position;
	current_method_owner = saved_owner;
	active_method_owner = saved_active;
	active_method_is_static = saved_static;
	return true;
}

bool Parser::ParseConstructor(stduint record_id, MemberAccess access,
	const DeclarationSpecifiers& specifiers, bool out_of_class) {
	if (specifiers.is_static) return Error("constructor cannot be static", DiagnosticStage::Semantic);
	Declarator declaration;
	if (!ReadIdentifier(declaration.name, "expected constructor name")) return false;
	if (StrCompare(declaration.name.reference(), records.begin()[record_id - 1].source_name.reference()))
		return Error("constructor name must match its record", DiagnosticStage::Semantic);
	declaration.function_kind = FunctionKind::Constructor;
	declaration.specifiers = specifiers;
	declaration.type.kind = TypeKind::Void;
	declaration.has_parameter_list = true;
	FunctionType signature;
	stduint saved_owner = current_method_owner;
	current_method_owner = record_id;
	bool parsed = ParseParameters(declaration.parameter_names, declaration.parameter_types,
		declaration.parameter_defaults, signature.is_variadic, 0);
	current_method_owner = saved_owner;
	if (!parsed) return false;
	if (signature.is_variadic) return Error("variadic constructors are not supported", DiagnosticStage::Semantic);
	signature.parameter_types = declaration.parameter_types;
	if (signature.parameter_types.Count() == 1) {
		Type parameter = signature.parameter_types.begin()[0];
		if (parameter.IsReference()) parameter.RemoveReference(parameter);
		if (parameter.IsRecord() && parameter.record_id == record_id)
			return Error("user-declared copy constructors are not supported", DiagnosticStage::Semantic);
	}
	TypeLayer layer;
	layer.kind = TypeLayerKind::Function;
	layer.function_type_id = InternFunctionType(signature);
	if (!layer.function_type_id || !declaration.type.layers.Append(layer))
		return Error("not enough memory for constructor type");
	if (Match("=")) {
		if (!Require("delete", "expected delete after '=' in constructor definition")) return false;
		if (!Is(";")) return Error("expected ';' after deleted constructor definition");
		declaration.specifiers.is_deleted = true;
	}
	bool definition = Is("{") || Is(":");
	if (definition && !out_of_class) declaration.specifiers.is_inline = true;
	bool previous_declaration = false;
	for (const FunctionSymbol& symbol : symbols)
		if (symbol.owner_record_id == record_id && symbol.function_kind == FunctionKind::Constructor &&
			symbol.type.IsSame(declaration.type)) previous_declaration = true;
	if (out_of_class && !previous_declaration)
		return Error("out-of-class constructor requires a matching declaration", DiagnosticStage::Semantic);
	if (!out_of_class && previous_declaration)
		return Error("duplicate constructor declaration", DiagnosticStage::Semantic);
	current_method_owner = record_id;
	stduint symbol_index;
	bool added = AddSymbol(declaration.name, declaration.type, symbol_index, false,
		declaration.specifiers, FunctionKind::Constructor);
	current_method_owner = saved_owner;
	if (!added) return false;
	if (!RegisterDefaultArguments(declaration, symbol_index)) return false;
	if (!out_of_class) symbols[symbol_index].access = access;
	records[record_id - 1].has_constructor = true;
	if (!declaration.specifiers.is_deleted) records[record_id - 1].has_user_provided_constructor = true;
	if (!definition) return Require(";", "expected ';' after constructor declaration");
	if (!out_of_class) return DeferMemberDefinition(declaration, record_id);
	current_method_owner = record_id;
	parsed = ParseFunction(declaration);
	current_method_owner = saved_owner;
	return parsed;
}

bool Parser::ParseOutOfClassDestructor(const DeclarationSpecifiers& specifiers, bool& matched) {
	matched = false;
	for (stduint index = position; index + 2 < tokens.Count(); index++) {
		if (index >= 2 && !StrCompare(tokens.begin()[index].spelling.reference(), "~") &&
			!StrCompare(tokens.begin()[index - 1].spelling.reference(), ":") &&
			!StrCompare(tokens.begin()[index - 2].spelling.reference(), ":")) {
			matched = true;
			break;
		}
		if (!StrCompare(tokens.begin()[index].spelling.reference(), ";") ||
			!StrCompare(tokens.begin()[index].spelling.reference(), "{")) break;
	}
	if (!matched) return true;
	bool qualified = MatchScopeResolution();
	stduint namespace_id = qualified ? 0 : CurrentNamespace(), record_id = 0;
	for (;;) {
		uni::String component;
		if (!ReadIdentifier(component, "expected record name before destructor")) return false;
		if (!MatchScopeResolution())
			return Error("expected '::' before destructor name", DiagnosticStage::Parser);
		NameLookup found = record_id ? LookupRecordName(component.reference(), record_id) :
			qualified ? LookupName(component.reference(), namespace_id) : LookupName(component.reference());
		if (found.kind == NameKind::Ambiguous)
			return Error("ambiguous destructor qualifier", DiagnosticStage::Semantic);
		if (found.kind == NameKind::LookupFailure)
			return Error("not enough memory while looking up destructor qualifier", DiagnosticStage::Semantic);
		if (AliasType(found) || found.kind == NameKind::Record) {
			Type type;
			if (!ResolveTypeAlias(found, type)) return false;
			if (!type.IsRecord())
				return Error("destructor qualifier requires a record type", DiagnosticStage::Semantic);
			found.kind = NameKind::Record;
			found.index = type.record_id - 1;
		}
		if (found.kind == NameKind::Namespace) namespace_id = found.index;
		else if (found.kind == NameKind::Record) {
			record_id = found.index + 1;
			namespace_id = records.begin()[found.index].namespace_id;
		}
		else return Error("unknown destructor qualifier", DiagnosticStage::Semantic);
		qualified = true;
		if (Is("~")) {
			if (!record_id) return Error("destructor qualifier must name a record", DiagnosticStage::Semantic);
			if (records.begin()[record_id - 1].namespace_id != CurrentNamespace())
				return Error("define the destructor inside its enclosing namespace", DiagnosticStage::Semantic);
			return ParseDestructor(record_id, MemberAccess::Public, specifiers, true);
		}
	}
}

bool Parser::ParseDestructor(stduint record_id, MemberAccess access,
	const DeclarationSpecifiers& specifiers, bool out_of_class) {
	if (specifiers.is_static)
		return Error("destructor cannot be static", DiagnosticStage::Semantic);
	if (!Match("~")) return Error("expected '~' before destructor name");
	Declarator declaration;
	if (!ReadIdentifier(declaration.name, "expected destructor name")) return false;
	if (StrCompare(declaration.name.reference(), records.begin()[record_id - 1].source_name.reference()))
		return Error("destructor name must match its record", DiagnosticStage::Semantic);
	declaration.function_kind = FunctionKind::Destructor;
	declaration.specifiers = specifiers;
	declaration.type.kind = TypeKind::Void;
	declaration.has_parameter_list = true;
	FunctionType signature;
	stduint saved_owner = current_method_owner;
	current_method_owner = record_id;
	bool parsed = ParseParameters(declaration.parameter_names, declaration.parameter_types,
		declaration.parameter_defaults, signature.is_variadic, 0);
	current_method_owner = saved_owner;
	if (!parsed) return false;
	if (signature.is_variadic || signature.parameter_types.Count())
		return Error("destructor cannot have parameters", DiagnosticStage::Semantic);
	while (Is("override") || Is("final")) {
		if (Match("override")) {
			if (declaration.specifiers.is_override)
				return Error("duplicate override specifier", DiagnosticStage::Semantic);
			declaration.specifiers.is_override = true;
		}
		else {
			if (declaration.specifiers.is_final)
				return Error("duplicate final specifier", DiagnosticStage::Semantic);
			declaration.specifiers.is_final = true;
		}
	}
	TypeLayer layer;
	layer.kind = TypeLayerKind::Function;
	layer.function_type_id = InternFunctionType(signature);
	if (!layer.function_type_id || !declaration.type.layers.Append(layer))
		return Error("not enough memory for destructor type");
	bool defaulted = false;
	bool pure_virtual = false;
	if (Match("=")) {
		if (Match("delete")) declaration.specifiers.is_deleted = true;
		else if (Match("default")) defaulted = true;
		else if (Match("0")) {
			pure_virtual = true;
			declaration.specifiers.is_pure_virtual = true;
			declaration.specifiers.is_virtual = true;
		}
		else return Error("expected delete, default, or 0 after '=' in destructor definition");
		if (!Require(";", "expected ';' after destructor definition")) return false;
	}
	else if (!Is("{") && !Require(";", "expected ';' or destructor body")) return false;
	if (Is("{") && !out_of_class) declaration.specifiers.is_inline = true;
	if (!defaulted && !declaration.specifiers.is_deleted && !pure_virtual && !Is("{")) return true;
	current_method_owner = record_id;
	stduint symbol_index;
	bool added = AddSymbol(declaration.name, declaration.type, symbol_index, false,
		declaration.specifiers, FunctionKind::Destructor);
	current_method_owner = saved_owner;
	if (!added) return false;
	if (!out_of_class) symbols[symbol_index].access = access;
	if (defaulted) symbols[symbol_index].is_defined = true;
	if (declaration.specifiers.is_deleted || defaulted || pure_virtual) return true;
	if (!out_of_class) return DeferMemberDefinition(declaration, record_id);
	current_method_owner = record_id;
	parsed = ParseFunction(declaration);
	current_method_owner = saved_owner;
	return parsed;
}

bool Parser::ParseConstructorCall(Value& destination, bool list_initialization,
	bool base_subobject) {
	if (!base_subobject && !CheckObjectMaterialization(destination.type)) return false;
	uni::Vector<Value> arguments;
	bool parentheses = !list_initialization && Match("(");
	if (list_initialization && !Require("{", "expected '{' before constructor arguments")) return false;
	const char* closing = list_initialization ? "}" : ")";
	if ((parentheses || list_initialization) && !Is(closing)) {
		do {
			Value argument;
			ConstantValue constant;
			Type inferred;
			inferred.kind = TypeKind::Void;
			if (!ParseConstantInitializer(inferred, argument, constant, false, false, false, true))
				return false;
			argument.constant = constant;
			if (!arguments.Append(argument)) return Error("not enough memory for constructor arguments");
			if (!Match(",")) break;
			if (list_initialization && Is(closing)) break;
		} while (true);
	}
	if ((parentheses || list_initialization) && !Require(closing, "expected closing constructor delimiter")) return false;
	if (arguments.Count() == 1 && arguments.begin()[0].type.IsRecord() &&
		arguments.begin()[0].type.record_id == destination.type.record_id)
		return EmitRecordCopy(arguments.begin()[0], destination);
	if (!records.begin()[destination.type.record_id - 1].has_constructor && !arguments.Count())
		return DefaultInitializeObject(destination);
	return EmitConstructorCall(destination, arguments, list_initialization);
}

bool Parser::EmitConstructorCall(Value& destination, uni::Vector<Value>& arguments, bool list_initialization) {
	if (destination.under_aligned)
		return Error("constructor receiver is under-aligned", DiagnosticStage::Semantic);
	uni::Vector<stduint> candidates;
	for (stduint index = 0; index < symbols.Count(); index++)
		if (symbols.begin()[index].owner_record_id == destination.type.record_id &&
			symbols.begin()[index].function_kind == FunctionKind::Constructor &&
			!candidates.Append(index)) return Error("not enough memory for constructor candidates");
	stduint selected;
	if (!SelectFunctionOverload(candidates, arguments, selected, true)) return false;
	FunctionSymbol constructor = symbols.begin()[selected];
	if (constructor.access != MemberAccess::Public &&
		active_method_owner != constructor.owner_record_id &&
		!(constructor.access == MemberAccess::Protected &&
			IsDerivedFrom(active_method_owner, constructor.owner_record_id)))
		return Error("constructor is not accessible", DiagnosticStage::Semantic);
	FunctionType signature = *FunctionSignature(constructor.type);
	stduint supplied = arguments.Count();
	if (!EmitDefaultArguments(selected, arguments, true)) return false;
	AnalyzedNode call;
	call.kind = SyntaxKind::Call;
	call.source_token = position;
	call.source_type.kind = TypeKind::Void;
	call.type = clover::Type::Void;
	call.is_initialization = true;
	call.callee = constructor.linkage_name;
	AnalyzedCallArgument receiver;
	receiver.value = destination.value;
	if (!call.call_arguments.Append(receiver) || !call.operands.Append(receiver.value))
		return Error("not enough memory for constructor receiver");
	for (stduint index = 0; index < arguments.Count(); index++) {
		Value argument = arguments.begin()[index];
		const Type& parameter = signature.parameter_types.begin()[index];
		stduint parent_block = current_block;
		if (argument.initializer_block != stduint(-1)) current_block = argument.initializer_block;
		if (list_initialization && index < supplied && !parameter.IsReference() &&
			!CheckListInitialization(argument, parameter, argument.constant)) return false;
		if (!ConvertForAssignment(argument, parameter)) return false;
		if (!parameter.IsReference() && argument.type.IsInteger() && !ConvertInteger(argument, ABIType(parameter))) return false;
		current_block = parent_block;
		AnalyzedCallArgument passed;
		passed.value = argument.value;
		if (!call.call_arguments.Append(passed) || !call.operands.Append(passed.value))
			return Error("not enough memory while passing constructor argument");
	}
	return CurrentBlock().nodes.Append(call) ? true : Error("not enough memory for constructor call");
}

bool Parser::ParseConstructorInitializers(stduint record_id) {
	struct MemberInitializer {
		stduint member = 0;
		stduint base_record_id = 0;
		stduint token = 0;
		bool is_base = false;
		uni::Vector<stduint> path;
	};
	uni::Vector<MemberInitializer> initializers;
	const RecordSymbol record = records.begin()[record_id - 1];
	if (Match(":")) {
		do {
			uni::String name;
			if (!ReadIdentifier(name, "expected member name in constructor initializer")) return false;
			stduint base_record_id = 0;
			for (const RecordBase& base : record.bases)
				if (!StrCompare(records.begin()[base.record_id - 1].source_name.reference(),
					name.reference())) base_record_id = base.record_id;
			if (base_record_id) {
				for (const MemberInitializer& previous : initializers)
					if (previous.is_base && previous.base_record_id == base_record_id)
						return Error("duplicate base class initializer", DiagnosticStage::Semantic);
				MemberInitializer initializer;
				initializer.is_base = true;
				initializer.base_record_id = base_record_id;
				initializer.token = position;
				if (!SkipBalancedGroup() || !initializers.Append(initializer))
					return Error("invalid base class initializer");
				continue;
			}
			NameLookup found = LookupRecordName(name.reference(), record_id);
			if (found.kind != NameKind::Member)
				return Error("constructor initializer does not name a direct base or data member",
					DiagnosticStage::Semantic);
			MemberInitializer initializer;
			initializer.path = found.member_path;
			if (!initializer.path.Append(found.index)) return Error("not enough memory for constructor member path");
			initializer.member = initializer.path.begin()[0];
			for (const MemberInitializer& previous : initializers) {
				if (previous.is_base) continue;
				stduint owner = record_id;
				bool same = previous.path.Count() == initializer.path.Count();
				for (stduint step = 0; step < previous.path.Count() && step < initializer.path.Count(); step++) {
					if (previous.path.begin()[step] != initializer.path.begin()[step]) {
						if (records[owner - 1].kind == RecordKind::Union)
							return Error("constructor cannot initialize two alternatives of one union", DiagnosticStage::Semantic);
						same = false;
						break;
					}
					const Type& child = records[owner - 1].members.begin()[initializer.path.begin()[step]].type;
					owner = child.IsRecord() ? child.record_id : owner;
				}
				if (same) return Error("duplicate constructor member initializer", DiagnosticStage::Semantic);
			}
			initializer.token = position;
			if (!SkipBalancedGroup() || !initializers.Append(initializer))
				return Error("invalid constructor member initializer");
		} while (Match(","));
	}
	if (record.kind == RecordKind::Union && initializers.Count() > 1)
		return Error("union constructor can initialize only one member", DiagnosticStage::Semantic);
	stduint body = position;
	if (!Is("{")) return Error("expected constructor body");
	bool constant_constructor = symbols.begin()[function.symbol_index].is_constexpr;
	Value object;
	object.type.kind = TypeKind::Record;
	object.type.record_id = record_id;
	object.value = function.parameters.begin()[0].value;
	object.valid = object.is_lvalue = true;
	object.alignment = TypeAlignmentBytes(object.type);
	AnalyzedNode begin;
	begin.kind = SyntaxKind::ObjectInit;
	begin.source_type = object.type;
	begin.source_token = body;
	if (!begin.operands.Append(object.value) || !CurrentBlock().nodes.Append(begin))
		return Error("not enough memory while beginning construction");
	if (record.bases.Count()) {
		const RecordBase& base = record.bases.begin()[0];
		Value base_object = object;
		if (!AdjustToBase(base_object, base.record_id)) return false;
		const MemberInitializer* initializer = nullptr;
		for (const MemberInitializer& candidate : initializers)
			if (candidate.is_base && candidate.base_record_id == base.record_id) initializer = &candidate;
		if (initializer) {
			position = initializer->token;
			bool list_initialization = Match("{");
			if (!ParseConstructorCall(base_object, list_initialization, true)) return false;
		}
		else if (!DefaultInitializeObject(base_object)) return false;
	}
	if (!InitializeVirtualPointer(object)) return false;
	if (record.kind == RecordKind::Union && initializers.Count()) {
		AnalyzedNode activation = begin;
		activation.kind = SyntaxKind::AggregateInit;
		activation.member_index = initializers.begin()[0].member;
		if (!CurrentBlock().nodes.Append(activation)) return Error("not enough memory for union constructor");
	}
	struct MemberTarget {
		Value parent;
		uni::Vector<stduint> path;
	};
	uni::Vector<MemberTarget> targets;
	for (stduint index = record.members.Count(); index; index--) {
		if (record.kind == RecordKind::Union && (!initializers.Count() || initializers.begin()[0].member != index - 1)) continue;
		MemberTarget target;
		target.parent = object;
		if (!target.path.Append(index - 1) || !targets.Append(target)) return Error("not enough memory for constructor targets");
	}
	while (targets.Count()) {
		MemberTarget target = targets[targets.Count() - 1];
		targets.Remove(targets.Count() - 1);
		stduint index = target.path.begin()[target.path.Count() - 1];
		const MemberInitializer* initializer = nullptr;
		const MemberInitializer* descendant = nullptr;
		for (const MemberInitializer& candidate : initializers) {
			bool matches = candidate.path.Count() >= target.path.Count();
			for (stduint step = 0; matches && step < target.path.Count(); step++)
				matches = candidate.path.begin()[step] == target.path.begin()[step];
			if (matches) {
				descendant = &candidate;
				if (candidate.path.Count() == target.path.Count()) initializer = &candidate;
			}
		}
		const RecordMember member = records[target.parent.type.record_id - 1].members.begin()[index];
		if (!member.name.getByteCount() && !member.is_anonymous_record) continue;
		Value destination;
		if (!LowerMember(target.parent, member.name, destination, index)) return false;
		if (member.is_anonymous_record && descendant) {
			AnalyzedNode activation;
			activation.source_token = body;
			activation.source_type = destination.type;
			activation.kind = SyntaxKind::ObjectInit;
			if (!activation.operands.Append(destination.value) || !CurrentBlock().nodes.Append(activation))
				return Error("not enough memory for anonymous constructor target");
			const RecordSymbol nested = records[member.type.record_id - 1];
			stduint selected = descendant->path.begin()[target.path.Count()];
			if (nested.kind == RecordKind::Union) {
				activation.kind = SyntaxKind::AggregateInit;
				activation.member_index = selected;
				if (!CurrentBlock().nodes.Append(activation)) return Error("not enough memory for anonymous union activation");
			}
			for (stduint child = nested.members.Count(); child; child--) {
				if (nested.kind == RecordKind::Union && child - 1 != selected) continue;
				MemberTarget next;
				next.parent = destination;
				next.path = target.path;
				if (!next.path.Append(child - 1) || !targets.Append(next)) return Error("not enough memory for nested constructor target");
			}
			continue;
		}
		if (!initializer) {
			if (constant_constructor && (member.type.IsArithmetic() || member.type.IsPointer()))
				return Error("C++17 constexpr constructor must initialize every data member", DiagnosticStage::Semantic);
			if (!DefaultInitializeObject(destination)) return false;
			continue;
		}
		position = initializer->token;
		if (member.type.IsRecord() || member.type.IsArray()) {
			if (!ParseObjectInitializer(destination)) return false;
		}
		else {
			bool list = Match("{");
			const char* closing = list ? "}" : ")";
			if (!list && !Require("(", "expected '(' in constructor member initializer")) return false;
			Value source;
			if (Is(closing)) {
				if (!EmitConstant(0, source)) return false;
				source.is_null_pointer_constant = true;
			}
			else {
				ConstantValue constant;
				if (list ? !ParseListInitializer(member.type, source, constant, false) : !ParseAssignment(source)) return false;
				if (list) Match(",");
			}
			if (!Require(closing, "expected closing member initializer delimiter") ||
				!EmitStore(source, destination, true)) return false;
		}
	}
	if (constant_constructor && record.kind == RecordKind::Union && record.members.Count() && !initializers.Count())
		return Error("C++17 constexpr union constructor must initialize one member", DiagnosticStage::Semantic);
	position = body;
	return true;
}

bool Parser::InitializeVirtualPointer(const Value& destination) {
	Type object_type = destination.type;
	while (object_type.IsArray())
		if (!object_type.RemoveArray(object_type)) return false;
	if (!object_type.IsRecord() || object_type.record_id > records.Count()) return true;
	const RecordSymbol& record = records[object_type.record_id - 1];
	if (!record.has_virtual_functions) return true;
	if (!record.vtable_name.getByteCount())
		return Error("polymorphic record has no virtual table", DiagnosticStage::Lowering);

	ExpressionReference slot_address = destination.value;
	Type offset_type = Type::FromCArithmeticType(
		frontend_c_detail::PointerIntegerType(data_layout, true));
	Type byte_type;
	byte_type.integer_rank = IntegerRank::Char;
	byte_type.is_unsigned = true;
	if (record.vptr_offset_bits) {
		if (record.vptr_offset_bits % target.byte_bits)
			return Error("virtual pointer is not byte aligned", DiagnosticStage::Lowering);
		Value offset;
		if (!EmitConstant((stdsint)(record.vptr_offset_bits / target.byte_bits), offset, offset_type)) return false;
		AnalyzedNode address;
		address.source_token = position;
		address.kind = SyntaxKind::PtrAdd;
		address.source_type = byte_type;
		address.has_object_type = true;
		address.type = clover::Type::I8;
		address.has_result = true;
		address.result = NewValue(clover::Type::Ptr);
		if (!address.operands.Append(destination.value) || !address.operands.Append(offset.value) ||
			!CurrentBlock().nodes.Append(address))
			return Error("not enough memory while addressing virtual pointer", DiagnosticStage::Lowering);
		slot_address = address.result;
	}

	AnalyzedNode table_address;
	table_address.source_token = position;
	table_address.kind = SyntaxKind::GlobalAddr;
	table_address.source_type.kind = TypeKind::Void;
	table_address.source_type.AddPointer();
	table_address.type = clover::Type::Ptr;
	table_address.has_result = true;
	table_address.result = NewValue(clover::Type::Ptr);
	table_address.name = record.vtable_name;
	if (!CurrentBlock().nodes.Append(table_address))
		return Error("not enough memory while addressing virtual table", DiagnosticStage::Lowering);

	Type pointer_object = object_type;
	pointer_object.kind = TypeKind::Void;
	pointer_object.record_id = 0;
	pointer_object.layers.Clear();
	if (!pointer_object.AddPointer())
		return Error("not enough memory while describing virtual pointer", DiagnosticStage::Lowering);
	Value source;
	source.type = pointer_object;
	source.value = table_address.result;
	source.valid = true;
	Value destination_slot;
	destination_slot.type = pointer_object;
	destination_slot.value = slot_address;
	destination_slot.valid = destination_slot.is_lvalue = true;
	destination_slot.alignment = target.pointer_bits / target.byte_bits;
	return EmitStore(source, destination_slot, true);
}

bool Parser::DefaultInitializeObject(Value& destination) {
	const Type& type = destination.type;
	if (type.IsRecord() && records.begin()[type.record_id - 1].has_constructor) {
		uni::Vector<Value> arguments;
		return EmitConstructorCall(destination, arguments, false);
	}
	if (type.IsRecord() || type.IsArray()) {
		AnalyzedNode begin;
		begin.kind = SyntaxKind::ObjectInit;
		begin.source_type = type;
		begin.source_token = position;
		if (!begin.operands.Append(destination.value) || !CurrentBlock().nodes.Append(begin))
			return Error("not enough memory for implicit default initialization");
	}
	if (type.IsRecord() && records.begin()[type.record_id - 1].bases.Count()) {
		const RecordBase& base = records.begin()[type.record_id - 1].bases.begin()[0];
		Value base_object = destination;
		if (!AdjustToBase(base_object, base.record_id) || !DefaultInitializeObject(base_object)) return false;
	}
	if (type.IsRecord() && !InitializeVirtualPointer(destination)) return false;
	if (type.IsArray()) {
		Type element;
		if (!type.RemoveArray(element)) return Error("invalid array element type", DiagnosticStage::Semantic);
		if (!element.IsRecord() && !element.IsArray())
			return !element.IsConst() || Error("const array member requires an initializer", DiagnosticStage::Semantic);
		stduint count = type.layers.begin()[type.layers.Count() - 1].array_count;
		for (stduint index = 0; index < count; index++) {
			Value offset;
			if (!EmitConstant((stdsint)index, offset)) return false;
			AnalyzedNode address;
			address.kind = SyntaxKind::PtrAdd;
			address.source_token = position;
			address.source_type = element;
			address.has_object_type = true;
			address.type = clover::Type::I8;
			address.has_result = true;
			address.result = NewValue(clover::Type::Ptr);
			if (!address.operands.Append(destination.value) || !address.operands.Append(offset.value) ||
				!CurrentBlock().nodes.Append(address)) return Error("not enough memory for default array initialization");
			Value child;
			child.type = element;
			child.value = address.result;
			child.valid = child.is_lvalue = true;
			child.alignment = destination.alignment && destination.alignment < TypeAlignmentBytes(element) ?
				destination.alignment : TypeAlignmentBytes(element);
			child.under_aligned = destination.under_aligned;
			if (!DefaultInitializeObject(child)) return false;
		}
		return true;
	}
	if (type.IsRecord()) {
		const RecordSymbol record = records.begin()[type.record_id - 1];
		if (record.kind == RecordKind::Union)
			return !RequiresConstruction(type) || Error("implicit union default constructor is deleted", DiagnosticStage::Semantic);
		struct AccessScope {
			stduint& owner;
			stduint previous;
			AccessScope(stduint& active, stduint record_id) : owner(active), previous(active) { owner = record_id; }
			~AccessScope() { owner = previous; }
		} access(active_method_owner, type.record_id);
		for (stduint index = 0; index < record.members.Count(); index++) {
			const RecordMember& member = record.members.begin()[index];
			if (!member.name.getByteCount() && !member.is_anonymous_record) continue;
			Value child;
			if (!LowerMember(destination, member.name, child, index) || !DefaultInitializeObject(child)) return false;
		}
		return true;
	}
	return !type.IsConst() || Error("const data member requires an initializer", DiagnosticStage::Semantic);
}

bool Parser::RequiresConstruction(const Type& type, unsigned depth) const {
	if (depth >= 128) return true;
	if (type.IsArray()) {
		Type element;
		return type.RemoveArray(element) && RequiresConstruction(element, depth + 1);
	}
	if (!type.IsRecord()) return false;
	const RecordSymbol& record = records.begin()[type.record_id - 1];
	if (record.has_constructor || record.has_virtual_functions) return true;
	for (const RecordBase& base : record.bases) {
		Type base_type;
		base_type.kind = TypeKind::Record;
		base_type.record_id = base.record_id;
		if (RequiresConstruction(base_type, depth + 1)) return true;
	}
	for (const RecordMember& member : record.members)
		if (RequiresConstruction(member.type, depth + 1)) return true;
	return false;
}

}
