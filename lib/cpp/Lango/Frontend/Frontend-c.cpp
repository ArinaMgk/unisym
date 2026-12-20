// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend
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

#include "../../../../inc/cpp/Lango/Frontend/Frontend-c.hpp"
#include "../../../../inc/cpp/Lango/Frontend/C/Frontend-c-internal.hpp"
#include "../../../../inc/cpp/Lango/Frontend/C/Frontend-c-preprocessor.hpp"

namespace uni::lango {

	bool FrontendCSupports(FrontendCStandard standard, FrontendCFeature feature) {
		static const FrontendCFeatureRequirement feature_map[] = {
			{ FrontendCFeature::AnonymousRecordMember, FrontendCStandard::C11 },
			{ FrontendCFeature::AlignmentSpecifier, FrontendCStandard::C11 }
		};
		for (const FrontendCFeatureRequirement& requirement : feature_map)
			if (requirement.feature == feature)
				return (unsigned)standard >= (unsigned)requirement.minimum_standard;
		return false;
	}

	namespace {
		void NormalizeCEllipsis(Dchain& tokens) {
			for (Dnode* node = tokens.Root(); node; node = node->next) {
				if (node->type == tok_symbol && node->addr &&
					!StrCompare(node->addr, "...")) {
					node->type = tok_symbol;
					continue;
				}
				Dnode* second = node->next;
				Dnode* third = second ? second->next : nullptr;
				if (node->type != tok_symbol || !node->addr || !second ||
					second->type != tok_symbol || !second->addr || !third ||
					third->type != tok_symbol || !third->addr ||
					StrCompare(node->addr, ".") || StrCompare(second->addr, ".") ||
					StrCompare(third->addr, ".")) continue;
				TnodeField* first_field = node->GetTnodeField();
				TnodeField* second_field = second->GetTnodeField();
				TnodeField* third_field = third->GetTnodeField();
				if (first_field->row != second_field->row ||
					first_field->row != third_field->row ||
					second_field->col != first_field->col + 1 ||
					third_field->col != second_field->col + 1) continue;
				srs(node->addr, StrHeap("..."));
				node->type = tok_symbol;
				tokens.Remove(second);
				tokens.Remove(third);
			}
		}

		void NormalizeCReturnKeyword(Dchain& tokens) {
			for (Dnode* node = tokens.Root(); node; node = node->next)
				if (node->type == tok_identy && node->addr &&
					!StrCompare(node->addr, "return"))
					node->type = ToToken(FrontendCToken::Return);
		}

		void MarkControlStatementBoundaries(uni::Nnode* node, bool mark) {
			for (; node; node = node->next) {
				if (mark && ((node->type == ToToken(FrontendCToken::Return) &&
					node->addr && !StrCompare(node->addr, "return")) ||
					node->type == ToToken(FrontendCToken::If) ||
					node->type == ToToken(FrontendCToken::Else) ||
					node->type == ToToken(FrontendCToken::While) ||
					node->type == ToToken(FrontendCToken::Do) ||
					node->type == ToToken(FrontendCToken::For) ||
					node->type == ToToken(FrontendCToken::Switch) ||
					node->type == ToToken(FrontendCToken::Case) ||
					node->type == ToToken(FrontendCToken::Default)))
					node->type = tok_symbol;
				else if (!mark && node->type == tok_symbol && node->addr) {
					if (!StrCompare(node->addr, "return"))
						node->type = ToToken(FrontendCToken::Return);
					else if (!StrCompare(node->addr, "if"))
						node->type = ToToken(FrontendCToken::If);
					else if (!StrCompare(node->addr, "else"))
						node->type = ToToken(FrontendCToken::Else);
					else if (!StrCompare(node->addr, "while"))
						node->type = ToToken(FrontendCToken::While);
					else if (!StrCompare(node->addr, "do"))
						node->type = ToToken(FrontendCToken::Do);
					else if (!StrCompare(node->addr, "for"))
						node->type = ToToken(FrontendCToken::For);
					else if (!StrCompare(node->addr, "switch"))
						node->type = ToToken(FrontendCToken::Switch);
					else if (!StrCompare(node->addr, "case"))
						node->type = ToToken(FrontendCToken::Case);
					else if (!StrCompare(node->addr, "default"))
						node->type = ToToken(FrontendCToken::Default);
				}
				if (node->subf) MarkControlStatementBoundaries(node->subf, mark);
			}
		}

