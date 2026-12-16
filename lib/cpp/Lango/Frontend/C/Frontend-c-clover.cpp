// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Clover Lowering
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

#include "../../../../../inc/cpp/integer"
#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-clover-internal.hpp"

namespace clover {
	using namespace uni::lango;
	using namespace frontend_c_internal;

	namespace {
		void AppendUnsigned(uni::String& text, unsigned value) {
			char digits[16];
			stduint count = 0;
			do {
				digits[count++] = (char)('0' + value % 10);
				value /= 10;
			} while (value);
			while (count) text << digits[--count];
		}

		const FrontendCEnumerator* FindConstant(
			const uni::Vector<FrontendCEnumerator>& constants, const char* name) {
			for (const FrontendCEnumerator& constant : constants)
				if (!StrCompare(constant.name.reference(), name)) return &constant;
			return nullptr;
		}

		FrontendCFunction* FindFunction(
			uni::Vector<FrontendCFunction>& functions, const char* name) {
			for (FrontendCFunction& function : functions)
				if (!StrCompare(function.name.reference(), name)) return &function;
			return nullptr;
		}

		const FrontendCFunction* FindFunction(
			const uni::Vector<FrontendCFunction>& functions, const char* name) {
			for (const FrontendCFunction& function : functions)
				if (!StrCompare(function.name.reference(), name)) return &function;
			return nullptr;
		}

		stduint FindFunctionIndex(const Module& module, const char* name) {
			for (stduint index = 0; index < module.functions.Count(); index++)
				if (!StrCompare(module.functions.begin()[index].name.reference(), name))
					return index;
			return module.functions.Count();
		}

		stduint FindNameIndex(const uni::Vector<uni::String>& names,
			const char* name) {
			for (stduint index = 0; index < names.Count(); index++)
				if (!StrCompare(names.begin()[index].reference(), name)) return index;
			return names.Count();
		}

		bool AddUniqueName(uni::Vector<uni::String>& names,
			const uni::String& name) {
			if (FindNameIndex(names, name.reference()) < names.Count()) return true;
			return names.Append(name);
		}

		bool MarkInlineFunction(const Module& module,
			const uni::Vector<uni::String>& inline_names,
			uni::Vector<stduint>& reachable, const char* name) {
			if (FindNameIndex(inline_names, name) == inline_names.Count()) return false;
			stduint index = FindFunctionIndex(module, name);
			if (index >= module.functions.Count() ||
				module.functions.begin()[index].is_declaration || reachable[index])
				return false;
			reachable[index] = 1;
			return true;
		}

		stduint StaticInlineGlobalOwner(const Global& global,
			const uni::Vector<uni::String>& inline_names) {
			for (stduint index = 0; index < inline_names.Count(); index++) {
				uni::String prefix(".L.clover.static.");
				prefix += inline_names.begin()[index];
				prefix << '.';
				if (StrLength(global.name.reference()) >= prefix.getByteCount() &&
					!StrCompareN(global.name.reference(), prefix.reference(),
						prefix.getByteCount())) return index;
			}
			return inline_names.Count();
		}

		bool MarkGlobalFunctionReferences(const Global& global,
			const Module& module, const uni::Vector<uni::String>& inline_names,
			uni::Vector<stduint>& reachable) {
			bool changed = false;
			if (global.initializer_symbol.getByteCount())
				changed = MarkInlineFunction(module, inline_names, reachable,
					global.initializer_symbol.reference()) || changed;
			for (const GlobalInitializerFragment& fragment : global.initializer_fragments)
				if (fragment.initializer_symbol.getByteCount())
					changed = MarkInlineFunction(module, inline_names, reachable,
						fragment.initializer_symbol.reference()) || changed;
			return changed;
		}

		void PruneUnusedStaticInlineFunctions(Module& module,
			const uni::Vector<uni::String>& inline_names) {
			if (!inline_names.Count()) return;
			uni::Vector<stduint> reachable;
			for (stduint index = 0; index < module.functions.Count(); index++)
				reachable.Append(0);
			for (stduint index = 0; index < module.functions.Count(); index++) {
				const Function& function = module.functions.begin()[index];
				if (!function.is_declaration &&
					FindNameIndex(inline_names, function.name.reference()) ==
						inline_names.Count()) reachable[index] = 1;
			}

			bool changed;
			do {
				changed = false;
				for (stduint index = 0; index < module.functions.Count(); index++) {
					if (!reachable[index]) continue;
					for (const BasicBlock& block :
						module.functions.begin()[index].blocks)
						for (const Instruction& instruction : block.instructions) {
							if (instruction.opcode == Opcode::Call &&
								instruction.callee.getByteCount())
								changed = MarkInlineFunction(module, inline_names,
									reachable, instruction.callee.reference()) || changed;
							else if (instruction.opcode == Opcode::FunctionAddr)
								changed = MarkInlineFunction(module, inline_names,
									reachable, instruction.name.reference()) || changed;
						}
				}
				for (const Global& global : module.globals) {
					stduint owner = StaticInlineGlobalOwner(global, inline_names);
					if (owner < inline_names.Count()) {
						stduint owner_function = FindFunctionIndex(module,
							inline_names.begin()[owner].reference());
						if (owner_function >= module.functions.Count() ||
							!reachable[owner_function]) continue;
					}
					changed = MarkGlobalFunctionReferences(global, module,
						inline_names, reachable) || changed;
				}
			} while (changed);

			for (stduint index = module.globals.Count(); index; index--) {
				stduint current = index - 1;
				stduint owner = StaticInlineGlobalOwner(
					module.globals.begin()[current], inline_names);
				if (owner >= inline_names.Count()) continue;
				stduint owner_function = FindFunctionIndex(module,
					inline_names.begin()[owner].reference());
				if (owner_function < reachable.Count() && !reachable[owner_function])
					module.globals.Remove(current);
			}
			for (stduint index = module.functions.Count(); index; index--) {
				stduint current = index - 1;
				const Function& function = module.functions.begin()[current];
				if (!function.is_declaration &&
					FindNameIndex(inline_names, function.name.reference()) <
						inline_names.Count() && !reachable[current])
					module.functions.Remove(current);
			}

			uni::Vector<uni::String> referenced;
			for (const Function& function : module.functions) {
				if (function.is_declaration) continue;
				for (const BasicBlock& block : function.blocks)
					for (const Instruction& instruction : block.instructions) {
						if (instruction.opcode == Opcode::Call &&
							instruction.callee.getByteCount())
							AddUniqueName(referenced, instruction.callee);
						else if (instruction.opcode == Opcode::FunctionAddr)
							AddUniqueName(referenced, instruction.name);
					}
			}
			for (const Global& global : module.globals) {
				if (global.initializer_symbol.getByteCount())
					AddUniqueName(referenced, global.initializer_symbol);
				for (const GlobalInitializerFragment& fragment :
					global.initializer_fragments)
					if (fragment.initializer_symbol.getByteCount())
						AddUniqueName(referenced, fragment.initializer_symbol);
			}
			for (stduint index = module.functions.Count(); index; index--) {
				stduint current = index - 1;
				const Function& function = module.functions.begin()[current];
				if (function.is_declaration &&
					FindNameIndex(referenced, function.name.reference()) ==
						referenced.Count()) module.functions.Remove(current);
			}
		}

