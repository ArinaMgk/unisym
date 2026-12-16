// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Clover Initializer Lowering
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

		void AppendInitializerItems(uni::Nnode* node,
			uni::Vector<uni::Nnode*>& items) {
			if (!node) return;
			if (IsCommaNode(node)) {
				for (uni::Nnode* child = node->subf; child; child = child->next)
					AppendInitializerItems(child, items);
				return;
			}
			items.Append(node);
		}

		void AppendDirectInitializerItems(uni::Nnode* node,
			uni::Vector<uni::Nnode*>& items) {
			if (node && node->type == tok_block) node = node->subf;
			AppendInitializerItems(node, items);
		}

		bool IsAggregateType(const FrontendCType& type) {
			return type.IsArray() || type.IsRecord();
		}

		bool IsDesignatedInitializer(const uni::Nnode* node) {
			return node && node->type ==
				ToToken(FrontendCToken::DesignatedInitializer);
		}

		uni::Nnode* DesignatedInitializerValue(uni::Nnode* node) {
			for (uni::Nnode* child = node ? node->subf : nullptr;
				child; child = child->next)
				if (child->type == ToToken(FrontendCToken::InitializerValue))
					return child->subf;
			return nullptr;
		}

		uni::Nnode* UnwrapInitializerExpression(uni::Nnode* node) {
			if (node && node->next) node = node->Tail();
			while (node && !node->next && !node->addr && node->subf)
				node = node->subf;
			return node;
		}

		bool HasDesignatedInitializer(const uni::Vector<uni::Nnode*>& items) {
			for (uni::Nnode* item : items)
				if (IsDesignatedInitializer(item)) return true;
			return false;
		}

		FrontendCType ArrayElementType(const FrontendCType& type) {
			return type.IsArray() ? type.RemoveOuterLayer() : type;
		}

		struct InitializerTarget {
			FrontendCType type;
			stduint offset = 0;
			unsigned bit_offset = 0; // Bit position within the first storage byte.
		};

		bool IsInitializableMember(const FrontendCRecordMember& member) {
			return !member.is_flexible_array &&
				(!member.is_bit_field || member.name.getByteCount());
		}

		InitializerTarget MemberInitializerTarget(const FrontendCRecordMember& member,
			const FrontendCTargetInfo& target) {
			InitializerTarget result;
			result.type = member.type;
			result.offset = member.offset_bits / target.char_bits;
			if (member.is_bit_field) {
				result.type.bit_field_width = (unsigned)member.bit_width;
				result.bit_offset = (unsigned)(member.offset_bits % target.char_bits);
			}
			return result;
		}

		struct InitializerCursorLevel {
			FrontendCType aggregate;
			stduint offset = 0;
			stduint child = 0;
		};

		class InitializerCursor {
		private:
			FrontendCType root_type;
			const FrontendCTargetInfo& target;
			const FrontendCTypeInfo& type_info;
			const FrontendCDiagnostics& diagnostics;
			uni::Vector<InitializerCursorLevel> levels;

			void SkipUnnamedBitFields(InitializerCursorLevel& level) const {
				if (!level.aggregate.IsRecord()) return;
				const FrontendCRecord* record =
					type_info.GetRecord(level.aggregate.record_id);
				while (record && level.child < record->members.Count()) {
					const FrontendCRecordMember& member =
						record->members.begin()[level.child];
					if (IsInitializableMember(member)) break;
					level.child++;
				}
			}

			bool Error(const char* message, const uni::Nnode* node) const {
				diagnostics.Report(DiagnosticStage::Semantic, message, node);
				return false;
			}

			stduint TypeSize(const FrontendCType& type) const {
				stduint bits = type_info.SizeBits(type, target);
				return bits && !(bits % target.char_bits) ?
					bits / target.char_bits : 0;
			}

			stduint ChildCount(const FrontendCType& type) const {
				if (type.IsArray()) return type.ArrayDimension(0);
				if (!type.IsRecord()) return 0;
				const FrontendCRecord* record = type_info.GetRecord(type.record_id);
				return record && record->complete ? record->members.Count() -
					(record->HasFlexibleArrayMember() ? 1 : 0) : 0;
			}

			bool TargetAt(const InitializerCursorLevel& level,
				InitializerTarget& result) const {
				if (level.aggregate.IsArray()) {
					if (level.child >= level.aggregate.ArrayDimension(0)) return false;
					result.type = ArrayElementType(level.aggregate);
					stduint size = TypeSize(result.type);
					if (!size) return false;
					result.offset = level.offset + level.child * size;
					return true;
				}
				const FrontendCRecord* record =
					type_info.GetRecord(level.aggregate.record_id);
				if (!record || !record->complete ||
					level.child >= record->members.Count()) return false;
				const FrontendCRecordMember& member =
					record->members.begin()[level.child];
				if (member.offset_bits % target.char_bits && !member.is_bit_field)
					return false;
				if (!IsInitializableMember(member)) return false;
				result = MemberInitializerTarget(member, target);
				result.offset += level.offset;
				return true;
			}

			bool SelectChildren(const FrontendCType& aggregate,
				uni::Nnode* designator, uni::Vector<stduint>& children) const {
				children.Clear();
				if (aggregate.IsArray()) {
					if (!designator || designator->type !=
						ToToken(FrontendCToken::IndexDesignator))
						return Error("array initializer requires an index designator",
							designator);
					stdsint value;
					if (!frontend_c_detail::EvaluateIntegerConstant(
						UnwrapInitializerExpression(designator->subf),
						target, type_info, value))
						return Error("array designator index must be an integer constant expression",
							designator);
					if (value < 0)
						return Error("array designator index cannot be negative", designator);
					if ((stduint)value >= aggregate.ArrayDimension(0))
						return Error("array designator index is out of bounds", designator);
					return children.Append((stduint)value);
				}
				if (!aggregate.IsRecord())
					return Error("initializer designator requires an aggregate object",
						designator);
				if (!designator || designator->type !=
					ToToken(FrontendCToken::MemberDesignator))
					return Error("record initializer requires a member designator",
						designator);
				const FrontendCRecord* record = type_info.GetRecord(aggregate.record_id);
				if (!record || !record->complete)
					return Error("member designator requires a complete record type",
						designator);
				FrontendCResolvedMember resolved;
				if (!type_info.ResolveRecordMember(aggregate,
					designator->addr, resolved))
					return Error("record has no such designated member", designator);
				if (resolved.member && resolved.member->is_flexible_array)
					return Error("flexible array member cannot be initialized", designator);
				for (stduint index : resolved.indices)
					if (!children.Append(index)) return false;
				return children.Count() != 0;
			}

		public:
			InitializerCursor(const FrontendCType& type,
				const FrontendCTargetInfo& target_info,
				const FrontendCTypeInfo& semantic_types,
				const FrontendCDiagnostics& diagnostic_output) :
				root_type(type), target(target_info), type_info(semantic_types),
				diagnostics(diagnostic_output) {}

			bool Reset() {
				levels.Clear();
				if (!ChildCount(root_type)) return false;
				InitializerCursorLevel level;
				level.aggregate = root_type;
				SkipUnnamedBitFields(level);
				return levels.Append(level);
			}

			bool Current(InitializerTarget& result) const {
				return levels.Count() &&
					TargetAt(levels.begin()[levels.Count() - 1], result);
			}

			bool OuterIndex(stduint& index) const {
				if (!levels.Count() || !levels.begin()[0].aggregate.IsArray())
					return false;
				index = levels.begin()[0].child;
				return true;
			}

			bool Descend() {
				InitializerTarget current;
				if (!Current(current) || !IsAggregateType(current.type) ||
					!ChildCount(current.type)) return false;
				InitializerCursorLevel level;
				level.aggregate = current.type;
				level.offset = current.offset;
				SkipUnnamedBitFields(level);
				return levels.Append(level);
			}

			bool Advance() {
				while (levels.Count()) {
					stduint index = levels.Count() - 1;
					InitializerCursorLevel& level = levels[index];
					const FrontendCRecord* record = level.aggregate.IsRecord() ?
						type_info.GetRecord(level.aggregate.record_id) : nullptr;
					if (!record || !record->is_union) {
						level.child++;
						SkipUnnamedBitFields(level);
						if (level.child < ChildCount(level.aggregate)) return true;
					}
					levels.Remove(index);
				}
				return false;
			}

			bool Select(uni::Nnode* initializer) {
				levels.Clear();
				FrontendCType aggregate = root_type;
				stduint offset = 0;
				bool found = false;
				for (uni::Nnode* designator = initializer ? initializer->subf : nullptr;
					designator && designator->type !=
						ToToken(FrontendCToken::InitializerValue);
					designator = designator->next) {
					uni::Vector<stduint> children;
					if (!SelectChildren(aggregate, designator, children)) return false;
					for (stduint child : children) {
						InitializerCursorLevel level;
						level.aggregate = aggregate;
						level.offset = offset;
						level.child = child;
						if (!levels.Append(level)) return false;
						InitializerTarget selected;
						if (!Current(selected)) return false;
						aggregate = selected.type;
						offset = selected.offset;
					}
					found = true;
				}
				return found;
			}
		};

		class StaticInitializerBuilder {
		private:
			Global& global;
			const FrontendCTargetInfo& target;
			const FrontendCTypeInfo& type_info;
			const uni::Vector<FrontendCEnumerator>& constants;
			const FrontendCDiagnostics& diagnostics;
			const StaticInitializerContext& context;
			uni::Vector<unsigned char> bit_field_bytes;
			uni::Vector<unsigned char> bit_field_masks;

			bool Error(const char* message, const uni::Nnode* node,
				DiagnosticStage stage = DiagnosticStage::Semantic) const {
				diagnostics.Report(stage, message, node);
				return false;
			}

			stduint TypeSize(const FrontendCType& type) const {
				stduint bits = type_info.SizeBits(type, target);
				return bits && !(bits % target.char_bits) ?
					bits / target.char_bits : 0;
			}

			bool AppendFragment(const GlobalInitializerFragment& fragment) {
				// An ordinary initializer supersedes pending bit-fields in its storage.
				stduint end = fragment.offset + FragmentSize(fragment);
				for (stduint byte = fragment.offset;
					byte < end && byte < bit_field_bytes.Count(); byte++) {
					bit_field_bytes[byte] = 0;
					bit_field_masks[byte] = 0;
				}
				for (stduint index = 0;
					index < global.initializer_fragments.Count(); index++) {
					GlobalInitializerFragment& previous =
						global.initializer_fragments[index];
					if (previous.offset != fragment.offset ||
						previous.type != fragment.type) continue;
					previous = fragment;
					return true;
				}
				return global.initializer_fragments.Append(fragment);
			}

			stduint FragmentSize(const GlobalInitializerFragment& fragment) const {
				switch (fragment.type) {
				case Type::I1:
				case Type::I8: return 1;
				case Type::I16: return 2;
				case Type::I32:
				case Type::F32: return 4;
				case Type::I64:
				case Type::F64: return 8;
				case Type::F128: return 16;
				case Type::Ptr: return target.pointer_bits / target.char_bits;
				default: return 0;
				}
			}

			bool AppendScalar(const FrontendCType& type,
				uni::Nnode* initializer, stduint offset) {
				StaticScalarInitializer value;
				uni::lango::frontend_c_detail::ConstantFailure failure;
				if (!ParseStaticScalarInitializer(initializer, type, target,
					type_info, constants, diagnostics, context, value, &failure))
					return Error(failure.message ? failure.message :
						"static initializer must contain constant expressions",
						failure.node ? const_cast<uni::Nnode*>(failure.node) : initializer,
						DiagnosticStage::Lowering);
				if (type.integer_rank == FrontendCIntegerRank::Bool &&
					!type.enum_id) value.low = value.low != 0;
				GlobalInitializerFragment fragment;
				fragment.offset = offset;
				fragment.type = CloverTypeFor(type, target);
				fragment.initializer = value.low;
				fragment.initializer_high = value.high;
				fragment.initializer_symbol = value.symbol;
				fragment.initializer_addend = value.addend;
				return AppendFragment(fragment);
			}

			bool InitializeScalar(const FrontendCType& type,
				uni::Nnode* initializer, stduint offset, unsigned bit_offset = 0) {
				if (initializer && initializer->type == tok_block) {
					uni::Vector<uni::Nnode*> items;
					AppendDirectInitializerItems(initializer, items);
					if (!items.Count()) return true;
					if (items.Count() != 1)
						return Error("excess elements in scalar initializer", items[1]);
					return InitializeScalar(type, items[0], offset, bit_offset);
				}
				if (type.IsComplex()) {
					ComplexConstant value;
					if (!EvaluateComplexConstant(initializer, target, type_info, value) ||
						!ConvertComplexConstant(value, type, target))
						return Error("complex static initializer must be a supported constant expression", initializer);
					FrontendCType component = type.RealType();
					stduint size = TypeSize(component);
					for (unsigned index = 0; index < 2; index++) {
						GlobalInitializerFragment fragment;
						fragment.offset = offset + index * size;
						fragment.type = CloverTypeFor(component, target);
						fragment.initializer = index ? value.imaginary : value.real;
						fragment.initializer_high = index ? value.imaginary_high : value.real_high;
						if (!AppendFragment(fragment)) return false;
					}
					return true;
				}
				if (!type.bit_field_width) return AppendScalar(type, initializer, offset);
				if (target.char_bits != 8 || type.bit_field_width > 64)
					return Error("bit-field initialization requires 8-bit target bytes and at most 64 bits",
						initializer);
				stduint first_bit = offset * target.char_bits + bit_offset;
				stduint byte_count = (first_bit + type.bit_field_width +
					target.char_bits - 1) / target.char_bits;
				while (bit_field_bytes.Count() < byte_count)
					if (!bit_field_bytes.Append(0) || !bit_field_masks.Append(0)) return false;
				uint64 value_bits = 0;
				if (initializer) {
					StaticScalarInitializer value;
					uni::lango::frontend_c_detail::ConstantFailure failure;
					if (!ParseStaticScalarInitializer(initializer, type, target,
						type_info, constants, diagnostics, context, value, &failure))
						return Error(failure.message ? failure.message :
							"bit-field initializer must be a constant expression",
							failure.node ? const_cast<uni::Nnode*>(failure.node) : initializer,
							DiagnosticStage::Lowering);
					if (value.symbol.getByteCount() || value.high)
						return Error("bit-field initializer must be an integer constant", initializer);
					value_bits = (uint64)value.low;
				}
				for (unsigned bit = 0; bit < type.bit_field_width; bit++) {
					stduint absolute = first_bit + bit;
					stduint byte = absolute / target.char_bits;
					unsigned shift = (unsigned)(absolute % target.char_bits);
					unsigned char mask = (unsigned char)(1u << shift);
					bit_field_masks[byte] |= mask;
					bit_field_bytes[byte] &= (unsigned char)~mask;
					if ((value_bits >> bit) & 1) bit_field_bytes[byte] |= mask;
				}
				return true;
			}

			bool InitializeStringArray(const FrontendCType& type,
				uni::Nnode* initializer, stduint offset) {
				uni::Vector<stdsint> values;
				if (!BuildStringArrayValues(type, initializer, values))
					return Error("invalid static character array string initializer",
						initializer);
				FrontendCType element_type = ArrayElementType(type);
				stduint element_size = TypeSize(element_type);
				for (stduint index = 0; index < values.Count(); index++) {
					GlobalInitializerFragment fragment;
					fragment.offset = offset + index * element_size;
					fragment.type = CloverTypeFor(element_type, target);
					fragment.initializer = values[index];
					if (!AppendFragment(fragment)) return false;
				}
				return true;
			}

			bool InitializeDesignatedAggregate(const FrontendCType& type,
				uni::Vector<uni::Nnode*>& items, stduint offset,
				const uni::Nnode* source) {
				InitializerCursor cursor(type, target, type_info, diagnostics);
				bool has_current = cursor.Reset();
				for (uni::Nnode* item : items) {
					if (IsDesignatedInitializer(item)) {
						if (!cursor.Select(item)) return false;
						InitializerTarget selected;
						uni::Nnode* value = DesignatedInitializerValue(item);
						if (!value || !cursor.Current(selected))
							return Error("invalid designated initializer", item);
						if (!InitializeObject(selected.type, value,
							offset + selected.offset, selected.bit_offset)) return false;
						has_current = cursor.Advance();
						continue;
					}

					InitializerTarget selected;
					if (!has_current || !cursor.Current(selected))
						return Error(type.IsArray() ?
							"excess elements in array initializer" :
							"excess elements in record initializer", item);
					while (IsAggregateType(selected.type) &&
						item->type != tok_block &&
						!(selected.type.IsArray() &&
							FindStringArrayInitializer(item))) {
						if (!cursor.Descend() || !cursor.Current(selected))
							return Error("invalid aggregate initializer target", item);
					}
					if (!InitializeObject(selected.type, item,
						offset + selected.offset, selected.bit_offset)) return false;
					has_current = cursor.Advance();
				}
				(void)source;
				return true;
			}

			bool InitializeAggregateFromItems(const FrontendCType& type,
				uni::Vector<uni::Nnode*>& items, stduint& cursor,
				stduint offset, const uni::Nnode* source) {
				if (type.IsArray()) {
					FrontendCType element_type = ArrayElementType(type);
					stduint element_size = TypeSize(element_type);
					if (!element_size) return Error("invalid array element size", source);
					for (stduint index = 0; index < type.ArrayDimension(0); index++)
						if (!InitializeObjectFromItems(element_type, items, cursor,
							offset + index * element_size, source)) return false;
					return true;
				}
				const FrontendCRecord* record = type_info.GetRecord(type.record_id);
				if (!record || !record->complete || !record->members.Count())
					return Error("invalid record initializer type", source);
				for (stduint index = 0; index < record->members.Count(); index++) {
					const FrontendCRecordMember& member = record->members.begin()[index];
					if (!IsInitializableMember(member)) continue;
					if (member.offset_bits % target.char_bits && !member.is_bit_field)
						return Error("record member is not byte-addressable", source);
					InitializerTarget selected = MemberInitializerTarget(member, target);
					if (!InitializeObjectFromItems(selected.type, items, cursor,
						offset + selected.offset, source, selected.bit_offset)) return false;
					if (record->is_union) break;
				}
				return true;
			}

			bool InitializeObjectFromItems(const FrontendCType& type,
				uni::Vector<uni::Nnode*>& items, stduint& cursor,
				stduint offset, const uni::Nnode* source, unsigned bit_offset = 0) {
				if (cursor >= items.Count()) return true;
				uni::Nnode* item = items[cursor];
				if (type.IsArray() && FindStringArrayInitializer(item)) {
					cursor++;
					return InitializeStringArray(type, item, offset);
				}
				if (!IsAggregateType(type)) {
					cursor++;
					return InitializeScalar(type, item, offset, bit_offset);
				}
				if (item->type == tok_block) {
					cursor++;
					return InitializeObject(type, item, offset);
				}
				return InitializeAggregateFromItems(type, items, cursor,
					offset, source);
			}

			bool InitializeObject(const FrontendCType& type,
				uni::Nnode* initializer, stduint offset, unsigned bit_offset = 0) {
				if (type.IsArray() && FindStringArrayInitializer(initializer))
					return InitializeStringArray(type, initializer, offset);
				if (!IsAggregateType(type))
					return InitializeScalar(type, initializer, offset, bit_offset);
				if (!initializer || initializer->type != tok_block)
					return Error("static aggregate initializer requires braces", initializer);
				// A later aggregate initializer replaces earlier designated bit-field values.
				stduint end = offset + TypeSize(type);
				for (stduint byte = offset; byte < end && byte < bit_field_bytes.Count(); byte++) {
					bit_field_bytes[byte] = 0;
					bit_field_masks[byte] = 0;
				}
				uni::Vector<uni::Nnode*> items;
				AppendDirectInitializerItems(initializer, items);
				if (HasDesignatedInitializer(items))
					return InitializeDesignatedAggregate(type, items,
						offset, initializer);
				stduint cursor = 0;
				if (!InitializeAggregateFromItems(type, items, cursor,
					offset, initializer)) return false;
				if (cursor == items.Count()) return true;
				if (type.IsArray())
					return Error("excess elements in array initializer", items[cursor]);
				const FrontendCRecord* record = type_info.GetRecord(type.record_id);
				return Error(record && record->is_union ?
					"excess elements in union initializer" :
					"excess elements in struct initializer", items[cursor]);
			}

		public:
			StaticInitializerBuilder(Global& output_global,
				const FrontendCTargetInfo& target_info,
				const FrontendCTypeInfo& semantic_types,
				const uni::Vector<FrontendCEnumerator>& visible_constants,
				const FrontendCDiagnostics& diagnostic_output,
				const StaticInitializerContext& initializer_context) :
				global(output_global), target(target_info), type_info(semantic_types),
				constants(visible_constants), diagnostics(diagnostic_output),
				context(initializer_context) {}

			bool Build(const FrontendCType& type, uni::Nnode* initializer) {
				bit_field_bytes.Clear();
				bit_field_masks.Clear();
				if (!InitializeObject(type, initializer, 0)) return false;
				for (stduint index = 0; index < bit_field_bytes.Count(); index++)
					if (bit_field_masks[index]) {
						GlobalInitializerFragment fragment;
						fragment.offset = index;
						fragment.type = Type::I8;
						fragment.initializer = bit_field_bytes[index];
						// Keep overlap validation explicit, including ordinary scalar fragments.
						if (!global.initializer_fragments.Append(fragment)) return false;
					}
				for (stduint left = 0;
					left < global.initializer_fragments.Count(); left++)
					for (stduint right = left + 1;
						right < global.initializer_fragments.Count(); right++)
						if (global.initializer_fragments[right].offset <
							global.initializer_fragments[left].offset)
							global.initializer_fragments.Exchange(left, right);
				for (stduint index = 1;
					index < global.initializer_fragments.Count(); index++) {
					const GlobalInitializerFragment& previous =
						global.initializer_fragments.begin()[index - 1];
					const GlobalInitializerFragment& current =
						global.initializer_fragments.begin()[index];
					if (previous.offset + FragmentSize(previous) > current.offset)
						return Error("overlapping static designated initializers are not supported",
							initializer);
				}
				return true;
			}
		};
	}

	bool CompleteArrayTypeFromInitializer(FrontendCType& type,
		uni::Nnode* initializer, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const FrontendCDiagnostics& diagnostics) {
		if (!type.IsArray() || type.ArrayDimension(0))
			return !type.HasIncompleteArray();
		for (stduint index = 1; index < type.ArrayDimensionCount(); index++)
			if (!type.ArrayDimension(index)) return false;
		if (!initializer) return false;
		uni::Nnode* string = FindStringArrayInitializer(initializer);
		if (string) {
			if (!IsCharacterArray(type) || type.ArrayDimensionCount() != 1)
				return false;
			uni::Vector<stdsint> bytes;
			if (!DecodeCString(string->addr, bytes)) return false;
			type.SetArrayDimension(0, bytes.Count() + 1);
			return true;
		}
		if (initializer->type != tok_block) return false;

		uni::Vector<uni::Nnode*> items;
		AppendDirectInitializerItems(initializer, items);
		if (!items.Count()) return false;
		stduint maximum_designated = 0;
		for (uni::Nnode* item : items) {
			if (!IsDesignatedInitializer(item)) continue;
			uni::Nnode* designator = item->subf;
			if (!designator || designator->type !=
				ToToken(FrontendCToken::IndexDesignator)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"incomplete array initializer requires an index designator",
					designator ? designator : item);
				return false;
			}
			stdsint value;
			if (!frontend_c_detail::EvaluateIntegerConstant(
				UnwrapInitializerExpression(designator->subf),
				target, type_info, value)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"array designator index must be an integer constant expression",
					designator);
				return false;
			}
			if (value < 0) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"array designator index cannot be negative", designator);
				return false;
			}
			if ((stduint)value > maximum_designated)
				maximum_designated = (stduint)value;
		}

		stduint spare = items.Count() + 1;
		if (maximum_designated > ~stduint(0) - spare) return false;
		FrontendCType provisional = type;
		provisional.SetArrayDimension(0, maximum_designated + spare);
		InitializerCursor cursor(provisional, target, type_info, diagnostics);
		bool has_current = cursor.Reset();
		bool touched = false;
		stduint maximum_touched = 0;
		for (uni::Nnode* item : items) {
			if (IsDesignatedInitializer(item)) {
				if (!cursor.Select(item)) return false;
			}
			else if (!has_current) return false;

			InitializerTarget selected;
			if (!cursor.Current(selected)) return false;
			bool whole_object = IsDesignatedInitializer(item) ||
				item->type == tok_block ||
				(selected.type.IsArray() && FindStringArrayInitializer(item));
			while (IsAggregateType(selected.type) && !whole_object) {
				if (!cursor.Descend() || !cursor.Current(selected)) return false;
				whole_object = item->type == tok_block ||
					(selected.type.IsArray() && FindStringArrayInitializer(item));
			}
			stduint outer_index;
			if (!cursor.OuterIndex(outer_index)) return false;
			if (!touched || outer_index > maximum_touched)
				maximum_touched = outer_index;
			touched = true;
			has_current = cursor.Advance();
		}
		if (!touched || maximum_touched == ~stduint(0)) return false;
		type.SetArrayDimension(0, maximum_touched + 1);
		return true;
	}

	bool BuildStaticObjectInitializer(Global& global,
		const FrontendCType& type, uni::Nnode* initializer,
		const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const uni::Vector<FrontendCEnumerator>& constants,
		const FrontendCDiagnostics& diagnostics,
		const StaticInitializerContext& context) {
		StaticInitializerBuilder builder(global, target, type_info,
			constants, diagnostics, context);
		return builder.Build(type, initializer);
	}

	bool CompleteCompoundLiteralObjectType(uni::Nnode* node,
		FrontendCType& type, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info,
		const FrontendCDiagnostics& diagnostics) {
		const FrontendCType* stored = type_info.Find(node);
		uni::Nnode* initializer = node ? node->subf : nullptr;
		if (!stored || !initializer || initializer->next ||
			initializer->type != tok_block) return false;
		type = *stored;
		if (type.HasIncompleteArray() && !CompleteArrayTypeFromInitializer(
			type, initializer, target, type_info, diagnostics)) return false;
		return !type.IsVoid() && !type.IsFunction() &&
			type_info.SizeBits(type, target) && type_info.AlignBits(type, target);
	}

	bool FunctionBuilder::CompleteCompoundLiteralType(
		uni::Nnode* node, FrontendCType& type) {
		return CompleteCompoundLiteralObjectType(node, type, *target,
			*type_info, *diagnostics);
	}

	LoweredValue FunctionBuilder::LowerCompoundLiteral(uni::Nnode* node) {
		FrontendCType type;
		if (!CompleteCompoundLiteralType(node, type))
			return Error("invalid compound literal type or initializer", node);
		LoweredValue storage = CreateTemporaryStorage(type);
		if (!storage.valid || !InitializeObject(storage.value, type,
			storage.alignment, node->subf)) return LoweredValue();
		return storage;
	}

	bool FunctionBuilder::InitializeScalar(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Nnode* initializer, unsigned bit_offset) {
		if (type.bit_field_width && target->char_bits != 8)
			return Error("bit-field initialization requires 8-bit target bytes", initializer).valid;
		if (initializer && initializer->type == tok_block) {
			uni::Vector<uni::Nnode*> items;
			AppendDirectInitializerItems(initializer, items);
			if (!items.Count())
				return ZeroInitializeObject(address, type, alignment, initializer, bit_offset);
			if (items.Count() != 1)
				return Error("excess elements in scalar initializer", items[1]).valid;
			return InitializeScalar(address, type, alignment, items[0], bit_offset);
		}
		LoweredValue lowered = ToRValue(
			LowerExpression(initializer), initializer);
		if (!lowered.valid) return false;
		if (type.IsArithmetic())
			lowered = ConvertArithmetic(lowered, type, initializer);
		else {
			if (type.IsPointer())
				lowered = ConvertPointerValue(lowered, type, initializer);
			if (!type.CanAssignFrom(lowered.type))
				return Error("incompatible initializer type", initializer).valid;
		}
		if (!lowered.valid) return false;
		if (type.IsComplex()) StoreComplex(address, alignment, lowered);
		else if (type.bit_field_width) {
			LoweredValue object = { address, true, type, true, alignment };
			object.is_bit_field = true;
			object.bit_offset = bit_offset;
			WriteLValue(object, lowered.value);
		}
		else EmitStore(lowered.value, address, alignment);
		return true;
	}

	bool FunctionBuilder::InitializeRecordCopy(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Nnode* initializer) {
		LoweredValue source = LowerExpression(initializer);
		if (!source.valid) return false;
		if ((!source.is_lvalue && !source.is_address_value) ||
			!source.type.IsRecord() ||
			!type.HasSameShape(source.type))
			return Error("incompatible record initializer", initializer).valid;
		return EmitRecordCopy(address, alignment, source.value,
			source.alignment, type, initializer);
	}

	bool FunctionBuilder::ZeroInitializeBitFieldStorage(Value address,
		const FrontendCRecord& record, const uni::Nnode* source) {
		if (!record.HasBitFields()) return true;
		if (target->char_bits != 8)
			return Error("bit-field initialization requires 8-bit target bytes", source).valid;
		// Initialize shared bytes before any read/modify/write of automatic bit-fields.
		stduint initialized_end = 0;
		Value zero;
		bool has_zero = false;
		for (const FrontendCRecordMember& member : record.members) {
			if (!member.is_bit_field || !IsInitializableMember(member)) continue;
			stduint first = member.offset_bits / target->char_bits;
			stduint end = (member.offset_bits + member.bit_width +
				target->char_bits - 1) / target->char_bits;
			if (first < initialized_end) first = initialized_end;
			if (first >= end) continue;
			if (!has_zero) {
				zero = EmitTypedConst(Type::I8, 0);
				has_zero = true;
			}
			for (stduint byte = first; byte < end; byte++)
				EmitStore(zero, EmitByteOffset(address, byte), 1);
			initialized_end = end;
		}
		return true;
	}

	bool FunctionBuilder::ZeroInitializeObject(Value address,
		const FrontendCType& type, stduint alignment,
		const uni::Nnode* source, unsigned bit_offset) {
		if (type.IsComplex()) {
			LoweredValue zero = { EmitFloatConst(0, type.RealType()), true, type, false };
			zero.imaginary = zero.value;
			StoreComplex(address, alignment, zero);
			return true;
		}
		if (type.bit_field_width) {
			if (target->char_bits != 8)
				return Error("bit-field initialization requires 8-bit target bytes", source).valid;
			LoweredValue object = { address, true, type, true, alignment };
			object.is_bit_field = true;
			object.bit_offset = bit_offset;
			WriteLValue(object, EmitConst(0, type));
			return true;
		}
		if (type.IsArray()) {
			FrontendCType element_type = ArrayElementType(type);
			stduint element_size = TypeSize(element_type);
			if (!element_size)
				return Error("invalid array element size", source).valid;
			for (stduint index = 0; index < type.ArrayDimension(0); index++) {
				stduint offset = index * element_size;
				if (!ZeroInitializeObject(EmitByteOffset(address, offset), element_type,
					OffsetAlignment(alignment, offset), source)) return false;
			}
			return true;
		}
		if (type.IsRecord()) {
			const FrontendCRecord* record = type_info->GetRecord(type.record_id);
			if (!record || !record->complete || !record->members.Count())
				return Error("invalid record initializer type", source).valid;
			if (!ZeroInitializeBitFieldStorage(address, *record, source)) return false;
			for (stduint index = 0; index < record->members.Count(); index++) {
				const FrontendCRecordMember& member = record->members.begin()[index];
				if (!IsInitializableMember(member)) continue;
				if (member.is_bit_field) {
					if (record->is_union) break;
					continue;
				}
				if (member.offset_bits % target->char_bits && !member.is_bit_field)
					return Error("record member is not byte-addressable", source).valid;
				stduint offset = member.offset_bits / target->char_bits;
				if (!ZeroInitializeObject(EmitByteOffset(address, offset), member.type,
					OffsetAlignment(alignment, offset), source)) return false;
				if (record->is_union) break;
			}
			return true;
		}
		Value value;
		if (type.IsFloating()) value = EmitFloatConst(0, type);
		else if (type.IsPointer()) {
			FrontendCType integer_type = PointerIntegerType(false);
			value = EmitConversion(Opcode::IntToPtr, Type::Ptr,
				EmitConst(0, integer_type));
		}
		else value = EmitConst(0, type);
		EmitStore(value, address, alignment);
		return true;
	}

	bool FunctionBuilder::InitializeDesignatedAggregate(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Vector<uni::Nnode*>& items, const uni::Nnode* source) {
		if (!ZeroInitializeObject(address, type, alignment, source)) return false;
		InitializerCursor cursor(type, *target, *type_info, *diagnostics);
		bool has_current = cursor.Reset();
		for (uni::Nnode* item : items) {
			if (IsDesignatedInitializer(item)) {
				if (!cursor.Select(item)) return false;
				InitializerTarget selected;
				uni::Nnode* value = DesignatedInitializerValue(item);
				if (!value || !cursor.Current(selected))
					return Error("invalid designated initializer", item).valid;
				stduint selected_alignment =
					OffsetAlignment(alignment, selected.offset);
				if (!InitializeObject(EmitByteOffset(address, selected.offset),
					selected.type, selected_alignment, value, selected.bit_offset)) return false;
				has_current = cursor.Advance();
				continue;
			}

			InitializerTarget selected;
			if (!has_current || !cursor.Current(selected))
				return Error(type.IsArray() ?
					"excess elements in array initializer" :
					"excess elements in record initializer", item).valid;
			bool whole_object = item->type == tok_block ||
				(selected.type.IsArray() && FindStringArrayInitializer(item));
			if (!whole_object && selected.type.IsRecord()) {
				FrontendCType source_type;
				whole_object = ResolveExpressionType(item, source_type) &&
					source_type.IsRecord() &&
					selected.type.HasSameShape(source_type);
			}
			while (IsAggregateType(selected.type) && !whole_object) {
				if (!cursor.Descend() || !cursor.Current(selected))
					return Error("invalid aggregate initializer target", item).valid;
				whole_object = item->type == tok_block ||
					(selected.type.IsArray() && FindStringArrayInitializer(item));
				if (!whole_object && selected.type.IsRecord()) {
					FrontendCType source_type;
					whole_object = ResolveExpressionType(item, source_type) &&
						source_type.IsRecord() &&
						selected.type.HasSameShape(source_type);
				}
			}
			stduint selected_alignment = OffsetAlignment(alignment, selected.offset);
			if (!InitializeObject(EmitByteOffset(address, selected.offset),
				selected.type, selected_alignment, item, selected.bit_offset)) return false;
			has_current = cursor.Advance();
		}
		return true;
	}

	bool FunctionBuilder::InitializeAggregateFromItems(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Vector<uni::Nnode*>& items, stduint& cursor,
		const uni::Nnode* source) {
		if (type.IsArray()) {
			FrontendCType element_type = ArrayElementType(type);
			stduint element_size = TypeSize(element_type);
			if (!element_size)
				return Error("invalid array element size", source).valid;
			for (stduint index = 0; index < type.ArrayDimension(0); index++) {
				stduint offset = index * element_size;
				if (!InitializeObjectFromItems(EmitByteOffset(address, offset),
					element_type, OffsetAlignment(alignment, offset),
					items, cursor, source)) return false;
			}
			return true;
		}
		const FrontendCRecord* record = type_info->GetRecord(type.record_id);
		if (!record || !record->complete || !record->members.Count())
			return Error("invalid record initializer type", source).valid;
		if (!ZeroInitializeBitFieldStorage(address, *record, source)) return false;
		for (stduint index = 0; index < record->members.Count(); index++) {
			const FrontendCRecordMember& member = record->members.begin()[index];
			if (!IsInitializableMember(member)) continue;
			if (member.offset_bits % target->char_bits && !member.is_bit_field)
				return Error("record member is not byte-addressable", source).valid;
			InitializerTarget selected = MemberInitializerTarget(member, *target);
			if (!InitializeObjectFromItems(EmitByteOffset(address, selected.offset),
				selected.type, OffsetAlignment(alignment, selected.offset),
				items, cursor, source, selected.bit_offset)) return false;
			if (record->is_union) break;
		}
		return true;
	}

	bool FunctionBuilder::InitializeObjectFromItems(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Vector<uni::Nnode*>& items, stduint& cursor,
		const uni::Nnode* source, unsigned bit_offset) {
		if (cursor >= items.Count())
			return ZeroInitializeObject(address, type, alignment, source, bit_offset);
		uni::Nnode* item = items[cursor];
		if (type.IsArray() && FindStringArrayInitializer(item)) {
			cursor++;
			return InitializeObject(address, type, alignment, item);
		}
		if (!IsAggregateType(type)) {
			cursor++;
			return InitializeScalar(address, type, alignment, item, bit_offset);
		}
		if (item->type == tok_block) {
			cursor++;
			return InitializeObject(address, type, alignment, item);
		}
		if (type.IsRecord()) {
			FrontendCType source_type;
			if (ResolveExpressionType(item, source_type) &&
				source_type.IsRecord() && type.HasSameShape(source_type)) {
				cursor++;
				return InitializeRecordCopy(address, type, alignment, item);
			}
		}
		return InitializeAggregateFromItems(address, type, alignment,
			items, cursor, source);
	}

	bool FunctionBuilder::InitializeObject(Value address,
		const FrontendCType& type, stduint alignment,
		uni::Nnode* initializer, unsigned bit_offset) {
		if (type.IsArray() && FindStringArrayInitializer(initializer)) {
			uni::Vector<stdsint> values;
			if (!BuildStringArrayValues(type, initializer, values))
				return Error("invalid character array string initializer", initializer).valid;
			FrontendCType element_type = ArrayElementType(type);
			stduint element_size = TypeSize(element_type);
			for (stduint index = 0; index < values.Count(); index++) {
				stduint offset = index * element_size;
				EmitStore(EmitConst(values[index], element_type),
					EmitByteOffset(address, offset), OffsetAlignment(alignment, offset));
			}
			return true;
		}
		if (!IsAggregateType(type))
			return InitializeScalar(address, type, alignment, initializer, bit_offset);
		if (!initializer || initializer->type != tok_block) {
			if (type.IsRecord()) {
				FrontendCType source_type;
				if (ResolveExpressionType(initializer, source_type) &&
					source_type.IsRecord() && type.HasSameShape(source_type))
					return InitializeRecordCopy(address, type, alignment, initializer);
			}
			return Error("aggregate initializer requires braces", initializer).valid;
		}
		uni::Vector<uni::Nnode*> items;
		AppendDirectInitializerItems(initializer, items);
		if (HasDesignatedInitializer(items))
			return InitializeDesignatedAggregate(address, type, alignment,
				items, initializer);
		stduint cursor = 0;
		if (!InitializeAggregateFromItems(address, type, alignment,
			items, cursor, initializer)) return false;
		if (cursor == items.Count()) return true;
		if (type.IsArray())
			return Error("excess elements in array initializer", items[cursor]).valid;
		const FrontendCRecord* record = type_info->GetRecord(type.record_id);
		return Error(record && record->is_union ?
			"excess elements in union initializer" :
			"excess elements in struct initializer", items[cursor]).valid;
	}
}
