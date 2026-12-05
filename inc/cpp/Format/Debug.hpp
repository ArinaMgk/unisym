// ASCII C++11 TAB4 LF
// Docutitle: Debug Format Interface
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

#ifndef UNISYM_FORMAT_DEBUG_HPP
#define UNISYM_FORMAT_DEBUG_HPP

#include "../../c/stdinc.h"

namespace uni {

class HostFile;
class CodeendInterface;
class DebuginfoInterface;

struct DebugDirective {
	const char* name;
	const char* parameters;
	int32_t section;
	uint64_t offset;
};

struct DebugCodePosition {
	int32 section;
	uint64 offset;
};

struct DebugSectionInfo {
	int32 section;
	uint64 size;
	bool executable;
};

DebuginfoInterface& DebugInfoFor(CodeendInterface& codeend);
bool SelectDebugFormat(CodeendInterface& codeend, const char* name);
void ListDebugFormats(const CodeendInterface& codeend, HostFile* output);
void DisableDebugFormat(CodeendInterface& codeend);

enum class DebuginfoFeature : uint8 {
	SourceLines,
	CallFrame,
	Symbols,
	Types
};

enum class DebuginfoErrorCode : uint8 {
	None,
	InvalidConfiguration,
	InvalidDirective,
	InvalidState,
	InvalidLocation,
	UnsupportedOperation,
	OutputRejected
};

struct DebuginfoDiagnostic {
	DebuginfoErrorCode code;
	const char* message;
	int32 section;
	uint64 offset;
};

class DebuginfoInterface {
public:
	virtual ~DebuginfoInterface() = default;

	virtual bool Supports(DebuginfoFeature feature) const = 0;
	virtual const DebuginfoDiagnostic* getDiagnostic() const { return nullptr; }

	virtual bool
		Initialize(HostFile* output) = 0;
	// Symbol notifications may be ignored when the Symbols feature is unsupported.
	virtual void
		DefineSymbol(char* name, int32_t section, int64_t value, int binding, char* attributes) = 0;
	virtual void
		ProcessDirective(const DebugDirective& directive) = 0;
	virtual void
		setLine(const char* filename, int32_t line, int32_t section) = 0;
	virtual void
		setCodePosition(const DebugCodePosition& position) = 0;
	// Final section sizes are supplied before Finalize.
	virtual void
		setSection(const DebugSectionInfo& section) = 0;
	virtual bool
		Finalize() = 0;
};

}

#endif