		bool CompatibleFunctionTypes(const FrontendCFunction& previous,
			const FrontendCFunctionDeclaration& current) {
			if (!previous.return_type.IsCompatible(current.return_type)) return false;
			if (!previous.has_prototype || !current.has_prototype) return true;
			if (previous.is_variadic != current.is_variadic ||
				previous.parameter_types.Count() !=
				current.parameter_types.Count()) return false;
			for (stduint index = 0; index < previous.parameter_types.Count(); index++)
				if (!previous.parameter_types.begin()[index].IsCompatible(
					current.parameter_types.begin()[index])) return false;
			return true;
		}

		bool EncodeFloatingConstant(double value, const FrontendCType& destination,
			stdsint& bits) {
			if (destination.scalar_kind == FrontendCScalarKind::Float) {
				union { float value; uint32 bits; } encoded;
				encoded.value = (float)value;
				bits = (stdsint)encoded.bits;
				return true;
			}
			if (destination.scalar_kind == FrontendCScalarKind::Double) {
				union { double value; uint64 bits; } encoded;
				encoded.value = value;
				bits = (stdsint)encoded.bits;
				return true;
			}
			return false;
		}

		bool ParseGlobalFloatingConstant(uni::Nnode* node,
			const FrontendCTargetInfo& target,
			const FrontendCTypeInfo& type_info,
			const FrontendCType& destination, stdsint& bits,
			stdsint& high_bits) {
			if (!node) return false;
			// Fold integer operators before conversion to float/double: -1U is unsigned arithmetic, not the floating-point negation of 1.
			frontend_c_detail::NumericConstant integer_constant;
			if (destination.scalar_kind != FrontendCScalarKind::LongDouble &&
				frontend_c_detail::EvaluateNumericConstant(node, target, type_info,
					integer_constant, nullptr, false) && integer_constant.type.IsInteger())
				return EncodeFloatingConstant(integer_constant.type.is_signed ?
					(double)frontend_c_detail::SignedConstantValue(integer_constant, target) :
					(double)integer_constant.bits, destination, bits);
			while (node->type == tok_func && !node->addr && node->subf &&
				!node->subf->next) node = node->subf;
			if (node->type == tok_func && node->addr && node->subf &&
				!node->subf->next && !StrCompare(node->addr, "OP@PRENEGA")) {
				if (!ParseGlobalFloatingConstant(node->subf, target, type_info,
					destination, bits, high_bits)) return false;
				if (destination.scalar_kind == FrontendCScalarKind::LongDouble)
					high_bits ^= (stdsint)UINT64_C(0x8000000000000000);
				else bits ^= destination.scalar_kind == FrontendCScalarKind::Float ?
					(stdsint)UINT32_C(0x80000000) :
					(stdsint)UINT64_C(0x8000000000000000);
				return true;
			}
			double value;
			if (node->type == tok_number) {
				if (destination.scalar_kind == FrontendCScalarKind::LongDouble)
					return ParseLongDoubleConstant(node->addr, bits, high_bits);
				FrontendCType source_type;
				stdsint source_bits;
				if (ParseFloatingLiteral(node->addr, source_bits, source_type)) {
					if (source_type.scalar_kind == FrontendCScalarKind::Float) {
						union { uint32 bits; float value; } decoded;
						decoded.bits = (uint32)source_bits;
						value = decoded.value;
					}
					else {
						union { uint64 bits; double value; } decoded;
						decoded.bits = (uint64)source_bits;
						value = decoded.value;
					}
					return EncodeFloatingConstant(value, destination, bits);
				}
				stdsint integer;
				if (!ParseIntegerLiteral(node->addr, target, integer, source_type)) return false;
				value = source_type.is_signed ? (double)integer : (double)(uint64)integer;
				return EncodeFloatingConstant(value, destination, bits);
			}
			frontend_c_detail::NumericConstant integer;
			if (!frontend_c_detail::EvaluateNumericConstant(node, target, type_info,
				integer, nullptr, false) || !integer.type.IsInteger()) return false;
			return EncodeFloatingConstant(integer.type.is_signed ?
				(double)frontend_c_detail::SignedConstantValue(integer, target) :
				(double)integer.bits, destination, bits);
		}

		FrontendCGlobal* FindGlobal(uni::Vector<FrontendCGlobal>& globals,
			const char* name) {
			for (FrontendCGlobal& global : globals)
				if (!StrCompare(global.name.reference(), name)) return &global;
			return nullptr;
		}

		const FrontendCGlobal* FindGlobal(
			const uni::Vector<FrontendCGlobal>& globals, const char* name) {
			for (const FrontendCGlobal& global : globals)
				if (global.file_scope_visible &&
					!StrCompare(global.name.reference(), name)) return &global;
			return nullptr;
		}

		bool MergeGlobalType(const FrontendCType& previous,
			const FrontendCType& current, FrontendCType& merged) {
			if (previous.layer_count != current.layer_count)
				return false;
			FrontendCType left = previous;
			FrontendCType right = current;
			for (stduint index = 0; index < left.layer_count; index++) {
				if (left.layers[index].kind != FrontendCTypeLayerKind::Array) continue;
				FrontendCTypeLayer& left_layer = left.layers[index];
				FrontendCTypeLayer& right_layer = right.layers[index];
				bool left_incomplete = left_layer.array_bound_kind ==
					FrontendCArrayBoundKind::Incomplete;
				bool right_incomplete = right_layer.array_bound_kind ==
					FrontendCArrayBoundKind::Incomplete;
				if (!left_incomplete && !right_incomplete &&
					(left_layer.array_bound_kind != right_layer.array_bound_kind ||
					 (left_layer.array_bound_kind == FrontendCArrayBoundKind::Constant &&
					  left_layer.array_count != right_layer.array_count))) return false;
				if (left_incomplete && !right_incomplete) left_layer = right_layer;
				else if (right_incomplete && !left_incomplete) right_layer = left_layer;
			}
			if (!left.IsSame(right)) return false;
			merged = left;
			return true;
		}

		void SetGlobalShape(Global& global, const FrontendCType& type,
			const FrontendCTargetInfo& target,
			const FrontendCTypeInfo& type_info) {
			stduint alignment_bits = type_info.AlignBits(type, target);
			global.alignment = alignment_bits &&
				!(alignment_bits % target.char_bits) ?
				alignment_bits / target.char_bits : 0;
			global.type = CloverObjectTypeFor(type, target, type_info);
			global.element_count = 1;
		}

		uni::Nnode* StripGroupedExpression(uni::Nnode* node) {
			while (node && node->type == tok_func && !node->addr && node->subf &&
				!node->subf->next) node = node->subf;
			return node;
		}

		bool IsReadOnlyObject(FrontendCType type) {
			while (type.IsArray()) type = type.RemoveOuterLayer();
			return type.IsConstObject();
		}

