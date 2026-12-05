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

// DWARF 4, sections 7.5, 7.7 and 7.8: encodings (verified against LLVM Dwarf.def).

enum DwarfTag : uint16 {
	DW_TAG_array_type = 0x0001,
	DW_TAG_class_type = 0x0002,
	DW_TAG_enumeration_type = 0x0004,
	DW_TAG_formal_parameter = 0x0005,
	DW_TAG_member = 0x000d,
	DW_TAG_pointer_type = 0x000f,
	DW_TAG_reference_type = 0x0010,
	DW_TAG_compile_unit = 0x0011,
	DW_TAG_structure_type = 0x0013,
	DW_TAG_subroutine_type = 0x0015,
	DW_TAG_typedef = 0x0016,
	DW_TAG_union_type = 0x0017,
	DW_TAG_subrange_type = 0x0021,
	DW_TAG_base_type = 0x0024,
	DW_TAG_const_type = 0x0026,
	DW_TAG_enumerator = 0x0028,
	DW_TAG_subprogram = 0x002e,
	DW_TAG_variable = 0x0034,
	DW_TAG_volatile_type = 0x0035,
	DW_TAG_restrict_type = 0x0037,
	DW_TAG_namespace = 0x0039,
	DW_TAG_unspecified_type = 0x003b,
	DW_TAG_rvalue_reference_type = 0x0042
};

enum DwarfAttribute : uint16 {
	DW_AT_sibling = 0x01,
	DW_AT_location = 0x02,
	DW_AT_name = 0x03,
	DW_AT_byte_size = 0x0b,
	DW_AT_bit_offset = 0x0c,
	DW_AT_bit_size = 0x0d,
	DW_AT_stmt_list = 0x10,
	DW_AT_low_pc = 0x11,
	DW_AT_high_pc = 0x12,
	DW_AT_language = 0x13,
	DW_AT_lower_bound = 0x22,
	DW_AT_producer = 0x25,
	DW_AT_upper_bound = 0x2f,
	DW_AT_abstract_origin = 0x31,
	DW_AT_count = 0x37,
	DW_AT_data_member_location = 0x38,
	DW_AT_declaration = 0x3c,
	DW_AT_encoding = 0x3e,
	DW_AT_external = 0x3f,
	DW_AT_specification = 0x47,
	DW_AT_type = 0x49,
	DW_AT_frame_base = 0x40,
	DW_AT_data_bit_offset = 0x6b
};

enum DwarfForm : uint8 {
	DW_FORM_addr = 0x01,
	DW_FORM_block2 = 0x03,
	DW_FORM_block4 = 0x04,
	DW_FORM_data2 = 0x05,
	DW_FORM_data4 = 0x06,
	DW_FORM_data8 = 0x07,
	DW_FORM_string = 0x08,
	DW_FORM_block = 0x09,
	DW_FORM_block1 = 0x0a,
	DW_FORM_data1 = 0x0b,
	DW_FORM_flag = 0x0c,
	DW_FORM_sdata = 0x0d,
	DW_FORM_strp = 0x0e,
	DW_FORM_udata = 0x0f,
	DW_FORM_ref_addr = 0x10,
	DW_FORM_ref1 = 0x11,
	DW_FORM_ref2 = 0x12,
	DW_FORM_ref4 = 0x13,
	DW_FORM_ref8 = 0x14,
	DW_FORM_ref_udata = 0x15,
	DW_FORM_indirect = 0x16,
	DW_FORM_sec_offset = 0x17,
	DW_FORM_exprloc = 0x18,
	DW_FORM_flag_present = 0x19,
	DW_FORM_ref_sig8 = 0x20
};

