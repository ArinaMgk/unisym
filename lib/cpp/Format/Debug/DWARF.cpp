// ASCII C++ TAB4 CRLF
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

#include "../../../../inc/c/stdinc.h"
#include "../../../../inc/cpp/Format/Debug/DWARF.hpp"
#include "../../../../inc/c/strbuff.h"
#include "../../../../inc/c/uctype.h"
#include "../../../../inc/c/ustring.h"

namespace uni {

// DWARF 3, sections 6.2.4 and 6.4.1; Appendix F, Figure 80.
struct DwarfEncodingRules {
	uint16 InfoVersion;
	uint16 LineVersion;
	uint8 CieVersion;
	uint8 OpcodeBase;
	bool ReturnRegisterUsesUleb;
};

static bool ResolveEncodingRules(DwarfVersion version, DwarfEncodingRules& rules)
{
	switch (version) {
	case DwarfVersion::V2:
		rules = { 2, 2, 1, 10, false };
		return true;
	case DwarfVersion::V3:
		rules = { 3, 3, 3, 13, true };
		return true;
	default:
		return false;
	}
}

class DwarfDebuginfo::Implementation {
public:
	struct Event {
		Event* next;
		uint64 offset;
		uint32 cfa_offset;
	};

	struct Procedure {
		Procedure* next;
		int32 section;
		uint64 begin;
		uint64 end;
		Event* first;
		Event** tail;
		bool closed;
	};

	struct SourceFile {
		SourceFile* Next;
		char* Name;
		uint64 Index;
	};

	struct LineRow {
		LineRow* Next;
		uint64 Offset;
		uint64 File;
		int32 Line;
	};

	struct CodeSection {
		CodeSection* Next;
		DebugSectionInfo Info;
		bool Described;
		LineRow* Rows;
		LineRow* Last;
	};

	DwarfConfiguration Configuration;
	DwarfEncodingRules Rules;
	char* ModuleName;
	char* Producer;
	SourceFile* Files;
	SourceFile* LastFile;
	CodeSection* Sections;
	CodeSection* LastSection;
	uint64 FileCount;
	uint64 PendingFile;
	int32 PendingLine;
	DwarfOutputInterface* Output;
	Procedure* First;
	Procedure** Tail;
	Procedure* Current;
	bool Failed;
	DebuginfoDiagnostic Diagnostic {};

	Implementation(const DwarfConfiguration& configuration,
		DwarfOutputInterface& output)
		: Configuration(configuration), Rules {},
		ModuleName(StrHeap(configuration.module_name ? configuration.module_name : "")),
		Producer(StrHeap(configuration.producer ? configuration.producer : "")),
		Files(0), LastFile(0), Sections(0), LastSection(0), FileCount(0),
		PendingFile(0), PendingLine(0), Output(&output), First(0),
		Tail(&First), Current(0), Failed(false)
	{
	}

	~Implementation()
	{
		Reset();
		memf(ModuleName);
		memf(Producer);
	}

	void Reset()
	{
		while (First) {
			Procedure* procedure = First;
			First = procedure->next;
			while (procedure->first) {
				Event* event = procedure->first;
				procedure->first = event->next;
				delete event;
			}
			delete procedure;
		}
		while (Files) {
			SourceFile* file = Files;
			Files = file->Next;
			memf(file->Name);
			delete file;
		}
		while (Sections) {
			CodeSection* section = Sections;
			Sections = section->Next;
			while (section->Rows) {
				LineRow* row = section->Rows;
				section->Rows = row->Next;
				delete row;
			}
			delete section;
		}
		LastFile = 0;
		LastSection = 0;
		FileCount = PendingFile = 0;
		PendingLine = 0;
		Tail = &First;
		Current = 0;
		Failed = false;
		Diagnostic = {};
	}

	bool Fail(DebuginfoErrorCode code, const char* message,
		int32 section = -1, uint64 offset = 0)
	{
		if (Diagnostic.code == DebuginfoErrorCode::None)
			Diagnostic = { code, message, section, offset };
		Failed = true;
		return false;
	}

	bool SubmitReference(const DwarfReference& reference)
	{
		if (Output->SubmitReference(reference)) return true;
		return Fail(DebuginfoErrorCode::OutputRejected,
			"DWARF output rejected a reference",
			reference.first_location.section, reference.first_location.offset);
	}