		bool CreateFileScopeCompoundLiteral(uni::Nnode* node,
			const FrontendCType& type,
			const FrontendCTargetInfo& target,
			const FrontendCTypeInfo& type_info,
			const uni::Vector<FrontendCEnumerator>& constants,
			const FrontendCDiagnostics& diagnostics,
			const StaticInitializerContext& context, uni::String& symbol) {
			if (!context.file_scope || !context.module ||
				!context.next_compound_literal) return false;
			// A C99 file-scope compound literal denotes one unnamed object with
			// static storage duration. Clover gives that object an internal symbol.
			Global global;
			global.name = ".L.clover.compound.";
			AppendUnsigned(global.name, (*context.next_compound_literal)++);
			global.is_read_only = IsReadOnlyObject(type);
			global.linkage = Linkage::Internal;
			SetGlobalShape(global, type, target, type_info);
			if (!BuildStaticObjectInitializer(global, type, node->subf,
				target, type_info, constants, diagnostics, context)) return false;
			symbol = global.name;
			return context.module->globals.Append(global);
		}

		struct StaticAddressValue {
			FrontendCType type;
			uni::String symbol;
			stdsint addend = 0;
		};

		class StaticAddressEvaluator {
		private:
			const FrontendCTargetInfo& target;
			const FrontendCTypeInfo& type_info;
			const uni::Vector<FrontendCEnumerator>& constants;
			const FrontendCDiagnostics& diagnostics;
			const StaticInitializerContext& context;

			bool IntegerConstant(uni::Nnode* node, stdsint& value) const {
				return frontend_c_detail::EvaluateIntegerConstant(
					StripGroupedExpression(node), target, type_info, value);
			}

			bool TypeSize(const FrontendCType& type, stdsint& bytes) const {
				stduint bits = type_info.SizeBits(type, target);
				if (!bits || bits % target.char_bits) return false;
				stduint unsigned_bytes = bits / target.char_bits;
				bytes = (stdsint)unsigned_bytes;
				return bytes >= 0 && (stduint)bytes == unsigned_bytes;
			}

			bool AddOffset(StaticAddressValue& value, stdsint offset) const {
				return !uni::IntegerAdd(value.addend, offset, &value.addend);
			}

			bool AddElementOffset(StaticAddressValue& value,
				stdsint element_offset) const {
				if (!value.type.IsPointer()) return false;
				stdsint element_size;
				stdsint byte_offset;
				if (!TypeSize(value.type.DereferenceType(), element_size) ||
					uni::IntegerMul(element_offset, element_size, &byte_offset)) return false;
				return AddOffset(value, byte_offset);
			}

			bool FunctionType(const FrontendCFunction& function,
				FrontendCType& type) const {
				type = function.return_type;
				FrontendCTypeLayer layer;
				layer.kind = FrontendCTypeLayerKind::Function;
				layer.function_type_id = function.function_type_id;
				return type.PrependLayer(layer);
			}

			FrontendCType MemberType(const FrontendCType& record_type,
				const FrontendCType& member_type) const {
				FrontendCType type = member_type;
				if (record_type.IsConstObject()) {
					if (type.IsPointer()) type.layers[0].qualifiers.is_const = true;
					else type.base_qualifiers.is_const = true;
				}
				return type;
			}

			bool ResolveMemberLValue(StaticAddressValue base,
				const FrontendCType& record_type, uni::Nnode* designator,
				StaticAddressValue& value) {
				if (!designator) return false;
				if (designator->type == tok_func && designator->addr &&
					!StrCompare(designator->addr, "operator[]")) {
					uni::Nnode* member_node = designator->subf;
					uni::Nnode* index_node = member_node ? member_node->next : nullptr;
					StaticAddressValue member;
					stdsint index;
					if (!member_node || !index_node || index_node->next ||
						!ResolveMemberLValue(base, record_type, member_node, member) ||
						!member.type.IsArray() || !IntegerConstant(index_node, index))
						return false;
					member.type = member.type.DecayType();
					if (!AddElementOffset(member, index)) return false;
					member.type = member.type.DereferenceType();
					value = member;
					return true;
				}
				if (designator->type != tok_identy || !designator->addr) return false;
				FrontendCResolvedMember resolved;
				if (!type_info.ResolveRecordMember(record_type,
					designator->addr, resolved)) return false;
				const FrontendCRecordMember* member = resolved.member;
				if (!member || member->is_bit_field ||
					resolved.offset_bits % target.char_bits) return false;
				stduint unsigned_offset = resolved.offset_bits / target.char_bits;
				stdsint offset = (stdsint)unsigned_offset;
				if (offset < 0 || (stduint)offset != unsigned_offset ||
					!AddOffset(base, offset)) return false;
				base.type = MemberType(record_type, resolved.type);
				value = base;
				return true;
			}

			bool ResolveSubscript(uni::Nnode* left, uni::Nnode* right,
				StaticAddressValue& value) {
				StaticAddressValue pointer;
				stdsint index;
				if (!ResolveAddress(left, pointer) || !IntegerConstant(right, index)) {
					if (!ResolveAddress(right, pointer) ||
						!IntegerConstant(left, index)) return false;
				}
				if (!AddElementOffset(pointer, index)) return false;
				pointer.type = pointer.type.DereferenceType();
				value = pointer;
				return true;
			}

		public:
			StaticAddressEvaluator(const FrontendCTargetInfo& target_info,
				const FrontendCTypeInfo& semantic_types,
				const uni::Vector<FrontendCEnumerator>& visible_constants,
				const FrontendCDiagnostics& diagnostic_output,
				const StaticInitializerContext& initializer_context) :
				target(target_info), type_info(semantic_types),
				constants(visible_constants), diagnostics(diagnostic_output),
				context(initializer_context) {}