		bool ResolveOptions(const FrontendOptions& options,
			const FrontendCDiagnostics& diagnostics, FrontendCTargetInfo& target,
			FrontendCStandard& standard) {
			standard = FrontendCLatestStandard;
			if (options.language_standard &&
				!StrCompare(options.language_standard, "c99"))
				standard = FrontendCStandard::C99;
			else if (options.language_standard &&
				!StrCompare(options.language_standard, "c11"))
				standard = FrontendCStandard::C11;
			else if (options.language_standard) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"unsupported C standard; supported standards: c99, c11");
				return false;
			}
			return frontend_c_detail::ResolveDataLayout(options, diagnostics, target);
		}
	}

	bool frontend_c_detail::ResolveDataLayout(const FrontendOptions& options,
		const FrontendCDiagnostics& diagnostics, FrontendCTargetInfo& target) {
		target = FrontendCTargetInfo::FromTarget(options.target);
		bool has_data_model = false;
		bool has_abi_model = false;
		CDataModel abi_model = target.data_model;
		if (target.abi.getByteCount()) {
			const char* abi = target.abi.reference();
			if (!StrCompare(abi, "ilp32") || !StrCompare(abi, "ilp32f") ||
				!StrCompare(abi, "ilp32d")) abi_model = CDataModel::ILP32;
			else if (!StrCompare(abi, "lp64") || !StrCompare(abi, "lp64f") ||
				!StrCompare(abi, "lp64d")) abi_model = CDataModel::LP64;
			else if (!StrCompare(abi, "llp64")) abi_model = CDataModel::LLP64;
			else {
				diagnostics.Report(DiagnosticStage::Semantic,
					"unsupported target ABI");
				return false;
			}
			if (options.target.machine_bits &&
				((abi_model == CDataModel::ILP32 && options.target.machine_bits != 32) ||
				(abi_model != CDataModel::ILP32 && options.target.machine_bits != 64))) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"-mabi is incompatible with -mbits");
				return false;
			}
			target = FrontendCTargetInfo::FromDataModel(abi_model);
			target.architecture = options.target.architecture;
			target.machine_bits = options.target.machine_bits ?
				options.target.machine_bits : (abi_model == CDataModel::ILP32 ? 32 : 64);
			target.instruction_set = options.target.instruction_set;
			target.abi = options.target.abi;
			target.char_bits = options.target.byte_bits;
			target.char_align_bits = options.target.byte_bits;
			has_abi_model = true;
		}
		if ((target.architecture == ArchitectureKind::ARM32 && target.machine_bits != 32) ||
			(target.architecture == ArchitectureKind::ARM64 && target.machine_bits != 64)) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"target ABI width is incompatible with -march");
			return false;
		}
		for (const FrontendLanguageOption& option : options.language_options) {
			if (StrCompare(option.name.reference(), "data-model")) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"unsupported frontend option");
				return false;
			}
			if (has_data_model) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"duplicate frontend option: data-model");
				return false;
			}
			if (!option.has_value || !option.value.getByteCount()) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"frontend option data-model requires a value");
				return false;
			}
			CDataModel data_model;
			if (!StrCompare(option.value.reference(), "ilp32"))
				data_model = CDataModel::ILP32;
			else if (!StrCompare(option.value.reference(), "lp64"))
				data_model = CDataModel::LP64;
			else if (!StrCompare(option.value.reference(), "llp64"))
				data_model = CDataModel::LLP64;
			else {
				diagnostics.Report(DiagnosticStage::Semantic,
					"unsupported data model; supported values: ilp32, lp64, llp64");
				return false;
			}
			if (options.target.machine_bits &&
				((data_model == CDataModel::ILP32 && options.target.machine_bits != 32) ||
				(data_model != CDataModel::ILP32 && options.target.machine_bits != 64))) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"-Fdata-model is incompatible with -mbits");
				return false;
			}
			if (has_abi_model && data_model != abi_model) {
				diagnostics.Report(DiagnosticStage::Semantic,
					"-Fdata-model conflicts with -mabi");
				return false;
			}
			ArchitectureKind architecture = target.architecture;
			unsigned machine_bits = target.machine_bits;
			uni::String instruction_set = target.instruction_set;
			uni::String abi = target.abi;
			target = FrontendCTargetInfo::FromDataModel(data_model);
			target.architecture = architecture;
			target.machine_bits = machine_bits;
			target.instruction_set = instruction_set;
			target.abi = abi;
			target.char_bits = options.target.byte_bits;
			target.char_align_bits = options.target.byte_bits;
			has_data_model = true;
		}
		if (target.int_bits != 32) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"unsupported target int width; supported width: 32");
			return false;
		}
		return true;
	}

	namespace {
		bool AnalyzeC(NestedParseUnit& parser, const FrontendCDiagnostics& diagnostics,
			const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
			FrontendCDebugInfo* debug_info) {
			Nchain& syntax_tree = *parser.GetNetwork();
			// C must retain single-item parentheses until type names are distinguished
			// from grouped expressions such as (identifier).
			if (!parser.ParseParen(syntax_tree.Root(), false, true)) {
				diagnostics.Report(DiagnosticStage::Parser,
					"unmatched or invalid delimiter", syntax_tree.Root());
				return false;
			}
			if (!frontend_c_detail::PreserveCompoundLiteralSyntax(syntax_tree))
				return false;
			parser.ParseStatements_CPL();
			if (!frontend_c_detail::Prepare(syntax_tree, diagnostics, target,
				type_info, debug_info)) return false;
			if (!frontend_c_detail::PrepareCompoundLiterals(
				syntax_tree, diagnostics, target, type_info)) return false;
			if (!parser.ParseOperator(syntax_tree.Root())) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid postfix operator expression", syntax_tree.Root());
				return false;
			}
			if (!frontend_c_detail::ParseCastOperators(
				syntax_tree, diagnostics, target, type_info)) return false;
			// Keep unbraced control statements separate from the expression that
			// follows them while the shared operator parser folds sibling tokens.
			MarkControlStatementBoundaries(syntax_tree.Root(), true);
			frontend_c_detail::ListPrefixOperators(
				*parser.TokenOperatorGroupChain);
			if (!parser.ParseOperator(syntax_tree.Root())) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid prefix or cast expression", syntax_tree.Root());
				return false;
			}
			if (!frontend_c_detail::ParseCallExpressions(syntax_tree)) return false;
			frontend_c_detail::ListBinaryOperators(
				*parser.TokenOperatorGroupChain);
			if (!parser.ParseOperator(syntax_tree.Root())) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid binary operator expression", syntax_tree.Root());
				return false;
			}
			if (!frontend_c_detail::ParseConditionalOperators(
				syntax_tree, diagnostics)) return false;
			frontend_c_detail::ListTrailingOperators(
				*parser.TokenOperatorGroupChain);
			if (!parser.ParseOperator(syntax_tree.Root())) {
				diagnostics.Report(DiagnosticStage::Parser,
					"invalid trailing operator expression", syntax_tree.Root());
				return false;
			}
			MarkControlStatementBoundaries(syntax_tree.Root(), false);
			if (!frontend_c_detail::FinalizeEnums(
				syntax_tree, diagnostics, target, type_info)) return false;
			if (!frontend_c_detail::FinalizeArrayBounds(
				diagnostics, target, type_info)) return false;
			if (!frontend_c_detail::FinalizeRecordLayouts(
				diagnostics, target, type_info)) return false;
			if (!frontend_c_detail::AnalyzeControlFlow(
				syntax_tree, diagnostics, type_info)) return false;
			return frontend_c_detail::Validate(syntax_tree, diagnostics);
		}

		bool ParseC(IstreamTrait& input, NodeChain& operators,
			NestedParseUnit*& syntax, const FrontendCDiagnostics& diagnostics,
			const FrontendCTargetInfo& target, FrontendCTypeInfo& type_info,
			FrontendCDebugInfo* debug_info,
			const uni::Vector<uni::String>& include_paths) {
			Dchain tokens;
			frontend_c_preprocessor::Preprocessor preprocessor(
				diagnostics, target, type_info.standard, include_paths);
			if (!preprocessor.Process(input, tokens)) return false;
			LinearParser::StringConcatenation(tokens);
			NormalizeCEllipsis(tokens);
			NormalizeCReturnKeyword(tokens);

			frontend_c_detail::ListPostfixOperators(operators);
			syntax = new NestedParseUnit(tokens, &operators, sizeof(mag_node_t));
			if (AnalyzeC(*syntax, diagnostics, target, type_info, debug_info)) return true;
			delete syntax;
			syntax = nullptr;
			return false;
		}

		void PrintNode(OstreamTrait& output, Nnode* node, stduint nest = 0) {
			for (; node; node = node->next) {
				for0(index, nest) output.OutFormat(index + 1 == _LIMIT ? "->" : "--");
				output.OutFormat("|%s|\n", node->addr ? node->addr : "(null)");
				if (node->subf) PrintNode(output, node->subf, nest + 1);
			}
		}

	}

	bool FrontendC::Generate(IstreamTrait& input, clover::Module& module,
		const FrontendOptions& options) {
		NodeChain operators(NodeHeapFreeSimple);
		NestedParseUnit* syntax = nullptr;
		FrontendCDiagnostics diagnostics;
		FrontendCSourceMap source_map;
		diagnostics.output = options.diagnostics ? options.diagnostics :
			&DefaultDiagnosticInterface();
		diagnostics.source_name = options.source_name ? options.source_name : "<input>";
		diagnostics.source_map = &source_map;
		FrontendCTargetInfo target;
		FrontendCStandard standard;
		if (!ResolveOptions(options, diagnostics, target, standard)) return false;
		FrontendCTypeInfo type_info;
		type_info.standard = standard;
		type_info.source_map = &source_map;
		FrontendCDebugInfo debug_info;
		FrontendCDebugInfo* requested_debug_info = options.debug_source ? &debug_info : nullptr;
		if (!ParseC(input, operators, syntax, diagnostics, target,
			type_info, requested_debug_info, options.include_paths)) return false;
		bool success = frontend_c_detail::Lower(
			*syntax->GetNetwork(), module, diagnostics, target,
			type_info, requested_debug_info);
		delete syntax;
		return success;
	}

	bool FrontendC::PrintAST(IstreamTrait& input, OstreamTrait& output,
		const FrontendOptions& options) {
		NodeChain operators(NodeHeapFreeSimple);
		NestedParseUnit* syntax = nullptr;
		FrontendCDiagnostics diagnostics;
		FrontendCSourceMap source_map;
		diagnostics.output = options.diagnostics ? options.diagnostics :
			&DefaultDiagnosticInterface();
		diagnostics.source_name = options.source_name ? options.source_name : "<input>";
		diagnostics.source_map = &source_map;
		FrontendCTargetInfo target;
		FrontendCStandard standard;
		if (!ResolveOptions(options, diagnostics, target, standard)) return false;
		FrontendCTypeInfo type_info;
		type_info.standard = standard;
		type_info.source_map = &source_map;
		if (!ParseC(input, operators, syntax, diagnostics, target,
			type_info, nullptr, options.include_paths)) return false;
		PrintNode(output, syntax->GetNetwork()->Root());
		delete syntax;
		return true;
	}

}