	bool ParseOffset(const char* text, uint32& value)
	{
		while (ascii_isspace(*text)) ++text;
		if (!ascii_isdigit(*text)) return false;
		uint64 parsed = 0;
		while (ascii_isdigit(*text)) {
			parsed = parsed * 10 + (*text++ - '0');
			if (parsed > UINT32_MAX) return false;
		}
		while (ascii_isspace(*text)) ++text;
		if (*text) return false;
		value = static_cast<uint32>(parsed);
		return true;
	}

	void Send16(Strbuff* buffer, uint16 value)
	{
		if (Configuration.little_endian) {
			StrbuffSend8(buffer, static_cast<uint8>(value));
			StrbuffSend8(buffer, static_cast<uint8>(value >> 8));
		}
		else {
			StrbuffSend8(buffer, static_cast<uint8>(value >> 8));
			StrbuffSend8(buffer, static_cast<uint8>(value));
		}
	}

	void Send32(Strbuff* buffer, uint32 value)
	{
		for (unsigned index = 0; index < 4; ++index) {
			unsigned shift = Configuration.little_endian ? index * 8 :
				(3 - index) * 8;
			StrbuffSend8(buffer, static_cast<uint8>(value >> shift));
		}
	}

	void Send64(Strbuff* buffer, uint64 value)
	{
		for (unsigned index = 0; index < 8; ++index) {
			unsigned shift = Configuration.little_endian ? index * 8 :
				(7 - index) * 8;
			StrbuffSend8(buffer, static_cast<uint8>(value >> shift));
		}
	}

	void SendUleb128(Strbuff* buffer, uint64 value)
	{
		do {
			uint8 part = static_cast<uint8>(value & 0x7f);
			value >>= 7;
			StrbuffSend8(buffer, part | (value ? 0x80 : 0));
		} while (value);
	}

	void SendSleb128(Strbuff* buffer, int64 value)
	{
		bool more;
		do {
			uint8 part = static_cast<uint8>(value & 0x7f);
			bool negative = value < 0;
			uint64 remaining = static_cast<uint64>(value) >> 7;
			if (negative) remaining |= UINT64_MAX << 57;
			value = static_cast<int64>(remaining);
			more = !((value == 0 && !(part & 0x40)) ||
				(value == -1 && (part & 0x40)));
			StrbuffSend8(buffer, part | (more ? 0x80 : 0));
		} while (more);
	}

	void SendAddress(Strbuff* buffer, uint64 value)
	{
		if (Configuration.address_size == 4) Send32(buffer, static_cast<uint32>(value));
		else Send64(buffer, value);
	}

	uint64 FindFile(const char* filename)
	{
		for (SourceFile* file = Files; file; file = file->Next)
			if (!StrCompare(file->Name, filename)) return file->Index;
		SourceFile* file = new SourceFile { 0, StrHeap(filename), ++FileCount };
		if (LastFile) LastFile->Next = file;
		else Files = file;
		LastFile = file;
		return file->Index;
	}

	CodeSection* FindSection(int32 id)
	{
		for (CodeSection* section = Sections; section; section = section->Next)
			if (section->Info.section == id) return section;
		CodeSection* section = new CodeSection {};
		section->Info.section = id;
		if (LastSection) LastSection->Next = section;
		else Sections = section;
		LastSection = section;
		return section;
	}

	bool SubmitBuffer(DwarfSectionKind kind, Strbuff* buffer, bool initial_length,
		uint64 alignment = 1)
	{
		if (buffer->total_len > UINT32_MAX - 4) {
			StrbuffFree(buffer);
			return Fail(DebuginfoErrorCode::UnsupportedOperation,
				"DWARF section exceeds the supported 32-bit length");
		}
		Strbuff* complete = buffer;
		if (initial_length) {
			complete = StrbuffNew(1);
			Send32(complete, static_cast<uint32>(buffer->total_len));
			byte chunk[256];
			uint64 remaining = buffer->total_len;
			while (remaining) {
				uint64 count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
				StrbuffPop(buffer, chunk, count);
				StrbuffSend(complete, chunk, count);
				remaining -= count;
			}
			StrbuffFree(buffer);
		}
		byte* bytes = new byte[complete->total_len];
		DwarfSectionData section { kind, bytes, complete->total_len, alignment };
		StrbuffPop(complete, bytes, section.size);
		bool result = Output->SubmitSection(section);
		delete[] bytes;
		StrbuffFree(complete);
		return result || Fail(DebuginfoErrorCode::OutputRejected,
			"DWARF output rejected a section");
	}