			bool ResolveLValue(uni::Nnode* node, StaticAddressValue& value) {
				node = StripGroupedExpression(node);
				if (!node) return false;
				if (node->type == tok_string) {
					if (!context.module || !context.next_string_literal ||
						!CreateStringLiteralObject(*context.module, node, target,
							*context.next_string_literal, diagnostics,
							value.symbol, value.type)) return false;
					value.addend = 0;
					return true;
				}
				if (node->type == tok_identy && node->addr) {
					if (context.locals)
						for (stduint index = context.locals->Count(); index; index--) {
							const LocalValue& local = context.locals->begin()[index - 1];
							if (!local.active || StrCompare(
								local.name.reference(), node->addr)) continue;
							if (!local.is_external_alias || !context.module ||
								!local.global_index || local.global_index >
								context.module->globals.Count()) return false;
							const Global& global = context.module->globals[
								local.global_index - 1];
							value.type = local.type;
							value.symbol = global.name;
							value.addend = 0;
							return true;
						}
					if (context.globals) {
						const FrontendCGlobal* global =
							FindGlobal(*context.globals, node->addr);
						if (global) {
							value.type = global->type;
							value.symbol = global->name;
							value.addend = 0;
							return true;
						}
					}
					if (context.functions) {
						const FrontendCFunction* function = nullptr;
						for (const FrontendCFunction& candidate : *context.functions)
							if (candidate.file_scope_visible &&
								!StrCompare(candidate.name.reference(), node->addr)) {
								function = &candidate;
								break;
							}
						if (function && FunctionType(*function, value.type)) {
							value.symbol = function->name;
							value.addend = 0;
							return true;
						}
					}
					return false;
				}
				if (node->type == ToToken(FrontendCToken::CompoundLiteral)) {
					FrontendCType type;
					if (!CompleteCompoundLiteralObjectType(node, type,
						target, type_info, diagnostics) ||
						!CreateFileScopeCompoundLiteral(node, type, target,
							type_info, constants, diagnostics, context,
							value.symbol)) return false;
					value.type = type;
					value.addend = 0;
					return true;
				}
				if (node->type != tok_func || !node->addr) return false;
				uni::Nnode* left = node->subf;
				uni::Nnode* right = left ? left->next : nullptr;
				if (!StrCompare(node->addr, "operator[]"))
					return left && right && !right->next &&
						ResolveSubscript(left, right, value);
				if (!StrCompare(node->addr, "OP@PREMEMB")) {
					StaticAddressValue pointer;
					if (!left || left->next || !ResolveAddress(left, pointer) ||
						!pointer.type.IsPointer()) return false;
					pointer.type = pointer.type.DereferenceType();
					value = pointer;
					return true;
				}
				if (!StrCompare(node->addr, "OP@SUFMEMB")) {
					StaticAddressValue object;
					return left && right && !right->next &&
						ResolveLValue(left, object) && object.type.IsRecord() &&
						ResolveMemberLValue(object, object.type, right, value);
				}
				if (!StrCompare(node->addr, "OP@SUFMEMP")) {
					StaticAddressValue pointer;
					if (!left || !right || right->next ||
						!ResolveAddress(left, pointer) ||
						!pointer.type.IsPointer()) return false;
					FrontendCType record_type = pointer.type.DereferenceType();
					return record_type.IsRecord() &&
						ResolveMemberLValue(pointer, record_type, right, value);
				}
				return false;
			}

			bool ResolveAddress(uni::Nnode* node, StaticAddressValue& value) {
				node = StripGroupedExpression(node);
				if (!node) return false;
				if (node->type == tok_func && node->addr) {
					uni::Nnode* left = node->subf;
					uni::Nnode* right = left ? left->next : nullptr;
					if (!StrCompare(node->addr, "OP@PREADDR")) {
						if (!left || left->next || !ResolveLValue(left, value))
							return false;
						value.type = value.type.AddressType();
						return true;
					}
					if (!StrCompare(node->addr, "OP@CAST")) {
						const FrontendCType* cast_type = type_info.Find(node);
						if (!cast_type || !cast_type->IsPointer() || !left ||
							left->next || !ResolveAddress(left, value)) return false;
						value.type = *cast_type;
						return true;
					}
					bool addition = !StrCompare(node->addr, "OP@ARIADD");
					bool subtraction = !StrCompare(node->addr, "OP@ARISUB");
					if (addition || subtraction) {
						stdsint offset;
						if (!left || !right || right->next) return false;
						if (ResolveAddress(left, value) &&
							IntegerConstant(right, offset)) {
							if (subtraction && uni::IntegerSub(
								stdsint(0), offset, &offset)) return false;
							return AddElementOffset(value, offset);
						}
						return addition && ResolveAddress(right, value) &&
							IntegerConstant(left, offset) &&
							AddElementOffset(value, offset);
					}
				}
				if (!ResolveLValue(node, value)) return false;
				if (!value.type.IsArray() && !value.type.IsFunction()) return false;
				value.type = value.type.DecayType();
				return true;
			}
		};