void uni::lango::FrontendCDiagnostics::Report(DiagnosticStage stage,
	const char* message, const uni::Nnode* node) const {
	if (!node) {
		Report(stage, message, source_id, 0, 0);
		return;
	}
	const uni::TnodeField* field =
		const_cast<uni::Nnode*>(node)->GetTnodeField();
	Report(stage, message, field->source_file, field->row, field->col);
}

void uni::lango::FrontendCDiagnostics::Report(DiagnosticStage stage,
	const char* message, stduint row, stduint column) const {
	Report(stage, message, source_id, row, column);
}

void uni::lango::FrontendCDiagnostics::Report(DiagnosticStage stage,
	const char* message, stduint source, stduint row, stduint column) const {
	Diagnostic diagnostic;
	diagnostic.stage = stage;
	diagnostic.message = message;
	diagnostic.location.file = source_name ? source_name : "<input>";
	if (source_map) {
		const uni::String* file = source_map->Find(source);
		if (file) diagnostic.location.file = *file;
	}
	diagnostic.location.row = row;
	diagnostic.location.column = column;
	(output ? output : &DefaultDiagnosticInterface())->Report(diagnostic);
	while (source && source_map && source <= source_map->sources.Count()) {
		const FrontendCSourceMap::Source& included =
			source_map->sources.begin()[source - 1];
		if (!included.parent || included.parent > source_map->sources.Count()) break;
		const FrontendCSourceMap::Source& parent =
			source_map->sources.begin()[included.parent - 1];
		Diagnostic note;
		note.level = DiagnosticLevel::Note;
		note.stage = stage;
		note.location.file = parent.file;
		note.location.row = included.include_row;
		note.location.column = included.include_column;
		note.message = "included from here";
		(output ? output : &DefaultDiagnosticInterface())->Report(note);
		source = included.parent;
	}
}
