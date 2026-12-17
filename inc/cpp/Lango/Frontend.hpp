// ASCII C++11 TAB4 LF
// Docutitle: Lango Frontend Interface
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

#ifndef UNISYM_LANGO_FRONTEND_HPP
#define UNISYM_LANGO_FRONTEND_HPP

#include "./CloverIR.hpp"
#include "./Diagnostic.hpp"
#include "./Target.hpp"

namespace uni::lango {

// Source-language policy for constructing a symbol's final linkage name.
enum class NameMangleStyle {
	None, // Preserve the source name, as used by C and assembly.
	Itanium // Use the Itanium C++ ABI name encoding.
};

// One opaque option passed through the compiler driver to a language frontend.
struct FrontendLanguageOption {
	uni::String name;
	uni::String value;
	bool has_value = false;
};

// Options shared by source-language frontends.
struct FrontendOptions {
	bool debug_source = false; // Retain source statements in generated Clover IR.
	const char* source_name = nullptr; // Path or synthetic name shown in diagnostics.
	DiagnosticInterface* diagnostics = nullptr; // Uses the default logger when null.
	const char* language_standard = nullptr; // Frontend-specific standard such as c99.
	TargetInfo target; // ABI sizes used while lowering source-language types.
	uni::Vector<uni::String> include_paths; // Ordered header search directories.
	uni::Vector<FrontendLanguageOption> language_options; // Options interpreted by one frontend.
};

// Common interface implemented by source-language Clover IR frontends.
class FrontendInterface {
public:
	virtual ~FrontendInterface() = default;

	// Parse one translation unit and generate its Soft, Hard, or Exec Clover module.
	virtual bool Generate(uni::IstreamTrait& input, clover::Module& module,
		const FrontendOptions& options = FrontendOptions()) = 0;
};

}

#endif