		bool LowerGlobalDeclarator(const FrontendCObjectDeclarator& object,
			Module& module, uni::Vector<FrontendCGlobal>& globals,
			const uni::Vector<FrontendCFunction>& functions,
			const uni::Vector<FrontendCEnumerator>& constants,
			const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
			const FrontendCDiagnostics& diagnostics,
			unsigned& next_compound_literal, unsigned& next_string_literal) {
			FrontendCType type = object.type;
			uni::Nnode* identifier = object.identifier;
			uni::Nnode* initializer_node = object.initializer;
			const uni::Nnode* declaration = object.declaration;
			for (const FrontendCFunction& function : functions)
				if (!StrCompare(function.name.reference(), identifier->addr)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"global variable conflicts with function", identifier);
					return false;
				}
			if (type.HasIncompleteArray() && initializer_node &&
				!CompleteArrayTypeFromInitializer(type, initializer_node,
					target, type_info, diagnostics)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"cannot infer global array bound from initializer", identifier);
				return false;
			}
			if (type.record_id && !type.StorageElementIsPointer() &&
				!type_info.SizeBits(type, target)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"global object has incomplete record type", identifier);
				return false;
			}
			if (type.enum_id && !type.StorageElementIsPointer() &&
				!type_info.SizeBits(type, target)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"global object has incomplete enum type", identifier);
				return false;
			}
			FrontendCGlobal* previous = FindGlobal(globals, identifier->addr);
			if (!previous && FindConstant(constants, identifier->addr)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"global variable conflicts with enumerator", identifier);
				return false;
			}
			FrontendCStorageClass storage = type_info.FindStorage(declaration);
			bool is_weak = type_info.IsWeak(declaration);
			Linkage requested_linkage = storage == FrontendCStorageClass::Static ?
				Linkage::Internal : Linkage::External;
			bool definition = initializer_node != nullptr;
			bool tentative = !definition && storage != FrontendCStorageClass::Extern;
			if (previous) {
				FrontendCType merged_type;
				FrontendCType previous_type = previous->type;
				if (previous->has_provisional_array_bound && type.IsArray() &&
					type.ArrayDimension(0)) previous_type.SetArrayDimension(0, 0);
				if (!MergeGlobalType(previous_type, type, merged_type)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"conflicting global variable types", identifier);
					return false;
				}
				if (storage == FrontendCStorageClass::Static &&
					previous->linkage == Linkage::External) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"global variable linkage conflicts with previous declaration",
						identifier);
					return false;
				}
				if (definition && previous->has_definition) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"redefinition of global variable", identifier);
					return false;
				}
				if (is_weak) previous->binding = SymbolBinding::Weak;
				previous->type = merged_type;
				previous->file_scope_visible = true;
				type = merged_type;
				if (type.IsArray() && type.ArrayDimension(0) &&
					(previous_type.ArrayDimension(0) == 0 ||
					initializer_node)) previous->has_provisional_array_bound = false;
			}
			else {
				FrontendCGlobal frontend_global;
				frontend_global.name = identifier->addr;
				if (tentative && type.HasIncompleteArray()) {
					type.SetArrayDimension(0, 1);
					frontend_global.has_provisional_array_bound = true;
				}
				frontend_global.type = type;
				frontend_global.linkage = requested_linkage;
				frontend_global.binding = is_weak ?
					SymbolBinding::Weak : SymbolBinding::Strong;
				Global global;
				global.name = identifier->addr;
				global.is_read_only = type.IsConstObject();
				global.linkage = requested_linkage;
				global.binding = frontend_global.binding;
				global.is_declaration = !definition && !tentative;
				SetGlobalShape(global, type, target, type_info);
				module.globals.Append(global);
				frontend_global.module_index = module.globals.Count();
				globals.Append(frontend_global);
				previous = &globals[globals.Count() - 1];
			}
			if (tentative && type.HasIncompleteArray()) {
				type.SetArrayDimension(0, 1);
				previous->type = type;
				previous->has_provisional_array_bound = true;
			}
			stduint global_index = previous->module_index - 1;
			Global& global = module.globals[global_index];
			SetGlobalShape(global, type, target, type_info);
			global.is_read_only = type.IsConstObject();
			global.linkage = previous->linkage;
			global.binding = previous->binding;
			stduint alignment_bits = type_info.AlignBits(type, target);
			stduint natural_alignment = alignment_bits &&
				!(alignment_bits % target.char_bits) ?
				alignment_bits / target.char_bits : 0;
			if (natural_alignment > previous->alignment)
				previous->alignment = natural_alignment;
			if (object.alignment > previous->alignment)
				previous->alignment = object.alignment;
			if (previous->alignment > global.alignment)
				global.alignment = previous->alignment;
			if (tentative) {
				global.is_declaration = false;
			}
			if (!definition) return true;
			StaticInitializerContext context;
			context.module = &module;
			context.globals = &globals;
			context.functions = &functions;
			context.next_compound_literal = &next_compound_literal;
			context.next_string_literal = &next_string_literal;
			context.file_scope = true;
			Global initialized_global = module.globals[global_index];
			initialized_global.is_declaration = false;
			initialized_global.initializer = 0;
			initialized_global.initializer_high = 0;
			initialized_global.initializer_symbol.Clear();
			initialized_global.initializer_addend = 0;
			initialized_global.initializer_values.Clear();
			initialized_global.initializer_fragments.Clear();
			bool initializer_valid;
			frontend_c_detail::ConstantFailure failure;
			if (type.IsArray() || type.IsRecord() || type.IsComplex())
				initializer_valid = BuildStaticObjectInitializer(initialized_global,
					type, initializer_node, target, type_info, constants,
					diagnostics, context);
			else {
				StaticScalarInitializer initializer;
				initializer_valid = ParseStaticScalarInitializer(initializer_node,
					type, target, type_info, constants, diagnostics, context,
					initializer, &failure);
				if (initializer_valid) {
					initialized_global.initializer = initializer.low;
					initialized_global.initializer_high = initializer.high;
					initialized_global.initializer_symbol = initializer.symbol;
					initialized_global.initializer_addend = initializer.addend;
				}
			}
			if (!initializer_valid) {
				if (!type.IsArray() && !type.IsRecord() && !type.IsComplex()) diagnostics.Report(DiagnosticStage::Lowering,
					failure.message ? failure.message : "global initializer must be a constant expression",
					failure.node ? failure.node : initializer_node);
				return false;
			}
			if (!type.IsArray() && type.integer_rank == FrontendCIntegerRank::Bool &&
				!type.enum_id) initialized_global.initializer =
					initialized_global.initializer != 0;
			module.globals[global_index] = initialized_global;
			previous->has_definition = true;
			return true;
		}

		bool AppendDeclarationParameters(const FrontendCFunctionDeclaration& source,
			Function& function, const FrontendCTypeInfo& type_info,
			const FrontendCTargetInfo& target,
			const FrontendCDiagnostics& diagnostics) {
			for (const FrontendCType& parameter_type : source.parameter_types) {
				if (parameter_type.IsComplex()) {
					Parameter parameter;
					parameter.value.type = Type::Ptr;
					parameter.value.id = function.parameters.Count();
					parameter.by_value = true;
					parameter.object_type = CloverObjectTypeFor(parameter_type, target, type_info);
					function.parameters.Append(parameter);
					continue;
				}
				if (parameter_type.enum_id && !parameter_type.IsPointer() &&
					!type_info.SizeBits(parameter_type, target)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"parameter has incomplete enum type", source.node);
					return false;
				}
				if (parameter_type.IsRecord()) {
					uni::Vector<FrontendCType> members;
					const FrontendCRecord* record =
						type_info.GetRecord(parameter_type.record_id);
					bool flatten = record && record->complete && !record->is_union &&
						record->layout != FrontendCRecordLayout::Packed &&
						record->members.Count() && record->members.Count() <= 2;
					bool has_float = false;
					if (flatten) for (const FrontendCRecordMember& member : record->members) {
						if (member.is_bit_field || !member.type.IsArithmetic() || member.type.IsComplex() || member.type.IsArray() ||
							member.type.scalar_kind == FrontendCScalarKind::LongDouble) {
							flatten = false;
							break;
						}
						has_float = has_float || member.type.IsFloating();
						members.Append(member.type);
					}
					flatten = flatten && has_float;
					if (flatten) {
						unsigned group = function.parameters.Count() + 1;
						for (const FrontendCType& member_type : members) {
							Parameter parameter;
							parameter.value.type = CloverTypeFor(member_type, target);
							parameter.value.id = function.parameters.Count();
							parameter.aggregate_group = group;
							function.parameters.Append(parameter);
						}
						continue;
					}
					Parameter parameter;
					parameter.value.type = Type::Ptr;
					parameter.value.id = function.parameters.Count();
					parameter.by_value = true;
					parameter.object_type = CloverObjectTypeFor(parameter_type,
						target, type_info);
					function.parameters.Append(parameter);
				}
				else {
					Parameter parameter;
					parameter.value.type = CloverTypeFor(parameter_type, target);
					parameter.value.id = function.parameters.Count();
					function.parameters.Append(parameter);
				}
			}
			return true;
		}

	}

	bool frontend_c_internal::RegisterBlockExternObject(Module& module,
		uni::Vector<FrontendCGlobal>& globals,
		const uni::Vector<FrontendCFunction>& functions,
		const uni::Vector<FrontendCEnumerator>& constants, const char* name,
		const FrontendCType& source_type, const uni::Nnode* declaration,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		const FrontendCDiagnostics& diagnostics, stduint& global_index,
		stduint explicit_alignment) {
		if (!name) return false;
		for (const FrontendCFunction& function : functions)
			if (!StrCompare(function.name.reference(), name)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"block-scope extern object conflicts with function", declaration);
				return false;
			}
		if (FindConstant(constants, name)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"block-scope extern object conflicts with enumerator", declaration);
			return false;
		}

		FrontendCType type = source_type;
		FrontendCGlobal* previous = FindGlobal(globals, name);
		if (previous) {
			FrontendCType merged_type;
			FrontendCType previous_type = previous->type;
			if (previous->has_provisional_array_bound && type.IsArray() &&
				type.ArrayDimension(0)) previous_type.SetArrayDimension(0, 0);
			if (!MergeGlobalType(previous_type, type, merged_type)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"conflicting global variable types", declaration);
				return false;
			}
			type = merged_type;
			previous->type = type;
			if (type.IsArray() && type.ArrayDimension(0) &&
				previous_type.ArrayDimension(0) == 0)
				previous->has_provisional_array_bound = false;
		}
		else {
			FrontendCGlobal object;
			object.name = name;
			object.type = type;
			object.linkage = Linkage::External;
			object.file_scope_visible = false;
			Global global;
			global.name = name;
			global.linkage = Linkage::External;
			global.is_declaration = true;
			global.is_read_only = type.IsConstObject();
			SetGlobalShape(global, type, target, type_info);
			module.globals.Append(global);
			object.module_index = module.globals.Count();
			globals.Append(object);
			previous = &globals[globals.Count() - 1];
		}
		global_index = previous->module_index;
		Global& global = module.globals[global_index - 1];
		SetGlobalShape(global, type, target, type_info);
		global.linkage = previous->linkage;
		global.is_read_only = type.IsConstObject();
		stduint alignment_bits = type_info.AlignBits(type, target);
		stduint natural_alignment = alignment_bits &&
			!(alignment_bits % target.char_bits) ?
			alignment_bits / target.char_bits : 0;
		if (natural_alignment > previous->alignment)
			previous->alignment = natural_alignment;
		if (explicit_alignment > previous->alignment)
			previous->alignment = explicit_alignment;
		if (previous->alignment > global.alignment)
			global.alignment = previous->alignment;
		return true;
	}

	bool frontend_c_internal::RegisterBlockFunctionDeclaration(Module& module,
		uni::Vector<FrontendCFunction>& functions,
		const uni::Vector<FrontendCGlobal>& globals,
		const uni::Vector<FrontendCEnumerator>& constants,
		const uni::Nnode* node, const FrontendCTypeInfo& type_info,
		const FrontendCTargetInfo& target,
		const FrontendCDiagnostics& diagnostics) {
		const FrontendCFunctionDeclaration* declaration =
			type_info.FindFunction(node);
		if (!declaration || !declaration->scope) return false;
		for (const FrontendCGlobal& global : globals)
			if (!StrCompare(global.name.reference(), declaration->name.reference())) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"block-scope function declaration conflicts with object", node);
				return false;
			}
		for (const FrontendCEnumerator& constant : constants)
			if (!StrCompare(constant.name.reference(), declaration->name.reference())) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"block-scope function declaration conflicts with enumerator", node);
				return false;
			}

		FrontendCFunction* previous = FindFunction(
			functions, declaration->name.reference());
		if (previous) {
			if (!CompatibleFunctionTypes(*previous, *declaration)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"conflicting function types", node);
				return false;
			}
			if (!previous->has_prototype && declaration->has_prototype) {
				previous->parameter_types = declaration->parameter_types;
				previous->function_type_id = declaration->function_type_id;
				previous->is_variadic = declaration->is_variadic;
				previous->has_prototype = true;
				if (previous->module_index && previous->module_index <=
					module.functions.Count()) {
					Function& function = module.functions[previous->module_index - 1];
					function.parameters.Clear();
					function.is_variadic = declaration->is_variadic ||
						!declaration->has_prototype;
					if (!AppendDeclarationParameters(*declaration, function,
						type_info, target, diagnostics)) return false;
				}
			}
			return true;
		}

		Function function;
		function.name = declaration->name;
		function.returns_by_value = declaration->return_type.IsRecord() || declaration->return_type.IsComplex();
		function.return_type = function.returns_by_value ? Type::Ptr :
			CloverTypeFor(declaration->return_type, target);
		if (function.returns_by_value)
			function.return_object_type = CloverObjectTypeFor(
				declaration->return_type, target, type_info);
		function.is_variadic = declaration->is_variadic ||
			!declaration->has_prototype;
		function.is_declaration = true;
		function.linkage = Linkage::External;
		if (!AppendDeclarationParameters(*declaration, function,
			type_info, target, diagnostics)) return false;
		module.functions.Append(function);

		FrontendCFunction visible;
		visible.name = declaration->name;
		visible.return_type = declaration->return_type;
		visible.parameter_types = declaration->parameter_types;
		visible.function_type_id = declaration->function_type_id;
		visible.is_variadic = declaration->is_variadic;
		visible.has_prototype = declaration->has_prototype;
		visible.is_inline = declaration->is_inline;
		visible.module_index = module.functions.Count();
		visible.linkage = Linkage::External;
		visible.file_scope_visible = false;
		functions.Append(visible);
		return true;
	}

	bool LowerFrontendC(uni::Nchain& syntax_tree, Module& module,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const FrontendCDebugInfo* debug_info) {
		module.globals.Clear();
		module.functions.Clear();
		module.source_files.Clear();
		module.target_arch.Clear();
		module.target_bits = target.machine_bits;
		module.target_instruction_set = target.instruction_set;
		module.target_abi = target.abi;
		switch (target.architecture) {
		case ArchitectureKind::X86: module.target_arch = "x86"; break;
		case ArchitectureKind::RISCV: module.target_arch = "riscv"; break;
		case ArchitectureKind::ARM32: module.target_arch = "arm32"; break;
		case ArchitectureKind::ARM64: module.target_arch = "arm64"; break;
		case ArchitectureKind::Unknown: break;
		}
		module.pointer_bits = target.pointer_bits;
		if (!AppendCloverTypeDefinitions(module, target, type_info)) {
			diagnostics.Report(DiagnosticStage::Lowering,
				"failed to lower C struct or union type definitions",
				syntax_tree.Root());
			return false;
		}
		uint32 debug_file_id = 0;
		if (debug_info) {
			SourceFile source;
			source.id = debug_file_id = 1;
			source.path = diagnostics.source_name ? diagnostics.source_name : "<input>";
			module.source_files.Append(source);
		}
		uni::Vector<FrontendCFunction> visible_functions;
		uni::Vector<FrontendCGlobal> visible_globals;
		uni::Vector<FrontendCEnumerator> visible_constants;
		uni::Vector<uni::String> static_inline_definitions;
		unsigned next_string_literal = 0;
		unsigned next_compound_literal = 0;
		for (uni::Nnode* node = syntax_tree.Root(); node;) {
			if (node->type == ToToken(FrontendCToken::TypedefDeclaration)) {
				node = node->next;
				continue;
			}
			if (node->type == ToToken(FrontendCToken::EnumDeclaration)) {
				node = node->next;
				continue;
			}
			if (node->type == ToToken(FrontendCToken::EnumDefinition)) {
				const FrontendCEnum* enumeration = nullptr;
				for (const FrontendCEnum& candidate : type_info.enums)
					if (candidate.declaration == node) {
						enumeration = &candidate;
						break;
					}
				if (!enumeration || !enumeration->complete) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"incomplete enum definition", node);
					return false;
				}
				for (const FrontendCEnumerator& enumerator : enumeration->enumerators) {
					for (const FrontendCGlobal& global : visible_globals)
						if (!StrCompare(global.name.reference(), enumerator.name.reference())) {
							diagnostics.Report(DiagnosticStage::Semantic,
								"enumerator conflicts with global variable", enumerator.declaration);
							return false;
						}
					for (const FrontendCFunction& function : visible_functions)
						if (!StrCompare(function.name.reference(), enumerator.name.reference())) {
							diagnostics.Report(DiagnosticStage::Semantic,
								"enumerator conflicts with function", enumerator.declaration);
							return false;
						}
					visible_constants.Append(enumerator);
				}
				node = node->next;
				continue;
			}
			if (node->type == ToToken(FrontendCToken::RecordDeclaration) ||
				node->type == ToToken(FrontendCToken::RecordDefinition)) {
				node = node->next;
				continue;
			}
			if (node->type == ToToken(FrontendCToken::FunctionDeclaration)) {
				const FrontendCFunctionDeclaration* declaration =
					type_info.FindFunction(node);
				if (!declaration) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"missing function declaration type", node);
					return false;
				}
				for (const FrontendCGlobal& previous : visible_globals)
					if (!StrCompare(previous.name.reference(),
						declaration->name.reference())) {
						diagnostics.Report(DiagnosticStage::Semantic,
							"function conflicts with global variable", node);
						return false;
					}
				if (FindConstant(visible_constants, declaration->name.reference())) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"function conflicts with enumerator", node);
					return false;
				}
				Linkage linkage = type_info.FindStorage(node) ==
					FrontendCStorageClass::Static ? Linkage::Internal : Linkage::External;
				bool is_weak = declaration->is_weak;
				FrontendCFunction* previous = FindFunction(
					visible_functions, declaration->name.reference());
				if (previous) {
					if (!CompatibleFunctionTypes(*previous, *declaration)) {
						diagnostics.Report(DiagnosticStage::Semantic,
							"conflicting function types", node);
						return false;
					}
					if (previous->linkage != linkage && linkage == Linkage::Internal) {
						diagnostics.Report(DiagnosticStage::Semantic,
							"function linkage conflicts with previous declaration", node);
						return false;
					}
					if (!previous->has_prototype && declaration->has_prototype) {
						previous->parameter_types = declaration->parameter_types;
						previous->function_type_id = declaration->function_type_id;
						previous->is_variadic = declaration->is_variadic;
						previous->has_prototype = true;
					}
					previous->is_inline = previous->is_inline || declaration->is_inline;
					if (is_weak) {
						previous->binding = SymbolBinding::Weak;
						module.functions[previous->module_index - 1].binding =
							SymbolBinding::Weak;
					}
					previous->file_scope_visible = true;
					node = node->next;
					continue;
				}

				Function function;
				function.name = declaration->name;
				function.returns_by_value = declaration->return_type.IsRecord() || declaration->return_type.IsComplex();
				function.return_type = function.returns_by_value ? Type::Ptr :
					CloverTypeFor(declaration->return_type, target);
				if (function.returns_by_value)
					function.return_object_type = CloverObjectTypeFor(
						declaration->return_type, target, type_info);
				function.is_variadic = declaration->is_variadic ||
					!declaration->has_prototype;
				function.is_declaration = true;
				function.linkage = linkage;
				function.binding = is_weak ?
					SymbolBinding::Weak : SymbolBinding::Strong;
				if (!AppendDeclarationParameters(*declaration, function,
					type_info, target, diagnostics)) return false;
				module.functions.Append(function);

				FrontendCFunction visible;
				visible.name = declaration->name;
				visible.return_type = declaration->return_type;
				visible.parameter_types = declaration->parameter_types;
				visible.function_type_id = declaration->function_type_id;
				visible.is_variadic = declaration->is_variadic;
				visible.has_prototype = declaration->has_prototype;
				visible.is_inline = declaration->is_inline;
				visible.binding = function.binding;
				visible.module_index = module.functions.Count();
				visible.linkage = linkage;
				visible.file_scope_visible = true;
				visible_functions.Append(visible);
				node = node->next;
				continue;
			}
			if (node->type == ToToken(FrontendCToken::GlobalDeclaration)) {
				bool found = false;
				for (const FrontendCObjectDeclarator& object :
					type_info.object_declarators) {
					if (object.declaration != node) continue;
					found = true;
					if (!LowerGlobalDeclarator(object, module, visible_globals,
						visible_functions, visible_constants, target, type_info,
						diagnostics, next_compound_literal,
						next_string_literal)) return false;
				}
				if (!found) {
					diagnostics.Report(DiagnosticStage::Lowering,
						"global declaration has no declarators", node);
					return false;
				}
				node = node->next;
				continue;
			}
			if (node->type != ToToken(FrontendCToken::Function) || !node->addr ||
				!node->next || node->next->type != tok_block) {
				diagnostics.Report(DiagnosticStage::Lowering,
					"expected analyzed function definition", node);
				return false;
			}

			uni::Nnode* body = node->next;
			const FrontendCFunctionDeclaration* declaration =
				type_info.FindFunction(node);
			if (!declaration) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"missing function definition type", node);
				return false;
			}
			for (const FrontendCGlobal& previous : visible_globals)
				if (!StrCompare(previous.name.reference(), node->addr)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"function conflicts with global variable", node);
					return false;
				}
			if (FindConstant(visible_constants, node->addr)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"function conflicts with enumerator", node);
				return false;
			}

			Function function;
			function.name = node->addr;
			Linkage linkage = type_info.FindStorage(node) ==
				FrontendCStorageClass::Static ? Linkage::Internal : Linkage::External;
			function.linkage = linkage;
			bool is_weak = declaration->is_weak;
			FrontendCFunction* previous_function = FindFunction(
				visible_functions, node->addr);
			if (previous_function) {
				if (!CompatibleFunctionTypes(*previous_function, *declaration)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"conflicting function types", node);
					return false;
				}
				if (previous_function->has_definition) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"redefinition of function", node);
					return false;
				}
				if (previous_function->linkage != linkage &&
					linkage == Linkage::Internal) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"function linkage conflicts with previous declaration", node);
					return false;
				}
			}
			const FrontendCType* function_return_type = type_info.Find(node);
			if (!function_return_type) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"missing function return type", node);
				return false;
			}
			if (function_return_type->enum_id && !function_return_type->IsPointer() &&
				!type_info.SizeBits(*function_return_type, target)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"function returns incomplete enum type", node);
				return false;
			}
			function.return_type = CloverTypeFor(*function_return_type, target);
			if (previous_function &&
				previous_function->binding == SymbolBinding::Weak)
				is_weak = true;
			function.binding = is_weak ? SymbolBinding::Weak :
				SymbolBinding::Strong;
			function.returns_by_value = function_return_type->IsRecord() || function_return_type->IsComplex();
			if (function.returns_by_value) {
				function.return_type = Type::Ptr;
				function.return_object_type = CloverObjectTypeFor(
					*function_return_type, target, type_info);
			}
			FrontendCFunction signature;
			signature.name = node->addr;
			signature.return_type = *function_return_type;
			signature.function_type_id = declaration->function_type_id;
			signature.has_prototype = declaration->has_prototype;
			signature.has_definition = true;
			signature.is_inline = declaration->is_inline ||
				(previous_function && previous_function->is_inline);
			signature.binding = function.binding;
			signature.linkage = linkage;
			signature.file_scope_visible = true;
			for (uni::Nnode* parameter_node = node->subf;
				parameter_node; parameter_node = parameter_node->next) {
				if ((parameter_node->type ==
					ToToken(FrontendCToken::VariadicParameter)) ||
					(parameter_node->addr && !StrCompare(parameter_node->addr, "..."))) {
					signature.is_variadic = true;
					function.is_variadic = true;
					continue;
				}
				if (parameter_node->type != ToToken(FrontendCToken::Parameter) ||
					!parameter_node->addr) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"invalid function parameter", parameter_node);
					return false;
				}
				const FrontendCType* parameter_type = type_info.Find(parameter_node);
				if (!parameter_type) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"missing function parameter type", parameter_node);
					return false;
				}
				if (parameter_type->enum_id && !parameter_type->IsPointer() &&
					!type_info.SizeBits(*parameter_type, target)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"parameter has incomplete enum type", parameter_node);
					return false;
				}
				FrontendCType signature_type = *parameter_type;
				signature_type.RemoveTopLevelQualifier();
				signature.parameter_types.Append(signature_type);
				if (parameter_type->IsComplex()) {
					Parameter parameter;
					parameter.name = parameter_node->addr;
					parameter.value.type = Type::Ptr;
					parameter.value.id = function.parameters.Count();
					parameter.by_value = true;
					parameter.object_type = CloverObjectTypeFor(*parameter_type, target, type_info);
					function.parameters.Append(parameter);
					continue;
				}
				if (parameter_type->IsRecord()) {
					const FrontendCRecord* record =
						type_info.GetRecord(parameter_type->record_id);
					uni::Vector<FrontendCType> members;
					bool flatten = record && record->complete && !record->is_union &&
						record->layout != FrontendCRecordLayout::Packed &&
						record->members.Count() && record->members.Count() <= 2;
					bool has_float = false;
					if (flatten) for (const FrontendCRecordMember& member : record->members) {
						if (member.is_bit_field || !member.type.IsArithmetic() || member.type.IsComplex() || member.type.IsArray() ||
							member.type.scalar_kind == FrontendCScalarKind::LongDouble) {
							flatten = false;
							break;
						}
						has_float = has_float || member.type.IsFloating();
						members.Append(member.type);
					}
					flatten = flatten && has_float;
					if (flatten) {
						unsigned group = function.parameters.Count() + 1;
						for (const FrontendCType& member_type : members) {
							Parameter parameter;
							parameter.name = parameter_node->addr;
							parameter.value.type = CloverTypeFor(member_type, target);
							parameter.value.id = function.parameters.Count();
							parameter.aggregate_group = group;
							function.parameters.Append(parameter);
						}
						continue;
					}
					Parameter parameter;
					parameter.name = parameter_node->addr;
					parameter.value.type = Type::Ptr;
					parameter.value.id = function.parameters.Count();
					parameter.by_value = true;
					parameter.object_type = CloverObjectTypeFor(*parameter_type,
						target, type_info);
					function.parameters.Append(parameter);
				}
				else {
					Parameter parameter;
					parameter.name = parameter_node->addr;
					parameter.value.type = CloverTypeFor(*parameter_type, target);
					parameter.value.id = function.parameters.Count();
					function.parameters.Append(parameter);
				}
			}
			if (previous_function) {
				signature.module_index = previous_function->module_index;
				*previous_function = signature;
				module.functions[signature.module_index - 1] = function;
			}
			else {
				module.functions.Append(function);
				signature.module_index = module.functions.Count();
				visible_functions.Append(signature);
			}
			if (signature.is_inline && linkage == Linkage::Internal &&
				!AddUniqueName(static_inline_definitions, signature.name)) return false;
			FunctionBuilder builder(module, function, visible_functions, visible_globals,
				visible_constants,
				*function_return_type,
				target, type_info, diagnostics, debug_info, next_string_literal,
				debug_file_id);
			if (!builder.Lower(body, node->subf)) return false;
			module.functions[signature.module_index - 1] = function;
			node = body->next;
		}
		PruneUnusedStaticInlineFunctions(module, static_inline_definitions);
		if (!RemoveUnusedGlobals(module) ||
			!RemoveUnusedTypeDefinitions(module)) {
			diagnostics.Report(DiagnosticStage::Lowering,
				"failed to remove unused Clover declarations or types",
				syntax_tree.Root());
			return false;
		}
		return true;
	}

	bool frontend_c_internal::ParseStaticScalarInitializer(uni::Nnode* node,
		const FrontendCType& destination, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const uni::Vector<FrontendCEnumerator>& constants,
		const FrontendCDiagnostics& diagnostics,
		const StaticInitializerContext& context,
		StaticScalarInitializer& initializer, frontend_c_detail::ConstantFailure* failure) {
		initializer = StaticScalarInitializer();
		if (destination.IsFloating() && ParseGlobalFloatingConstant(node, target, type_info,
			destination, initializer.low, initializer.high)) return true;
		frontend_c_detail::NumericConstant numeric;
		if (frontend_c_detail::EvaluateNumericConstant(node, target, type_info, numeric, failure)) {
			bool compatible = destination.IsPointer() ?
				(numeric.type.IsPointer() ? destination.CanAssignFrom(numeric.type) : !numeric.bits) :
				destination.IsInteger() && (numeric.type.IsArithmetic() ||
					destination.integer_rank == FrontendCIntegerRank::Bool);
			if (!compatible) return false;
			bool floating = numeric.type.IsFloating();
			if (!frontend_c_detail::ConvertNumericConstant(numeric, destination, target)) {
				if (floating && failure) {
					failure->message = "floating constant is out of range for integer type";
					failure->node = node;
				}
				return false;
			}
			initializer.low = (stdsint)(numeric.type.IsInteger() && numeric.type.is_signed ?
				(uint64)frontend_c_detail::SignedConstantValue(numeric, target) : numeric.bits);
			return true;
		}
		if (failure && failure->message) return false;
		if (destination.IsPointer()) {
			StaticAddressEvaluator evaluator(target, type_info, constants,
				diagnostics, context);
			StaticAddressValue address;
			if (evaluator.ResolveAddress(node, address) &&
				destination.CanAssignFrom(address.type)) {
				initializer.symbol = address.symbol;
				initializer.addend = address.addend;
				return true;
			}
		}
		if (destination.IsArithmetic()) {
			ComplexConstant value;
			if (EvaluateComplexConstant(node, target, type_info, value) &&
				ConvertComplexConstant(value, destination, target)) {
				initializer.low = value.real;
				initializer.high = value.real_high;
				return true;
			}
		}
		return false;
	}

}

bool uni::lango::frontend_c_detail::Lower(uni::Nchain& syntax_tree,
	clover::Module& module, const FrontendCDiagnostics& diagnostics,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
	const FrontendCDebugInfo* debug_info) {
	return clover::LowerFrontendC(syntax_tree, module, diagnostics, target,
		type_info, debug_info);
}