enum DwarfOperation : uint8 {
	DW_OP_addr = 0x03,
	DW_OP_constu = 0x10,
	DW_OP_consts = 0x11,
	DW_OP_plus = 0x22,
	DW_OP_plus_uconst = 0x23,
	DW_OP_lit0 = 0x30,
	DW_OP_lit31 = 0x4f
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
	Loc,
	Str,
	Types,
	Count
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

// Reading uses ordinary DWARF 2--4 information units; generation remains DWARF 2/3.
enum class DwarfReadResult : uint8 {
	Success, End, Error
};

enum class DwarfLookupResult : uint8 {
	Success, Absent, Unsupported, Error
};

enum class DwarfReadError : uint8 {
	None, InvalidInput, UnsupportedVersion, UnsupportedEncoding,
	TruncatedData, InvalidData, Overflow, LimitExceeded
};

struct DwarfReadDiagnostic {
	DwarfReadError code;
	DwarfSectionKind section;
	uint64 offset;
	const char* message;
};

struct DwarfInputSection {
	const byte* data;
	uint64 size;
};

class DwarfInputInterface {
public:
	virtual ~DwarfInputInterface() = default;
	/* Views remain valid until reinitialization or destruction.
	   The provider handles container decoding, decompression and relocations. */
	virtual DwarfLookupResult GetSection(DwarfSectionKind kind,
		DwarfInputSection& section) = 0;
};

struct DwarfReadConfiguration {
	bool little_endian = true;
	uint32 maximum_depth = 256;
	uint32 maximum_abbreviations = 65536;
	uint32 maximum_attributes = 4096;
};

struct DwarfUnit {
	uint64 offset;
	uint64 end_offset;
	uint64 entries_offset;
	uint64 abbreviation_offset;
	uint16 version;
	uint8 address_size;
	uint8 offset_size;
};

struct DwarfDie {
	uint64 offset;
	uint64 unit_offset;
	uint64 parent_offset;
	uint64 attributes_offset;
	uint64 abbreviation;
	uint64 tag;
	uint32 depth;
	bool has_children;
};

enum class DwarfValueKind : uint8 {
	Unsigned, Signed, Address, String, Block, Reference,
	SectionOffset, Flag, Signature
};

struct DwarfValue {
	uint64 form;
	DwarfValueKind kind;
	uint64 unsigned_value;
	int64 signed_value;
	// String and block views borrow the input storage; size excludes a string's NUL.
	const byte* data;
	uint64 size;
};

class DwarfReader {
public:
	DwarfReader();
	~DwarfReader();
	DwarfReader(const DwarfReader&) = delete;
	DwarfReader& operator=(const DwarfReader&) = delete;

	bool Initialize(DwarfInputInterface& input,
		const DwarfReadConfiguration& configuration = DwarfReadConfiguration());
	const DwarfReadDiagnostic& getDiagnostic() const;
	// Finish NextDie before advancing to the next unit, so malformed trees are detected.
	DwarfReadResult NextUnit(DwarfUnit& unit);
	DwarfReadResult NextDie(DwarfDie& die);
	/* DIE handles remain queryable across subsequent units. Queries preserve
	   traversal cursors; missing or unsupported values are not reader errors. */
	DwarfLookupResult ReadAttribute(const DwarfDie& die, uint64 attribute,
		DwarfValue& value);
	DwarfLookupResult ReadUnsigned(const DwarfDie& die, uint64 attribute,
		uint64& value);
	DwarfLookupResult ReadSigned(const DwarfDie& die, uint64 attribute,
		int64& value);
	DwarfLookupResult ReadString(const DwarfDie& die, uint64 attribute,
		const char*& value);
	// Returns a section-global .debug_info offset, never a CU-relative offset.
	DwarfLookupResult ReadReference(const DwarfDie& die, uint64 attribute,
		uint64& offset);
	DwarfLookupResult ReadMemberOffset(const DwarfDie& die, uint64& offset);
	// Only a complete direct-address expression, or a list of identical addresses, succeeds.
	DwarfLookupResult ReadStaticAddress(const DwarfDie& die, uint64& address);

private:
	class Implementation;
	Implementation* State;
};

}

#endif // _INCX_DWARF
