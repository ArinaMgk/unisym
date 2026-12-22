// ASCII C++11 TAB4 LF
// Docutitle: Lango C++ Frontend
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

#include "../../../../inc/cpp/Lango/Frontend/Frontend-cpp.hpp"
#include "../../../../inc/cpp/Lango/Frontend/Cpp/Frontend-cpp-internal.hpp"

namespace uni::lango {

	bool FrontendCpp::Generate(IstreamTrait& input, clover::Module& module,
		const FrontendOptions& options) {
		FrontendCSourceMap source_map;
		FrontendCDiagnostics diagnostics;
		diagnostics.output = options.diagnostics ? options.diagnostics :
			&DefaultDiagnosticInterface();
		diagnostics.source_name = options.source_name ? options.source_name : "<input>";
		diagnostics.source_map = &source_map;

		FrontendCppStandard standard = FrontendCppLatestStandard;
		if (options.language_standard && !StrCompare(options.language_standard, "c++17"))
			standard = FrontendCppStandard::Cpp17;
		else if (options.language_standard) {
			diagnostics.Report(DiagnosticStage::Semantic,
				"unsupported C++ standard; supported standards: c++17");
			return false;
		}

		TargetInfo target = options.target;
		if (!target.pointer_bits) target.pointer_bits = target.register_bits;
		FrontendOptions layout_options = options;
		layout_options.target = target;
		FrontendCTargetInfo data_layout;
		if (!frontend_c_detail::ResolveDataLayout(layout_options, diagnostics, data_layout))
			return false;
		target.pointer_bits = data_layout.pointer_bits;
		target.machine_bits = data_layout.machine_bits;
		frontend_c_preprocessor::Preprocessor preprocessor(diagnostics,
			data_layout, FrontendCLatestStandard, options.include_paths,
			frontend_c_preprocessor::LanguageMode::Cpp, (stduint)standard);
		uni::Vector<frontend_c_preprocessor::Token> tokens;
		if (!preprocessor.Process(input, tokens)) return false;
		frontend_cpp_internal::Parser parser(diagnostics, target, data_layout, tokens);
		if (!parser.ParseTranslationUnit() || !parser.Lower()) return false;
		clover::Module& generated = parser.Generated();
		generated.ir_class = clover::IRClass::Soft;
		generated.target_bits = target.machine_bits;
		generated.target_instruction_set = target.instruction_set;
		generated.target_abi = target.abi;
		generated.pointer_bits = target.pointer_bits;
		switch (target.architecture) {
		case ArchitectureKind::X86: generated.target_arch = "x86"; break;
		case ArchitectureKind::RISCV: generated.target_arch = "riscv"; break;
		case ArchitectureKind::ARM32: generated.target_arch = "arm32"; break;
		case ArchitectureKind::ARM64: generated.target_arch = "arm64"; break;
		case ArchitectureKind::Unknown: break;
		}
		module = generated;
		return true;
	}

	bool FrontendCpp::PrintAST(IstreamTrait& input, OstreamTrait& output,
		const FrontendOptions& options) {
		(void)input;
		(void)output;
		Diagnostic diagnostic;
		diagnostic.stage = DiagnosticStage::Semantic;
		diagnostic.location.file = options.source_name ? options.source_name : "<input>";
		diagnostic.message = "C++ frontend is not available yet";
		(options.diagnostics ? options.diagnostics :
			&DefaultDiagnosticInterface())->Report(diagnostic);
		return false;
	}

}
