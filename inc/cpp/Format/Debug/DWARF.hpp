// ASCII C/C++ TAB4 CRLF
// Docutitle: [Format.Debug] DWARF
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

#ifndef _INCX_DWARF
#define _INCX_DWARF

#include "../../../c/stdinc.h"
#include "../Debug.hpp"

namespace uni {

// DWARF 3, chapter 7: debugging information encodings.

enum DwarfTag : uint16 {
	DW_TAG_compile_unit = 0x11,
	DW_TAG_subprogram = 0x2e
};

enum DwarfAttribute : uint16 {
	DW_AT_name = 0x03,
	DW_AT_stmt_list = 0x10,
	DW_AT_low_pc = 0x11,
	DW_AT_high_pc = 0x12,
	DW_AT_language = 0x13,
	DW_AT_producer = 0x25,
	DW_AT_frame_base = 0x40
};

enum DwarfForm : uint8 {
	DW_FORM_addr = 0x01,
	DW_FORM_data2 = 0x05,
	DW_FORM_data4 = 0x06,
	DW_FORM_string = 0x08
};

enum DwarfLineOpcode : uint8 {
	DW_LNS_copy = 1,
	DW_LNS_extended_op = 0,
	DW_LNS_advance_pc = 2,
	DW_LNS_advance_line = 3,
	DW_LNS_set_file = 4
};

enum DwarfLineExtendedOpcode : uint8 {
	DW_LNE_end_sequence = 1,
	DW_LNE_set_address = 2,
	DW_LNE_define_file = 3
};

enum DwarfCallFrameOpcode : uint8 {
	DW_CFA_advance_loc = 0x40,
	DW_CFA_advance_loc1 = 0x02,
	DW_CFA_advance_loc2 = 0x03,
	DW_CFA_advance_loc4 = 0x04,
	DW_CFA_def_cfa = 0x0c,
	DW_CFA_def_cfa_offset = 0x0e
};

enum DwarfLanguage : uint16 {
	DW_LANG_Mips_Assembler = 0x8001
};

enum class DwarfVersion : uint8 {
	V2 = 2,
	V3 = 3
};

constexpr DwarfVersion DefaultDwarfVersion = DwarfVersion::V3;

enum class DwarfSectionKind : uint8 {
	Aranges,
	Pubnames,
	Info,
	Abbrev,
	Line,
	Frame,
	Loc
};

struct DwarfConfiguration {
	DwarfVersion version;
	uint8 address_size;
	uint8 offset_size;
	bool little_endian;
	uint64 code_alignment;
	int64 data_alignment;
	uint64 return_register;
	uint64 cfa_register;
	uint64 initial_cfa_offset;
	// Explicit CFI directives remain active without source debug information.
	bool source_debug;
	const char* module_name;
	const char* producer;
};

struct DwarfSectionData {
	DwarfSectionKind kind;
	const byte* data;
	uint64 size;
	uint64 alignment;
};

struct DwarfCodeLocation {
	int32 section;
	uint64 offset;
};

enum class DwarfReferenceKind : uint8 {
	CodeAddress,
	AddressDifference,
	AddressRange,
	DebugSectionOffset
};

struct DwarfReference {
	DwarfSectionKind source_section;
	uint64 source_offset;
	DwarfReferenceKind kind;
	DwarfCodeLocation first_location;
	DwarfCodeLocation second_location;
	DwarfSectionKind target_section;
	uint64 target_offset;
	uint8 storage_bits;
	uint8 value_bits;
	uint8 bit_offset;
	int64 addend;
};

class DwarfOutputInterface {
public:
	virtual ~DwarfOutputInterface() = default;
	// The receiver copies section bytes before returning.
	virtual bool SubmitSection(const DwarfSectionData& section) = 0;
	// The receiver maps semantic references to target-specific relocations.
	virtual bool SubmitReference(const DwarfReference& reference) = 0;
};

class DwarfDebuginfo final : public DebuginfoInterface {
public:
	DwarfDebuginfo(const DwarfConfiguration& configuration,
		DwarfOutputInterface& output);
	~DwarfDebuginfo() override;

	DwarfDebuginfo(const DwarfDebuginfo&) = delete;
	DwarfDebuginfo& operator=(const DwarfDebuginfo&) = delete;

	bool Supports(DebuginfoFeature feature) const override;
	const DebuginfoDiagnostic* getDiagnostic() const override;
	bool Initialize(HostFile* output) override;
	void DefineSymbol(char* name, int32 section, int64 value,
		int binding, char* attributes) override;
	void ProcessDirective(const DebugDirective& directive) override;
	void setLine(const char* filename, int32 line,
		int32 section) override;
	void setCodePosition(const DebugCodePosition& position) override;
	void setSection(const DebugSectionInfo& section) override;
	bool Finalize() override;

private:
	class Implementation;
	Implementation* State;
};

}

#endif // _INCX_DWARF