	bool EmitCodeReference(DwarfSectionKind kind, Strbuff* body,
		DwarfCodeLocation first, DwarfReferenceKind reference_kind = DwarfReferenceKind::CodeAddress,
		DwarfCodeLocation second = {})
	{
		DwarfReference reference {};
		reference.source_section = kind;
		reference.source_offset = body->total_len + 4;
		reference.kind = reference_kind;
		reference.first_location = first;
		reference.second_location = second;
		reference.storage_bits = reference.value_bits = Configuration.address_size * 8;
		SendAddress(body, 0);
		return SubmitReference(reference);
	}

	bool EmitSectionReference(DwarfSectionKind source, Strbuff* body,
		DwarfSectionKind target)
	{
		DwarfReference reference {};
		reference.source_section = source;
		reference.source_offset = body->total_len + 4;
		reference.kind = DwarfReferenceKind::DebugSectionOffset;
		reference.target_section = target;
		reference.storage_bits = reference.value_bits = 32;
		Send32(body, 0);
		return SubmitReference(reference);
	}

	bool EmitLineAddress(Strbuff* body, DwarfCodeLocation location)
	{
		StrbuffSend8(body, DW_LNS_extended_op);
		SendUleb128(body, Configuration.address_size + 1);
		StrbuffSend8(body, DW_LNE_set_address);
		return EmitCodeReference(DwarfSectionKind::Line, body, location);
	}

	bool GenerateLines()
	{
		// DWARF 3, section 6.2: each code section has an independent sequence.
		Strbuff* prologue = StrbuffNew(1);
		StrbuffSend8(prologue, 1);
		StrbuffSend8(prologue, 1);
		StrbuffSend8(prologue, static_cast<uint8>(-5));
		StrbuffSend8(prologue, 14);
		StrbuffSend8(prologue, Rules.OpcodeBase);
		const uint8 lengths[] = { 0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1 };
		for (unsigned index = 0; index + 1 < Rules.OpcodeBase; ++index)
			StrbuffSend8(prologue, lengths[index]);
		StrbuffSend8(prologue, 0);
		for (SourceFile* file = Files; file; file = file->Next) {
			StrbuffSend(prologue, file->Name, StrLength(file->Name) + 1);
			SendUleb128(prologue, 0);
			SendUleb128(prologue, 0);
			SendUleb128(prologue, 0);
		}
		StrbuffSend8(prologue, 0);
		if (prologue->total_len > UINT32_MAX) {
			StrbuffFree(prologue);
			return Fail(DebuginfoErrorCode::UnsupportedOperation,
				"DWARF line prologue exceeds the supported 32-bit length");
		}
		Strbuff* body = StrbuffNew(1);
		Send16(body, Rules.LineVersion);
		Send32(body, static_cast<uint32>(prologue->total_len));
		byte* bytes = new byte[prologue->total_len];
		StrbuffPop(prologue, bytes, prologue->total_len);
		StrbuffSend(body, bytes, prologue->total_len);
		delete[] bytes;
		StrbuffFree(prologue);
		for (CodeSection* section = Sections; section; section = section->Next) {
			if (!section->Described || !section->Info.executable || !section->Info.size || !section->Rows) continue;
			uint64 file = 1;
			int64 line = 1;
			for (LineRow* row = section->Rows; row; row = row->Next) {
				if (row->Offset > section->Info.size) {
					StrbuffFree(body);
					return Fail(DebuginfoErrorCode::InvalidLocation,
						"DWARF line address exceeds the final section size",
						section->Info.section, row->Offset);
				}
				if (!EmitLineAddress(body, { section->Info.section, row->Offset })) {
					StrbuffFree(body);
					return false;
				}
				if (row->File != file) {
					StrbuffSend8(body, DW_LNS_set_file);
					SendUleb128(body, row->File);
					file = row->File;
				}
				if (row->Line != line) {
					StrbuffSend8(body, DW_LNS_advance_line);
					SendSleb128(body, static_cast<int64>(row->Line) - line);
					line = row->Line;
				}
				StrbuffSend8(body, DW_LNS_copy);
			}
			if (!EmitLineAddress(body, { section->Info.section, section->Info.size })) {
				StrbuffFree(body);
				return false;
			}
			StrbuffSend8(body, DW_LNS_extended_op);
			SendUleb128(body, 1);
			StrbuffSend8(body, DW_LNE_end_sequence);
		}
		return SubmitBuffer(DwarfSectionKind::Line, body, true);
	}

