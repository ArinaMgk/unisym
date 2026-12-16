// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Clover Statement Lowering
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

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace clover::frontend_c_internal {
	namespace {
		bool IsCommaNode(const uni::Nnode* node) {
			return node && node->type == tok_func && node->addr &&
				!StrCompare(node->addr, "OP@COMMA");
		}

		void AppendInitializerListItems(uni::Nnode* node,
			uni::Vector<uni::Nnode*>& items) {
			if (!node) return;
			if (IsCommaNode(node)) {
				for (uni::Nnode* child = node->subf; child; child = child->next)
					AppendInitializerListItems(child, items);
				return;
			}
			items.Append(node);
		}

		void AppendDirectInitializerItems(uni::Nnode* node,
			uni::Vector<uni::Nnode*>& items) {
			if (node && node->type == tok_block) node = node->subf;
			AppendInitializerListItems(node, items);
		}

	}

	bool IsCharacterArray(const FrontendCType& type) {
		return type.IsArray() && type.scalar_kind == FrontendCScalarKind::Integer &&
			!type.record_id && !type.enum_id &&
			type.integer_rank == FrontendCIntegerRank::Char;
	}

	uni::Nnode* FindStringArrayInitializer(uni::Nnode* initializer) {
		if (!initializer) return nullptr;
		if (initializer->type == tok_string) return initializer;
		if (initializer->type != tok_block) return nullptr;
		uni::Vector<uni::Nnode*> items;
		AppendDirectInitializerItems(initializer, items);
		return items.Count() == 1 && items[0]->type == tok_string ? items[0] : nullptr;
	}

	bool BuildStringArrayValues(const FrontendCType& type,
		uni::Nnode* initializer, uni::Vector<stdsint>& values) {
		uni::Nnode* string = FindStringArrayInitializer(initializer);
		if (!string || !IsCharacterArray(type) || type.ArrayDimensionCount() != 1 ||
			type.HasIncompleteArray()) return false;
		uni::Vector<stdsint> bytes;
		if (!DecodeCString(string->addr, bytes) ||
			type.ArrayDimension(0) < bytes.Count()) return false;
		for (stdsint byte : bytes) values.Append(byte);
		while (values.Count() < type.ArrayDimension(0)) values.Append(0);
		return true;
	}

	bool FunctionBuilder::PredeclareLocal(const char* name, const FrontendCType& type,
		const uni::Nnode* declaration, const uni::Nnode* scope,
		FrontendCStorageClass storage_class, stduint explicit_alignment) {
		stduint object_alignment = TypeAlignment(type);
		if (explicit_alignment > object_alignment)
			object_alignment = explicit_alignment;
		bool is_extern = storage_class == FrontendCStorageClass::Extern;
		for (const LocalValue& local : locals)
			if (local.scope == scope && !StrCompare(local.name.reference(), name)) {
				if (is_extern && local.is_external_alias) continue;
				diagnostics->Report(DiagnosticStage::Semantic,
					"redefinition of local variable", declaration);
				failed = true;
				return false;
			}
		for (const LocalFunction& local : local_functions)
			if (local.scope == scope && !StrCompare(local.name.reference(), name))
				return Error("local object declaration conflicts with function",
					declaration).valid;
		FrontendCType storage_element = type;
		while (storage_element.IsArray())
			storage_element = storage_element.RemoveOuterLayer();
		if (!is_extern && storage_element.record_id &&
			!type.StorageElementIsPointer() &&
			!type_info->SizeBits(storage_element, *target)) {
			diagnostics->Report(DiagnosticStage::Semantic,
				"object has incomplete record type", declaration);
			failed = true;
			return false;
		}
		if (!is_extern && storage_element.enum_id &&
			!type.StorageElementIsPointer() &&
			!type_info->SizeBits(storage_element, *target)) {
			diagnostics->Report(DiagnosticStage::Semantic,
				"object has incomplete enum type", declaration);
			failed = true;
			return false;
		}
		if (!is_extern && type.HasIncompleteArray()) {
			diagnostics->Report(DiagnosticStage::Semantic,
				"object has incomplete array type", declaration);
			failed = true;
			return false;
		}
		if (!is_extern && type.IsArray() && type.HasVariableArrayBound()) {
			LocalValue local;
			local.name = name;
			local.type = type;
			local.alignment = object_alignment;
			local.declaration = declaration;
			local.scope = scope;
			local.is_variable_length = type.IsArray() &&
				type.HasVariableArrayBound();
			local.is_register_object = storage_class == FrontendCStorageClass::Register;
			locals.Append(local);
			return true;
		}
		Instruction instruction;
		bool is_static = storage_class == FrontendCStorageClass::Static;
		stduint global_index = 0;
		if (is_extern) {
			if (!visible_globals || !module ||
				!RegisterBlockExternObject(*module, *visible_globals,
					*visible_functions, *visible_constants, name, type, declaration,
					*target, *type_info, *diagnostics, global_index,
					explicit_alignment)) {
				failed = true;
				return false;
			}
			instruction.opcode = Opcode::GlobalAddr;
			instruction.name = module->globals[global_index - 1].name;
			instruction.type = Type::Ptr;
			if (explicit_alignment > module->globals[global_index - 1].alignment)
				module->globals[global_index - 1].alignment = explicit_alignment;
			instruction.alignment = module->globals[global_index - 1].alignment;
		}
		else {
			instruction.opcode = is_static ? Opcode::GlobalAddr : Opcode::Local;
			instruction.object_type = CloverObjectTypeFor(type, *target, *type_info);
			instruction.has_object_type = !is_static;
			instruction.type = instruction.object_type.IsScalar() ?
				instruction.object_type.scalar : Type::I8;
			instruction.immediate = 1;
			instruction.alignment = object_alignment;
		}
		instruction.has_result = true;
		instruction.result = NewValue(Type::Ptr);
		if (!is_extern) instruction.name = name;
		if (is_static) {
			Global global;
			global.name = ".L.clover.static.";
			global.name += function->name;
			global.name += ".";
			AppendUnsigned(global.name, next_static_local++);
			global.type = CloverObjectTypeFor(type, *target, *type_info);
			global.element_count = 1;
			global.alignment = object_alignment;
			global.is_read_only = type.IsConstObject();
			global.linkage = Linkage::Internal;
			module->globals.Append(global);
			global_index = module->globals.Count();
			instruction.name = global.name;
			instruction.type = Type::Ptr;
			instruction.immediate = 0;
		}
		AttachSource(instruction, declaration);
		EntryBlock().instructions.Append(instruction);

		LocalValue local;
		local.name = name;
		local.address = instruction.result;
		local.type = type;
		local.alignment = object_alignment;
		local.declaration = declaration;
		local.scope = scope;
		local.global_index = global_index;
		local.is_external_alias = is_extern;
		local.is_register_object = storage_class == FrontendCStorageClass::Register;
		local.address_ready = true;
		locals.Append(local);
		return true;
	}

	bool FunctionBuilder::ParseDeclaratorNode(uni::Nnode* node, uni::Nnode*& identifier,
		FrontendCType& type, const uni::Nnode* end) {
		return uni::lango::frontend_c_detail::ParseDeclarator(
			node, type, identifier, *target, *type_info, end);
	}

	bool FunctionBuilder::ParseDeclarator(uni::Nnode* node, uni::Nnode*& identifier,
		FrontendCType& type, const FrontendCType& base_type,
		const uni::Nnode* end) {
		type = base_type;
		return ParseDeclaratorNode(node, identifier, type, end);
	}

	bool FunctionBuilder::PredeclareDeclarator(uni::Nnode* node, const uni::Nnode* declaration,
		const uni::Nnode* scope, const FrontendCType& base_type) {
		(void)node;
		(void)base_type;
		if (type_info->FindFunction(declaration)) {
			const FrontendCFunctionDeclaration* function_declaration =
				type_info->FindFunction(declaration);
			if (!function_declaration->scope) return true;
			for (const LocalValue& local : locals)
				if (local.scope == scope && !StrCompare(
					local.name.reference(), function_declaration->name.reference()))
					return Error("function declaration conflicts with local object",
						declaration).valid;
			for (const FrontendCEnum& enumeration : type_info->enums) {
				if (enumeration.scope != scope) continue;
				for (const FrontendCEnumerator& enumerator : enumeration.enumerators)
					if (!StrCompare(enumerator.name.reference(),
						function_declaration->name.reference()))
						return Error("function declaration conflicts with enumerator",
							declaration).valid;
			}
			for (const LocalFunction& local : local_functions)
				if (local.declaration == declaration) return true;
			LocalFunction local;
			local.name = function_declaration->name;
			local.declaration = declaration;
			local.scope = scope;
			local_functions.Append(local);
			return true;
		}
		bool found = false;
		for (const FrontendCObjectDeclarator& object :
			type_info->object_declarators) {
			if (object.declaration != declaration) continue;
			found = true;
			FrontendCType type = object.type;
			FrontendCStorageClass storage = type_info->FindStorage(declaration);
			if (storage == FrontendCStorageClass::Extern && object.initializer) {
				diagnostics->Report(DiagnosticStage::Semantic,
					"block-scope extern declaration cannot have an initializer",
					object.identifier);
				failed = true;
				return false;
			}
			if (storage != FrontendCStorageClass::Extern && type.HasIncompleteArray() &&
				!CompleteArrayTypeFromInitializer(
					type, object.initializer, *target,
					*type_info, *diagnostics)) {
				diagnostics->Report(DiagnosticStage::Semantic,
					"object has incomplete array type", declaration);
				failed = true;
				return false;
			}
			if (!PredeclareLocal(object.identifier->addr, type, declaration, scope,
				storage, object.alignment)) return false;
		}
		return found;
	}

	bool FunctionBuilder::PredeclareBlock(uni::Nnode* block) {
		for (uni::Nnode* node = block ? block->subf : nullptr; node; node = node->next) {
			if (node->type == ToToken(FrontendCToken::Declaration) ||
				node->type == ToToken(FrontendCToken::FunctionDeclaration)) {
				const FrontendCType* base_type = type_info->Find(node);
				if ((!base_type && !type_info->FindFunction(node)) ||
					!PredeclareDeclarator(node->subf, node, block,
						base_type ? *base_type : FrontendCType())) {
					if (failed) return false;
					return Error("invalid int declaration", node).valid;
				}
			}
			if (node->type == tok_block) {
				if (!PredeclareBlock(node)) return false;
				continue;
			}
			if (node->subf) {
				for (uni::Nnode* child = node->subf; child; child = child->next)
					if (child->type == tok_block && !PredeclareBlock(child)) return false;
			}
		}
		return true;
	}


	LocalValue* FunctionBuilder::FindDeclaredLocal(const char* name,
		const uni::Nnode* declaration) {
		for (LocalValue& local : locals) {
			if (local.declaration == declaration &&
				!StrCompare(local.name.reference(), name)) return &local;
		}
		return nullptr;
	}

	LocalValue* FunctionBuilder::ActivateLocal(const char* name, const uni::Nnode* declaration) {
		LocalValue* local = FindDeclaredLocal(name, declaration);
		if (local) {
			for (const FrontendCLocalConstant& constant : local_constants)
				if (constant.active && constant.scope == local->scope &&
					constant.constant && !StrCompare(
						constant.constant->name.reference(), name)) {
					diagnostics->Report(DiagnosticStage::Semantic,
						"local variable conflicts with enumerator", declaration);
					failed = true;
					return nullptr;
				}
			local->active = true;
			return local;
		}
		return nullptr;
	}

	bool FunctionBuilder::InitializeStatic(LocalValue& local,
		uni::Nnode* initializer) {
		if (!local.global_index || local.global_index > module->globals.Count())
			return Error("invalid block static object", initializer).valid;
		if (!initializer) return true;
		StaticInitializerContext context;
		context.module = module;
		context.globals = visible_globals;
		context.locals = &locals;
		context.functions = visible_functions;
		context.next_string_literal = next_string_literal;
		context.file_scope = false;
		Global global = module->globals[local.global_index - 1];
		global.initializer = 0;
		global.initializer_high = 0;
		global.initializer_symbol.Clear();
		global.initializer_addend = 0;
		global.initializer_values.Clear();
		global.initializer_fragments.Clear();
		bool initialized = false;
		uni::lango::frontend_c_detail::ConstantFailure failure;
		if (local.type.IsArray() || local.type.IsRecord() || local.type.IsComplex()) {
			initialized = BuildStaticObjectInitializer(global, local.type,
				initializer, *target, *type_info, *visible_constants,
				*diagnostics, context);
		}
		else {
			StaticScalarInitializer value;
			initialized = ParseStaticScalarInitializer(initializer, local.type,
				*target, *type_info, *visible_constants, *diagnostics, context,
				value, &failure);
			if (initialized) {
				global.initializer = value.low;
				global.initializer_high = value.high;
				global.initializer_symbol = value.symbol;
				global.initializer_addend = value.addend;
			}
		}
		if (!initialized)
			return Error(failure.message ? failure.message :
				"block static initializer must be a constant expression",
				failure.node ? const_cast<uni::Nnode*>(failure.node) : initializer).valid;
		if (local.type.integer_rank == FrontendCIntegerRank::Bool &&
			!local.type.enum_id) global.initializer = global.initializer != 0;
		module->globals[local.global_index - 1] = global;
		return true;
	}

	bool FunctionBuilder::LowerDeclarator(uni::Nnode* node, const uni::Nnode* declaration) {
		(void)node;
		bool found = false;
		for (const FrontendCObjectDeclarator& object :
			type_info->object_declarators) {
			if (object.declaration != declaration) continue;
			found = true;
			if (object.type.IsArray() && object.type.HasVariableArrayBound()) {
				LocalValue* local = FindDeclaredLocal(
					object.identifier->addr, declaration);
				if (!local) return Error("invalid local declaration",
					object.identifier).valid;
				if (!LowerVariableLengthArray(*local, object)) return false;
				if (!ActivateLocal(object.identifier->addr, declaration))
					return failed ? false : Error("invalid local declaration",
						object.identifier).valid;
				continue;
			}
			LocalValue* local = ActivateLocal(
				object.identifier->addr, declaration);
			if (!local) return failed ? false :
				Error("invalid local declaration", object.identifier).valid;
			if (local->is_external_alias) continue;
			if (object.type.HasVariablyModifiedType()) {
				stduint first_array_layer = 0;
				while (first_array_layer < object.type.layer_count &&
					object.type.layers[first_array_layer].kind !=
						FrontendCTypeLayerKind::Array)
					first_array_layer++;
				Value element_count;
				FrontendCType element_type;
				if (!BuildRuntimeArrayShape(object.type, first_array_layer,
					object.identifier, local->runtime_shape_id,
					element_count, element_type)) return false;
				local->runtime_dimension = 0;
			}
			if (local->global_index) {
				if (!InitializeStatic(*local, object.initializer)) return false;
				continue;
			}
			if (object.initializer && !InitializeObject(local->address, local->type,
				local->alignment, object.initializer)) return false;
		}
		return found ? true : Error("missing declarator", declaration).valid;
	}

	void FunctionBuilder::LeaveScope(const uni::Nnode* block) {
		for (LocalValue& local : locals)
			if (local.scope == block) local.active = false;
		for (LocalFunction& local : local_functions)
			if (local.scope == block) local.active = false;
		for (FrontendCLocalConstant& constant : local_constants)
			if (constant.scope == block) constant.active = false;
	}

	bool FunctionBuilder::ActivateEnum(
		const uni::Nnode* declaration, const uni::Nnode* scope) {
		const FrontendCEnum* enumeration = nullptr;
		for (const FrontendCEnum& candidate : type_info->enums)
			if (candidate.declaration == declaration) {
				enumeration = &candidate;
				break;
			}
		if (!enumeration || !enumeration->complete)
			return Error("incomplete enum definition", declaration).valid;
		for (const FrontendCEnumerator& enumerator : enumeration->enumerators) {
			for (const LocalValue& local : locals)
				if (local.active && local.scope == scope &&
					!StrCompare(local.name.reference(), enumerator.name.reference()))
					return Error("enumerator conflicts with local variable",
						enumerator.declaration).valid;
			FrontendCLocalConstant constant;
			constant.constant = &enumerator;
			constant.scope = scope;
			constant.active = true;
			local_constants.Append(constant);
		}
		return true;
	}

	FunctionBuilder::FunctionBuilder(Module& output_module, Function& function,
		uni::Vector<FrontendCFunction>& functions,
		uni::Vector<FrontendCGlobal>& globals,
		const uni::Vector<FrontendCEnumerator>& constants,
		const FrontendCType& function_return_type,
		const FrontendCTargetInfo& target_info,
		const FrontendCTypeInfo& semantic_types,
		const FrontendCDiagnostics& diagnostic_output,
		const FrontendCDebugInfo* debug_information,
		unsigned& string_literal_index, uint32 source_file_id)
		: module(&output_module), function(&function), return_type(function_return_type),
			next_value(function.parameters.Count()),
			visible_functions(&functions), visible_globals(&globals),
			visible_constants(&constants),
			target(&target_info), type_info(&semantic_types),
			debug_info(debug_information),
			diagnostics(&diagnostic_output),
			next_string_literal(&string_literal_index),
			debug_file_id(source_file_id)
	{
		function.blocks.Append(BasicBlock());
		function.blocks[0].name = "entry";
	}

	bool FunctionBuilder::EmitReturnExpression(uni::Nnode* expression) {
		if (!expression)
			return Error("return requires a value", expression).valid;
		LoweredValue lowered = LowerExpression(expression);
		if (!lowered.valid) return false;
		if (return_type.IsArithmetic())
			lowered = ConvertArithmetic(lowered, return_type, expression);
		else {
			lowered = return_type.IsPointer() ?
				ConvertPointerValue(lowered, return_type, expression) :
				ToRValue(lowered, expression);
			if (!lowered.valid || !return_type.CanAssignFrom(lowered.type))
				return Error("incompatible function return type", expression).valid;
		}
		if (!lowered.valid) return false;
		if (return_type.IsComplex()) {
			lowered = MaterializeComplex(lowered);
			if (!lowered.valid) return false;
		}
		if (return_type.IsRecord() && dynamic_allocations.Count()) {
			LoweredValue temporary = CreateTemporaryStorage(return_type);
			if (!temporary.valid || !EmitRecordCopy(temporary.value,
				temporary.alignment, lowered.value, lowered.alignment,
				return_type, expression)) return false;
			lowered = temporary;
			lowered.is_lvalue = false;
			lowered.is_address_value = true;
		}
		Instruction instruction;
		instruction.opcode = Opcode::Ret;
		instruction.by_value_return = return_type.IsRecord() || return_type.IsComplex();
		instruction.type = instruction.by_value_return ? Type::Ptr :
			CloverType(return_type);
		if (instruction.by_value_return) {
			instruction.object_type = CloverObjectTypeFor(return_type,
				*target, *type_info);
			instruction.has_object_type = true;
		}
		instruction.operands.Append(lowered.value);
		EmitDynamicCleanup(0);
		CurrentBlock().instructions.Append(instruction);
		return true;
	}

	bool FunctionBuilder::BeginIf(uni::Nnode* condition_node, const uni::Nnode* source_statement,
		stduint& then_block, stduint& else_block, uni::String& end_block) {
		stduint first_instruction = CurrentBlock().instructions.Count();
		LoweredValue lowered = LowerExpression(condition_node);
		if (!lowered.valid) return false;
		Value condition = AsCondition(lowered, condition_node);
		if (failed) return false;
		AttachSource(first_instruction, source_statement);
		then_block = NewBlock("if.then");
		else_block = NewBlock("if.else");
		end_block = NewBlockName("if.end");
		EmitJump(condition, then_block, else_block);
		current_block = then_block;
		return true;
	}

	void FunctionBuilder::EndIfBranch(const uni::String& end_block) {
		if (!BlockTerminated()) EmitJump(end_block);
	}

	void FunctionBuilder::AppendStatementAtoms(uni::Nnode* node,
		uni::Vector<StatementAtom>& atoms) {
		for (; node; node = node->next) {
			if (node->type == tok_statement) {
				for (uni::Nnode* child = node->subf; child; child = child->next) {
					StatementAtom atom;
					atom.node = child;
					atom.source = node;
					atoms.Append(atom);
				}
				continue;
			}
			StatementAtom atom;
			atom.node = node;
			atom.source = node;
			atoms.Append(atom);
		}
	}

	FunctionLabel* FunctionBuilder::FindLabel(const char* name) {
		if (!name) return nullptr;
		for (FunctionLabel& label : labels)
			if (!StrCompare(label.name.reference(), name)) return &label;
		return nullptr;
	}

	bool FunctionBuilder::CollectLabels(uni::Nnode* node) {
		for (; node; node = node->next) {
			if (node->type == ToToken(FrontendCToken::Label)) {
				if (!node->addr)
					return Error("label requires a name", node).valid;
				if (FindLabel(node->addr))
					return Error("redefinition of label", node).valid;
				FunctionLabel label;
				label.name = node->addr;
				label.block = NewBlock("label");
				label.declaration = node;
				labels.Append(label);
			}
			if (node->subf && !CollectLabels(node->subf)) return false;
		}
		return true;
	}

	bool FunctionBuilder::CollectSwitchBlock(
		uni::Nnode* block, SwitchContext& context) {
		uni::Vector<StatementAtom> atoms;
		AppendStatementAtoms(block ? block->subf : nullptr, atoms);
		for (stduint index = 0; index < atoms.Count();)
			if (!CollectSwitchStatement(atoms, index, context, true)) return false;
		return true;
	}

	bool FunctionBuilder::CollectSwitchStatement(
		uni::Vector<StatementAtom>& atoms, stduint& index,
		SwitchContext& context, bool collect) {
		if (index >= atoms.Count())
			return Error("control statement requires a body", nullptr).valid;
		StatementAtom atom = atoms.begin()[index++];
		uni::Nnode* node = atom.node;
		if (!node) return Error("missing statement", node).valid;

		if (node->type == ToToken(FrontendCToken::Case) ||
			node->type == ToToken(FrontendCToken::Default)) {
			if (collect) {
				SwitchLabelTarget label;
				label.node = node;
				label.is_default =
					node->type == ToToken(FrontendCToken::Default);
				context.labels.Append(label);
			}
			return CollectSwitchStatement(atoms, index, context, collect);
		}
		if (node->type == ToToken(FrontendCToken::Label))
			return CollectSwitchStatement(atoms, index, context, collect);
		if (node->type == ToToken(FrontendCToken::Switch))
			return CollectSwitchStatement(atoms, index, context, false);
		if (node->type == ToToken(FrontendCToken::If)) {
			if (!CollectSwitchStatement(atoms, index, context, collect)) return false;
			if (index < atoms.Count() && atoms.begin()[index].node &&
				atoms.begin()[index].node->type == ToToken(FrontendCToken::Else)) {
				index++;
				return CollectSwitchStatement(atoms, index, context, collect);
			}
			return true;
		}
		if (node->type == ToToken(FrontendCToken::While) ||
			node->type == ToToken(FrontendCToken::Do) ||
			node->type == ToToken(FrontendCToken::For))
			return CollectSwitchStatement(atoms, index, context, collect);
		if (node->type == tok_block)
			return collect ? CollectSwitchBlock(node, context) : true;
		if (node->type == ToToken(FrontendCToken::Goto)) {
			if (index < atoms.Count()) index++;
			return true;
		}
		if (node->type == ToToken(FrontendCToken::Return) && !node->subf) {
			if (index >= atoms.Count() || atoms.begin()[index].source != atom.source)
				return Error("return requires a value", node).valid;
			index++;
			return true;
		}
		return true;
	}

	uni::Nnode* FunctionBuilder::ForClause(uni::Nnode* clause) {
		return clause && clause->type == tok_statement ? clause->subf : nullptr;
	}

	bool FunctionBuilder::LowerSwitch(uni::Nnode* node,
		const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index) {
		if (!node->subf || node->subf->next)
			return Error("switch requires one controlling expression", node).valid;

		SwitchContext context;
		context.entry_dynamic_depth = dynamic_allocations.Count();
		stduint scan = index;
		if (!CollectSwitchStatement(atoms, scan, context, true)) return false;

		stduint first_instruction = CurrentBlock().instructions.Count();
		LoweredValue controlling = ToRValue(
			LowerExpression(node->subf), node->subf);
		if (!controlling.valid) return false;
		if (!controlling.type.IsInteger())
			return Error("switch expression requires an integer type", node->subf).valid;
		FrontendCType comparison_type = PromoteType(controlling.type);
		controlling = ConvertInteger(controlling, comparison_type, node->subf);
		if (!controlling.valid) return false;
		AttachSource(first_instruction, source_statement);

		bool has_default = false;
		stduint default_block = 0;
		for (stduint label_index = 0;
			label_index < context.labels.Count(); label_index++) {
			SwitchLabelTarget& label = context.labels[label_index];
			if (label.is_default) {
				if (has_default)
					return Error("multiple default labels in one switch",
						const_cast<uni::Nnode*>(label.node)).valid;
				has_default = true;
				label.block = NewBlock("switch.default");
				default_block = label.block;
				continue;
			}
			if (!label.node->subf || label.node->subf->next ||
				!uni::lango::frontend_c_detail::EvaluateIntegerConstant(
					const_cast<uni::Nnode*>(label.node->subf), *target,
					*type_info, label.value) ||
				!NormalizeIntegerConstant(label.value, comparison_type))
				return Error("case requires an integer constant expression",
					const_cast<uni::Nnode*>(label.node)).valid;
			for (stduint previous = 0; previous < label_index; previous++)
				if (!context.labels[previous].is_default &&
					context.labels[previous].value == label.value)
					return Error("duplicate case value",
						const_cast<uni::Nnode*>(label.node)).valid;
			label.block = NewBlock("switch.case");
		}

		uni::String end_name = NewBlockName("switch.end");
		uni::String fallback = has_default ?
			function->blocks[default_block].name : end_name;
		bool emitted_test = false;
		for (stduint label_index = 0;
			label_index < context.labels.Count(); label_index++) {
			SwitchLabelTarget& label = context.labels[label_index];
			if (label.is_default) continue;
			emitted_test = true;
			bool has_more = false;
			for (stduint next = label_index + 1;
				next < context.labels.Count(); next++)
				if (!context.labels[next].is_default) {
					has_more = true;
					break;
				}
			stduint next_test = has_more ? NewBlock("switch.test") : 0;
			Value constant = EmitConst(label.value, comparison_type);
			Instruction comparison;
			comparison.opcode = Opcode::ICmp;
			comparison.type = CloverType(comparison_type);
			comparison.has_result = true;
			comparison.result = NewValue(Type::I1);
			comparison.operands.Append(controlling.value);
			comparison.operands.Append(constant);
			comparison.predicate = ICmpPredicate::EQ;
			CurrentBlock().instructions.Append(comparison);
			EmitJump(comparison.result, function->blocks[label.block].name,
				has_more ? function->blocks[next_test].name : fallback);
			if (has_more) current_block = next_test;
		}
		if (!emitted_test) EmitJump(fallback);

		current_block = NewBlock("switch.body");
		switch_contexts.Append(context);
		BranchTarget break_target;
		break_target.target = end_name;
		break_target.dynamic_depth = context.entry_dynamic_depth;
		break_targets.Append(break_target);
		bool body_lowered = LowerStatement(atoms, index);
		break_targets.Remove(break_targets.Count() - 1);
		switch_contexts.Remove(switch_contexts.Count() - 1);
		if (!body_lowered) return false;
		if (!BlockTerminated()) EmitJump(end_name);
		current_block = AppendBlock(end_name);
		return true;
	}

	bool FunctionBuilder::LowerWhile(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index) {
		if (!node->subf) return Error("while requires a condition", node).valid;
		stduint loop_dynamic_depth = dynamic_allocations.Count();
		stduint condition_block = NewBlock("while.cond");
		stduint body_block = NewBlock("while.body");
		uni::String end_name = NewBlockName("while.end");
		EmitJump(condition_block);

		current_block = condition_block;
		stduint first_instruction = CurrentBlock().instructions.Count();
		LoweredValue lowered = LowerExpression(node->subf);
		if (!lowered.valid) return false;
		Value condition = AsCondition(lowered, node->subf);
		if (failed) return false;
		AttachSource(first_instruction, source_statement);
		EmitJump(condition, function->blocks[body_block].name, end_name);

		current_block = body_block;
		LoopContext loop;
		loop.continue_target = function->blocks[condition_block].name;
		loop.continue_dynamic_depth = loop_dynamic_depth;
		loop_contexts.Append(loop);
		BranchTarget break_target;
		break_target.target = end_name;
		break_target.dynamic_depth = loop_dynamic_depth;
		break_targets.Append(break_target);
		bool body_lowered = LowerStatement(atoms, index);
		break_targets.Remove(break_targets.Count() - 1);
		loop_contexts.Remove(loop_contexts.Count() - 1);
		if (!body_lowered) return false;
		if (!BlockTerminated()) EmitJump(condition_block);
		current_block = AppendBlock(end_name);
		return true;
	}

	bool FunctionBuilder::LowerDoWhile(uni::Nnode* node,
		const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index) {
		stduint loop_dynamic_depth = dynamic_allocations.Count();
		stduint body_block = NewBlock("do.body");
		stduint condition_block = NewBlock("do.cond");
		uni::String end_name = NewBlockName("do.end");
		EmitJump(body_block);

		current_block = body_block;
		LoopContext loop;
		loop.continue_target = function->blocks[condition_block].name;
		loop.continue_dynamic_depth = loop_dynamic_depth;
		loop_contexts.Append(loop);
		BranchTarget break_target;
		break_target.target = end_name;
		break_target.dynamic_depth = loop_dynamic_depth;
		break_targets.Append(break_target);
		bool body_lowered = LowerStatement(atoms, index);
		break_targets.Remove(break_targets.Count() - 1);
		loop_contexts.Remove(loop_contexts.Count() - 1);
		if (!body_lowered) return false;
		if (!BlockTerminated()) EmitJump(condition_block);

		if (index >= atoms.Count() || !atoms.begin()[index].node ||
			atoms.begin()[index].node->type != ToToken(FrontendCToken::While))
			return Error("do statement requires trailing while", node).valid;
		StatementAtom condition_atom = atoms.begin()[index++];
		uni::Nnode* while_node = condition_atom.node;
		if (!while_node->subf)
			return Error("do while requires a condition", while_node).valid;
		if (index >= atoms.Count() || !atoms.begin()[index].node ||
			atoms.begin()[index].node->type != ToToken(FrontendCToken::Empty))
			return Error("do while requires a trailing semicolon", while_node).valid;
		index++;

		current_block = condition_block;
		stduint first_instruction = CurrentBlock().instructions.Count();
		LoweredValue lowered = LowerExpression(while_node->subf);
		if (!lowered.valid) return false;
		Value condition = AsCondition(lowered, while_node->subf);
		if (failed) return false;
		AttachSource(first_instruction,
			condition_atom.source ? condition_atom.source : source_statement);
		EmitJump(condition, function->blocks[body_block].name, end_name);
		current_block = AppendBlock(end_name);
		return true;
	}

	bool FunctionBuilder::LowerFor(uni::Nnode* node, const uni::Nnode* source_statement,
		uni::Vector<StatementAtom>& atoms, stduint& index) {
		uni::Nnode* init_clause = node->subf;
		uni::Nnode* condition_clause = init_clause ? init_clause->next : nullptr;
		uni::Nnode* step_clause = condition_clause ? condition_clause->next : nullptr;
		if (!init_clause || !condition_clause ||
			(init_clause->type != tok_statement &&
				init_clause->type != ToToken(FrontendCToken::Declaration)) ||
			condition_clause->type != tok_statement ||
			(step_clause && (step_clause->type != tok_statement || step_clause->next)))
			return Error("invalid for clauses", node).valid;

		uni::Nnode* init = ForClause(init_clause);
		uni::Nnode* condition_node = ForClause(condition_clause);
		uni::Nnode* step = ForClause(step_clause);
		stduint outer_dynamic_depth = dynamic_allocations.Count();
		stduint source_instruction = CurrentBlock().instructions.Count();
		if (init_clause->type == ToToken(FrontendCToken::Declaration)) {
			const FrontendCType* base_type = type_info->Find(init_clause);
			if (!base_type || !PredeclareDeclarator(init_clause->subf,
				init_clause, node, *base_type) ||
				!LowerDeclarator(init_clause->subf, init_clause)) return false;
		}
		else if (init && !LowerExpression(init).valid) return false;
		AttachSource(source_instruction, source_statement);
		stduint loop_dynamic_depth = dynamic_allocations.Count();

		stduint condition_block = NewBlock("for.cond");
		stduint body_block = NewBlock("for.body");
		uni::String step_name = NewBlockName("for.step");
		uni::String end_name = NewBlockName("for.end");
		EmitJump(condition_block);

		current_block = condition_block;
		if (condition_node) {
			stduint first_instruction = CurrentBlock().instructions.Count();
			LoweredValue lowered = LowerExpression(condition_node);
			if (!lowered.valid) return false;
			Value condition = AsCondition(lowered, condition_node);
			if (failed) return false;
			AttachSource(first_instruction, source_statement);
			EmitJump(condition, function->blocks[body_block].name, end_name);
		}
		else EmitJump(body_block);

		current_block = body_block;
		LoopContext loop;
		loop.continue_target = step_name;
		loop.continue_dynamic_depth = loop_dynamic_depth;
		loop_contexts.Append(loop);
		BranchTarget break_target;
		break_target.target = end_name;
		break_target.dynamic_depth = loop_dynamic_depth;
		break_targets.Append(break_target);
		bool body_lowered = LowerStatement(atoms, index);
		break_targets.Remove(break_targets.Count() - 1);
		loop_contexts.Remove(loop_contexts.Count() - 1);
		if (!body_lowered) return false;
		if (!BlockTerminated()) EmitJump(step_name);

		current_block = AppendBlock(step_name);
		if (step && !LowerExpression(step).valid) return false;
		if (!BlockTerminated()) EmitJump(condition_block);
		current_block = AppendBlock(end_name);
		EmitDynamicCleanup(outer_dynamic_depth);
		TruncateDynamicAllocations(outer_dynamic_depth);
		LeaveScope(node);
		return true;
	}

	bool FunctionBuilder::LowerStatement(uni::Vector<StatementAtom>& atoms, stduint& index) {
		if (index >= atoms.Count())
			return Error("if requires a statement", nullptr).valid;
		StatementAtom atom = atoms.begin()[index++];
		uni::Nnode* node = atom.node;
		if (!node) return Error("missing statement", node).valid;

		if (node->type == ToToken(FrontendCToken::Empty)) return true;
		if (node->type == ToToken(FrontendCToken::RecordDeclaration) ||
			node->type == ToToken(FrontendCToken::RecordDefinition)) return true;
		if (node->type == ToToken(FrontendCToken::TypedefDeclaration)) {
			for (const FrontendCTypedef& alias : type_info->typedefs) {
				if (alias.declaration != node ||
					!alias.type.HasVariablyModifiedType()) continue;
				for (stduint layer = 0; layer < alias.type.layer_count; layer++) {
					const FrontendCTypeLayer& array = alias.type.layers[layer];
					if (array.kind != FrontendCTypeLayerKind::Array ||
						array.array_bound_kind != FrontendCArrayBoundKind::Variable)
						continue;
					FrontendCType bound_type;
					if (!ResolveExpressionType(const_cast<uni::Nnode*>(
						array.array_bound_expression), bound_type) ||
						!bound_type.IsInteger())
						return Error("array bound expression must have integer type",
							array.array_bound_expression).valid;
				}
				return Error("variably modified typedef lowering is not implemented",
					node).valid;
			}
			return true;
		}
		if (node->type == ToToken(FrontendCToken::EnumDeclaration)) return true;
		if (node->type == ToToken(FrontendCToken::EnumDefinition))
			return ActivateEnum(node,
				const_cast<uni::Nnode*>(node)->getParent());
		if (node->type == ToToken(FrontendCToken::Else))
			return Error("else has no matching if", node).valid;
		if (node->type == ToToken(FrontendCToken::If)) {
			if (!node->subf) return Error("if requires a condition", node).valid;
			stduint then_block, else_block;
			uni::String end_block;
			if (!BeginIf(node->subf, node,
				then_block, else_block, end_block)) return false;
			if (!LowerStatement(atoms, index)) return false;
			EndIfBranch(end_block);

			current_block = else_block;
			if (index < atoms.Count() &&
				atoms.begin()[index].node->type == ToToken(FrontendCToken::Else)) {
				index++;
				if (!LowerStatement(atoms, index)) return false;
			}
			EndIfBranch(end_block);
			current_block = AppendBlock(end_block);
			return true;
		}
		if (node->type == ToToken(FrontendCToken::While))
			return LowerWhile(node, atom.source, atoms, index);
		if (node->type == ToToken(FrontendCToken::Do))
			return LowerDoWhile(node, atom.source, atoms, index);
		if (node->type == ToToken(FrontendCToken::For))
			return LowerFor(node, atom.source, atoms, index);
		if (node->type == ToToken(FrontendCToken::Switch))
			return LowerSwitch(node, atom.source, atoms, index);
		if (node->type == ToToken(FrontendCToken::Case) ||
			node->type == ToToken(FrontendCToken::Default)) {
			if (!switch_contexts.Count())
				return Error(node->type == ToToken(FrontendCToken::Case) ?
					"case label not within a switch" :
					"default label not within a switch", node).valid;
			SwitchContext& context =
				switch_contexts[switch_contexts.Count() - 1];
			SwitchLabelTarget* target_label = nullptr;
			for (SwitchLabelTarget& candidate : context.labels)
				if (candidate.node == node) {
					target_label = &candidate;
					break;
				}
			if (!target_label)
				return Error("switch label belongs to another switch", node).valid;
			if (current_block != target_label->block && !BlockTerminated())
				EmitJump(target_label->block);
			current_block = target_label->block;
			if (index >= atoms.Count())
				return Error("switch label requires a statement", node).valid;
			return LowerStatement(atoms, index);
		}
		if (node->type == ToToken(FrontendCToken::Label)) {
			FunctionLabel* label = FindLabel(node->addr);
			if (!label) return Error("undefined label", node).valid;
			stduint first_instruction = CurrentBlock().instructions.Count();
			if (current_block != label->block && !BlockTerminated()) {
				EmitJump(label->block);
				AttachSource(first_instruction, atom.source);
			}
			current_block = label->block;
			if (index >= atoms.Count())
				return Error("label requires a statement", node).valid;
			return LowerStatement(atoms, index);
		}
		if (node->type == ToToken(FrontendCToken::Goto)) {
			if (index >= atoms.Count())
				return Error("goto requires a label name", node).valid;
			uni::Nnode* target_node = atoms.begin()[index++].node;
			if (!target_node || target_node->type != tok_identy || !target_node->addr)
				return Error("goto requires a label name", target_node).valid;
			FunctionLabel* label = FindLabel(target_node->addr);
			if (!label) return Error("use of undefined label", target_node).valid;
			const FrontendCGotoControl* control =
				type_info->FindGotoControl(node);
			if (!control || control->target_label != label->declaration)
				return Error("missing goto control-flow information", node).valid;
			const FrontendCVariablyModifiedState* source_state =
				type_info->GetVariablyModifiedState(control->source_state);
			stduint source_dynamic_depth = source_state ?
				source_state->dynamic_depth : 0;
			if (source_dynamic_depth != dynamic_allocations.Count())
				return Error("inconsistent dynamic storage state at goto", node).valid;
			stduint first_instruction = CurrentBlock().instructions.Count();
			EmitDynamicCleanup(control->target_dynamic_depth);
			EmitJump(label->block);
			AttachSource(first_instruction, atom.source);
			return true;
		}
		if (node->type == ToToken(FrontendCToken::Break)) {
			if (!break_targets.Count())
				return Error("break statement not within a loop or switch", node).valid;
			const BranchTarget& target =
				break_targets[break_targets.Count() - 1];
			stduint first_instruction = CurrentBlock().instructions.Count();
			EmitDynamicCleanup(target.dynamic_depth);
			EmitJump(target.target);
			AttachSource(first_instruction, atom.source);
			return true;
		}
		if (node->type == ToToken(FrontendCToken::Continue)) {
			if (!loop_contexts.Count())
				return Error("continue statement not within a loop", node).valid;
			const LoopContext& loop = loop_contexts[loop_contexts.Count() - 1];
			stduint first_instruction = CurrentBlock().instructions.Count();
			EmitDynamicCleanup(loop.continue_dynamic_depth);
			EmitJump(loop.continue_target);
			AttachSource(first_instruction, atom.source);
			return true;
		}

		if (node->type == tok_block) return LowerBlock(node);
		stduint first_instruction = CurrentBlock().instructions.Count();
		if (node->type == ToToken(FrontendCToken::Declaration) ||
			node->type == ToToken(FrontendCToken::FunctionDeclaration)) {
			if (type_info->FindFunction(node)) {
				if (!RegisterBlockFunctionDeclaration(*module,
					*visible_functions, *visible_globals, *visible_constants,
					node, *type_info, *target, *diagnostics)) {
					failed = true;
					return false;
				}
				for (LocalFunction& local : local_functions)
					if (local.declaration == node) local.active = true;
				return true;
			}
			bool success = LowerDeclarator(node->subf, node);
			if (success) AttachSource(first_instruction, atom.source);
			return success;
		}
		if (node->type == ToToken(FrontendCToken::Return)) {
			bool success;
			if (node->subf) success = EmitReturnExpression(node->subf);
			else if (index < atoms.Count() &&
				atoms.begin()[index].source == atom.source)
				success = EmitReturnExpression(atoms.begin()[index++].node);
			else success = Error("return requires a value", node).valid;
			if (success) AttachSource(first_instruction, atom.source);
			return success;
		}
		if (node->type == ToToken(FrontendCToken::ReturnVoid)) {
			if (!return_type.IsVoid())
				return Error("non-void function requires a return value", node).valid;
			Instruction instruction;
			instruction.opcode = Opcode::Ret;
			instruction.type = Type::Void;
			EmitDynamicCleanup(0);
			CurrentBlock().instructions.Append(instruction);
			AttachSource(first_instruction, atom.source);
			return true;
		}

		bool success = LowerExpression(node).valid;
		if (success) AttachSource(first_instruction, atom.source);
		return success;
	}

	bool FunctionBuilder::LowerBlock(uni::Nnode* block) {
		if (!block || block->type != tok_block) {
			Error("expected block", block);
			return false;
		}
		stduint dynamic_depth = dynamic_allocations.Count();
		uni::Vector<StatementAtom> atoms;
		AppendStatementAtoms(block->subf, atoms);
		for (stduint index = 0; index < atoms.Count();) {
			uni::Nnode* next = atoms.begin()[index].node;
			if (BlockTerminated() && next &&
				next->type != ToToken(FrontendCToken::Label) &&
				next->type != ToToken(FrontendCToken::Case) &&
				next->type != ToToken(FrontendCToken::Default))
				current_block = NewBlock("unreachable");
			if (!LowerStatement(atoms, index) || failed) return false;
		}
		if (!BlockTerminated()) EmitDynamicCleanup(dynamic_depth);
		TruncateDynamicAllocations(dynamic_depth);
		LeaveScope(block);
		return true;
	}

	bool FunctionBuilder::InitializeParameters(uni::Nnode* parameter_node,
		const uni::Nnode* body) {
		stduint index = 0;
		for (; parameter_node; parameter_node = parameter_node->next) {
			if (parameter_node->addr && !StrCompare(parameter_node->addr, "...")) break;
			if (!parameter_node->addr)
				return Error("invalid function parameter", parameter_node).valid;
			const FrontendCType* parameter_type = type_info->Find(parameter_node);
			if (!parameter_type)
				return Error("missing function parameter type", parameter_node).valid;
			FrontendCType type = *parameter_type;
			if (!PredeclareLocal(parameter_node->addr, type,
				parameter_node, body, type_info->FindStorage(parameter_node))) return false;
			LocalValue* local = FindDeclaredLocal(
				parameter_node->addr, parameter_node);
			if (!local) return Error("invalid function parameter", parameter_node).valid;
			if (type.IsComplex()) {
				if (index >= function->parameters.Count() || !function->parameters.begin()[index].by_value)
					return Error("invalid complex parameter", parameter_node).valid;
				LoweredValue argument = { function->parameters.begin()[index++].value,
					true, type, false, TypeAlignment(type), true };
				StoreComplex(local->address, local->alignment, ReadComplex(argument));
			}
			else if (type.IsRecord()) {
				if (index >= function->parameters.Count())
					return Error("invalid record parameter", parameter_node).valid;
				if (function->parameters.begin()[index].by_value) {
					if (!EmitRecordCopy(local->address, local->alignment,
						function->parameters.begin()[index++].value,
						TypeAlignment(type), type, parameter_node)) return false;
				}
				else {
					const FrontendCRecord* record = type_info->GetRecord(type.record_id);
					if (!record) return Error("missing record parameter layout", parameter_node).valid;
					for (const FrontendCRecordMember& member : record->members) {
						if (index >= function->parameters.Count())
							return Error("invalid flattened record parameter", parameter_node).valid;
						Value address = EmitByteOffset(local->address,
							member.offset_bits / target->char_bits);
						EmitStore(function->parameters.begin()[index++].value, address,
							OffsetAlignment(local->alignment,
								member.offset_bits / target->char_bits));
					}
				}
			}
			else {
				if (index >= function->parameters.Count())
					return Error("invalid function parameter", parameter_node).valid;
				EmitStore(function->parameters.begin()[index++].value,
					local->address, local->alignment);
			}

			const FrontendCArrayParameter* array_parameter = nullptr;
			for (const FrontendCArrayParameter& candidate :
				type_info->array_parameters)
				if (candidate.belongs_to_definition &&
					candidate.parameter == parameter_node) {
					array_parameter = &candidate;
					break;
				}
			if (array_parameter) {
				const FrontendCType& declared = array_parameter->declared_type;
				stduint first_array_layer = 0;
				if (declared.IsArray() &&
					declared.layers[0].array_bound_kind ==
						FrontendCArrayBoundKind::Incomplete)
					first_array_layer = 1;
				while (first_array_layer < declared.layer_count &&
					declared.layers[first_array_layer].kind !=
						FrontendCTypeLayerKind::Array)
					first_array_layer++;
				bool has_runtime_bound = false;
				for (stduint layer = first_array_layer;
					layer < declared.layer_count &&
					declared.layers[layer].kind ==
						FrontendCTypeLayerKind::Array; layer++)
					has_runtime_bound = has_runtime_bound ||
						declared.layers[layer].array_bound_kind ==
							FrontendCArrayBoundKind::Variable;
				if (has_runtime_bound) {
					Value element_count;
					FrontendCType element_type;
					if (!BuildRuntimeArrayShape(declared, first_array_layer,
						parameter_node, local->runtime_shape_id,
						element_count, element_type)) return false;
					local->runtime_dimension = declared.IsArray() &&
						!first_array_layer ? 1 : 0;
				}
			}
			if (!ActivateLocal(parameter_node->addr, parameter_node))
				return failed ? false :
					Error("invalid function parameter", parameter_node).valid;
		}
		return index == function->parameters.Count();
	}

	bool FunctionBuilder::Lower(uni::Nnode* body, uni::Nnode* parameters) {
		if (!CollectLabels(body ? body->subf : nullptr)) return false;
		if (!InitializeParameters(parameters, body)) return false;
		if (!InitializeFunctionName(body)) return false;
		if (!PredeclareBlock(body)) return false;
		if (!LowerBlock(body)) return false;
		if (return_type.IsVoid() && !BlockTerminated()) {
			Instruction instruction;
			instruction.opcode = Opcode::Ret;
			instruction.type = Type::Void;
			CurrentBlock().instructions.Append(instruction);
		}
		return true;
	}

	bool FunctionBuilder::InitializeFunctionName(const uni::Nnode* body) {
		for (const LocalValue& local : locals)
			if (local.scope == body &&
				!StrCompare(local.name.reference(), "__func__"))
				return Error("parameter conflicts with __func__", body).valid;
		for (const FrontendCOrdinaryName& ordinary : type_info->ordinary_names)
			if (ordinary.scope == body &&
				!StrCompare(ordinary.name.reference(), "__func__")) {
				diagnostics->Report(DiagnosticStage::Semantic,
					"declaration conflicts with implicit __func__",
					ordinary.declaration);
				failed = true;
				return false;
			}
		for (const FrontendCTypedef& alias : type_info->typedefs)
			if (alias.scope == body &&
				!StrCompare(alias.name.reference(), "__func__")) {
				diagnostics->Report(DiagnosticStage::Semantic,
					"typedef conflicts with implicit __func__",
					alias.declaration);
				failed = true;
				return false;
			}
		LocalValue local;
		local.name = "__func__";
		local.type = FunctionNameType();
		local.alignment = 1;
		local.scope = body;
		local.is_function_name = true;
		local.active = true;
		locals.Append(local);
		return true;
	}
}
