// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend Statements
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0
/*
	Copyright 2023 ArinaMgk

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

#include "../../../../../inc/cpp/Lango/Frontend/C/Frontend-c-internal.hpp"
#include "../../../../../inc/cpp/integer"

namespace uni::lango {

bool FrontendCSourceMap::Precedes(stduint left_source, stduint left_row,
	stduint left_column, stduint right_source, stduint right_row,
	stduint right_column) const {
	auto position_precedes = [](stduint first_row, stduint first_column,
		stduint second_row, stduint second_column) {
		return first_row < second_row ||
			(first_row == second_row && first_column <= second_column);
	};
	if (left_source == right_source)
		return position_precedes(left_row, left_column, right_row, right_column);
	if (!left_source || !right_source || left_source > sources.Count() ||
		right_source > sources.Count()) return false;

	uni::Vector<stduint> left_path;
	uni::Vector<stduint> right_path;
	for (stduint source = left_source; source && source <= sources.Count();) {
		left_path.Append(source);
		stduint parent = sources.begin()[source - 1].parent;
		if (parent == source) return false;
		source = parent;
	}
	for (stduint source = right_source; source && source <= sources.Count();) {
		right_path.Append(source);
		stduint parent = sources.begin()[source - 1].parent;
		if (parent == source) return false;
		source = parent;
	}

	stduint common = 0;
	while (common < left_path.Count() && common < right_path.Count() &&
		left_path.begin()[left_path.Count() - common - 1] ==
		right_path.begin()[right_path.Count() - common - 1]) common++;
	if (!common) return false;
	if (common == left_path.Count() && common == right_path.Count())
		return position_precedes(left_row, left_column, right_row, right_column);

	if (common == left_path.Count()) {
		stduint child = right_path.begin()[right_path.Count() - common - 1];
		const Source& include = sources.begin()[child - 1];
		return position_precedes(left_row, left_column,
			include.include_row, include.include_column);
	}
	if (common == right_path.Count()) {
		stduint child = left_path.begin()[left_path.Count() - common - 1];
		const Source& include = sources.begin()[child - 1];
		return position_precedes(include.include_row, include.include_column,
			right_row, right_column);
	}

	stduint left_child = left_path.begin()[left_path.Count() - common - 1];
	stduint right_child = right_path.begin()[right_path.Count() - common - 1];
	const Source& left_include = sources.begin()[left_child - 1];
	const Source& right_include = sources.begin()[right_child - 1];
	return position_precedes(left_include.include_row,
		left_include.include_column, right_include.include_row,
		right_include.include_column);
}

namespace {

	bool IsSourceWordCharacter(char character) {
		return character == '_' ||
			(character >= '0' && character <= '9') ||
			(character >= 'A' && character <= 'Z') ||
			(character >= 'a' && character <= 'z');
	}

	void AppendSourceText(uni::String& text, const char* token) {
		if (!token || !*token) return;
		stduint length = text.getByteCount();
		if (length && IsSourceWordCharacter(text[length - 1]) &&
			IsSourceWordCharacter(token[0])) text << ' ';
		while (*token) text << *token++;
	}

	void AppendSourceNodes(uni::String& text, uni::Nnode* node) {
		for (; node; node = node->next) {
			if (node->type == tok_string ||
				node->type == ToToken(FrontendCToken::CharacterLiteral)) {
				char quote = node->type == tok_string ? '"' : '\'';
				text << quote;
				if (node->addr) {
					const char* source = node->addr;
					while (*source) text << *source++;
				}
				text << quote;
			}
			else if (node->addr) AppendSourceText(text, node->addr);
			if (node->subf) {
				text << '(';
				AppendSourceNodes(text, node->subf);
				text << ')';
			}
		}
	}

	void SaveStatementSource(FrontendCDebugInfo* debug_info, uni::Nnode* statement) {
		if (!debug_info || !statement || !statement->subf) return;
		uni::String text;
		AppendSourceNodes(text, statement->subf);
		text << ';';
		debug_info->Add(statement, text);
	}

	void SaveControlSource(FrontendCDebugInfo* debug_info, uni::Nnode* control) {
		if (!debug_info || !control) return;
		uni::String text;
		if (control->addr) AppendSourceText(text, control->addr);
		if (control->subf) {
			text << '(';
			if (control->addr && !StrCompare(control->addr, "for")) {
				uni::Nnode* clause = control->subf;
				for (stduint index = 0; index < 3; index++) {
					if (clause) {
						AppendSourceNodes(text, clause->subf);
						clause = clause->next;
					}
					if (index < 2) text << ';';
				}
			}
			else AppendSourceNodes(text, control->subf);
			text << ')';
		}
		debug_info->Add(control, text);
	}

	bool IsKeyword(const uni::Nnode* node, const char* keyword) {
		return node && node->addr && !StrCompare(node->addr, keyword);
	}

	bool IsSymbol(const uni::Nnode* node, const char* symbol) {
		return node && node->type == tok_symbol && node->addr &&
			!StrCompare(node->addr, symbol);
	}

	bool IsStorageClassSpecifier(const uni::Nnode* node) {
		return IsKeyword(node, "static") || IsKeyword(node, "extern") ||
			IsKeyword(node, "typedef") || IsKeyword(node, "register") ||
			IsKeyword(node, "_WEAK");
	}

	bool IsAssignmentStart(const uni::Nnode* node) {
		return node && node->type == tok_symbol && node->addr &&
			node->addr[0] == '=';
	}

	const uni::Nnode* ParentNode(const uni::Nnode* node) {
		return node ? const_cast<uni::Nnode*>(node)->getParent() : nullptr;
	}

	const uni::Nnode* EnclosingBlock(const uni::Nnode* node) {
		for (const uni::Nnode* current = node; current; current = ParentNode(current))
			if (current->type == tok_block) return current;
		return nullptr;
	}

	bool ScopeContains(const uni::Nnode* outer, const uni::Nnode* inner) {
		if (!outer) return true;
		for (const uni::Nnode* scope = inner; scope;
			scope = EnclosingBlock(ParentNode(scope)))
			if (scope == outer) return true;
		return false;
	}

	bool NodePrecedes(const uni::Nnode* declaration, const uni::Nnode* use,
		const FrontendCSourceMap* source_map) {
		if (!declaration || !use) return true;
		const uni::TnodeField* left =
			const_cast<uni::Nnode*>(declaration)->GetTnodeField();
		const uni::TnodeField* right =
			const_cast<uni::Nnode*>(use)->GetTnodeField();
		if (source_map)
			return source_map->Precedes(left->source_file, left->row, left->col,
				right->source_file, right->row, right->col);
		if (left->source_file != right->source_file) return false;
		return left->row < right->row ||
			(left->row == right->row && left->col <= right->col);
	}

	bool IsTypeSpecifier(const uni::Nnode* node) {
		if (!node || node->type != tok_identy || !node->addr) return false;
		return IsKeyword(node, "para_list") || IsKeyword(node, "const") ||
			IsKeyword(node, "signed") || IsKeyword(node, "unsigned") ||
			IsKeyword(node, "_Bool") ||
			IsKeyword(node, "char") || IsKeyword(node, "short") ||
			IsKeyword(node, "int") || IsKeyword(node, "long") ||
			IsKeyword(node, "float") || IsKeyword(node, "double") ||
			IsKeyword(node, "_Complex") ||
			IsKeyword(node, "void") || IsKeyword(node, "struct") ||
			IsKeyword(node, "union") || IsKeyword(node, "enum");
	}

	bool IsTypeSpecifierName(const char* name) {
		if (!name) return false;
		return !StrCompare(name, "para_list") || !StrCompare(name, "const") || !StrCompare(name, "signed") ||
			!StrCompare(name, "unsigned") || !StrCompare(name, "_Bool") ||
			!StrCompare(name, "char") || !StrCompare(name, "short") ||
			!StrCompare(name, "int") || !StrCompare(name, "long") ||
			!StrCompare(name, "float") || !StrCompare(name, "double") ||
			!StrCompare(name, "_Complex") ||
			!StrCompare(name, "void");
	}

	uni::Nnode* FindEmbeddedDeclaratorType(uni::Nnode* node,
		const FrontendCTypeInfo& type_info, bool allow_tag) {
		while (node) {
			bool declarator_operator = node->addr &&
				(!StrCompare(node->addr, "operator[]") ||
					!StrCompare(node->addr, "OP@PREMEMB"));
			if (node->type == tok_func && node->addr && node->subf &&
				(IsTypeSpecifierName(node->addr) ||
					(allow_tag && !declarator_operator) ||
					type_info.FindTypedef(node->addr, node))) return node;
			if (node->type != tok_func || !node->subf) return nullptr;
			if (node->addr && !declarator_operator) return nullptr;
			node = node->subf;
		}
		return nullptr;
	}

	// ParseParen treats an identifier immediately before '(' as a call target.
	// Restore C declarations such as int (*pointer)[3] before type parsing.
	void NormalizeParenthesizedDeclarator(uni::Nchain& syntax_tree,
		uni::Nnode*& declaration, const FrontendCTypeInfo& type_info) {
		uni::Nnode* cursor = declaration;
		bool allow_tag = false;
		while (cursor && cursor->type == tok_identy && cursor->addr &&
			(IsTypeSpecifier(cursor) || IsStorageClassSpecifier(cursor))) {
			allow_tag = IsKeyword(cursor, "struct") ||
				IsKeyword(cursor, "union") || IsKeyword(cursor, "enum");
			cursor = cursor->next;
		}
		if (!cursor) return;
		uni::Nnode* embedded = FindEmbeddedDeclaratorType(
			cursor, type_info, allow_tag);
		if (!embedded) return;
		uni::Nnode* specifier = syntax_tree.Append(
			StrHeap(embedded->addr), true, cursor);
		specifier->type = tok_identy;
		*specifier->GetTnodeField() = *embedded->GetTnodeField();
		srs(embedded->addr, nullptr);
		if (cursor == declaration) declaration = specifier;
	}

	bool IsDeclarationStart(const uni::Nnode* node,
		const FrontendCTypeInfo& type_info) {
		return IsTypeSpecifier(node) || IsStorageClassSpecifier(node) ||
			IsKeyword(node, "inline") ||
			(node && node->type == tok_func && node->addr &&
				(!StrCompare(node->addr, "_Alignas") ||
				 !StrCompare(node->addr, "alignb") ||
				 !StrCompare(node->addr, "aligne"))) ||
			(node && node->type == tok_identy && node->addr &&
				type_info.FindTypedef(node->addr, node));
	}

	bool IsAlignmentSpecifier(const uni::Nnode* node) {
		return node && node->type == tok_func && node->addr &&
			(!StrCompare(node->addr, "_Alignas") ||
			 !StrCompare(node->addr, "alignb") ||
			 !StrCompare(node->addr, "aligne"));
	}

	bool ParseObjectAlignment(const uni::Nnode* specifier,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		const FrontendCDiagnostics& diagnostics, stduint& alignment) {
		alignment = 0;
		const uni::Nnode* argument = specifier ? specifier->subf : nullptr;
		if (!argument || argument->next) {
			diagnostics.Report(DiagnosticStage::Parser,
				"alignment specifier requires one argument",
				const_cast<uni::Nnode*>(specifier));
			return false;
		}
		if (IsKeyword(specifier, "_Alignas") &&
			!FrontendCSupports(type_info.standard,
				FrontendCFeature::AlignmentSpecifier)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"_Alignas requires C11", const_cast<uni::Nnode*>(specifier));
			return false;
		}

		stduint alignment_bytes = 0;
		if (IsKeyword(specifier, "_Alignas")) {
			FrontendCType aligned_type;
			if (frontend_c_detail::ParseTypeName(argument, aligned_type,
				target, type_info)) {
				stduint bits = type_info.AlignBits(aligned_type, target);
				if (!bits || bits % target.char_bits) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"_Alignas type must have a complete object type",
						const_cast<uni::Nnode*>(argument));
					return false;
				}
				alignment_bytes = bits / target.char_bits;
			}
			else {
				stdsint value = 0;
				if (!frontend_c_detail::EvaluateIntegerConstant(
					const_cast<uni::Nnode*>(argument), target, type_info, value) ||
					value < 0) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"_Alignas requires a nonnegative integer constant or type name",
						const_cast<uni::Nnode*>(argument));
					return false;
				}
				if (!value) return true;
				alignment_bytes = (stduint)value;
			}
		}
		else {
			stdsint value = 0;
			if (!frontend_c_detail::EvaluateIntegerConstant(
				const_cast<uni::Nnode*>(argument), target, type_info, value)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"object alignment requires an integer constant expression",
					const_cast<uni::Nnode*>(argument));
				return false;
			}
			if (IsKeyword(specifier, "alignb")) {
				if (value <= 0) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"alignb requires a positive byte count",
						const_cast<uni::Nnode*>(argument));
					return false;
				}
				alignment_bytes = (stduint)value;
			}
			else {
				if (value < 0 || value > 4) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"aligne exponent must be between 0 and 4",
						const_cast<uni::Nnode*>(argument));
					return false;
				}
				alignment_bytes = stduint(1) << value;
			}
		}

		if ((alignment_bytes & (alignment_bytes - 1)) || alignment_bytes > 16) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"object alignment must be a power of two up to 16 bytes",
				const_cast<uni::Nnode*>(argument));
			return false;
		}
		alignment = alignment_bytes;
		return true;
	}

	bool ExtractStorageClass(uni::Nchain& syntax_tree, uni::Nnode*& node,
		FrontendCStorageClass& storage_class, bool& inline_specifier,
		bool& weak_specifier,
		stduint& object_alignment, bool& has_alignment_specifier,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info) {
		storage_class = FrontendCStorageClass::None;
		inline_specifier = false;
		weak_specifier = false;
		object_alignment = 0;
		has_alignment_specifier = false;
		uni::Nnode* cursor = node;
		while (cursor && ((cursor->type == tok_identy && cursor->addr &&
			(IsTypeSpecifier(cursor) || IsStorageClassSpecifier(cursor) ||
				IsKeyword(cursor, "inline"))) || IsAlignmentSpecifier(cursor))) {
			if (IsAlignmentSpecifier(cursor)) {
				has_alignment_specifier = true;
				stduint requested = 0;
				if (!ParseObjectAlignment(cursor, target, type_info,
					diagnostics, requested)) return false;
				if (requested > object_alignment) object_alignment = requested;
				uni::Nnode* next = cursor->next;
				if (cursor == node) node = next;
				syntax_tree.Remove(cursor);
				cursor = next;
				continue;
			}
			if (IsKeyword(cursor, "inline")) {
				if (inline_specifier) {
					diagnostics.Report(DiagnosticStage::Parser,
						"duplicate inline function specifier", cursor);
					return false;
				}
				inline_specifier = true;
				uni::Nnode* next = cursor->next;
				if (cursor == node) node = next;
				syntax_tree.Remove(cursor);
				cursor = next;
				continue;
			}
			if (IsKeyword(cursor, "_WEAK")) {
				if (weak_specifier) {
					diagnostics.Report(DiagnosticStage::Parser,
						"duplicate _WEAK declaration specifier", cursor);
					return false;
				}
				weak_specifier = true;
				uni::Nnode* next = cursor->next;
				if (cursor == node) node = next;
				syntax_tree.Remove(cursor);
				cursor = next;
				continue;
			}
			bool is_static = IsKeyword(cursor, "static");
			bool is_extern = IsKeyword(cursor, "extern");
			bool is_typedef = IsKeyword(cursor, "typedef");
			if (!is_static && !is_extern && !is_typedef && !IsKeyword(cursor, "register")) {
				cursor = cursor->next;
				continue;
			}
			if (storage_class != FrontendCStorageClass::None) {
				diagnostics.Report(DiagnosticStage::Parser,
					"duplicate storage-class specifier", cursor);
				return false;
			}
			storage_class = is_static ? FrontendCStorageClass::Static :
				is_extern ? FrontendCStorageClass::Extern :
				is_typedef ? FrontendCStorageClass::Typedef : FrontendCStorageClass::Register;
			uni::Nnode* next = cursor->next;
			if (cursor == node) node = next;
			syntax_tree.Remove(cursor);
			cursor = next;
		}
		return true;
	}

	bool PrepareRecordTypeBody(uni::Nchain& syntax_tree,
		uni::Nnode* source, uni::Nnode* keyword, uni::Nnode* tag,
		uni::Nnode* body, const uni::Nnode* scope, bool is_union,
		FrontendCRecordLayout layout, stduint explicit_align_bits,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
		stduint& record_id);

	bool PrepareEnumTypeBody(uni::Nnode* source, uni::Nnode* tag,
		uni::Nnode* body, const uni::Nnode* scope,
		const FrontendCDiagnostics& diagnostics,
		FrontendCTypeInfo& type_info, stduint& enum_id);

	// Consume one C99 scalar type-specifier sequence before its declarator.
	bool ParseTypeSpecifiers(uni::Nchain& syntax_tree, uni::Nnode*& node,
		FrontendCType& type, const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info) {
		unsigned signed_count = 0, unsigned_count = 0, bool_count = 0, char_count = 0;
		unsigned short_count = 0, int_count = 0, long_count = 0, void_count = 0;
		unsigned float_count = 0, double_count = 0, complex_count = 0;
		unsigned const_count = 0;
		uni::Nnode* first = node;
		uni::Nnode* after_type = node;
		while (IsKeyword(after_type, "const")) {
			const_count++;
			after_type = after_type->next;
		}
		if (IsKeyword(after_type, "para_list")) {
			if (const_count > 1) {
				diagnostics.Report(DiagnosticStage::Parser,
					"duplicate const qualifier", after_type);
				return false;
			}
			after_type = after_type->next;
			while (node != after_type) node = syntax_tree.Remove(node);
			type = FrontendCType();
			type.is_va_list = true;
			type.scalar_kind = FrontendCScalarKind::VaList;
			type.base_qualifiers.is_const = const_count != 0;
			return true;
		}
		bool is_union = IsKeyword(after_type, "union");
		bool is_enum = IsKeyword(after_type, "enum");
		const FrontendCTypedef* alias = after_type && after_type->type == tok_identy ?
			type_info.FindTypedef(after_type->addr, after_type) : nullptr;
		if (alias) {
			type = alias->type;
			if (const_count) {
				FrontendCTypeQualifier* qualifiers = type.layer_count ?
					&type.layers[0].qualifiers : &type.base_qualifiers;
				if (const_count > 1 || qualifiers->is_const) {
					diagnostics.Report(DiagnosticStage::Parser,
						"duplicate const qualifier", after_type);
					return false;
				}
				qualifiers->is_const = true;
			}
			after_type = after_type->next;
			while (node != after_type) node = syntax_tree.Remove(node);
			return true;
		}
		if (IsKeyword(after_type, "struct") || is_union || is_enum) {
			uni::Nnode* tag = after_type->next;
			if (is_enum) {
				uni::Nnode* enum_tag = nullptr;
				uni::Nnode* enum_body = nullptr;
				if (tag && tag->type == tok_block) enum_body = tag;
				else if (tag && tag->type == tok_identy && tag->addr &&
					tag->next && tag->next->type == tok_block) {
					enum_tag = tag;
					enum_body = tag->next;
				}
				if (enum_body) {
					if (const_count > 1) {
						diagnostics.Report(DiagnosticStage::Parser,
							"duplicate const qualifier", after_type);
						return false;
					}
					stduint type_id = 0;
					if (!PrepareEnumTypeBody(after_type, enum_tag, enum_body,
						EnclosingBlock(after_type), diagnostics, type_info, type_id))
						return false;
					// Retain the enumerator syntax until the shared operator and constant passes run.
					uni::Nnode* owner = after_type;
					while (owner->type != tok_statement && owner->getParent())
						owner = owner->getParent();
					uni::Nnode* marker = syntax_tree.Append(nullptr, true, owner);
					*marker->GetTnodeField() = *after_type->GetTnodeField();
					after_type = enum_body->next;
					syntax_tree.Adopt(marker, enum_body, enum_body, false);
					marker->type = ToToken(FrontendCToken::EnumDefinition);
					FrontendCEnum* enumeration = type_info.GetEnum(type_id);
					enumeration->declaration = marker;
					if (enum_tag) enumeration->tag_declaration = marker;
					while (node != after_type) node = syntax_tree.Remove(node);
					type = FrontendCType();
					type.enum_id = type_id;
					type.base_qualifiers.is_const = const_count != 0;
					return true;
				}
			}
			if (!is_enum && tag && tag->type == tok_block) {
				if (const_count > 1) {
					diagnostics.Report(DiagnosticStage::Parser,
						"duplicate const qualifier", after_type);
					return false;
				}
				stduint type_id = 0;
				if (!PrepareRecordTypeBody(syntax_tree, after_type, after_type,
					nullptr, tag, EnclosingBlock(after_type), is_union,
					FrontendCRecordLayout::Default, 0, diagnostics, target,
					type_info, type_id)) return false;
				// Deferred array bounds and nested type scopes still refer to this body.
				uni::Nnode* owner = after_type;
				while (owner->type != tok_statement && owner->getParent())
					owner = owner->getParent();
				uni::Nnode* marker = syntax_tree.Append(nullptr, true, owner);
				*marker->GetTnodeField() = *after_type->GetTnodeField();
				after_type = tag->next;
				syntax_tree.Adopt(marker, tag, tag, false);
				marker->type = ToToken(FrontendCToken::RecordDefinition);
				type_info.GetRecord(type_id)->declaration = marker;
				while (node != after_type) node = syntax_tree.Remove(node);
				type = FrontendCType();
				type.record_id = type_id;
				type.base_qualifiers.is_const = const_count != 0;
				return true;
			}
			if (const_count > 1 || !tag || tag->type != tok_identy || !tag->addr) {
				diagnostics.Report(DiagnosticStage::Parser,
					is_enum ? "expected enum tag" : "expected record tag", after_type);
				return false;
			}
			FrontendCTagReference tag_reference =
				type_info.FindTag(tag->addr, tag);
			stduint type_id = tag_reference.type_id;
			if (is_enum) {
				if (tag_reference.kind != FrontendCTagKind::Enumeration) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"use of undefined enum type", tag);
					return false;
				}
			}
			else {
				FrontendCTagKind expected_kind = is_union ?
					FrontendCTagKind::Union : FrontendCTagKind::Structure;
				if (tag_reference.kind == FrontendCTagKind::None) {
					FrontendCRecord incomplete;
					incomplete.tag = tag->addr;
					incomplete.is_union = is_union;
					incomplete.has_tag = true;
					incomplete.declaration = tag;
					incomplete.tag_declaration = tag;
					incomplete.scope = EnclosingBlock(tag);
					type_info.records.Append(incomplete);
					type_id = type_info.records.Count();
					tag_reference.kind = expected_kind;
				}
				const FrontendCRecord* record = type_info.GetRecord(type_id);
				if (tag_reference.kind != expected_kind || !record ||
					record->is_union != is_union) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"use of undefined or mismatched record type", tag);
					return false;
				}
			}
			after_type = tag->next;
			while (node != after_type) node = syntax_tree.Remove(node);
			type = FrontendCType();
			if (is_enum) {
				type.enum_id = type_id;
				const FrontendCEnum* enumeration = type_info.GetEnum(type_id);
				type.is_incomplete = !enumeration || !enumeration->body;
			}
			else type.record_id = type_id;
			type.base_qualifiers.is_const = const_count != 0;
			return true;
		}
		after_type = first;
		const_count = 0;
		while (IsTypeSpecifier(after_type) && !IsKeyword(after_type, "struct") &&
			!IsKeyword(after_type, "union")) {
			if (IsKeyword(after_type, "const")) const_count++;
			else if (IsKeyword(after_type, "signed")) signed_count++;
			else if (IsKeyword(after_type, "unsigned")) unsigned_count++;
			else if (IsKeyword(after_type, "_Bool")) bool_count++;
			else if (IsKeyword(after_type, "char")) char_count++;
			else if (IsKeyword(after_type, "short")) short_count++;
			else if (IsKeyword(after_type, "int")) int_count++;
			else if (IsKeyword(after_type, "long")) long_count++;
			else if (IsKeyword(after_type, "float")) float_count++;
			else if (IsKeyword(after_type, "double")) double_count++;
			else if (IsKeyword(after_type, "_Complex")) complex_count++;
			else if (IsKeyword(after_type, "void")) void_count++;
			after_type = after_type->next;
		}
		if (after_type == first) {
			if (first && first->type == tok_identy && first->addr) {
				uni::String message("unknown type name '");
				message += first->addr;
				message += "'";
				diagnostics.Report(DiagnosticStage::Parser,
					message.reference(), first);
			}
			return false;
		}
		if (const_count > 1 || signed_count > 1 || unsigned_count > 1 || void_count > 1 ||
			!(signed_count || unsigned_count || bool_count || char_count || short_count ||
				int_count || long_count || float_count || double_count || void_count) ||
			(signed_count && unsigned_count) || char_count > 1 ||
			bool_count > 1 || short_count > 1 || int_count > 1 || long_count > 2 ||
			float_count > 1 || double_count > 1 || (float_count && double_count) ||
			complex_count > 1 || (complex_count && !(float_count || double_count)) ||
			(float_count && (signed_count || unsigned_count || bool_count ||
				char_count || short_count || int_count || long_count || void_count)) ||
			(double_count && (signed_count || unsigned_count || bool_count ||
				char_count || short_count || int_count || void_count || long_count > 1)) ||
			(bool_count && (signed_count || unsigned_count || char_count ||
				short_count || int_count || long_count || void_count)) ||
			(char_count && (short_count || int_count || long_count)) ||
			(short_count && long_count) ||
			(void_count && (signed_count || unsigned_count || char_count ||
				short_count || int_count || long_count))) {
			diagnostics.Report(DiagnosticStage::Parser,
				"invalid type specifier sequence", first);
			return false;
		}
		while (node != after_type) node = syntax_tree.Remove(node);
		type = FrontendCType();
		type.is_void = void_count != 0;
		type.is_complex = complex_count != 0;
		type.base_qualifiers.is_const = const_count != 0;
		if (float_count || double_count) {
			type.scalar_kind = float_count ? FrontendCScalarKind::Float :
				long_count ? FrontendCScalarKind::LongDouble :
				FrontendCScalarKind::Double;
			return true;
		}
		type.is_signed = unsigned_count ? false :
			(char_count && !signed_count ? target.char_is_signed : true);
		if (bool_count) {
			type.integer_rank = FrontendCIntegerRank::Bool;
			type.is_signed = false;
		}
		else if (char_count) type.integer_rank = FrontendCIntegerRank::Char;
		else if (short_count) type.integer_rank = FrontendCIntegerRank::Short;
		else if (long_count == 1) type.integer_rank = FrontendCIntegerRank::Long;
		else if (long_count == 2) type.integer_rank = FrontendCIntegerRank::LongLong;
		else type.integer_rank = FrontendCIntegerRank::Int;
		return true;
	}

	const FrontendCOrdinaryName* FindOrdinaryNameInScope(
		const FrontendCTypeInfo& type_info, const char* name,
		const uni::Nnode* scope) {
		for (stduint index = type_info.ordinary_names.Count(); index; index--) {
			const FrontendCOrdinaryName& ordinary =
				type_info.ordinary_names.begin()[index - 1];
			if (ordinary.scope == scope &&
				!StrCompare(ordinary.name.reference(), name)) return &ordinary;
		}
		return nullptr;
	}

	bool AddOrdinaryName(FrontendCTypeInfo& type_info, const char* name,
		const uni::Nnode* declaration, const uni::Nnode* scope,
		const FrontendCDiagnostics& diagnostics) {
		if (!name) return false;
		for (const FrontendCTypedef& alias : type_info.typedefs)
			if (alias.scope == scope &&
				!StrCompare(alias.name.reference(), name)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"ordinary identifier conflicts with typedef name", declaration);
				return false;
			}
		if (FindOrdinaryNameInScope(type_info, name, scope)) return true;
		FrontendCOrdinaryName ordinary;
		ordinary.name = name;
		ordinary.declaration = declaration;
		ordinary.scope = scope;
		type_info.ordinary_names.Append(ordinary);
		return true;
	}

	bool RegisterObjectDeclarators(uni::Nchain& syntax_tree, uni::Nnode* node,
		const FrontendCType& base_type, const uni::Nnode* declaration,
		const uni::Nnode* scope, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info, const FrontendCDiagnostics& diagnostics,
		stduint object_alignment = 0) {
		while (node) {
			uni::Nnode* equal = nullptr;
			uni::Nnode* comma = nullptr;
			for (uni::Nnode* cursor = node; cursor; cursor = cursor->next) {
				if (!equal && IsAssignmentStart(cursor)) equal = cursor;
				if (IsSymbol(cursor, ",")) {
					comma = cursor;
					break;
				}
			}
			FrontendCType type = base_type;
			uni::Nnode* identifier = nullptr;
			const uni::Nnode* end = equal ? equal : comma;
			if (!frontend_c_detail::PrepareDeclarator(syntax_tree, node, type,
				identifier, diagnostics, target, type_info, false, end)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid object declarator", node);
				return false;
			}
			if (type.IsFunction() || type.IsVoid()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					type.IsFunction() ? "function declaration is not valid here" :
					"object cannot have void type", identifier);
				return false;
			}
			if (object_alignment) {
				if (type_info.FindStorage(declaration) ==
					FrontendCStorageClass::Register) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"alignment specifier cannot be used with register",
						identifier);
					return false;
				}
				stduint natural_bits = type_info.AlignBits(type, target);
				stduint natural_bytes = natural_bits &&
					!(natural_bits % target.char_bits) ?
					natural_bits / target.char_bits : 0;
				if (natural_bytes && object_alignment < natural_bytes) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"object alignment is weaker than its natural alignment",
						identifier);
					return false;
				}
			}
			FrontendCStorageClass storage = type_info.FindStorage(declaration);
			if (type.HasVariablyModifiedType()) {
				if (!scope) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"variably modified type is not allowed at file scope", identifier);
					return false;
				}
				if (storage == FrontendCStorageClass::Static ||
					storage == FrontendCStorageClass::Extern) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"variably modified object cannot have linkage or static storage duration",
						identifier);
					return false;
				}
				if (type.IsArray() && type.HasVariableArrayBound() && equal) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"variable length array cannot have an initializer", equal);
					return false;
				}
			}
			if (!identifier || !AddOrdinaryName(type_info, identifier->addr,
				declaration, scope, diagnostics)) return false;
			type_info.Add(identifier, type);
			uni::Nnode* initializer = equal ? equal->next : nullptr;
			if (equal && (!initializer || initializer == comma)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"initializer requires an expression", equal);
				return false;
			}
			if (initializer) {
				uni::Nnode* initializer_last = comma ? comma->getLeft() : node->Tail();
				if (initializer != initializer_last) {
					uni::Nnode* wrapper = syntax_tree.Append(nullptr, true, initializer);
					*wrapper->GetTnodeField() = *initializer->GetTnodeField();
					syntax_tree.Adopt(wrapper, initializer, initializer_last);
					initializer = wrapper;
				}
				if (!frontend_c_detail::PrepareInitializer(
					syntax_tree, initializer, diagnostics)) return false;
			}
			FrontendCObjectDeclarator object;
			object.declaration = declaration;
			object.identifier = identifier;
			object.initializer = initializer;
			object.type = type;
			object.alignment = object_alignment;
			type_info.object_declarators.Append(object);
			node = comma ? comma->next : nullptr;
		}
		return true;
	}

	void NormalizeDeclaratorSeparators(uni::Nchain& syntax_tree,
		uni::Nnode* head) {
		bool changed;
		do {
			changed = false;
			for (uni::Nnode* node = head; node; node = node->next) {
				if (node->type != tok_symbol || !node->addr) continue;
				const char* comma = StrIndexChar(node->addr, ',');
				if (comma && StrLength(node->addr) != 1) {
					syntax_tree.DivideSymbols(node, 1, comma - node->addr);
					changed = true;
					break;
				}
				if (node->addr[0] == '=' && node->addr[1] && node->addr[1] != '=') {
					syntax_tree.DivideSymbols(node, 1, 0);
					changed = true;
					break;
				}
			}
		} while (changed);
	}

	bool PrepareTypedefDeclarators(uni::Nchain& syntax_tree,
		uni::Nnode* declarator,
		const FrontendCType& base_type, const uni::Nnode* declaration,
		const uni::Nnode* scope, const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info) {
		uni::Nnode* node = declarator;
		while (node) {
			FrontendCType type = base_type;
			uni::Nnode* comma = node;
			while (comma && !IsSymbol(comma, ",")) comma = comma->next;
			if (IsSymbol(node, ",")) {
				diagnostics.Report(DiagnosticStage::Parser,
					"typedef requires a declarator", node);
				return false;
			}
			uni::Nnode* identifier = nullptr;
			if (!frontend_c_detail::PrepareDeclarator(syntax_tree,
				node, type, identifier, diagnostics, target, type_info,
				false, comma)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid typedef declarator", node);
				return false;
			}
			if (type.HasVariablyModifiedType() && !scope) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"variably modified typedef is not allowed at file scope", identifier);
				return false;
			}
			for (const FrontendCTypedef& previous : type_info.typedefs)
				if (previous.scope == scope &&
					!StrCompare(previous.name.reference(), identifier->addr)) {
					if (!previous.type.IsSame(type)) {
						diagnostics.Report(DiagnosticStage::Semantic,
							"conflicting typedef declaration", identifier);
						return false;
					}
					identifier = nullptr;
					break;
				}
			if (identifier) {
				if (FindOrdinaryNameInScope(
					type_info, identifier->addr, scope)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"typedef name conflicts with ordinary identifier", identifier);
					return false;
				}
				FrontendCTypedef alias;
				alias.name = identifier->addr;
				alias.type = type;
				alias.declaration = declaration;
				alias.scope = scope;
				type_info.typedefs.Append(alias);
			}
			node = comma ? comma->next : nullptr;
		}
		return true;
	}

	bool PrepareDeclaration(uni::Nchain& syntax_tree, uni::Nnode* statement,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info, bool global = false) {
		uni::Nnode* declarator = statement ? statement->subf : nullptr;
		FrontendCStorageClass storage_class;
		bool inline_specifier;
		bool weak_specifier;
		stduint object_alignment;
		bool has_alignment_specifier;
		if (!ExtractStorageClass(syntax_tree, declarator, storage_class,
			inline_specifier, weak_specifier, object_alignment,
			has_alignment_specifier,
			diagnostics, target, type_info)) return false;
		if (weak_specifier && !global) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"_WEAK is only supported on file-scope declarations", statement);
			return false;
		}
		if (weak_specifier && storage_class == FrontendCStorageClass::Static) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"_WEAK cannot be combined with static", statement);
			return false;
		}
		if (global && storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"register storage class is not allowed at file scope", statement);
			return false;
		}
		if (has_alignment_specifier &&
			storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"alignment specifier cannot be used with register",
				statement);
			return false;
		}
		NormalizeParenthesizedDeclarator(syntax_tree, declarator, type_info);
		if (statement) statement->subf = declarator;
		FrontendCType type;
		if (!ParseTypeSpecifiers(syntax_tree, declarator, type, diagnostics,
			target, type_info)) return false;
		if (!declarator) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected declarator after type", statement);
			return false;
		}
		NormalizeDeclaratorSeparators(syntax_tree, declarator);
		if (storage_class == FrontendCStorageClass::Typedef) {
			if (weak_specifier) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"_WEAK is not supported on typedef declarations", statement);
				return false;
			}
			if (has_alignment_specifier) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"alignment specifier cannot be used on a typedef", statement);
				return false;
			}
			if (inline_specifier) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"inline specifier requires a function declarator", statement);
				return false;
			}
			const uni::Nnode* scope = global ? nullptr :
				const_cast<uni::Nnode*>(statement)->getParent();
			if (!PrepareTypedefDeclarators(syntax_tree, declarator, type, statement, scope,
				diagnostics, target, type_info)) return false;
			statement->type = ToToken(FrontendCToken::TypedefDeclaration);
			type_info.Add(statement, type);
			type_info.AddStorage(statement, storage_class, weak_specifier);
			return true;
		}
		uni::Nnode* delimiter = declarator;
		while (delimiter && !IsSymbol(delimiter, ",") &&
			!IsAssignmentStart(delimiter)) delimiter = delimiter->next;
		FrontendCType declared_type = type;
		uni::Nnode* declared_identifier = nullptr;
		bool one_declarator = !delimiter;
		if (one_declarator && !frontend_c_detail::PrepareDeclarator(
			syntax_tree, declarator, declared_type, declared_identifier,
			diagnostics, target, type_info)) {
			diagnostics.Report(DiagnosticStage::Parser,
				"invalid declarator", declarator);
			return false;
		}
		if (one_declarator && declared_type.IsFunction()) {
			if (has_alignment_specifier) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"alignment specifier cannot be used on a function", statement);
				return false;
			}
			if (storage_class == FrontendCStorageClass::Register) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"function cannot have register storage class", statement);
				return false;
			}
			if (inline_specifier && storage_class != FrontendCStorageClass::Static) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"inline function without static is not supported yet", statement);
				return false;
			}
			if (!global && storage_class == FrontendCStorageClass::Static) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"block-scope function declaration cannot be static", statement);
				return false;
			}
			const FrontendCFunctionType* function_type = type_info.GetFunctionType(
				declared_type.layers[0].function_type_id);
			if (!function_type) return false;
			bool top_level_identifier = false;
			for (uni::Nnode* cursor = statement->subf; cursor; cursor = cursor->next)
				if (cursor == declared_identifier) {
					top_level_identifier = true;
					break;
				}
			if (top_level_identifier)
				while (statement->subf != declared_identifier)
					statement->subf = syntax_tree.Remove(statement->subf);
			FrontendCFunctionDeclaration function;
			function.node = statement;
			function.scope = global ? nullptr : statement->getParent();
			function.name = declared_identifier->addr;
			function.return_type = declared_type.RemoveOuterLayer();
			if (function.return_type.HasVariablyModifiedType()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"function cannot return a variably modified type",
					declared_identifier);
				return false;
			}
			function.parameter_types = function_type->parameter_types;
			function.function_type_id = declared_type.layers[0].function_type_id;
			function.is_variadic = function_type->is_variadic;
			function.has_prototype = function_type->has_prototype;
			function.is_inline = inline_specifier;
			function.is_weak = weak_specifier;
			statement->type = ToToken(FrontendCToken::FunctionDeclaration);
			type_info.Add(statement, function.return_type);
			type_info.AddStorage(statement, storage_class, weak_specifier);
			type_info.functions.Append(function);
			if (!AddOrdinaryName(type_info, declared_identifier->addr,
				statement, function.scope, diagnostics)) return false;
			return true;
		}
		if (inline_specifier) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"inline specifier requires a static function declarator", statement);
			return false;
		}
		statement->type = ToToken(global ? FrontendCToken::GlobalDeclaration :
			FrontendCToken::Declaration);
		type_info.Add(statement, type);
		type_info.AddStorage(statement, storage_class, weak_specifier);
		const uni::Nnode* scope = global ? nullptr : statement->getParent();
		if (!RegisterObjectDeclarators(syntax_tree, statement->subf, type,
			statement, scope, target, type_info, diagnostics,
			object_alignment)) return false;
		return true;
	}

	bool PrepareFunctionTypeCore(uni::Nchain& syntax_tree,
		uni::Nnode*& parameter_head, const uni::Nnode* function,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info, FrontendCFunctionType& function_type,
		bool require_names) {
		uni::Nnode* node = parameter_head;
		if (!node) return true;
		if (node->type == tok_identy && IsKeyword(node, "void") && !node->next) {
			function_type.has_prototype = true;
			syntax_tree.Remove(node);
			parameter_head = nullptr;
			return true;
		}
		stduint count = 0;
		while (node) {
			uni::Nnode* normalized = node;
			NormalizeParenthesizedDeclarator(
				syntax_tree, normalized, type_info);
			if (node == parameter_head) parameter_head = normalized;
			node = normalized;
			if (node->type == tok_symbol && node->addr &&
				!StrCompare(node->addr, "...")) {
				if (!count || node->next) {
					diagnostics.Report(DiagnosticStage::Parser,
						"ellipsis must terminate a non-empty parameter list", node);
					return false;
				}
				node->type = ToToken(FrontendCToken::VariadicParameter);
				function_type.is_variadic = true;
				function_type.has_prototype = true;
				return true;
			}
			uni::Nnode* parameter_start = node;
			FrontendCStorageClass parameter_storage;
			bool parameter_inline;
			bool parameter_weak;
			stduint parameter_alignment;
			bool has_parameter_alignment;
			if (!ExtractStorageClass(syntax_tree, node, parameter_storage,
				parameter_inline, parameter_weak, parameter_alignment,
				has_parameter_alignment,
				diagnostics, target, type_info)) return false;
			if (parameter_weak) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"_WEAK is not supported on parameters", node);
				return false;
			}
			if (has_parameter_alignment) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"alignment specifier cannot be used on a parameter",
					parameter_start);
				return false;
			}
			if (parameter_head == parameter_start) parameter_head = node;
			if (parameter_inline || (parameter_storage != FrontendCStorageClass::None &&
				parameter_storage != FrontendCStorageClass::Register)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"parameter storage class must be register", node ? node : function);
				return false;
			}
			FrontendCType type;
			if (!ParseTypeSpecifiers(syntax_tree, node, type, diagnostics,
				target, type_info)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected integer parameter type", node);
				return false;
			}
			uni::Vector<FrontendCTypeLayer> pointers;
			const uni::Nnode* after_pointers = node;
			if (!frontend_c_detail::ParsePointerPrefix(
				after_pointers, nullptr, pointers)) return false;
			while (node != after_pointers) node = syntax_tree.Remove(node);
			for (const FrontendCTypeLayer& pointer : pointers)
				if (!type.PrependLayer(pointer)) return false;
			uni::Nnode* parameter = node;
			uni::Nnode* identifier = nullptr;
			bool unnamed = !parameter ||
				(parameter->type == tok_symbol && parameter->addr &&
					!StrCompare(parameter->addr, ","));
			uni::Nnode* parameter_end = parameter;
			while (parameter_end && !IsSymbol(parameter_end, ",") &&
				!IsSymbol(parameter_end, "...") && !IsSymbol(parameter_end, ",..."))
				parameter_end = parameter_end->next;
			if (!unnamed && !frontend_c_detail::PrepareDeclarator(
				syntax_tree, parameter, type, identifier, diagnostics,
				target, type_info, false, parameter_end, !require_names)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected parameter name", parameter ? parameter : function);
				return false;
			}
			if (unnamed && require_names) {
				diagnostics.Report(DiagnosticStage::Parser,
					"function definition parameter requires a name",
					parameter ? parameter : function);
				return false;
			}
			if (!unnamed && parameter->next != parameter_end) {
				// Keep the complete declarator together so its suffix cannot become another parameter.
				uni::Nnode* normalized_parameter = syntax_tree.Append(
					nullptr, true, parameter);
				*normalized_parameter->GetTnodeField() = *parameter->GetTnodeField();
				if (parameter_head == parameter) parameter_head = normalized_parameter;
				syntax_tree.Adopt(normalized_parameter, parameter,
					parameter_end ? parameter_end->getLeft() : parameter->Tail());
				parameter = normalized_parameter;
			}
			if (type.IsArray() || type.HasVariablyModifiedType()) {
				FrontendCArrayParameter array_parameter;
				array_parameter.parameter = parameter;
				array_parameter.declared_type = type;
				if (!require_names)
					for (stduint layer = 0;
						layer < array_parameter.declared_type.layer_count; layer++) {
						FrontendCTypeLayer& array_layer =
							array_parameter.declared_type.layers[layer];
						if (array_layer.kind != FrontendCTypeLayerKind::Array ||
							array_layer.array_bound_kind !=
								FrontendCArrayBoundKind::Variable) continue;
						array_layer.array_bound_kind =
							FrontendCArrayBoundKind::UnspecifiedVariable;
						array_layer.array_bound_expression = nullptr;
					}
				array_parameter.belongs_to_definition = require_names;
				type_info.array_parameters.Append(array_parameter);
				type = array_parameter.declared_type;
			}
			if (type.IsArray()) {
				type = type.DecayType();
			}
			else if (type.IsFunction()) type = type.DecayType();
			if (type.IsVoid()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"parameter cannot have void type", parameter ? parameter : function);
				return false;
			}
			// C99 6.7.5.3: parameter object qualifiers do not affect function type compatibility.
			FrontendCType signature_type = type;
			signature_type.RemoveTopLevelQualifier();
			function_type.parameter_types.Append(signature_type);
			function_type.has_prototype = true;
			if (!unnamed) {
				if (parameter != identifier)
					srs(parameter->addr, StrHeap(identifier->addr));
				parameter->type = ToToken(FrontendCToken::Parameter);
				type_info.Add(parameter, type);
				type_info.AddStorage(parameter, parameter_storage);
			}
			++count;

			node = unnamed ? parameter : parameter->next;
			if (!node) break;
			if (node->type == tok_symbol && node->addr &&
				(!StrCompare(node->addr, "...") ||
					!StrCompare(node->addr, ",..."))) {
				srs(node->addr, StrHeap("..."));
				node->type = ToToken(FrontendCToken::VariadicParameter);
				function_type.is_variadic = true;
				if (node->next) {
					diagnostics.Report(DiagnosticStage::Parser,
						"ellipsis must terminate the parameter list", node);
					return false;
				}
				return true;
			}
			if (node->type != tok_symbol || !node->addr || StrCompare(node->addr, ",")) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected ',' between function parameters", node);
				return false;
			}
			node = syntax_tree.Remove(node);
			if (!node) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected parameter after ','", parameter ? parameter : function);
				return false;
			}
		}
		return true;
	}

	stduint AlignUp(stduint value, stduint alignment) {
		if (!alignment) return value;
		stduint remainder = value % alignment;
		return remainder ? value + alignment - remainder : value;
	}

	constexpr stduint MaximumExplicitRecordAlignmentBytes = 16;

	bool IsRecordLayoutModifier(const uni::Nnode* node) {
		return IsKeyword(node, "packed") || IsKeyword(node, "padded") ||
			(node && node->type == tok_func &&
				(IsKeyword(node, "alignb") || IsKeyword(node, "aligne")));
	}

	const uni::Nnode* SkipRecordLayoutModifiers(const uni::Nnode* node) {
		while (IsRecordLayoutModifier(node) || IsStorageClassSpecifier(node)) node = node->next;
		return node;
	}

	bool IsRecordDefinition(const uni::Nnode* statement) {
		const uni::Nnode* keyword = SkipRecordLayoutModifiers(
			statement ? statement->subf : nullptr);
		const uni::Nnode* tag = keyword ? keyword->next : nullptr;
		if (!IsKeyword(keyword, "struct") && !IsKeyword(keyword, "union"))
			return false;
		const uni::Nnode* body = tag && tag->type == tok_identy && tag->addr ?
			tag->next : tag;
		return body && body->type == tok_block;
	}

	bool IsRecordDeclaration(const uni::Nnode* statement) {
		const uni::Nnode* keyword = statement ? statement->subf : nullptr;
		const uni::Nnode* tag = keyword ? keyword->next : nullptr;
		return (IsKeyword(keyword, "struct") || IsKeyword(keyword, "union")) &&
			tag && tag->type == tok_identy && tag->addr && !tag->next;
	}

	bool IsEnumDefinition(const uni::Nnode* statement) {
		const uni::Nnode* keyword = statement ? statement->subf : nullptr;
		while (IsStorageClassSpecifier(keyword)) keyword = keyword->next;
		const uni::Nnode* tag = keyword ? keyword->next : nullptr;
		if (!IsKeyword(keyword, "enum")) return false;
		const uni::Nnode* body = tag && tag->type == tok_identy && tag->addr ?
			tag->next : tag;
		return body && body->type == tok_block;
	}

	bool IsEnumForwardDeclaration(const uni::Nnode* statement) {
		const uni::Nnode* keyword = statement ? statement->subf : nullptr;
		const uni::Nnode* tag = keyword ? keyword->next : nullptr;
		return IsKeyword(keyword, "enum") && tag && tag->type == tok_identy &&
			tag->addr && !tag->next;
	}

	bool PrepareEnumTypeBody(uni::Nnode* source, uni::Nnode* tag,
		uni::Nnode* body, const uni::Nnode* scope,
		const FrontendCDiagnostics& diagnostics,
		FrontendCTypeInfo& type_info, stduint& enum_id) {
		bool has_tag = tag && tag->type == tok_identy && tag->addr;
		if (!body || body->type != tok_block) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected enum body", has_tag ? tag : source);
			return false;
		}
		enum_id = has_tag ? type_info.FindEnumInScope(tag->addr, scope) : 0;
		FrontendCEnum* enumeration = type_info.GetEnum(enum_id);
		if (has_tag) {
			FrontendCTagReference visible_tag = type_info.FindTagInScope(
				tag->addr, scope);
			if (visible_tag.kind == FrontendCTagKind::Structure ||
				visible_tag.kind == FrontendCTagKind::Union) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"enum tag conflicts with record tag", tag);
				return false;
			}
			if (enumeration && enumeration->body) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"redefinition of enum tag", tag);
				return false;
			}
		}
		if (!enumeration) {
			FrontendCEnum definition;
			if (has_tag) definition.tag = tag->addr;
			definition.has_tag = has_tag;
			definition.scope = scope;
			definition.declaration = source;
			if (has_tag) definition.tag_declaration = source;
			definition.body = body;
			type_info.enums.Append(definition);
			enum_id = type_info.enums.Count();
			enumeration = type_info.GetEnum(enum_id);
		}
		else {
			enumeration->declaration = source;
			enumeration->body = body;
		}
		return true;
	}

	bool PrepareEnumStatement(uni::Nchain& syntax_tree, uni::Nnode* statement,
		const uni::Nnode* scope, bool global,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		uni::Nnode* keyword = statement ? statement->subf : nullptr;
		FrontendCStorageClass storage_class;
		bool inline_specifier;
		bool weak_specifier;
		stduint object_alignment;
		bool has_alignment_specifier;
		if (!ExtractStorageClass(syntax_tree, keyword, storage_class,
			inline_specifier, weak_specifier, object_alignment,
			has_alignment_specifier,
			diagnostics, target, type_info)) return false;
		if (weak_specifier) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"_WEAK is not supported on enum declarations", statement);
			return false;
		}
		if (has_alignment_specifier) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"alignment specifier cannot be used on an enum declaration",
				statement);
			return false;
		}
		statement->subf = keyword;
		if (inline_specifier || (global && storage_class == FrontendCStorageClass::Register)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				inline_specifier ? "inline specifier requires a function declarator" :
				"register storage class is not allowed at file scope", statement);
			return false;
		}
		bool is_typedef = storage_class == FrontendCStorageClass::Typedef;
		uni::Nnode* tag = keyword ? keyword->next : nullptr;
		bool has_tag = tag && tag->type == tok_identy && tag->addr;
		uni::Nnode* body = has_tag ? tag->next : tag;
		if (body && body->type != tok_block) body = nullptr;
		if (!body) {
			if (!has_tag) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected enum tag or definition", keyword);
				return false;
			}
			stduint enum_id = type_info.FindEnumInScope(tag->addr, scope);
			FrontendCEnum* enumeration = type_info.GetEnum(enum_id);
			FrontendCTagReference visible_tag = type_info.FindTagInScope(
				tag->addr, scope);
			if (visible_tag.kind == FrontendCTagKind::Structure ||
				visible_tag.kind == FrontendCTagKind::Union) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"enum tag conflicts with record tag", tag);
				return false;
			}
			if (!enumeration) {
				FrontendCEnum declaration;
				declaration.tag = tag->addr;
				declaration.has_tag = true;
				declaration.scope = scope;
				declaration.tag_declaration = statement;
				type_info.enums.Append(declaration);
				enum_id = type_info.enums.Count();
				enumeration = type_info.GetEnum(enum_id);
			}
			statement->type = ToToken(FrontendCToken::EnumDeclaration);
			if (!enumeration->declaration) enumeration->declaration = statement;
			return true;
		}
		stduint enum_id = 0;
		if (!PrepareEnumTypeBody(statement, has_tag ? tag : nullptr, body,
			scope, diagnostics, type_info, enum_id)) return false;
		FrontendCEnum* enumeration = type_info.GetEnum(enum_id);

		uni::Nnode* marker = statement;
		if (body->next) {
			uni::Nnode* declarator = body->next;
			uni::Nnode* declaration = syntax_tree.Append(nullptr, false, statement);
			*declaration->GetTnodeField() = *statement->GetTnodeField();
			syntax_tree.Adopt(declaration, declarator, declarator->Tail(), false);
			declaration->type = is_typedef ?
				ToToken(FrontendCToken::TypedefDeclaration) :
				ToToken(global ? FrontendCToken::GlobalDeclaration :
					FrontendCToken::Declaration);
			FrontendCType type;
			type.enum_id = enum_id;
			type_info.Add(declaration, type);
			type_info.AddStorage(declaration, storage_class);
			NormalizeDeclaratorSeparators(syntax_tree, declaration->subf);
			if (is_typedef) {
				if (!PrepareTypedefDeclarators(syntax_tree, declaration->subf,
					type, declaration, scope, diagnostics, target, type_info))
					return false;
			}
			else {
				if (!RegisterObjectDeclarators(syntax_tree, declaration->subf, type,
					declaration, scope, target, type_info, diagnostics)) return false;
			}
		}
		else if (is_typedef) {
			diagnostics.Report(DiagnosticStage::Parser,
				"typedef enum definition requires a declarator", statement);
			return false;
		}
		else if (storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"register declaration requires an object declarator", statement);
			return false;
		}
		marker->type = ToToken(FrontendCToken::EnumDefinition);
		enumeration->declaration = marker;
		enumeration->body = body;
		return true;
	}

	bool ParseRecordAlignment(const uni::Nnode* modifier,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		stduint& align_bits) {
		const uni::Nnode* argument = modifier ? modifier->subf : nullptr;
		if (!argument || argument->next || argument->type != tok_number ||
			!argument->addr) {
			diagnostics.Report(DiagnosticStage::Parser,
				"record alignment requires one integer argument", modifier);
			return false;
		}
		stdsint value;
		FrontendCType literal_type;
		if (!frontend_c_detail::ParseIntegerLiteral(
			argument->addr, target, value, literal_type)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record alignment requires a valid integer constant", argument);
			return false;
		}
		stduint align_bytes = 0;
		if (IsKeyword(modifier, "alignb")) {
			if (value <= 0) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"alignb requires a positive byte count", argument);
				return false;
			}
			align_bytes = (stduint)value;
		}
		else {
			if (value < 0 || value > 4) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"aligne exponent must be between 0 and 4", argument);
				return false;
			}
			align_bytes = stduint(1) << value;
		}
		if ((align_bytes & (align_bytes - 1)) ||
			align_bytes > MaximumExplicitRecordAlignmentBytes) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record alignment must be a power of two up to 16 bytes", argument);
			return false;
		}
		align_bits = align_bytes * target.char_bits;
		return true;
	}

	bool ParseRecordDefinitionPrefix(uni::Nnode* statement,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		uni::Nnode*& keyword, FrontendCRecordLayout& layout,
		stduint& explicit_align_bits, FrontendCStorageClass& storage_class,
		uni::Nchain& syntax_tree) {
		keyword = statement ? statement->subf : nullptr;
		storage_class = FrontendCStorageClass::None;
		layout = FrontendCRecordLayout::Default;
		explicit_align_bits = 0;
		while (IsRecordLayoutModifier(keyword) || IsStorageClassSpecifier(keyword)) {
			if (!IsRecordLayoutModifier(keyword)) {
				if (storage_class != FrontendCStorageClass::None) {
					diagnostics.Report(DiagnosticStage::Parser,
						"duplicate storage-class specifier", keyword);
					return false;
				}
				storage_class = IsKeyword(keyword, "extern") ? FrontendCStorageClass::Extern :
					IsKeyword(keyword, "static") ? FrontendCStorageClass::Static :
					IsKeyword(keyword, "typedef") ? FrontendCStorageClass::Typedef :
					FrontendCStorageClass::Register;
				uni::Nnode* next = keyword->next;
				syntax_tree.Remove(keyword);
				keyword = next;
				continue;
			}
			if (IsKeyword(keyword, "packed") || IsKeyword(keyword, "padded")) {
				if (layout != FrontendCRecordLayout::Default) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"conflicting or duplicate record layout modifier", keyword);
					return false;
				}
				layout = IsKeyword(keyword, "packed") ?
					FrontendCRecordLayout::Packed : FrontendCRecordLayout::Padded;
			}
			else {
				if (explicit_align_bits) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"duplicate record alignment modifier", keyword);
					return false;
				}
				if (!ParseRecordAlignment(keyword, diagnostics, target,
					explicit_align_bits)) return false;
			}
			keyword = keyword->next;
		}
		return true;
	}

	// C99 6.7.2.1: retain unnamed fields and zero-width allocation barriers.
	bool AppendRecordBitField(stduint record_id, uni::Nnode* identifier,
		const FrontendCType& type, stdsint width, const uni::Nnode* source,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		if (!type.IsInteger() || type.enum_id) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"bit-field requires an integer type", source);
			return false;
		}
		stduint type_size = type_info.SizeBits(type, target);
		stduint type_align = type_info.AlignBits(type, target);
		stduint maximum_width = type.integer_rank == FrontendCIntegerRank::Bool ?
			1 : type_size;
		if (width < 0 || (stduint)width > maximum_width) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"bit-field width is outside the declared type range", source);
			return false;
		}
		if (!width && identifier) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"zero-width bit-field must be unnamed", identifier);
			return false;
		}
		FrontendCRecord* record = type_info.GetRecord(record_id);
		if (!record || !type_size || !type_align) return false;
		if (record->HasFlexibleArrayMember()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"flexible array member must be last", source);
			return false;
		}
		if (identifier) {
			FrontendCType record_type;
			record_type.record_id = record_id;
			FrontendCResolvedMember previous;
			if (type_info.ResolveRecordMember(record_type,
				identifier->addr, previous)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"duplicate record member", identifier);
				return false;
			}
		}
		FrontendCRecordMember member;
		if (identifier) member.name = identifier->addr;
		member.type = type;
		const uni::TnodeField* location = const_cast<uni::Nnode*>(source)->GetTnodeField();
		member.source_row = location->row;
		member.source_column = location->col;
		member.bit_width = (stduint)width;
		member.is_bit_field = true;
		return record->members.Append(member);
	}

	bool PrepareRecordDeclaration(uni::Nnode* statement,
		const uni::Nnode* scope, const FrontendCDiagnostics& diagnostics,
		FrontendCTypeInfo& type_info) {
		uni::Nnode* keyword = const_cast<uni::Nnode*>(SkipRecordLayoutModifiers(
			statement->subf));
		uni::Nnode* tag = keyword->next;
		bool is_union = IsKeyword(keyword, "union");
		FrontendCTagReference visible_tag = type_info.FindTagInScope(
			tag->addr, scope);
		if (visible_tag.kind == FrontendCTagKind::Enumeration) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record tag conflicts with enum tag", tag);
			return false;
		}
		stduint record_id = type_info.FindRecordInScope(tag->addr, scope);
		FrontendCRecord* record = type_info.GetRecord(record_id);
		if (record && record->is_union != is_union) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record tag redeclared with a different kind", tag);
			return false;
		}
		if (!record) {
			FrontendCRecord declaration;
			declaration.tag = tag->addr;
			declaration.is_union = is_union;
			declaration.has_tag = true;
			declaration.declaration = statement;
			declaration.tag_declaration = statement;
			declaration.scope = scope;
			type_info.records.Append(declaration);
		}
		else if (!record->tag_declaration) record->tag_declaration = statement;
		statement->type = ToToken(FrontendCToken::RecordDeclaration);
		return true;
	}

	bool AnonymousMemberNamesAvailable(stduint outer_record_id,
		const FrontendCType& member_type, const uni::Nnode* source,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTypeInfo& type_info) {
		const FrontendCRecord* nested = type_info.GetRecord(member_type.record_id);
		if (!nested || !nested->members_prepared) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"anonymous record member requires a complete type", source);
			return false;
		}
		FrontendCType outer_type;
		outer_type.record_id = outer_record_id;
		for (const FrontendCRecordMember& member : nested->members) {
			if (member.name.getByteCount()) {
				FrontendCResolvedMember previous;
				if (type_info.ResolveRecordMember(outer_type,
					member.name.reference(), previous)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"anonymous record member introduces a duplicate member name", source);
					return false;
				}
			}
			else if (member.is_anonymous_record &&
				!AnonymousMemberNamesAvailable(outer_record_id, member.type,
					source, diagnostics, type_info)) return false;
		}
		return true;
	}

	// Register members before layout so enum-compatible integer types can be resolved first.
	bool AppendRecordMember(stduint record_id, uni::Nnode* identifier,
		const FrontendCType& member_type,
		const FrontendCDiagnostics& diagnostics,
		FrontendCTypeInfo& type_info, const uni::Nnode* source = nullptr,
		bool anonymous_record = false) {
		FrontendCRecord* record = type_info.GetRecord(record_id);
		if (!record || (!anonymous_record && (!identifier || !identifier->addr)))
			return false;
		if (!source) source = identifier;
		if (record->HasFlexibleArrayMember()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"flexible array member must be last", source);
			return false;
		}
		if (member_type.IsVoid()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record member cannot have void type", source);
			return false;
		}
		if (member_type.IsFunction()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"record member cannot have function type", source);
			return false;
		}
		// C99 6.7.2.1: a later definition must not repair an incomplete by-value member.
		if (!member_type.StorageElementIsPointer()) {
			const FrontendCRecord* nested = type_info.GetRecord(member_type.record_id);
			const FrontendCEnum* enumeration = type_info.GetEnum(member_type.enum_id);
			if ((member_type.record_id && (!nested || !nested->members_prepared)) ||
				(member_type.enum_id && (!enumeration || !enumeration->body ||
					member_type.is_incomplete))) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"record member has incomplete type", source);
				return false;
			}
		}
		if (anonymous_record && !member_type.IsRecord()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"anonymous member requires a struct or union type", source);
			return false;
		}
		if (!anonymous_record) {
			FrontendCType record_type;
			record_type.record_id = record_id;
			FrontendCResolvedMember previous;
			if (type_info.ResolveRecordMember(record_type,
				identifier->addr, previous)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"duplicate record member", identifier);
				return false;
			}
		}
		else if (!AnonymousMemberNamesAvailable(record_id, member_type,
			source, diagnostics, type_info)) return false;
		bool flexible = member_type.IsArray() &&
			member_type.layers[0].array_bound_kind == FrontendCArrayBoundKind::Incomplete;
		bool named_prefix = false;
		for (const FrontendCRecordMember& previous : record->members) {
			if (previous.name.getByteCount()) named_prefix = true;
			else if (previous.is_anonymous_record) {
				const FrontendCRecord* nested = type_info.GetRecord(previous.type.record_id);
				if (nested) for (const FrontendCRecordMember& promoted : nested->members)
					if (promoted.name.getByteCount()) named_prefix = true;
			}
		}
		if (flexible && (record->is_union || !named_prefix)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"flexible array requires a struct prefix and a complete element type", source);
			return false;
		}
		if ((!record->is_union || member_type.IsArray()) &&
			type_info.ContainsFlexibleArray(member_type)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"type containing a flexible array cannot be a struct member or array element", source);
			return false;
		}
		FrontendCRecordMember member;
		if (identifier) member.name = identifier->addr;
		member.type = member_type;
		const uni::TnodeField* location = const_cast<uni::Nnode*>(source)->GetTnodeField();
		member.source_row = location->row;
		member.source_column = location->col;
		member.is_flexible_array = flexible;
		member.is_anonymous_record = anonymous_record;
		return record->members.Append(member);
	}

	// Parse all comma-separated declarators sharing one record member base type.
	bool PrepareRecordMemberDeclarators(uni::Nchain& syntax_tree,
		uni::Nnode* node, const FrontendCType& base_type, stduint record_id,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		while (node) {
			uni::Nnode* comma = node;
			while (comma && !IsSymbol(comma, ",")) comma = comma->next;
			if (IsSymbol(node, ",")) {
				diagnostics.Report(DiagnosticStage::Parser,
					"record member requires a declarator", node);
				return false;
			}
			for (uni::Nnode* cursor = node; cursor && cursor != comma;
				cursor = cursor->next)
				if (IsAssignmentStart(cursor)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"record member cannot have an initializer", cursor);
					return false;
				}
			FrontendCType member_type = base_type;
			uni::Nnode* identifier = nullptr;
			uni::Nnode* colon = node;
			while (colon && colon != comma && !IsSymbol(colon, ":")) colon = colon->next;
			if (colon == comma) colon = nullptr;
			if ((!colon || node != colon) &&
				!frontend_c_detail::PrepareDeclarator(syntax_tree, node,
					member_type, identifier, diagnostics, target, type_info,
					false, colon ? colon : comma)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid record member declarator", node);
				return false;
			}
			if (colon) {
				uni::Nnode* expression = colon->next;
				if (!expression || expression == comma) {
					diagnostics.Report(DiagnosticStage::Parser,
						"bit-field requires a width", colon);
					return false;
				}
				uni::Nnode* last = comma ? comma->getLeft() : expression->Tail();
				uni::Nnode* wrapper = syntax_tree.Append(nullptr, true, expression);
				syntax_tree.Adopt(wrapper, expression, last);
				stdsint width;
				if (!frontend_c_detail::EvaluateIntegerConstant(wrapper->subf,
					target, type_info, width)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"bit-field width must be an integer constant expression", expression);
					return false;
				}
				if (!AppendRecordBitField(record_id, identifier, member_type, width,
					expression, diagnostics, target,
					type_info)) return false;
				// The semantic member owns the width; keep ':' out of expression parsing.
				syntax_tree.Remove(wrapper);
				syntax_tree.Remove(colon);
			}
			else if (!AppendRecordMember(record_id, identifier, member_type,
				diagnostics, type_info)) return false;
			node = comma ? comma->next : nullptr;
			if (comma && !node) {
				diagnostics.Report(DiagnosticStage::Parser,
					"record member requires a declarator", comma);
				return false;
			}
		}
		return true;
	}

	bool FinalizeTypeArrayBounds(FrontendCType& type,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info);

	// Layout is eager when dependencies are known, and retried after enum evaluation otherwise.
	bool LayoutRecord(stduint record_id, bool final_pass,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		FrontendCRecord* record = type_info.GetRecord(record_id);
		if (!record || record->complete || !record->members_prepared) return true;
		stduint size_bits = 0;
		stduint align_bits = 0;
		bool packed = record->layout == FrontendCRecordLayout::Packed;
		for (FrontendCRecordMember& member : record->members) {
			FrontendCType& type = member.type;
			if (!FinalizeTypeArrayBounds(type, diagnostics, target, type_info)) return false;
			if (type.HasVariablyModifiedType()) {
				if (!final_pass) return true;
				diagnostics.Report(DiagnosticStage::Semantic,
					"record member cannot have a variably modified type",
					member.source_row, member.source_column);
				return false;
			}
			if (!type.StorageElementIsPointer()) {
				const FrontendCEnum* enumeration = type_info.GetEnum(type.enum_id);
				if (enumeration && enumeration->complete) {
					type.integer_rank = enumeration->integer_rank;
					type.is_signed = enumeration->is_signed;
				}
				if (type.record_id && !LayoutRecord(type.record_id, final_pass,
					diagnostics, target, type_info)) return false;
			}
			stduint member_size = type_info.SizeBits(type, target);
			stduint member_align = type_info.AlignBits(type, target);
			bool flexible = member.is_flexible_array;
			if ((!member_size && !flexible) || !member_align ||
				(flexible && !type_info.SizeBits(type.RemoveOuterLayer(), target))) {
				if (!final_pass) return true;
				diagnostics.Report(DiagnosticStage::Semantic,
					"record member has incomplete type", member.source_row, member.source_column);
				return false;
			}
			stduint offset = record->is_union ? 0 : size_bits;
			if (member.is_bit_field) {
				if (!record->is_union) {
					if (!member.bit_width) offset = AlignUp(offset, member_align);
					else if (!packed && offset % member_size + member.bit_width > member_size)
						offset = AlignUp(offset, member_align);
				}
				member_size = member.bit_width;
				// Named fields contribute alignment; anonymous fields and zero-width barriers do not.
				if (!member_size) member_align = 0;
				else if (!member.name.getByteCount()) member_align = target.char_align_bits;
			}
			else if (!record->is_union)
				offset = AlignUp(offset, packed ? target.char_bits : member_align);
			member.offset_bits = offset;
			stduint end = offset + member_size;
			if (end < offset || (!record->is_union && offset < size_bits)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"record layout is too large", member.source_row, member.source_column);
				return false;
			}
			if (end > size_bits) size_bits = end;
			if (!packed && member_align > align_bits) align_bits = member_align;
		}
		if ((!packed && !align_bits) || (packed && !size_bits)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				packed ? "empty packed record is not supported" : "empty record is not supported",
				record->source_row, record->source_column);
			return false;
		}
		stduint natural_align = packed ? target.char_align_bits : align_bits;
		if (record->explicit_align_bits && !packed && record->explicit_align_bits < natural_align) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"explicit alignment cannot reduce padded ABI alignment",
				record->source_row, record->source_column);
			return false;
		}
		record->align_bits = record->explicit_align_bits ? record->explicit_align_bits : natural_align;
		record->size_bits = AlignUp(size_bits, record->align_bits);
		record->complete = true;
		return true;
	}

	bool LayoutRecords(bool final_pass, const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info) {
		for (stduint index = 0; index < type_info.records.Count(); index++)
			if (!LayoutRecord(index + 1, final_pass, diagnostics, target, type_info)) return false;
		return true;
	}

	// Build a tagged or anonymous record from one shared definition path.
	bool PrepareRecordTypeBody(uni::Nchain& syntax_tree,
		uni::Nnode* source, uni::Nnode* keyword, uni::Nnode* tag,
		uni::Nnode* body, const uni::Nnode* scope, bool is_union,
		FrontendCRecordLayout layout, stduint explicit_align_bits,
		const FrontendCDiagnostics& diagnostics,
		const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
		stduint& record_id) {
		bool has_tag = tag && tag->type == tok_identy && tag->addr;
		if (!body || body->type != tok_block) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected record body", has_tag ? tag : keyword);
			return false;
		}
		record_id = has_tag ? type_info.FindRecordInScope(tag->addr, scope) : 0;
		FrontendCRecord* record = type_info.GetRecord(record_id);
		if (has_tag) {
			FrontendCTagReference visible_tag = type_info.FindTagInScope(
				tag->addr, scope);
			if (visible_tag.kind == FrontendCTagKind::Enumeration) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"record tag conflicts with enum tag", tag);
				return false;
			}
			if (record && record->is_union != is_union) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"record tag defined with a different kind", tag);
				return false;
			}
			if (record && record->body) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"redefinition of record type", tag);
				return false;
			}
		}
		if (!record) {
			FrontendCRecord definition;
			if (has_tag) definition.tag = tag->addr;
			definition.is_union = is_union;
			definition.has_tag = has_tag;
			definition.declaration = source;
			if (has_tag) definition.tag_declaration = source;
			definition.scope = scope;
			type_info.records.Append(definition);
			record_id = type_info.records.Count();
			record = type_info.GetRecord(record_id);
		}
		record->declaration = source;
		if (has_tag && !record->tag_declaration)
			record->tag_declaration = source;
		record->body = body;
		const uni::TnodeField* location = source->GetTnodeField();
		record->source_row = location->row;
		record->source_column = location->col;
		record->layout = layout;
		record->explicit_align_bits = explicit_align_bits;
		for (uni::Nnode* member_statement = body->subf;
			member_statement; member_statement = member_statement->next) {
			if (type_info.GetRecord(record_id)->HasFlexibleArrayMember()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"flexible array member must be last", member_statement);
				return false;
			}
			if (member_statement->type != tok_statement || !member_statement->subf) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected record member declaration", member_statement);
				return false;
			}
			uni::Nnode* declarator = member_statement->subf;
			NormalizeParenthesizedDeclarator(syntax_tree, declarator, type_info);
			member_statement->subf = declarator;
			uni::Nnode* direct_specifier = declarator;
			while (IsKeyword(direct_specifier, "const"))
				direct_specifier = direct_specifier->next;
			bool direct_record_specifier = IsKeyword(direct_specifier, "struct") ||
				IsKeyword(direct_specifier, "union");
			bool anonymous_record_specifier = direct_record_specifier &&
				direct_specifier->next && direct_specifier->next->type == tok_block;
			FrontendCType member_type;
			if (!ParseTypeSpecifiers(syntax_tree, declarator, member_type,
				diagnostics, target, type_info)) return false;
			if (!declarator) {
				if (anonymous_record_specifier) {
					if (!FrontendCSupports(type_info.standard,
						FrontendCFeature::AnonymousRecordMember)) {
						diagnostics.Report(DiagnosticStage::Semantic,
							"anonymous struct or union member requires C11", member_statement);
						return false;
					}
					if (!AppendRecordMember(record_id, nullptr, member_type,
						diagnostics, type_info,
						member_statement, true)) return false;
					continue;
				}
				diagnostics.Report(DiagnosticStage::Parser,
					"record member requires a declarator", member_statement);
				return false;
			}
			NormalizeDeclaratorSeparators(syntax_tree, declarator);
			if (!PrepareRecordMemberDeclarators(syntax_tree, declarator,
				member_type, record_id,
				diagnostics, target, type_info)) return false;
		}
		type_info.GetRecord(record_id)->members_prepared = true;
		return LayoutRecord(record_id, false, diagnostics, target, type_info);
	}

	bool PrepareRecordDefinition(uni::Nchain& syntax_tree, uni::Nnode* statement,
		const uni::Nnode* scope, bool global,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		uni::Nnode* keyword;
		FrontendCRecordLayout layout;
		stduint explicit_align_bits;
		FrontendCStorageClass storage_class;
		if (!ParseRecordDefinitionPrefix(statement, diagnostics, target,
			keyword, layout, explicit_align_bits, storage_class, syntax_tree)) return false;
		if (global && storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"register storage class is not allowed at file scope", statement);
			return false;
		}
		uni::Nnode* tag = keyword->next;
		bool has_tag = tag && tag->type == tok_identy && tag->addr;
		uni::Nnode* body = has_tag ? tag->next : tag;
		bool is_union = IsKeyword(keyword, "union");
		stduint record_id = 0;
		if (!PrepareRecordTypeBody(syntax_tree, statement, keyword,
			has_tag ? tag : nullptr, body, scope, is_union, layout,
			explicit_align_bits, diagnostics, target, type_info, record_id))
			return false;
		if (body->next) {
			uni::Nnode* declarator = body->next;
			uni::Nnode* declaration = syntax_tree.Append(nullptr, false, statement);
			*declaration->GetTnodeField() = *statement->GetTnodeField();
			syntax_tree.Adopt(declaration, declarator, declarator->Tail(), false);
			declaration->type = ToToken(global ? FrontendCToken::GlobalDeclaration :
				FrontendCToken::Declaration);
			FrontendCType type;
			type.record_id = record_id;
			type_info.Add(declaration, type);
			NormalizeDeclaratorSeparators(syntax_tree, declaration->subf);
			type_info.AddStorage(declaration, storage_class);
			if (storage_class == FrontendCStorageClass::Typedef) {
				if (!PrepareTypedefDeclarators(syntax_tree, declaration->subf, type,
					declaration, scope, diagnostics, target, type_info)) return false;
				declaration->type = ToToken(FrontendCToken::TypedefDeclaration);
			}
			else if (!RegisterObjectDeclarators(syntax_tree, declaration->subf, type,
				declaration, scope, target, type_info, diagnostics)) return false;
		}
		else if (storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"register declaration requires an object declarator", statement);
			return false;
		}
		statement->type = ToToken(FrontendCToken::RecordDefinition);
		return true;
	}

	void MarkPrefixKeywords(uni::Nnode* node) {
		for (; node; node = node->next) {
			if (node->type == tok_identy && IsKeyword(node, "sizeof"))
				node->type = tok_symbol;
			if (node->subf) MarkPrefixKeywords(node->subf);
		}
	}

	void ClassifyControlNode(uni::Nnode* node, FrontendCDebugInfo* debug_info) {
		if (!node) return;
		if (node->type == tok_func && IsKeyword(node, "if")) {
			SaveControlSource(debug_info, node);
			node->type = ToToken(FrontendCToken::If);
		}
		else if (node->type == tok_func && IsKeyword(node, "while")) {
			SaveControlSource(debug_info, node);
			node->type = ToToken(FrontendCToken::While);
		}
		else if (node->type == tok_identy && IsKeyword(node, "do")) {
			SaveControlSource(debug_info, node);
			node->type = ToToken(FrontendCToken::Do);
		}
		else if (node->type == tok_func && IsKeyword(node, "for")) {
			SaveControlSource(debug_info, node);
			node->type = ToToken(FrontendCToken::For);
		}
		else if (node->type == tok_func && IsKeyword(node, "switch")) {
			SaveControlSource(debug_info, node);
			node->type = ToToken(FrontendCToken::Switch);
		}
		else if (node->type == tok_identy && IsKeyword(node, "else")) {
			node->type = ToToken(FrontendCToken::Else);
		}
		else if (node->type == tok_identy && IsKeyword(node, "break")) {
			node->type = ToToken(FrontendCToken::Break);
		}
		else if (node->type == tok_identy && IsKeyword(node, "continue")) {
			node->type = ToToken(FrontendCToken::Continue);
		}
		else if (node->type == tok_identy && IsKeyword(node, "goto")) {
			node->type = ToToken(FrontendCToken::Goto);
		}
	}

	bool PrepareForInitializer(uni::Nchain& syntax_tree, uni::Nnode* node,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info) {
		if (!node || node->type != ToToken(FrontendCToken::For)) return true;
		uni::Nnode* initializer = node->subf;
		if (!initializer || initializer->type != tok_statement ||
			!initializer->subf) return true;
		uni::Nnode* first = initializer->subf;
		NormalizeParenthesizedDeclarator(syntax_tree, first, type_info);
		initializer->subf = first;
		if (!IsDeclarationStart(first, type_info)) return true;
		if (!PrepareDeclaration(syntax_tree, initializer, diagnostics,
			target, type_info)) return false;
		MarkPrefixKeywords(initializer->subf);
		return true;
	}

	bool PrepareOneLabel(uni::Nchain& syntax_tree, uni::Nnode* node,
		const FrontendCDiagnostics& diagnostics, bool& matched) {
		matched = false;
		if (!node || node->type != tok_identy || !node->addr) return true;
		if (IsSymbol(node->next, ":")) {
			if (IsKeyword(node, "case")) {
				diagnostics.Report(DiagnosticStage::Parser,
					"case requires a constant expression", node);
				return false;
			}
			matched = true;
			node->type = IsKeyword(node, "default") ?
				ToToken(FrontendCToken::Default) : ToToken(FrontendCToken::Label);
			syntax_tree.Remove(node->next);
			return true;
		}
		if (!IsKeyword(node, "case")) return true;

		uni::Nnode* expression = node->next;
		uni::Nnode* colon = expression;
		unsigned conditional_depth = 0;
		for (; colon; colon = colon->next) {
			if (IsSymbol(colon, "?")) conditional_depth++;
			else if (IsSymbol(colon, ":")) {
				if (conditional_depth) conditional_depth--;
				else break;
			}
		}
		if (!expression || !colon || expression == colon) {
			diagnostics.Report(DiagnosticStage::Parser,
				"case requires a constant expression", node);
			return false;
		}
		matched = true;
		syntax_tree.Adopt(node, expression, colon->getLeft());
		// Adopt classifies a node with children as a function-like node. Restore
		// the C statement kind after attaching the case constant expression.
		node->type = ToToken(FrontendCToken::Case);
		syntax_tree.Remove(colon);
		return true;
	}

	bool PrepareStatementLabels(uni::Nchain& syntax_tree, uni::Nnode* statement,
		const FrontendCDiagnostics& diagnostics) {
		uni::Nnode* node = statement ? statement->subf : nullptr;
		uni::Nnode* last_label = nullptr;
		while (node) {
			bool matched;
			if (!PrepareOneLabel(syntax_tree, node, diagnostics, matched)) return false;
			if (!matched) break;
			last_label = node;
			node = node->next;
		}
		if (last_label && !node) {
			uni::Nnode* empty = syntax_tree.Append(nullptr, false, last_label);
			empty->type = ToToken(FrontendCToken::Empty);
			*empty->GetTnodeField() = *last_label->GetTnodeField();
		}
		return true;
	}

	void AppendTrailingEmptyStatement(uni::Nchain& syntax_tree,
		uni::Nnode* statement) {
		if (!statement || !statement->subf) return;
		uni::Nnode* tail = statement->subf->Tail();
		if (tail->type != ToToken(FrontendCToken::If) &&
			tail->type != ToToken(FrontendCToken::Else) &&
			tail->type != ToToken(FrontendCToken::While) &&
			tail->type != ToToken(FrontendCToken::Do) &&
			tail->type != ToToken(FrontendCToken::For) &&
			tail->type != ToToken(FrontendCToken::Switch)) return;
		uni::Nnode* empty = syntax_tree.Append(nullptr, false, tail);
		empty->type = ToToken(FrontendCToken::Empty);
		*empty->GetTnodeField() = *tail->GetTnodeField();
	}

	// Classify return statements before operator parsing. Removing the keyword
	// prevents unary and binary operators from treating it as an operand.
	bool PrepareBlock(uni::Nchain& syntax_tree, uni::Nnode* block,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		FrontendCTypeInfo& type_info,
		FrontendCDebugInfo* debug_info) {
		if (!block || block->type != tok_block) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected function block", block);
			return false;
		}

		for (uni::Nnode* node = block->subf; node; node = node->next) {
			bool raw_label;
			if (!PrepareOneLabel(syntax_tree, node, diagnostics, raw_label)) return false;
			if (raw_label) {
				continue;
			}
			if (node->type == ToToken(FrontendCToken::Declaration)) {
				SaveStatementSource(debug_info, node);
				MarkPrefixKeywords(node->subf);
				continue;
			}
			if (node->type == ToToken(FrontendCToken::TypedefDeclaration)) continue;
			if (node->type == ToToken(FrontendCToken::EnumDeclaration) ||
				node->type == ToToken(FrontendCToken::EnumDefinition)) continue;
			if (node->type == ToToken(FrontendCToken::RecordDeclaration) ||
				node->type == ToToken(FrontendCToken::RecordDefinition)) continue;
			if (node->type == tok_block) {
				if (!PrepareBlock(syntax_tree, node, diagnostics, target, type_info, debug_info)) return false;
				continue;
			}
			if (node->type == tok_func &&
				(IsKeyword(node, "if") || IsKeyword(node, "while") ||
					IsKeyword(node, "for") || IsKeyword(node, "switch"))) {
				ClassifyControlNode(node, debug_info);
				if (!PrepareForInitializer(syntax_tree, node, diagnostics,
					target, type_info)) return false;
				continue;
			}
			if (node->type == tok_identy && IsKeyword(node, "do")) {
				ClassifyControlNode(node, debug_info);
				continue;
			}
			if (node->type == tok_identy && IsKeyword(node, "else")) {
				ClassifyControlNode(node, debug_info);
				continue;
			}
			if (node->type != tok_statement) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected statement or block", node);
				return false;
			}

			SaveStatementSource(debug_info, node);
			if (!node->subf) {
				node->type = ToToken(FrontendCToken::Empty);
				continue;
			}
			if (!PrepareStatementLabels(syntax_tree, node, diagnostics)) return false;
			if (IsKeyword(node->subf, "break") ||
				IsKeyword(node->subf, "continue")) {
				if (node->subf->next) {
					diagnostics.Report(DiagnosticStage::Parser,
						"jump statement does not accept an expression", node->subf->next);
					return false;
				}
				node->type = ToToken(IsKeyword(node->subf, "break") ?
					FrontendCToken::Break : FrontendCToken::Continue);
				continue;
			}
			if (IsEnumDefinition(node) || IsEnumForwardDeclaration(node)) {
				if (!PrepareEnumStatement(syntax_tree, node, block, false,
					diagnostics, target, type_info)) return false;
				continue;
			}
			if (IsRecordDeclaration(node)) {
				if (!PrepareRecordDeclaration(node, block, diagnostics, type_info))
					return false;
				continue;
			}
			if (IsRecordDefinition(node)) {
				if (!PrepareRecordDefinition(syntax_tree, node, block, false,
					diagnostics, target, type_info)) return false;
				continue;
			}
			uni::Nnode* declaration = node->subf;
			NormalizeParenthesizedDeclarator(
				syntax_tree, declaration, type_info);
			node->subf = declaration;
			if (IsDeclarationStart(node->subf, type_info)) {
				if (!PrepareDeclaration(syntax_tree, node, diagnostics, target, type_info)) return false;
				MarkPrefixKeywords(node->subf);
				continue;
			}
			MarkPrefixKeywords(node->subf);
			// C99 6.8: only statement prefixes can introduce labels or control keywords.
			for (uni::Nnode* child = node->subf; child; child = child->next) {
				if (child->type == tok_block) {
					if (!PrepareBlock(syntax_tree, child, diagnostics, target, type_info, debug_info)) return false;
					continue;
				}
				bool child_label;
				if (!PrepareOneLabel(syntax_tree, child,
					diagnostics, child_label)) return false;
				if (child_label || child->type == ToToken(FrontendCToken::Label) ||
					child->type == ToToken(FrontendCToken::Case) ||
					child->type == ToToken(FrontendCToken::Default)) continue;
				ClassifyControlNode(child, debug_info);
				if (!PrepareForInitializer(syntax_tree, child, diagnostics,
					target, type_info)) return false;
				if (child->type == ToToken(FrontendCToken::If) ||
					child->type == ToToken(FrontendCToken::Else) ||
					child->type == ToToken(FrontendCToken::While) ||
					child->type == ToToken(FrontendCToken::Do) ||
					child->type == ToToken(FrontendCToken::For) ||
					child->type == ToToken(FrontendCToken::Switch)) continue;
				if ((child->type == tok_identy || child->type == tok_func ||
					child->type == ToToken(FrontendCToken::Return)) &&
					IsKeyword(child, "return"))
					child->type = ToToken(!child->subf && !child->next ?
						FrontendCToken::ReturnVoid : FrontendCToken::Return);
				// C99 6.8.6.4: tokens after return up to ';' belong to its expression.
				break;
			}
			uni::Nnode* first = node->subf;
			if (first && first->type == ToToken(FrontendCToken::ReturnVoid)) {
				node->type = ToToken(FrontendCToken::ReturnVoid);
				syntax_tree.Remove(first);
			}
			else if (first && first->type == ToToken(FrontendCToken::Return) && first->subf) {
				node->type = ToToken(FrontendCToken::Return);
				// The statement owns the return keyword; keep return(...) as an
				// anonymous grouped expression for the common return lowering path.
				first->type = tok_func;
				srs(first->addr, nullptr);
			}
			else if (first && first->type == ToToken(FrontendCToken::Return)) {
				node->type = ToToken(FrontendCToken::Return);
				if (!syntax_tree.Remove(first)) {
					node->type = ToToken(FrontendCToken::ReturnVoid);
				}
			}
			else AppendTrailingEmptyStatement(syntax_tree, node);
		}
		return true;
	}

	// Validate expression shape after operator parsing has folded each return
	// expression into one syntax-tree node.
	bool ValidateBlock(uni::Nnode* block, const FrontendCDiagnostics& diagnostics) {
		for (uni::Nnode* node = block ? block->subf : nullptr; node; node = node->next) {
			if (node->type == tok_block) {
				if (!ValidateBlock(node, diagnostics)) return false;
			}
			else if (node->type == ToToken(FrontendCToken::If) ||
				node->type == ToToken(FrontendCToken::Else) ||
				node->type == ToToken(FrontendCToken::While) ||
				node->type == ToToken(FrontendCToken::Do) ||
				node->type == ToToken(FrontendCToken::For) ||
				node->type == ToToken(FrontendCToken::Switch) ||
				node->type == ToToken(FrontendCToken::Case) ||
				node->type == ToToken(FrontendCToken::Default) ||
				node->type == ToToken(FrontendCToken::Break) ||
				node->type == ToToken(FrontendCToken::Continue) ||
				node->type == ToToken(FrontendCToken::Label) ||
				node->type == ToToken(FrontendCToken::Empty) ||
				node->type == ToToken(FrontendCToken::RecordDeclaration) ||
				node->type == ToToken(FrontendCToken::RecordDefinition) ||
				node->type == ToToken(FrontendCToken::EnumDeclaration) ||
				node->type == ToToken(FrontendCToken::EnumDefinition) ||
				node->type == ToToken(FrontendCToken::TypedefDeclaration) ||
				node->type == ToToken(FrontendCToken::FunctionDeclaration) ||
				node->type == ToToken(FrontendCToken::Declaration)) continue;
			else if (node->type == ToToken(FrontendCToken::Return) &&
				(!node->subf || node->subf->next)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid return expression", node);
				return false;
			}
			else if (node->type == ToToken(FrontendCToken::ReturnVoid)) continue;
			else if (node->type == tok_statement) {
				for (uni::Nnode* child = node->subf; child; child = child->next)
					if (child->type == tok_block &&
						!ValidateBlock(child, diagnostics)) return false;
			}
		}
		return true;
	}

}

bool frontend_c_detail::PrepareFunctionType(uni::Nchain& syntax_tree,
	uni::Nnode*& parameters, const FrontendCDiagnostics& diagnostics,
	const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
	FrontendCFunctionType& function_type, bool require_names) {
	return PrepareFunctionTypeCore(syntax_tree, parameters, nullptr,
		diagnostics, target, type_info, function_type, require_names);
}

// Parse the shared type-name form used by sizeof and explicit casts.
bool frontend_c_detail::ParseTypeName(const uni::Nnode* node,
	FrontendCType& type, const FrontendCTargetInfo& target,
	const FrontendCTypeInfo& type_info, const uni::Nnode* end) {
	if (!end && node && node->type == tok_func && node->addr &&
		!StrCompare(node->addr, "operator[]")) {
		const uni::Nnode* dimension = node->subf ? node->subf->Tail() : nullptr;
		if (!dimension) return false;
		if (dimension == node->subf) {
			if (!ParseTypeName(node->subf, type, target, type_info) ||
				type.IsArray() || type_info.ContainsFlexibleArray(type)) return false;
			return type.AppendArrayDimension(0);
		}
		const uni::Nnode* base = node->subf;
		if (base->next == dimension && base->type == tok_func && base->addr &&
			!StrCompare(base->addr, "operator[]")) {
			if (!ParseTypeName(base, type, target, type_info)) return false;
		}
		else if (!ParseTypeName(base, type, target, type_info, dimension))
			return false;
		if (type_info.ContainsFlexibleArray(type)) return false;
		stdsint count;
		if (frontend_c_detail::EvaluateIntegerConstant(
			const_cast<uni::Nnode*>(dimension), target, type_info, count))
			return count > 0 && type.AppendArrayDimension((stduint)count);
		return type.AppendVariableArray(dimension);
	}
	const uni::Nnode* current = node;
	unsigned const_count = 0;
	while (current != end && IsKeyword(current, "const")) {
		const_count++;
		current = current->next;
	}

	bool is_union = IsKeyword(current, "union");
	bool is_enum = IsKeyword(current, "enum");
	const FrontendCTypedef* alias = current && current != end &&
		current->type == tok_identy && current->addr ?
		type_info.FindTypedef(current->addr, current) : nullptr;
	if (current && current != end && IsKeyword(current, "para_list")) {
		if (const_count > 1) return false;
		type = FrontendCType();
		type.is_va_list = true;
		type.scalar_kind = FrontendCScalarKind::VaList;
		type.base_qualifiers.is_const = const_count != 0;
		current = current->next;
	}
	else if (alias) {
		type = alias->type;
		if (const_count) {
			FrontendCTypeQualifier* qualifiers = type.layer_count ?
				&type.layers[0].qualifiers : &type.base_qualifiers;
			if (const_count > 1 || qualifiers->is_const) return false;
			qualifiers->is_const = true;
		}
		current = current->next;
	}
	else if (IsKeyword(current, "struct") || is_union || is_enum) {
		const uni::Nnode* tag = current->next;
		if (!is_enum && tag && tag != end && tag->next == end && tag->type == tok_func &&
			tag->addr && !StrCompare(tag->addr, "operator[]")) {
			const uni::Nnode* tag_name = tag->subf;
			const uni::Nnode* dimension = tag_name ? tag_name->next : nullptr;
			if (const_count > 1 || !tag_name || !dimension || dimension->next ||
				tag_name->type != tok_identy || !tag_name->addr ||
				dimension->type != tok_number || !dimension->addr) return false;
			FrontendCTagReference tag_reference =
				type_info.FindTag(tag_name->addr, tag_name);
			stduint record_id = tag_reference.type_id;
			const FrontendCRecord* record = type_info.GetRecord(record_id);
			stdsint count;
			FrontendCType literal_type;
			if (tag_reference.kind != (is_union ? FrontendCTagKind::Union :
				FrontendCTagKind::Structure) || !record ||
				record->is_union != is_union ||
				!frontend_c_detail::ParseIntegerLiteral(
					dimension->addr, target, count, literal_type) || count <= 0) return false;
			type = FrontendCType();
			type.record_id = record_id;
			type.base_qualifiers.is_const = const_count != 0;
			if (type_info.ContainsFlexibleArray(type)) return false;
			return type.AppendArrayDimension((stduint)count);
		}
		if (const_count > 1 || !tag || tag == end ||
			tag->type != tok_identy || !tag->addr) return false;
		type = FrontendCType();
		if (is_enum) {
			type.enum_id = type_info.FindEnum(tag->addr, tag);
			if (!type.enum_id) return false;
			const FrontendCEnum* enumeration = type_info.GetEnum(type.enum_id);
			type.is_incomplete = !enumeration || !enumeration->body ||
				!NodePrecedes(enumeration->declaration, tag,
					type_info.source_map);
			if (enumeration && enumeration->complete) {
				type.integer_rank = enumeration->integer_rank;
				type.is_signed = enumeration->is_signed;
			}
		}
		else {
			FrontendCTagReference tag_reference =
				type_info.FindTag(tag->addr, tag);
			if (tag_reference.kind != (is_union ? FrontendCTagKind::Union :
				FrontendCTagKind::Structure)) return false;
			type.record_id = tag_reference.type_id;
			const FrontendCRecord* record = type_info.GetRecord(type.record_id);
			if (!record || record->is_union != is_union) return false;
		}
		type.base_qualifiers.is_const = const_count != 0;
		current = tag->next;
		while (current != end && IsKeyword(current, "const")) {
			if (type.base_qualifiers.is_const) return false;
			type.base_qualifiers.is_const = true;
			current = current->next;
		}
	}
	else {
		unsigned signed_count = 0, unsigned_count = 0, bool_count = 0, char_count = 0;
		unsigned short_count = 0, int_count = 0, long_count = 0, void_count = 0;
		unsigned float_count = 0, double_count = 0, complex_count = 0;
		bool found_specifier = false;
		const_count = 0;
		current = node;
		for (; current != end && current && current->type == tok_identy;
			current = current->next) {
			if (IsKeyword(current, "const")) const_count++;
			else if (IsKeyword(current, "signed")) signed_count++;
			else if (IsKeyword(current, "unsigned")) unsigned_count++;
			else if (IsKeyword(current, "_Bool")) bool_count++;
			else if (IsKeyword(current, "char")) char_count++;
			else if (IsKeyword(current, "short")) short_count++;
			else if (IsKeyword(current, "int")) int_count++;
			else if (IsKeyword(current, "long")) long_count++;
			else if (IsKeyword(current, "float")) float_count++;
			else if (IsKeyword(current, "double")) double_count++;
			else if (IsKeyword(current, "_Complex")) complex_count++;
			else if (IsKeyword(current, "void")) void_count++;
			else break;
			if (!IsKeyword(current, "const")) found_specifier = true;
		}
		if (!found_specifier || const_count > 1 || signed_count > 1 ||
			unsigned_count > 1 || void_count > 1 ||
			(signed_count && unsigned_count) || char_count > 1 ||
			bool_count > 1 || short_count > 1 || int_count > 1 || long_count > 2 ||
			float_count > 1 || double_count > 1 || (float_count && double_count) ||
			complex_count > 1 || (complex_count && !(float_count || double_count)) ||
			(float_count && (signed_count || unsigned_count || bool_count ||
				char_count || short_count || int_count || long_count || void_count)) ||
			(double_count && (signed_count || unsigned_count || bool_count ||
				char_count || short_count || int_count || void_count || long_count > 1)) ||
			(bool_count && (signed_count || unsigned_count || char_count ||
				short_count || int_count || long_count || void_count)) ||
			(char_count && (short_count || int_count || long_count)) ||
			(short_count && long_count) ||
			(void_count && (signed_count || unsigned_count || char_count ||
				short_count || int_count || long_count))) return false;
		type = FrontendCType();
		type.is_void = void_count != 0;
		type.is_complex = complex_count != 0;
		type.base_qualifiers.is_const = const_count != 0;
		if (float_count || double_count) {
			type.scalar_kind = float_count ? FrontendCScalarKind::Float :
				long_count ? FrontendCScalarKind::LongDouble :
				FrontendCScalarKind::Double;
		}
		type.is_signed = unsigned_count ? false :
			(char_count && !signed_count ? target.char_is_signed : true);
		if (!(float_count || double_count) && bool_count) {
			type.integer_rank = FrontendCIntegerRank::Bool;
			type.is_signed = false;
		}
		else if (char_count) type.integer_rank = FrontendCIntegerRank::Char;
		else if (short_count) type.integer_rank = FrontendCIntegerRank::Short;
		else if (!(float_count || double_count) && long_count == 1)
			type.integer_rank = FrontendCIntegerRank::Long;
		else if (!(float_count || double_count) && long_count == 2)
			type.integer_rank = FrontendCIntegerRank::LongLong;
	}

	uni::Vector<FrontendCTypeLayer> pointers;
	if (!ParsePointerPrefix(current, end, pointers)) return false;
	for (const FrontendCTypeLayer& pointer : pointers)
		if (!type.PrependLayer(pointer)) return false;
	return current == end;
}

void FrontendCDebugInfo::Add(const uni::Nnode* node, const uni::String& text) {
	FrontendCDebugSource source;
	source.node = node;
	source.text = text;
	sources.Append(source);
}

const uni::String* FrontendCDebugInfo::Find(const uni::Nnode* node) const {
	for (const FrontendCDebugSource& source : sources)
		if (source.node == node) return &source.text;
	return nullptr;
}

void FrontendCTypeInfo::Add(const uni::Nnode* node, const FrontendCType& type) {
	FrontendCTypedNode typed_node;
	typed_node.node = node;
	typed_node.type = type;
	nodes.Append(typed_node);
}

const FrontendCType* FrontendCTypeInfo::Find(const uni::Nnode* node) const {
	for (const FrontendCTypedNode& typed_node : nodes)
		if (typed_node.node == node) return &typed_node.type;
	return nullptr;
}

stduint FrontendCTypeInfo::InternFunctionType(
	const FrontendCFunctionType& type) {
	for (stduint index = 0; index < function_types.Count(); index++) {
		const FrontendCFunctionType& previous = function_types.begin()[index];
		if (previous.is_variadic != type.is_variadic ||
			previous.has_prototype != type.has_prototype ||
			previous.parameter_types.Count() != type.parameter_types.Count()) continue;
		bool same = true;
		for (stduint parameter = 0;
			parameter < type.parameter_types.Count(); parameter++)
			if (!previous.parameter_types.begin()[parameter].IsCompatible(
				type.parameter_types.begin()[parameter])) {
				same = false;
				break;
			}
		if (same) return index + 1;
	}
	function_types.Append(type);
	return function_types.Count();
}

void FrontendCTypeInfo::AddFunctionTypeNode(
	const uni::Nnode* node, stduint function_type_id) {
	for (FrontendCFunctionTypeNode& previous : function_type_nodes)
		if (previous.node == node) {
			previous.function_type_id = function_type_id;
			return;
		}
	FrontendCFunctionTypeNode typed_node;
	typed_node.node = node;
	typed_node.function_type_id = function_type_id;
	function_type_nodes.Append(typed_node);
}

stduint FrontendCTypeInfo::FindFunctionTypeNode(const uni::Nnode* node) const {
	for (const FrontendCFunctionTypeNode& typed_node : function_type_nodes)
		if (typed_node.node == node) return typed_node.function_type_id;
	return 0;
}

const FrontendCFunctionType* FrontendCTypeInfo::GetFunctionType(
	stduint function_type_id) const {
	return function_type_id && function_type_id <= function_types.Count() ?
		&function_types.begin()[function_type_id - 1] : nullptr;
}

void FrontendCTypeInfo::AddStorage(const uni::Nnode* node,
	FrontendCStorageClass storage_class, bool is_weak) {
	FrontendCStorageNode storage_node;
	storage_node.node = node;
	storage_node.storage_class = storage_class;
	storage_node.is_weak = is_weak;
	storage_nodes.Append(storage_node);
}

FrontendCStorageClass FrontendCTypeInfo::FindStorage(const uni::Nnode* node) const {
	for (const FrontendCStorageNode& storage_node : storage_nodes)
		if (storage_node.node == node) return storage_node.storage_class;
	return FrontendCStorageClass::None;
}

bool FrontendCTypeInfo::IsWeak(const uni::Nnode* node) const {
	for (const FrontendCStorageNode& storage_node : storage_nodes)
		if (storage_node.node == node) return storage_node.is_weak;
	return false;
}

const FrontendCFunctionDeclaration* FrontendCTypeInfo::FindFunction(
	const uni::Nnode* node) const {
	for (const FrontendCFunctionDeclaration& function : functions)
		if (function.node == node) return &function;
	return nullptr;
}

const FrontendCTypedef* FrontendCTypeInfo::FindTypedef(
	const char* name, const uni::Nnode* use) const {
	if (!name) return nullptr;
	const uni::Nnode* use_scope = EnclosingBlock(use);
	for (stduint index = typedefs.Count(); index; index--) {
		const FrontendCTypedef& alias = typedefs.begin()[index - 1];
		if (StrCompare(alias.name.reference(), name) ||
			!ScopeContains(alias.scope, use_scope)) continue;
		bool hidden = false;
		for (const FrontendCOrdinaryName& ordinary : ordinary_names)
			if (!StrCompare(ordinary.name.reference(), name) &&
				ScopeContains(alias.scope, ordinary.scope) &&
				ScopeContains(ordinary.scope, use_scope)) {
				hidden = true;
				break;
			}
		if (hidden) continue;
		return &alias;
	}
	return nullptr;
}

stduint FrontendCTypeInfo::FindRecordInScope(
	const char* tag, const uni::Nnode* scope) const {
	if (!tag) return 0;
	for (stduint index = records.Count(); index; index--) {
		const FrontendCRecord& record = records.begin()[index - 1];
		if (record.has_tag && record.scope == scope &&
			!StrCompare(record.tag.reference(), tag)) return index;
	}
	return 0;
}

stduint FrontendCTypeInfo::FindRecord(
	const char* tag, const uni::Nnode* use) const {
	FrontendCTagReference reference = FindTag(tag, use);
	return reference.kind == FrontendCTagKind::Structure ||
		reference.kind == FrontendCTagKind::Union ? reference.type_id : 0;
}

const FrontendCRecord* FrontendCTypeInfo::GetRecord(stduint record_id) const {
	return record_id && record_id <= records.Count() ?
		&records.begin()[record_id - 1] : nullptr;
}

FrontendCRecord* FrontendCTypeInfo::GetRecord(stduint record_id) {
	return record_id && record_id <= records.Count() ?
		&records.begin()[record_id - 1] : nullptr;
}

bool FrontendCTypeInfo::ResolveRecordMember(const FrontendCType& record_type,
	const char* name, FrontendCResolvedMember& result) const {
	result = FrontendCResolvedMember();
	if (!record_type.IsRecord() || !name) return false;
	const FrontendCRecord* record = GetRecord(record_type.record_id);
	if (!record) return false;
	for (stduint index = 0; index < record->members.Count(); index++) {
		const FrontendCRecordMember& member = record->members.begin()[index];
		if (member.name.getByteCount() &&
			!StrCompare(member.name.reference(), name)) {
			result.member = &member;
			result.type = member.type;
			result.offset_bits = member.offset_bits;
			return result.indices.Append(index);
		}
	}
	for (stduint index = 0; index < record->members.Count(); index++) {
		const FrontendCRecordMember& member = record->members.begin()[index];
		if (!member.is_anonymous_record) continue;
		FrontendCResolvedMember nested;
		if (!ResolveRecordMember(member.type, name, nested)) continue;
		result.member = nested.member;
		result.type = nested.type;
		if (member.type.IsConstObject()) {
			if (result.type.IsPointer())
				result.type.layers[0].qualifiers.is_const = true;
			else result.type.base_qualifiers.is_const = true;
		}
		result.offset_bits = member.offset_bits + nested.offset_bits;
		if (!result.indices.Append(index)) return false;
		for (stduint nested_index : nested.indices)
			if (!result.indices.Append(nested_index)) return false;
		return true;
	}
	return false;
}

bool FrontendCTypeInfo::ContainsFlexibleArray(const FrontendCType& type) const {
	for (stduint index = 0; index < type.layer_count; index++)
		if (type.layers[index].kind != FrontendCTypeLayerKind::Array) return false;
	const FrontendCRecord* record = GetRecord(type.record_id);
	if (!record || !record->members_prepared) return false;
	if (record->HasFlexibleArrayMember()) return true;
	// C99 6.7.2.1 also restricts unions recursively containing such a struct.
	if (record->is_union)
		for (const FrontendCRecordMember& member : record->members)
			if (ContainsFlexibleArray(member.type)) return true;
	return false;
}

stduint FrontendCTypeInfo::FindEnumInScope(
	const char* tag, const uni::Nnode* scope) const {
	if (!tag) return 0;
	for (stduint index = enums.Count(); index; index--) {
		const FrontendCEnum& enumeration = enums.begin()[index - 1];
		if (enumeration.has_tag && enumeration.scope == scope &&
			!StrCompare(enumeration.tag.reference(), tag)) return index;
	}
	return 0;
}

FrontendCTagReference FrontendCTypeInfo::FindTagInScope(
	const char* tag, const uni::Nnode* scope) const {
	FrontendCTagReference result;
	if (!tag) return result;
	stduint record_id = FindRecordInScope(tag, scope);
	stduint enum_id = FindEnumInScope(tag, scope);
	if (record_id) {
		const FrontendCRecord* record = GetRecord(record_id);
		result.kind = record && record->is_union ? FrontendCTagKind::Union :
			FrontendCTagKind::Structure;
		result.type_id = record_id;
	}
	else if (enum_id) {
		result.kind = FrontendCTagKind::Enumeration;
		result.type_id = enum_id;
	}
	return result;
}

FrontendCTagReference FrontendCTypeInfo::FindTag(
	const char* tag, const uni::Nnode* use) const {
	if (!tag) return FrontendCTagReference();
	const uni::Nnode* scope = EnclosingBlock(use);
	for (;;) {
		FrontendCTagReference result = FindTagInScope(tag, scope);
		if (result.kind != FrontendCTagKind::None) {
			const uni::Nnode* declaration = nullptr;
			if (result.kind == FrontendCTagKind::Enumeration) {
				const FrontendCEnum* enumeration = GetEnum(result.type_id);
				declaration = enumeration ? enumeration->tag_declaration : nullptr;
			}
			else {
				const FrontendCRecord* record = GetRecord(result.type_id);
				declaration = record ? record->tag_declaration : nullptr;
			}
			if (NodePrecedes(declaration, use, source_map)) return result;
		}
		if (!scope) break;
		scope = EnclosingBlock(ParentNode(scope));
	}
	return FrontendCTagReference();
}

stduint FrontendCTypeInfo::FindEnum(
	const char* tag, const uni::Nnode* use) const {
	FrontendCTagReference reference = FindTag(tag, use);
	return reference.kind == FrontendCTagKind::Enumeration ? reference.type_id : 0;
}

const FrontendCEnum* FrontendCTypeInfo::GetEnum(stduint enum_id) const {
	return enum_id && enum_id <= enums.Count() ?
		&enums.begin()[enum_id - 1] : nullptr;
}

FrontendCEnum* FrontendCTypeInfo::GetEnum(stduint enum_id) {
	return enum_id && enum_id <= enums.Count() ?
		&enums.begin()[enum_id - 1] : nullptr;
}

const FrontendCEnumerator* FrontendCTypeInfo::FindEnumerator(
	const char* name, const uni::Nnode* use) const {
	if (!name) return nullptr;
	const uni::Nnode* use_scope = EnclosingBlock(use);
	for (stduint enum_index = enums.Count(); enum_index; enum_index--) {
		const FrontendCEnum& enumeration = enums.begin()[enum_index - 1];
		if (!ScopeContains(enumeration.scope, use_scope)) continue;
		for (stduint item_index = enumeration.enumerators.Count(); item_index; item_index--) {
			const FrontendCEnumerator& enumerator =
				enumeration.enumerators.begin()[item_index - 1];
			if (!StrCompare(enumerator.name.reference(), name) &&
				NodePrecedes(enumerator.declaration, use, source_map)) {
				// A runtime object or parameter can hide an outer enumeration item. It must not become a constant merely because the spelling matches.
				for (const FrontendCOrdinaryName& ordinary : ordinary_names)
					if (ordinary.declaration != enumerator.declaration &&
						!StrCompare(ordinary.name.reference(), name) &&
						ScopeContains(enumeration.scope, ordinary.scope) &&
						ScopeContains(ordinary.scope, use_scope) &&
						NodePrecedes(ordinary.declaration, use, source_map) &&
						(ordinary.scope != enumeration.scope ||
						 !NodePrecedes(ordinary.declaration,
							enumerator.declaration, source_map)))
						return nullptr;
				return &enumerator;
			}
		}
	}
	return nullptr;
}

stduint FrontendCTypeInfo::SizeBits(const FrontendCType& type,
	const FrontendCTargetInfo& target) const {
	if (type.IsVaList()) return target.pointer_bits * 3;
	if (type.enum_id && type.is_incomplete && !type.StorageElementIsPointer())
		return 0;
	stduint bits = 0;
	bool complete = true;
	if (type.record_id) {
		const FrontendCRecord* record = GetRecord(type.record_id);
		if (!record || !record->complete) bits = 0;
		else bits = record->size_bits;
	}
	else {
		if (type.scalar_kind == FrontendCScalarKind::Float)
			bits = target.float_bits;
		else if (type.scalar_kind == FrontendCScalarKind::Double)
			bits = target.double_bits;
		else if (type.scalar_kind == FrontendCScalarKind::LongDouble)
			bits = target.long_double_bits;
		FrontendCIntegerRank rank = type.integer_rank;
		if (type.enum_id) {
			const FrontendCEnum* enumeration = GetEnum(type.enum_id);
			if (!enumeration || !enumeration->complete) {
				if (!type.StorageElementIsPointer()) return 0;
			}
			else rank = enumeration->integer_rank;
		}
		if (type.scalar_kind == FrontendCScalarKind::Integer) {
			switch (rank) {
			case FrontendCIntegerRank::Bool: bits = target.char_bits; break;
			case FrontendCIntegerRank::Char: bits = target.char_bits; break;
			case FrontendCIntegerRank::Short: bits = target.short_bits; break;
			case FrontendCIntegerRank::Int: bits = target.int_bits; break;
			case FrontendCIntegerRank::Long: bits = target.long_bits; break;
			case FrontendCIntegerRank::LongLong: bits = target.long_long_bits; break;
			}
		}
	}
	if (type.is_complex) bits *= 2;
	for (stduint index = type.layer_count; index; index--) {
		const FrontendCTypeLayer& layer = type.layers[index - 1];
		if (layer.kind == FrontendCTypeLayerKind::Pointer) {
			bits = target.pointer_bits;
			complete = true;
		}
		else if (layer.kind == FrontendCTypeLayerKind::Array) {
			if (layer.array_bound_kind != FrontendCArrayBoundKind::Constant)
				complete = false;
			else if (complete) bits *= layer.array_count;
		}
		else {
			bits = 0;
			complete = false;
		}
	}
	return complete ? bits : 0;
}

stduint FrontendCTypeInfo::AlignBits(const FrontendCType& type,
	const FrontendCTargetInfo& target) const {
	if (type.IsVaList()) return target.pointer_align_bits;
	for (stduint index = 0; index < type.layer_count; index++) {
		if (type.layers[index].kind == FrontendCTypeLayerKind::Pointer)
			return target.pointer_align_bits;
		if (type.layers[index].kind == FrontendCTypeLayerKind::Function) return 0;
	}
	if (type.enum_id && type.is_incomplete) return 0;
	if (type.record_id) {
		const FrontendCRecord* record = GetRecord(type.record_id);
		return record && record->complete ? record->align_bits : 0;
	}
	if (type.scalar_kind == FrontendCScalarKind::Float)
		return target.float_align_bits;
	if (type.scalar_kind == FrontendCScalarKind::Double)
		return target.double_align_bits;
	if (type.scalar_kind == FrontendCScalarKind::LongDouble)
		return target.long_double_align_bits;
	FrontendCIntegerRank rank = type.integer_rank;
	if (type.enum_id) {
		const FrontendCEnum* enumeration = GetEnum(type.enum_id);
		if (!enumeration || !enumeration->complete) return 0;
		rank = enumeration->integer_rank;
	}
	switch (rank) {
	case FrontendCIntegerRank::Bool: return target.char_align_bits;
	case FrontendCIntegerRank::Char: return target.char_align_bits;
	case FrontendCIntegerRank::Short: return target.short_align_bits;
	case FrontendCIntegerRank::Int: return target.int_align_bits;
	case FrontendCIntegerRank::Long: return target.long_align_bits;
	case FrontendCIntegerRank::LongLong: return target.long_long_align_bits;
	}
	return 0;
}

bool frontend_c_detail::Prepare(uni::Nchain& syntax_tree,
	const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
	FrontendCTypeInfo& type_info, FrontendCDebugInfo* debug_info) {
	for (uni::Nnode* node = syntax_tree.Root(); node;) {
		if (node->type == tok_statement) {
			uni::Nnode* next = node->next;
			if (IsEnumDefinition(node) || IsEnumForwardDeclaration(node)) {
				if (!PrepareEnumStatement(syntax_tree, node, nullptr, true,
					diagnostics, target, type_info)) return false;
				if (node->next &&
					node->next->type == ToToken(FrontendCToken::GlobalDeclaration))
					MarkPrefixKeywords(node->next->subf);
				node = next;
				continue;
			}
			if (IsRecordDeclaration(node)) {
				if (!PrepareRecordDeclaration(node, nullptr, diagnostics, type_info)) return false;
				node = next;
				continue;
			}
			if (IsRecordDefinition(node)) {
				if (!PrepareRecordDefinition(syntax_tree, node, nullptr, true,
					diagnostics, target, type_info)) return false;
				node = next;
				continue;
			}
			uni::Nnode* declaration = node->subf;
			NormalizeParenthesizedDeclarator(
				syntax_tree, declaration, type_info);
			node->subf = declaration;
			if (!node->subf || !IsDeclarationStart(node->subf, type_info)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"expected global declaration", node);
				return false;
			}
			if (!PrepareDeclaration(syntax_tree, node, diagnostics, target,
				type_info, true)) return false;
			MarkPrefixKeywords(node->subf);
			node = next;
			continue;
		}
		uni::Nnode* normalized_declaration = node;
		NormalizeParenthesizedDeclarator(
			syntax_tree, normalized_declaration, type_info);
		node = normalized_declaration;
		FrontendCStorageClass storage_class;
		bool inline_specifier;
		bool weak_specifier;
		stduint object_alignment;
		bool has_alignment_specifier;
		if (!ExtractStorageClass(syntax_tree, node, storage_class,
			inline_specifier, weak_specifier, object_alignment,
			has_alignment_specifier,
			diagnostics, target, type_info)) return false;
		if (weak_specifier && storage_class == FrontendCStorageClass::Static) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"_WEAK cannot be combined with static", node);
			return false;
		}
		if (has_alignment_specifier) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"alignment specifier cannot be used on a function",
				node);
			return false;
		}
		if (storage_class == FrontendCStorageClass::Register) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"function cannot have register storage class", node);
			return false;
		}
		FrontendCType return_type;
		if (!ParseTypeSpecifiers(syntax_tree, node, return_type, diagnostics,
			target, type_info)) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected function return type", node);
			return false;
		}
		uni::Nnode* body = node;
		while (body && body->type != tok_block) body = body->next;
		if (!body) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected function body", node);
			return false;
		}
		FrontendCType function_type = return_type;
		uni::Nnode* function = nullptr;
		if (!frontend_c_detail::PrepareDeclarator(syntax_tree, node,
			function_type, function, diagnostics, target, type_info, true, body) ||
			!function_type.IsFunction()) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected function definition", function ? function : node);
			return false;
		}
		if (inline_specifier && storage_class != FrontendCStorageClass::Static) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"inline function without static is not supported yet", function);
			return false;
		}
		return_type = function_type.RemoveOuterLayer();
		if (return_type.HasVariablyModifiedType()) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"function cannot return a variably modified type", function);
			return false;
		}
		const FrontendCFunctionType* signature = type_info.GetFunctionType(
			function_type.layers[0].function_type_id);
		if (!signature) return false;
		bool top_level_function = false;
		for (uni::Nnode* cursor = node; cursor && cursor != body;
			cursor = cursor->next)
			if (cursor == function) {
				top_level_function = true;
				break;
			}
		if (top_level_function) {
			while (node != function) node = syntax_tree.Remove(node);
		}
		else {
			uni::Nnode* normalized_function = syntax_tree.Append(
				StrHeap(function->addr), true, node);
			normalized_function->type = function->type;
			*normalized_function->GetTnodeField() = *function->GetTnodeField();
			if (function->subf)
				syntax_tree.Adopt(normalized_function,
					function->subf, function->subf->Tail());
			while (normalized_function->next != body)
				syntax_tree.Remove(normalized_function->next);
			function = normalized_function;
			node = function;
		}
		type_info.Add(function, return_type);
		type_info.AddStorage(function, storage_class, weak_specifier);
		if (!AddOrdinaryName(type_info, function->addr,
			function, nullptr, diagnostics)) return false;
		FrontendCFunctionDeclaration declaration;
		declaration.node = function;
		declaration.name = function->addr;
		declaration.return_type = return_type;
		declaration.parameter_types = signature->parameter_types;
		declaration.function_type_id = function_type.layers[0].function_type_id;
		declaration.is_variadic = signature->is_variadic;
		declaration.has_prototype = signature->has_prototype;
		declaration.is_definition = true;
		declaration.is_inline = inline_specifier;
		declaration.is_weak = weak_specifier;
		type_info.functions.Append(declaration);

		if (!body || body->type != tok_block) {
			diagnostics.Report(DiagnosticStage::Parser,
				"expected function body", body ? body : function);
			return false;
		}
		for (uni::Nnode* parameter = function->subf;
			parameter; parameter = parameter->next)
			if (parameter->type == ToToken(FrontendCToken::Parameter) &&
				!AddOrdinaryName(type_info, parameter->addr,
					parameter, body, diagnostics)) return false;

		function->type = ToToken(FrontendCToken::Function);
		if (!PrepareBlock(syntax_tree, body, diagnostics, target, type_info, debug_info)) return false;
		node = body->next;
	}
	return true;
}

namespace {

	void AppendEnumeratorNodes(uni::Nnode* node,
		uni::Vector<uni::Nnode*>& enumerators) {
		if (node && node->type == tok_func && node->addr &&
			!StrCompare(node->addr, "OP@COMMA")) {
			for (uni::Nnode* child = node->subf; child; child = child->next)
				AppendEnumeratorNodes(child, enumerators);
			return;
		}
		if (node) enumerators.Append(node);
	}

	unsigned IntegerRankBits(FrontendCIntegerRank rank,
		const FrontendCTargetInfo& target) {
		switch (rank) {
		case FrontendCIntegerRank::Bool: return 1;
		case FrontendCIntegerRank::Char: return target.char_bits;
		case FrontendCIntegerRank::Short: return target.short_bits;
		case FrontendCIntegerRank::Int: return target.int_bits;
		case FrontendCIntegerRank::Long: return target.long_bits;
		case FrontendCIntegerRank::LongLong: return target.long_long_bits;
		}
		return 0;
	}

	bool FitsSigned(stdsint value, unsigned bits) {
		if (!bits || bits > sizeof(stdsint) * 8) return false;
		if (bits == sizeof(stdsint) * 8) return true;
		stdsint minimum = -(stdsint)(stduint(1) << (bits - 1));
		stdsint maximum = (stdsint)((stduint(1) << (bits - 1)) - 1);
		return value >= minimum && value <= maximum;
	}

	bool FitsUnsigned(stdsint value, unsigned bits) {
		if (value < 0 || !bits || bits > sizeof(stduint) * 8) return false;
		if (bits == sizeof(stduint) * 8) return true;
		return (stduint)value <= ((stduint(1) << bits) - 1);
	}

	stdsint SignedMinimum() {
		return (stdsint)(stduint(1) << (sizeof(stdsint) * 8 - 1));
	}

	stdsint SignedMaximum() {
		return (stdsint)((stduint)-1 >> 1);
	}


	bool SelectEnumCompatibleType(stdsint minimum, stdsint maximum,
		const FrontendCTargetInfo& target, FrontendCIntegerRank& rank,
		bool& is_signed) {
		const FrontendCIntegerRank ranks[] = {
			FrontendCIntegerRank::Int,
			FrontendCIntegerRank::Long,
			FrontendCIntegerRank::LongLong
		};
		for (FrontendCIntegerRank candidate : ranks) {
			unsigned bits = IntegerRankBits(candidate, target);
			if (FitsSigned(minimum, bits) && FitsSigned(maximum, bits)) {
				rank = candidate;
				is_signed = true;
				return true;
			}
			if (minimum >= 0 && FitsUnsigned(maximum, bits)) {
				rank = candidate;
				is_signed = false;
				return true;
			}
		}
		return false;
	}

	bool EvaluateRawIntegerExpression(uni::Nnode*& node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		unsigned minimum_precedence, stdsint& value);

	// Declarations are prepared before general expression parsing, so array bounds
	// need a small constant-expression path over the still-flat token nodes.
	bool EvaluateRawIntegerPrimary(uni::Nnode*& node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		stdsint& value) {
		if (!node) return false;
		if (node->type == tok_symbol && node->addr &&
			(!StrCompare(node->addr, "+") || !StrCompare(node->addr, "-") ||
			 !StrCompare(node->addr, "!") || !StrCompare(node->addr, "~"))) {
			const char* operation = node->addr;
			node = node->next;
			if (!EvaluateRawIntegerPrimary(node, target, type_info, value)) return false;
			if (!StrCompare(operation, "-")) {
				if (value == SignedMinimum()) return false;
				value = -value;
			}
			else if (!StrCompare(operation, "!")) value = !value;
			else if (!StrCompare(operation, "~")) value = ~value;
			return true;
		}
		if (node->type == tok_func && node->addr &&
			!StrCompare(node->addr, "sizeof") && node->subf) {
			FrontendCType type;
			stduint bits = 0;
			if (!frontend_c_detail::ParseTypeName(
				node->subf, type, target, type_info) || type.IsVoid() ||
				type.IsFunction() || !(bits = type_info.SizeBits(type, target)) ||
				bits % target.char_bits) return false;
			value = bits / target.char_bits;
			node = node->next;
			return true;
		}
		if (node->type == tok_func && !node->addr && node->subf) {
			uni::Nnode* expression = node->subf;
			if (!EvaluateRawIntegerExpression(expression, target, type_info, 1, value) ||
				expression) return false;
			node = node->next;
			return true;
		}
		if (node->type == tok_number) {
			FrontendCType literal_type;
			if (!frontend_c_detail::ParseIntegerLiteral(
				node->addr, target, value, literal_type)) return false;
		}
		else if (node->type == ToToken(FrontendCToken::CharacterLiteral)) {
			if (!frontend_c_detail::ParseCharacterLiteral(node->addr, target, value))
				return false;
		}
		else if (node->type == tok_identy) {
			const FrontendCEnumerator* enumerator =
				type_info.FindEnumerator(node->addr, node);
			if (!enumerator) return false;
			value = enumerator->value;
		}
		else return false;
		node = node->next;
		return true;
	}

	unsigned RawIntegerOperatorPrecedence(const uni::Nnode* node) {
		if (!node || node->type != tok_symbol || !node->addr) return 0;
		if (!StrCompare(node->addr, "||")) return 1;
		if (!StrCompare(node->addr, "&&")) return 2;
		if (!StrCompare(node->addr, "|")) return 3;
		if (!StrCompare(node->addr, "^")) return 4;
		if (!StrCompare(node->addr, "&")) return 5;
		if (!StrCompare(node->addr, "==") || !StrCompare(node->addr, "!=")) return 6;
		if (!StrCompare(node->addr, "<") || !StrCompare(node->addr, "<=") ||
			!StrCompare(node->addr, ">") || !StrCompare(node->addr, ">=")) return 7;
		if (!StrCompare(node->addr, "<<") || !StrCompare(node->addr, ">>")) return 8;
		if (!StrCompare(node->addr, "+") || !StrCompare(node->addr, "-")) return 9;
		if (!StrCompare(node->addr, "*") || !StrCompare(node->addr, "/") ||
			!StrCompare(node->addr, "%")) return 10;
		return 0;
	}

	bool EvaluateRawIntegerExpression(uni::Nnode*& node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		unsigned minimum_precedence, stdsint& value) {
		if (!EvaluateRawIntegerPrimary(node, target, type_info, value)) return false;
		while (node) {
			unsigned precedence = RawIntegerOperatorPrecedence(node);
			if (precedence < minimum_precedence) break;
			const char* operation = node->addr;
			node = node->next;
			stdsint right;
			if (!EvaluateRawIntegerExpression(node, target, type_info,
				precedence + 1, right)) return false;
			stdsint result;
			if (!StrCompare(operation, "+")) {
				if (uni::IntegerAdd(value, right, &result)) return false;
			}
			else if (!StrCompare(operation, "-")) {
				if (uni::IntegerSub(value, right, &result)) return false;
			}
			else if (!StrCompare(operation, "*")) {
				if (uni::IntegerMul(value, right, &result)) return false;
			}
			else if (!StrCompare(operation, "/") || !StrCompare(operation, "%")) {
				if (!right || (value == SignedMinimum() && right == -1)) return false;
				result = !StrCompare(operation, "/") ? value / right : value % right;
			}
			else if (!StrCompare(operation, "<<") || !StrCompare(operation, ">>")) {
				if (right < 0 || right >= (stdsint)(sizeof(stdsint) * 8)) return false;
				if (!StrCompare(operation, "<<")) {
					if (value < 0 || value > (SignedMaximum() >> right)) return false;
					result = value << right;
				}
				else result = value >> right;
			}
			else if (!StrCompare(operation, "&")) result = value & right;
			else if (!StrCompare(operation, "^")) result = value ^ right;
			else if (!StrCompare(operation, "|")) result = value | right;
			else if (!StrCompare(operation, "==")) result = value == right;
			else if (!StrCompare(operation, "!=")) result = value != right;
			else if (!StrCompare(operation, "<")) result = value < right;
			else if (!StrCompare(operation, "<=")) result = value <= right;
			else if (!StrCompare(operation, ">")) result = value > right;
			else if (!StrCompare(operation, ">=")) result = value >= right;
			else if (!StrCompare(operation, "&&")) result = value && right;
			else result = value || right;
			value = result;
		}
		return true;
	}

	bool EvaluateEnumeratorValue(uni::Nnode* node,
		const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
		stdsint& value) {
		frontend_c_detail::NumericConstant constant;
		if (!frontend_c_detail::EvaluateNumericConstant(node, target, type_info,
			constant, nullptr, false) || !constant.type.IsInteger()) return false;
		// This legacy interface cannot represent unsigned values above INT64_MAX.
		if (!constant.type.is_signed && constant.bits > (uint64)SignedMaximum())
			return false;
		value = (stdsint)frontend_c_detail::SignedConstantValue(constant, target);
		return true;
	}

	bool EnumeratorExistsInScope(const FrontendCTypeInfo& type_info,
		const char* name, const uni::Nnode* scope) {
		for (const FrontendCEnum& enumeration : type_info.enums) {
			if (enumeration.scope != scope) continue;
			for (const FrontendCEnumerator& enumerator : enumeration.enumerators)
				if (!StrCompare(enumerator.name.reference(), name)) return true;
		}
		return false;
	}

	void ApplyEnumCompatibleType(FrontendCType& type,
		const FrontendCTypeInfo& type_info) {
		if (!type.enum_id) return;
		const FrontendCEnum* enumeration = type_info.GetEnum(type.enum_id);
		if (!enumeration || !enumeration->complete) return;
		type.integer_rank = enumeration->integer_rank;
		type.is_signed = enumeration->is_signed;
	}

}

bool frontend_c_detail::EvaluateIntegerConstant(uni::Nnode* node,
	const FrontendCTargetInfo& target, const FrontendCTypeInfo& type_info,
	stdsint& value) {
	if (node && !node->next &&
		EvaluateEnumeratorValue(node, target, type_info, value)) return true;
	uni::Nnode* expression = node;
	return EvaluateRawIntegerExpression(expression, target, type_info, 1, value) &&
		!expression;
}

namespace {
	bool FinalizeTypeArrayBounds(FrontendCType& type,
		const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
		const FrontendCTypeInfo& type_info) {
		for (stduint index = 0; index < type.layer_count; index++) {
			FrontendCTypeLayer& layer = type.layers[index];
			if (layer.kind != FrontendCTypeLayerKind::Array ||
				layer.array_bound_kind != FrontendCArrayBoundKind::Variable ||
				!layer.array_bound_expression) continue;
			// An unevaluated inner enum can still hide an already evaluated outer item.
			const uni::Nnode* scope = EnclosingBlock(layer.array_bound_expression);
			bool pending_enum = false;
			for (const FrontendCEnum& enumeration : type_info.enums)
				if (enumeration.body && !enumeration.complete &&
					ScopeContains(enumeration.scope, scope) &&
					NodePrecedes(enumeration.declaration,
						layer.array_bound_expression, type_info.source_map)) {
					pending_enum = true;
					break;
				}
			if (pending_enum) continue;
			stdsint count;
			if (!frontend_c_detail::EvaluateIntegerConstant(
				const_cast<uni::Nnode*>(layer.array_bound_expression),
				target, type_info, count)) continue;
			if (count <= 0) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"array size must be greater than zero",
					layer.array_bound_expression);
				return false;
			}
			layer.array_bound_kind = FrontendCArrayBoundKind::Constant;
			layer.array_count = (stduint)count;
			layer.array_bound_expression = nullptr;
		}
		return true;
	}
}

bool frontend_c_detail::FinalizeArrayBounds(
	const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
	FrontendCTypeInfo& type_info) {
	for (FrontendCTypedNode& node : type_info.nodes)
		if (!FinalizeTypeArrayBounds(node.type, diagnostics, target, type_info))
			return false;
	for (FrontendCObjectDeclarator& object : type_info.object_declarators)
		if (!FinalizeTypeArrayBounds(object.type, diagnostics, target, type_info))
			return false;
	for (FrontendCTypedef& alias : type_info.typedefs)
		if (!FinalizeTypeArrayBounds(alias.type, diagnostics, target, type_info))
			return false;
	for (FrontendCRecord& record : type_info.records)
		for (FrontendCRecordMember& member : record.members)
			if (!FinalizeTypeArrayBounds(member.type, diagnostics, target, type_info))
				return false;
	for (FrontendCFunctionType& function : type_info.function_types)
		for (FrontendCType& parameter : function.parameter_types)
			if (!FinalizeTypeArrayBounds(parameter, diagnostics, target, type_info))
				return false;
	for (FrontendCFunctionDeclaration& function : type_info.functions) {
		if (!FinalizeTypeArrayBounds(function.return_type, diagnostics, target, type_info))
			return false;
		for (FrontendCType& parameter : function.parameter_types)
			if (!FinalizeTypeArrayBounds(parameter, diagnostics, target, type_info))
				return false;
	}
	for (FrontendCArrayParameter& parameter : type_info.array_parameters) {
		if (!FinalizeTypeArrayBounds(parameter.declared_type,
			diagnostics, target, type_info)) return false;
	}
	return true;
}

bool frontend_c_detail::FinalizeRecordLayouts(
	const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
	FrontendCTypeInfo& type_info) {
	return LayoutRecords(true, diagnostics, target, type_info);
}

bool frontend_c_detail::FinalizeEnums(uni::Nchain& syntax_tree,
	const FrontendCDiagnostics& diagnostics, const FrontendCTargetInfo& target,
	FrontendCTypeInfo& type_info) {
	(void)syntax_tree;
	for (FrontendCEnum& enumeration : type_info.enums) {
		if (!enumeration.body) continue;
		uni::Nnode* statement = const_cast<uni::Nnode*>(enumeration.declaration);
		uni::Nnode* body = const_cast<uni::Nnode*>(enumeration.body);
		if (!body || body->type != tok_block || !body->subf) {
			diagnostics.Report(DiagnosticStage::Parser,
				"enum requires at least one enumerator", statement);
			return false;
		}
		uni::Vector<uni::Nnode*> nodes;
		for (uni::Nnode* node = body->subf; node; node = node->next)
			AppendEnumeratorNodes(node, nodes);
		// C99 permits one comma after the final enumerator.
		if (nodes.Count()) {
			uni::Nnode* tail = nodes.begin()[nodes.Count() - 1];
			if (tail && tail->type == tok_symbol && tail->addr &&
				!StrCompare(tail->addr, ",")) nodes.Remove(nodes.Count() - 1);
		}
		if (!nodes.Count()) {
			diagnostics.Report(DiagnosticStage::Parser,
				"enum requires at least one enumerator", statement);
			return false;
		}
		stdsint next_value = 0;
		stdsint minimum = 0;
		stdsint maximum = 0;
		for (stduint index = 0; index < nodes.Count(); index++) {
			uni::Nnode* node = nodes.begin()[index];
			uni::Nnode* name_node = node;
			uni::Nnode* value_node = nullptr;
			if (node->type == tok_func && node->addr &&
				!StrCompare(node->addr, "OP@ASSIGN")) {
				name_node = node->subf;
				value_node = name_node ? name_node->next : nullptr;
				if (!name_node || !value_node || value_node->next) name_node = nullptr;
			}
			if (!name_node || name_node->type != tok_identy || !name_node->addr) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid enum enumerator", node);
				return false;
			}
			if (EnumeratorExistsInScope(
				type_info, name_node->addr, enumeration.scope)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"redefinition of enumerator", name_node);
				return false;
			}
			if (FindOrdinaryNameInScope(
				type_info, name_node->addr, enumeration.scope)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"enumerator conflicts with ordinary identifier", name_node);
				return false;
			}
			for (const FrontendCTypedef& alias : type_info.typedefs)
				if (alias.scope == enumeration.scope &&
					!StrCompare(alias.name.reference(), name_node->addr)) {
					diagnostics.Report(DiagnosticStage::Semantic,
						"enumerator conflicts with typedef name", name_node);
					return false;
				}
			stdsint value = next_value;
			if (value_node && !frontend_c_detail::EvaluateIntegerConstant(
				value_node, target, type_info, value)) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"enum value must be an integer constant", value_node);
				return false;
			}
			FrontendCEnumerator enumerator;
			enumerator.name = name_node->addr;
			enumerator.value = value;
			// Earlier items can be referenced before the enclosing enum is complete.
			SelectEnumCompatibleType(value, value, target,
				enumerator.type.integer_rank, enumerator.type.is_signed);
			enumerator.declaration = name_node;
			enumeration.enumerators.Append(enumerator);
			FrontendCOrdinaryName ordinary;
			ordinary.name = name_node->addr;
			ordinary.declaration = name_node;
			ordinary.scope = enumeration.scope;
			type_info.ordinary_names.Append(ordinary);
			if (!index || value < minimum) minimum = value;
			if (!index || value > maximum) maximum = value;
			if (index + 1 < nodes.Count() && value == SignedMaximum()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"implicit enum value overflows the supported integer range", name_node);
				return false;
			}
			if (index + 1 < nodes.Count()) next_value = value + 1;
		}
		if (!SelectEnumCompatibleType(minimum, maximum, target,
			enumeration.integer_rank, enumeration.is_signed)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"enum values exceed the supported integer range", statement);
			return false;
		}
		enumeration.complete = true;
		FrontendCType compatible_type;
		compatible_type.integer_rank = enumeration.integer_rank;
		compatible_type.is_signed = enumeration.is_signed;
		for (FrontendCEnumerator& enumerator : enumeration.enumerators)
			enumerator.type = compatible_type;
		if (!LayoutRecords(false, diagnostics, target, type_info)) return false;
	}
	for (FrontendCTypedNode& typed_node : type_info.nodes)
		ApplyEnumCompatibleType(typed_node.type, type_info);
	for (FrontendCTypedef& alias : type_info.typedefs)
		ApplyEnumCompatibleType(alias.type, type_info);
	for (FrontendCObjectDeclarator& object : type_info.object_declarators)
		ApplyEnumCompatibleType(object.type, type_info);
	for (FrontendCRecord& record : type_info.records)
		for (FrontendCRecordMember& member : record.members)
			ApplyEnumCompatibleType(member.type, type_info);
	return true;
}

bool frontend_c_detail::Validate(uni::Nchain& syntax_tree,
	const FrontendCDiagnostics& diagnostics) {
	for (uni::Nnode* node = syntax_tree.Root(); node;) {
		if (node->type == ToToken(FrontendCToken::GlobalDeclaration) ||
			node->type == ToToken(FrontendCToken::FunctionDeclaration) ||
			node->type == ToToken(FrontendCToken::TypedefDeclaration) ||
			node->type == ToToken(FrontendCToken::RecordDeclaration) ||
			node->type == ToToken(FrontendCToken::RecordDefinition) ||
			node->type == ToToken(FrontendCToken::EnumDeclaration) ||
			node->type == ToToken(FrontendCToken::EnumDefinition)) {
			node = node->next;
			continue;
		}
		uni::Nnode* body = node->next;
		if (node->type != ToToken(FrontendCToken::Function) ||
			!body || body->type != tok_block ||
			!ValidateBlock(body, diagnostics)) return false;
		node = body->next;
	}
	return true;
}

}