	bool GenerateInfo()
	{
		CodeSection* single = 0;
		unsigned ranges = 0;
		for (CodeSection* section = Sections; section; section = section->Next)
			if (section->Described && section->Info.executable && section->Info.size) {
				single = section;
				++ranges;
			}
		Strbuff* abbrev = StrbuffNew(1);
		SendUleb128(abbrev, 1);
		SendUleb128(abbrev, DW_TAG_compile_unit);
		StrbuffSend8(abbrev, 0);
		if (ranges == 1) {
			SendUleb128(abbrev, DW_AT_low_pc);
			SendUleb128(abbrev, DW_FORM_addr);
			SendUleb128(abbrev, DW_AT_high_pc);
			SendUleb128(abbrev, DW_FORM_addr);
		}
		SendUleb128(abbrev, DW_AT_stmt_list);
		SendUleb128(abbrev, DW_FORM_data4);
		SendUleb128(abbrev, DW_AT_name);
		SendUleb128(abbrev, DW_FORM_string);
		SendUleb128(abbrev, DW_AT_producer);
		SendUleb128(abbrev, DW_FORM_string);
		SendUleb128(abbrev, DW_AT_language);
		SendUleb128(abbrev, DW_FORM_data2);
		SendUleb128(abbrev, 0);
		SendUleb128(abbrev, 0);
		SendUleb128(abbrev, 0);
		if (!SubmitBuffer(DwarfSectionKind::Abbrev, abbrev, false)) return false;
		Strbuff* body = StrbuffNew(1);
		Send16(body, Rules.InfoVersion);
		if (!EmitSectionReference(DwarfSectionKind::Info, body, DwarfSectionKind::Abbrev)) {
			StrbuffFree(body);
			return false;
		}
		StrbuffSend8(body, Configuration.address_size);
		SendUleb128(body, 1);
		if (ranges == 1 &&
			(!EmitCodeReference(DwarfSectionKind::Info, body, { single->Info.section, 0 }) ||
			 !EmitCodeReference(DwarfSectionKind::Info, body, { single->Info.section, single->Info.size }))) {
			StrbuffFree(body);
			return false;
		}
		if (!EmitSectionReference(DwarfSectionKind::Info, body, DwarfSectionKind::Line)) {
			StrbuffFree(body);
			return false;
		}
		StrbuffSend(body, ModuleName, StrLength(ModuleName) + 1);
		StrbuffSend(body, Producer, StrLength(Producer) + 1);
		Send16(body, DW_LANG_Mips_Assembler);
		return SubmitBuffer(DwarfSectionKind::Info, body, true);
	}

	bool GenerateAranges()
	{
		// DWARF 3, section 6.1.2: the aranges format version remains 2.
		Strbuff* body = StrbuffNew(1);
		Send16(body, 2);
		if (!EmitSectionReference(DwarfSectionKind::Aranges, body, DwarfSectionKind::Info)) {
			StrbuffFree(body);
			return false;
		}
		StrbuffSend8(body, Configuration.address_size);
		StrbuffSend8(body, 0);
		while ((body->total_len + 4) % (Configuration.address_size * 2))
			StrbuffSend8(body, 0);
		for (CodeSection* section = Sections; section; section = section->Next) {
			if (!section->Described || !section->Info.executable || !section->Info.size) continue;
			DwarfCodeLocation begin { section->Info.section, 0 };
			DwarfCodeLocation end { section->Info.section, section->Info.size };
			if (!EmitCodeReference(DwarfSectionKind::Aranges, body, begin) ||
				!EmitCodeReference(DwarfSectionKind::Aranges, body, end,
					DwarfReferenceKind::AddressRange, begin)) {
				StrbuffFree(body);
				return false;
			}
		}
		SendAddress(body, 0);
		SendAddress(body, 0);
		return SubmitBuffer(DwarfSectionKind::Aranges, body, true);
	}

	bool Generate()
	{
		if (Configuration.source_debug) {
			for (CodeSection* section = Sections; section; section = section->Next)
				if (section->Rows && !section->Described)
					return Fail(DebuginfoErrorCode::InvalidLocation,
						"DWARF code section has no final size", section->Info.section);
			if (!Files) FindFile(ModuleName);
			if (!GenerateInfo() || !GenerateLines() || !GenerateAranges()) return false;
		}
		return GenerateFrame();
	}

