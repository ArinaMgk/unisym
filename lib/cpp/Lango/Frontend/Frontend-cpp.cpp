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

namespace uni::lango {

	bool FrontendCpp::Generate(IstreamTrait& input, clover::Module& module,
		const FrontendOptions& options) {
		(void)input;
		(void)module;
		Diagnostic diagnostic;
		diagnostic.stage = DiagnosticStage::Semantic;
		diagnostic.location.file = options.source_name ? options.source_name : "<input>";
		diagnostic.message = "C++ frontend is not available yet";
		(options.diagnostics ? options.diagnostics :
			&DefaultDiagnosticInterface())->Report(diagnostic);
		return false;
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