	bool AddReference(uint64 source,
		DwarfReferenceKind kind, DwarfCodeLocation first,
		DwarfCodeLocation second, uint8 bits, uint8 value_bits)
	{
		DwarfReference reference {};
		reference.source_section = DwarfSectionKind::Frame;
		reference.source_offset = source;
		reference.kind = kind;
		reference.first_location = first;
		reference.second_location = second;
		reference.storage_bits = bits;
		reference.value_bits = value_bits;
		return SubmitReference(reference);
	}

	bool AppendRecord(Strbuff* frame, Strbuff* body)
	{
		uint64 alignment = Configuration.address_size;
		if (body->total_len > UINT32_MAX - alignment - 4 ||
			frame->total_len > UINT32_MAX - body->total_len - alignment - 4) {
			StrbuffFree(body);
			return Fail(DebuginfoErrorCode::UnsupportedOperation,
				"CFI record exceeds the supported 32-bit length");
		}
		while ((body->total_len + 4) % alignment)
			StrbuffSend8(body, 0);
		Send32(frame, static_cast<uint32>(body->total_len));
		uint8 bytes[256];
		uint64 length = body->total_len;
		while (length) {
			uint64 chunk = length < sizeof(bytes) ? length : sizeof(bytes);
			StrbuffPop(body, bytes, chunk);
			StrbuffSend(frame, bytes, chunk);
			length -= chunk;
		}
		StrbuffFree(body);
		return true;
	}

	bool EmitAdvance(Strbuff* body, uint64 record_start,
		int32 section, uint64 begin, uint64 end)
	{
		if (end < begin || end - begin > UINT32_MAX)
			return Fail(DebuginfoErrorCode::InvalidLocation,
				"CFI address advance exceeds the supported range", section, end);
		uint32 delta = static_cast<uint32>(end - begin);
		uint8 storage_bits;
		uint8 value_bits;
		uint64 source;
		if (delta <= 0x3f) {
			source = record_start + 4 + body->total_len;
			StrbuffSend8(body, DW_CFA_advance_loc | delta);
			storage_bits = 8;
			value_bits = 6;
		}
		else if (delta <= UINT8_MAX) {
			StrbuffSend8(body, DW_CFA_advance_loc1);
			source = record_start + 4 + body->total_len;
			StrbuffSend8(body, delta);
			storage_bits = value_bits = 8;
		}
		else if (delta <= UINT16_MAX) {
			StrbuffSend8(body, DW_CFA_advance_loc2);
			source = record_start + 4 + body->total_len;
			Send16(body, static_cast<uint16>(delta));
			storage_bits = value_bits = 16;
		}
		else {
			StrbuffSend8(body, DW_CFA_advance_loc4);
			source = record_start + 4 + body->total_len;
			Send32(body, delta);
			storage_bits = value_bits = 32;
		}
		DwarfCodeLocation first { section, end };
		DwarfCodeLocation second { section, begin };
		return AddReference(source,
			DwarfReferenceKind::AddressDifference,
			first, second, storage_bits, value_bits);
	}

	bool GenerateFrame()
	{
		if (!Configuration.address_size ||
			(Configuration.address_size != 4 && Configuration.address_size != 8))
			return false;
		if (!First) return true;
		Strbuff* frame = StrbuffNew(1);
		Strbuff* cie = StrbuffNew(1);
		Send32(cie, UINT32_MAX);
		StrbuffSend8(cie, Rules.CieVersion);
		StrbuffSend8(cie, 0);
		SendUleb128(cie, Configuration.code_alignment);
		SendSleb128(cie, Configuration.data_alignment);
		if (Rules.ReturnRegisterUsesUleb) SendUleb128(cie, Configuration.return_register);
		else StrbuffSend8(cie, static_cast<uint8>(Configuration.return_register));
		StrbuffSend8(cie, DW_CFA_def_cfa);
		SendUleb128(cie, Configuration.cfa_register);
		SendUleb128(cie, Configuration.initial_cfa_offset);
		if (!AppendRecord(frame, cie)) {
			StrbuffFree(frame);
			return false;
		}

		for (Procedure* procedure = First; procedure; procedure = procedure->next) {
			if (!procedure->closed) {
				StrbuffFree(frame);
				return Fail(DebuginfoErrorCode::InvalidState,
					"CFI procedure is missing cfi_endproc",
					procedure->section, procedure->begin);
			}
			uint64 record_start = frame->total_len;
			Strbuff* fde = StrbuffNew(1);
			Send32(fde, 0);
			uint64 address_offset = record_start + 4 + fde->total_len;
			if (Configuration.address_size == 4)
				Send32(fde, 0);
			else
				Send64(fde, 0);
			DwarfCodeLocation begin { procedure->section, procedure->begin };
			DwarfCodeLocation end { procedure->section, procedure->end };
			if (!AddReference(address_offset,
				DwarfReferenceKind::CodeAddress, begin, {},
				Configuration.address_size * 8,
				Configuration.address_size * 8)) {
				StrbuffFree(fde);
				StrbuffFree(frame);
				return false;
			}
			uint64 range_offset = record_start + 4 + fde->total_len;
			if (Configuration.address_size == 4)
				Send32(fde, 0);
			else
				Send64(fde, 0);
			if (!AddReference(range_offset,
				DwarfReferenceKind::AddressRange, end, begin,
				Configuration.address_size * 8,
				Configuration.address_size * 8)) {
				StrbuffFree(fde);
				StrbuffFree(frame);
				return false;
			}

			uint64 previous = procedure->begin;
			for (Event* event = procedure->first; event; event = event->next) {
				if (event->offset < previous || event->offset > procedure->end) {
					StrbuffFree(fde);
					StrbuffFree(frame);
					return Fail(DebuginfoErrorCode::InvalidLocation,
						"CFI event lies outside its procedure",
						procedure->section, event->offset);
				}
				if (event->offset != previous &&
					!EmitAdvance(fde, record_start, procedure->section,
						previous, event->offset)) {
					StrbuffFree(fde);
					StrbuffFree(frame);
					return false;
				}
				StrbuffSend8(fde, DW_CFA_def_cfa_offset);
				SendUleb128(fde, event->cfa_offset);
				previous = event->offset;
			}
			if (!AppendRecord(frame, fde)) {
				StrbuffFree(frame);
				return false;
			}
		}

		DwarfSectionData section {};
		section.kind = DwarfSectionKind::Frame;
		section.size = frame->total_len;
		section.alignment = Configuration.address_size;
		byte* bytes = new byte[section.size];
		StrbuffPop(frame, bytes, section.size);
		section.data = bytes;
		bool submitted = Output->SubmitSection(section);
		delete[] bytes;
		StrbuffFree(frame);
		return submitted || Fail(DebuginfoErrorCode::OutputRejected,
			"DWARF output rejected the call frame section");
	}
};

DwarfDebuginfo::DwarfDebuginfo(const DwarfConfiguration& configuration,
	DwarfOutputInterface& output)
	: State(new Implementation(configuration, output))
{
}

DwarfDebuginfo::~DwarfDebuginfo()
{
	delete State;
}

bool DwarfDebuginfo::Supports(DebuginfoFeature feature) const
{
	return feature == DebuginfoFeature::SourceLines ||
		feature == DebuginfoFeature::CallFrame;
}

const DebuginfoDiagnostic* DwarfDebuginfo::getDiagnostic() const
{
	return State->Diagnostic.code == DebuginfoErrorCode::None ? nullptr : &State->Diagnostic;
}

bool DwarfDebuginfo::Initialize(HostFile*)
{
	State->Reset();
	if (!ResolveEncodingRules(State->Configuration.version, State->Rules))
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration, "unsupported DWARF version");
	if (State->Configuration.address_size != 4 && State->Configuration.address_size != 8)
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration, "unsupported DWARF address size");
	if (State->Configuration.offset_size != 4)
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration, "unsupported DWARF offset size");
	if (State->Configuration.code_alignment != 1)
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration, "unsupported CFI code alignment");
	if (State->Configuration.source_debug && !*State->ModuleName)
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration, "DWARF module name is missing");
	if (!State->Rules.ReturnRegisterUsesUleb && State->Configuration.return_register > 255)
		return State->Fail(DebuginfoErrorCode::InvalidConfiguration,
			"CFI return register does not fit the version 1 CIE");
	return true;
}

void DwarfDebuginfo::DefineSymbol(char*, int32, int64, int, char*)
{
}

void DwarfDebuginfo::ProcessDirective(const DebugDirective& directive)
{
	if (State->Failed) return;
	if (!directive.name || !directive.parameters) {
		State->Fail(DebuginfoErrorCode::InvalidDirective, "invalid debug directive",
			directive.section, directive.offset);
		return;
	}
	bool start = !StrCompareInsensitive(directive.name, "cfi_startproc");
	bool finish = !StrCompareInsensitive(directive.name, "cfi_endproc");
	if (start || finish) {
		const char* parameter = directive.parameters;
		while (ascii_isspace(*parameter)) ++parameter;
		if (*parameter) {
			State->Fail(DebuginfoErrorCode::InvalidDirective,
				"CFI procedure directive does not accept parameters", directive.section, directive.offset);
			return;
		}
	}
	if (start) {
		if (State->Current && !State->Current->closed) {
			State->Fail(DebuginfoErrorCode::InvalidState,
				"cfi_startproc inside an open procedure", directive.section, directive.offset);
			return;
		}
		Implementation::Procedure* procedure = new Implementation::Procedure;
		procedure->next = 0;
		procedure->section = directive.section;
		procedure->begin = procedure->end = directive.offset;
		procedure->first = 0;
		procedure->tail = &procedure->first;
		procedure->closed = false;
		*State->Tail = procedure;
		State->Tail = &procedure->next;
		State->Current = procedure;
		return;
	}
	bool cfa = !StrCompareInsensitive(directive.name, "cfi_def_cfa_offset");
	if (cfa || finish) {
		if (!State->Current || State->Current->closed) {
			State->Fail(DebuginfoErrorCode::InvalidState,
				"CFI directive requires an open procedure", directive.section, directive.offset);
			return;
		}
		if (directive.section != State->Current->section ||
			directive.offset < State->Current->begin ||
			(State->Current->first && directive.offset <
				State->Current->end)) {
			State->Fail(DebuginfoErrorCode::InvalidLocation,
				"CFI address moved backwards or changed section", directive.section, directive.offset);
			return;
		}
		if (cfa) {
			uint32 cfa_offset;
			if (!State->ParseOffset(directive.parameters, cfa_offset)) {
				State->Fail(DebuginfoErrorCode::InvalidDirective,
					"invalid cfi_def_cfa_offset parameter", directive.section, directive.offset);
				return;
			}
			Implementation::Event* event = new Implementation::Event {
				0, directive.offset, cfa_offset
			};
			*State->Current->tail = event;
			State->Current->tail = &event->next;
			State->Current->end = directive.offset;
			return;
		}
		State->Current->end = directive.offset;
		State->Current->closed = true;
		State->Current = 0;
		return;
	}
	if (!StrCompareNInsensitive(directive.name, "cfi_", 4))
		State->Fail(DebuginfoErrorCode::UnsupportedOperation,
			"unsupported CFI directive", directive.section, directive.offset);
}

void DwarfDebuginfo::setLine(const char* filename, int32 line, int32)
{
	if (!State->Configuration.source_debug || !filename || !*filename || line <= 0) return;
	State->PendingFile = State->FindFile(filename);
	State->PendingLine = line;
}

void DwarfDebuginfo::setCodePosition(const DebugCodePosition& position)
{
	if (!State->Configuration.source_debug || !State->PendingFile) return;
	Implementation::CodeSection* section = State->FindSection(position.section);
	if (section->Last) {
		if (position.offset < section->Last->Offset) {
			State->Fail(DebuginfoErrorCode::InvalidLocation,
				"DWARF source address moved backwards", position.section, position.offset);
			return;
		}
		if (section->Last->File == State->PendingFile &&
			section->Last->Line == State->PendingLine) return;
	}
	Implementation::LineRow* row = new Implementation::LineRow {
		0, position.offset, State->PendingFile, State->PendingLine
	};
	if (section->Last) section->Last->Next = row;
	else section->Rows = row;
	section->Last = row;
}

void DwarfDebuginfo::setSection(const DebugSectionInfo& info)
{
	Implementation::CodeSection* section = State->FindSection(info.section);
	section->Info = info;
	section->Described = true;
}

bool DwarfDebuginfo::Finalize()
{
	if (State->Failed) return false;
	if (State->Generate()) return true;
	if (!State->Failed)
		State->Fail(DebuginfoErrorCode::InvalidState, "DWARF generation failed");
	return false;
}

}
