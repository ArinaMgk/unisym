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

// DWARF 4, sections 7.2, 7.4, 7.5 and 7.7; appendix C (LEB128).
class DwarfReader::Implementation {
public:
	struct AttributeSpecification {
		uint64 Name;
		uint64 Form;
	};
	struct Abbreviation {
		uint64 Code;
		uint64 Tag;
		bool Children;
		AttributeSpecification* Attributes;
		uint32 Count;
	};
	struct AbbreviationTable {
		uint64 Offset;
		Abbreviation** Entries;
		stduint Capacity;
		uint32 Count;
		AbbreviationTable* Next;
	};
	struct UnitRecord {
		DwarfUnit Unit;
		AbbreviationTable* Table;
		UnitRecord* Next;
	};

	DwarfInputInterface* Input = nullptr;
	DwarfReadConfiguration Configuration;
	DwarfReadDiagnostic Diagnostic {};
	DwarfInputSection Sections[static_cast<unsigned>(DwarfSectionKind::Count)] {};
	DwarfLookupResult SectionStatus[static_cast<unsigned>(DwarfSectionKind::Count)] {};
	bool SectionLoaded[static_cast<unsigned>(DwarfSectionKind::Count)] {};
	AbbreviationTable* Tables = nullptr;
	UnitRecord* Units = nullptr;
	UnitRecord** UnitTail = &Units;
	UnitRecord* Current = nullptr;
	uint64 NextUnitOffset = 0;
	uint64 DieOffset = 0;
	uint64* Parents = nullptr;
	uint32 Depth = 0;
	bool RootSeen = false;
	bool UnitFinished = true;

	~Implementation()
	{
		delete[] Parents;
		while (Units) {
			UnitRecord* next = Units->Next;
			delete Units;
			Units = next;
		}
		while (Tables) {
			AbbreviationTable* next = Tables->Next;
			for (stduint index = 0; index < Tables->Capacity; ++index) {
				Abbreviation* entry = Tables->Entries[index];
				if (entry) {
					delete[] entry->Attributes;
					delete entry;
				}
			}
			delete[] Tables->Entries;
			delete Tables;
			Tables = next;
		}
	}

	bool Fail(DwarfReadError code, DwarfSectionKind section,
		uint64 offset, const char* message)
	{
		if (Diagnostic.code == DwarfReadError::None)
			Diagnostic = { code, section, offset, message };
		return false;
	}

	DwarfLookupResult LoadSection(DwarfSectionKind kind)
	{
		unsigned index = static_cast<unsigned>(kind);
		if (!Input || index >= static_cast<unsigned>(DwarfSectionKind::Count)) {
			Fail(DwarfReadError::InvalidInput, kind, 0, "DWARF reader is not initialized");
			return DwarfLookupResult::Error;
		}
		if (!SectionLoaded[index]) {
			SectionLoaded[index] = true;
			DwarfInputSection section {};
			SectionStatus[index] = Input->GetSection(kind, section);
			if (SectionStatus[index] == DwarfLookupResult::Success) {
				if ((!section.data && section.size) || section.size > static_cast<stduint>(-1)) {
					Fail(DwarfReadError::InvalidInput, kind, 0, "Invalid DWARF section view");
					SectionStatus[index] = DwarfLookupResult::Error;
				}
				else Sections[index] = section;
			}
			if (SectionStatus[index] == DwarfLookupResult::Error)
				Fail(DwarfReadError::InvalidInput, kind, 0, "Cannot read DWARF input section");
		}
		return SectionStatus[index];
	}

	struct Cursor {
		Implementation& Owner;
		DwarfSectionKind Kind;
		const byte* Data;
		uint64 Position;
		uint64 End;
		uint64 Origin;

		Cursor(Implementation& owner, DwarfSectionKind kind, uint64 position, uint64 end)
			: Owner(owner), Kind(kind), Data(owner.Sections[static_cast<unsigned>(kind)].data),
			Position(position), End(end), Origin(0) {}
		Cursor(Implementation& owner, DwarfSectionKind kind,
			const byte* data, uint64 size, uint64 origin)
			: Owner(owner), Kind(kind), Data(data), Position(0), End(size), Origin(origin) {}

		bool Fail(DwarfReadError code, const char* message)
		{
			return Owner.Fail(code, Kind, Origin + Position, message);
		}
		bool Require(uint64 size)
		{
			return Position <= End && size <= End - Position ? true :
				Fail(DwarfReadError::TruncatedData, "Truncated DWARF data");
		}
		bool Read(uint8 width, uint64& value)
		{
			if (!width || width > 8)
				return Fail(DwarfReadError::UnsupportedEncoding, "Unsupported integer width");
			if (!Require(width)) return false;
			value = 0;
			for (unsigned index = 0; index < width; ++index) {
				unsigned shift = Owner.Configuration.little_endian ? index * 8 : (width - 1 - index) * 8;
				value |= static_cast<uint64>(Data[Position++]) << shift;
			}
			return true;
		}
		bool Uleb(uint64& value)
		{
			value = 0;
			for (unsigned index = 0; index < 10; ++index) {
				uint64 part;
				if (!Read(1, part)) return false;
				if (index == 9 && (part & 0x7e))
					return Fail(DwarfReadError::Overflow, "ULEB128 exceeds 64 bits");
				value |= (part & 0x7f) << (index * 7);
				if (!(part & 0x80)) return true;
			}
			return Fail(DwarfReadError::Overflow, "Unterminated ULEB128");
		}
		bool Sleb(int64& value)
		{
			uint64 bits = 0;
			for (unsigned index = 0; index < 10; ++index) {
				uint64 part;
				if (!Read(1, part)) return false;
				if (index == 9 && (part & 0x7f) != 0 && (part & 0x7f) != 0x7f)
					return Fail(DwarfReadError::Overflow, "SLEB128 exceeds 64 bits");
				bits |= (part & 0x7f) << (index * 7);
				if (!(part & 0x80)) {
					unsigned shift = (index + 1) * 7;
					if ((part & 0x40) && shift < 64) bits |= UINT64_MAX << shift;
					// Avoid converting an out-of-range unsigned integer to a signed integer.
					value = bits <= static_cast<uint64>(INT64_MAX) ? static_cast<int64>(bits) :
						-1 - static_cast<int64>(~bits);
					return true;
				}
			}
			return Fail(DwarfReadError::Overflow, "Unterminated SLEB128");
		}
		bool Block(uint64 size, DwarfValue& value)
		{
			if (!Require(size)) return false;
			value.data = Data + static_cast<stduint>(Position);
			value.size = size;
			Position += size;
			return true;
		}
		bool String(DwarfValue& value)
		{
			uint64 start = Position;
			while (Position < End && Data[Position]) ++Position;
			if (Position == End)
				return Fail(DwarfReadError::TruncatedData, "Unterminated DWARF string");
			value.data = Data + static_cast<stduint>(start);
			value.size = Position++ - start;
			return true;
		}
	};

	static stduint Hash(uint64 code, stduint capacity)
	{
		return static_cast<stduint>(code ^ (code >> 32)) & (capacity - 1);
	}
	static Abbreviation* FindAbbreviation(AbbreviationTable* table, uint64 code)
	{
		if (!table || !table->Capacity) return nullptr;
		stduint slot = Hash(code, table->Capacity);
		while (table->Entries[slot]) {
			if (table->Entries[slot]->Code == code) return table->Entries[slot];
			slot = (slot + 1) & (table->Capacity - 1);
		}
		return nullptr;
	}
	bool InsertAbbreviation(AbbreviationTable* table, Abbreviation* entry)
	{
		if (FindAbbreviation(table, entry->Code))
			return Fail(DwarfReadError::InvalidData, DwarfSectionKind::Abbrev,
				table->Offset, "Duplicate abbreviation code");
		if (!table->Capacity || table->Count >= table->Capacity / 2) {
			stduint capacity = table->Capacity ? table->Capacity * 2 : 32;
			if (capacity < table->Capacity || capacity > static_cast<stduint>(-1) / sizeof(Abbreviation*))
				return Fail(DwarfReadError::LimitExceeded, DwarfSectionKind::Abbrev,
					table->Offset, "Abbreviation table is too large");
			Abbreviation** entries = new Abbreviation*[capacity] {};
			for (stduint index = 0; index < table->Capacity; ++index) {
				Abbreviation* item = table->Entries[index];
				if (!item) continue;
				stduint slot = Hash(item->Code, capacity);
				while (entries[slot]) slot = (slot + 1) & (capacity - 1);
				entries[slot] = item;
			}
			delete[] table->Entries;
			table->Entries = entries;
			table->Capacity = capacity;
		}
		stduint slot = Hash(entry->Code, table->Capacity);
		while (table->Entries[slot]) slot = (slot + 1) & (table->Capacity - 1);
		table->Entries[slot] = entry;
		++table->Count;
		return true;
	}

	static bool IsSupportedForm(uint64 form)
	{
		switch (form) {
		case DW_FORM_addr: case DW_FORM_block2: case DW_FORM_block4:
		case DW_FORM_data2: case DW_FORM_data4: case DW_FORM_data8:
		case DW_FORM_string: case DW_FORM_block: case DW_FORM_block1:
		case DW_FORM_data1: case DW_FORM_flag: case DW_FORM_sdata:
		case DW_FORM_strp: case DW_FORM_udata: case DW_FORM_ref_addr:
		case DW_FORM_ref1: case DW_FORM_ref2: case DW_FORM_ref4: case DW_FORM_ref8:
		case DW_FORM_ref_udata: case DW_FORM_indirect: case DW_FORM_sec_offset:
		case DW_FORM_exprloc: case DW_FORM_flag_present: case DW_FORM_ref_sig8:
			return true;
		default: return false;
		}
	}

	AbbreviationTable* LoadTable(uint64 offset)
	{
		for (AbbreviationTable* table = Tables; table; table = table->Next)
			if (table->Offset == offset) return table;
		uint64 size = Sections[static_cast<unsigned>(DwarfSectionKind::Abbrev)].size;
		if (offset >= size) {
			Fail(DwarfReadError::InvalidData, DwarfSectionKind::Abbrev, offset,
				"Abbreviation offset is outside the section");
			return nullptr;
		}
		AbbreviationTable* table = new AbbreviationTable { offset, nullptr, 0, 0, Tables };
		Tables = table;
		Cursor cursor(*this, DwarfSectionKind::Abbrev, offset, size);
		for (;;) {
			uint64 code, tag, children;
			if (!cursor.Uleb(code)) return nullptr;
			if (!code) return table;
			if (table->Count >= Configuration.maximum_abbreviations) {
				cursor.Fail(DwarfReadError::LimitExceeded, "Too many DWARF abbreviations");
				return nullptr;
			}
			if (!cursor.Uleb(tag) || !cursor.Read(1, children)) return nullptr;
			if (!tag || children > 1) {
				cursor.Fail(DwarfReadError::InvalidData, "Invalid abbreviation header");
				return nullptr;
			}
			Abbreviation* entry = new Abbreviation { code, tag, children != 0, nullptr, 0 };
			if (!InsertAbbreviation(table, entry)) { delete entry; return nullptr; }
			stduint capacity = 0;
			for (;;) {
				uint64 name, form;
				if (!cursor.Uleb(name) || !cursor.Uleb(form)) return nullptr;
				if (!name && !form) break;
				if (!name || !form) {
					cursor.Fail(DwarfReadError::InvalidData, "Invalid abbreviation attribute");
					return nullptr;
				}
				if (!IsSupportedForm(form)) {
					cursor.Fail(DwarfReadError::UnsupportedEncoding, "Unsupported abbreviation attribute form");
					return nullptr;
				}
				if (entry->Count >= Configuration.maximum_attributes) {
					cursor.Fail(DwarfReadError::LimitExceeded, "Too many attributes in an abbreviation");
					return nullptr;
				}
				if (entry->Count == capacity) {
					stduint next = capacity ? capacity * 2 : 8;
					if (next < capacity || next > static_cast<stduint>(-1) / sizeof(AttributeSpecification)) {
						cursor.Fail(DwarfReadError::LimitExceeded, "Attribute table is too large");
						return nullptr;
					}
					AttributeSpecification* attributes = new AttributeSpecification[next];
					for (uint32 index = 0; index < entry->Count; ++index)
						attributes[index] = entry->Attributes[index];
					delete[] entry->Attributes;
					entry->Attributes = attributes;
					capacity = next;
				}
				entry->Attributes[entry->Count++] = { name, form };
			}
		}
	}

	// All DWARF 4 forms can be skipped; interpretation is separate from framing.
	bool DecodeValue(Cursor& cursor, const DwarfUnit& unit,
		uint64 form, DwarfValue& value, bool materialize)
	{
		value = {};
		for (unsigned depth = 0; form == DW_FORM_indirect; ++depth) {
			if (depth == 16)
				return cursor.Fail(DwarfReadError::LimitExceeded, "Too many indirect DWARF forms");
			if (!cursor.Uleb(form)) return false;
		}
		value.form = form;
		value.kind = DwarfValueKind::Unsigned;
		uint64& number = value.unsigned_value;
		uint8 width = 0;
		bool local_reference = false;
		switch (form) {
		case DW_FORM_addr: value.kind = DwarfValueKind::Address; width = unit.address_size; break;
		case DW_FORM_data1: width = 1; break;
		case DW_FORM_data2: width = 2; break;
		case DW_FORM_data4: width = 4; break;
		case DW_FORM_data8: width = 8; break;
		case DW_FORM_flag: value.kind = DwarfValueKind::Flag; width = 1; break;
		case DW_FORM_flag_present: value.kind = DwarfValueKind::Flag; number = 1; return true;
		case DW_FORM_udata: return cursor.Uleb(number);
		case DW_FORM_sdata: value.kind = DwarfValueKind::Signed; return cursor.Sleb(value.signed_value);
		case DW_FORM_string: value.kind = DwarfValueKind::String; return cursor.String(value);
		case DW_FORM_strp: {
			value.kind = DwarfValueKind::String;
			if (!cursor.Read(unit.offset_size, number)) return false;
			if (!materialize) return true;
			DwarfLookupResult status = LoadSection(DwarfSectionKind::Str);
			if (status != DwarfLookupResult::Success)
				return Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Str,
					number, "Missing or unsupported DWARF string section");
			Cursor strings(*this, DwarfSectionKind::Str, number,
				Sections[static_cast<unsigned>(DwarfSectionKind::Str)].size);
			if (!strings.Require(1)) return false;
			return strings.String(value);
		}
		case DW_FORM_block1: width = 1; break;
		case DW_FORM_block2: width = 2; break;
		case DW_FORM_block4: width = 4; break;
		case DW_FORM_block:
		case DW_FORM_exprloc:
			value.kind = DwarfValueKind::Block;
			if (!cursor.Uleb(number)) return false;
			return cursor.Block(number, value);
		case DW_FORM_sec_offset: value.kind = DwarfValueKind::SectionOffset; width = unit.offset_size; break;
		case DW_FORM_ref_addr:
			value.kind = DwarfValueKind::Reference;
			width = unit.version == 2 ? unit.address_size : unit.offset_size;
			break;
		case DW_FORM_ref1: width = 1; local_reference = true; break;
		case DW_FORM_ref2: width = 2; local_reference = true; break;
		case DW_FORM_ref4: width = 4; local_reference = true; break;
		case DW_FORM_ref8: width = 8; local_reference = true; break;
		case DW_FORM_ref_udata:
			local_reference = true;
			if (!cursor.Uleb(number)) return false;
			break;
		case DW_FORM_ref_sig8: value.kind = DwarfValueKind::Signature; width = 8; break;
		default: return cursor.Fail(DwarfReadError::UnsupportedEncoding, "Unsupported DWARF attribute form");
		}
		if (width && !cursor.Read(width, number)) return false;
		if (form == DW_FORM_block1 || form == DW_FORM_block2 || form == DW_FORM_block4) {
			value.kind = DwarfValueKind::Block;
			return cursor.Block(number, value);
		}
		if (local_reference) {
			value.kind = DwarfValueKind::Reference;
			if (number >= unit.end_offset - unit.offset || number < unit.entries_offset - unit.offset)
				return cursor.Fail(DwarfReadError::InvalidData, "DIE reference is outside its unit");
			number += unit.offset;
		}
		if (value.kind == DwarfValueKind::Reference &&
			number >= Sections[static_cast<unsigned>(DwarfSectionKind::Info)].size)
			return cursor.Fail(DwarfReadError::InvalidData, "DIE reference is outside .debug_info");
		return true;
	}

	UnitRecord* FindUnit(const DwarfDie& die)
	{
		if (Current && Current->Unit.offset == die.unit_offset) return Current;
		for (UnitRecord* unit = Units; unit; unit = unit->Next)
			if (unit->Unit.offset == die.unit_offset) return unit;
		return nullptr;
	}

	DwarfLookupResult Attribute(const DwarfDie& die, uint64 name, DwarfValue& value)
	{
		if (Diagnostic.code != DwarfReadError::None) return DwarfLookupResult::Error;
		UnitRecord* record = FindUnit(die);
		if (!record || die.offset < record->Unit.entries_offset ||
			die.attributes_offset <= die.offset || die.attributes_offset > record->Unit.end_offset) {
			Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Info, die.offset, "Invalid DIE handle");
			return DwarfLookupResult::Error;
		}
		Abbreviation* entry = FindAbbreviation(record->Table, die.abbreviation);
		if (!entry) {
			Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Info, die.offset, "Invalid DIE abbreviation");
			return DwarfLookupResult::Error;
		}
		Cursor cursor(*this, DwarfSectionKind::Info, die.attributes_offset, record->Unit.end_offset);
		for (uint32 index = 0; index < entry->Count; ++index) {
			DwarfValue current;
			bool requested = entry->Attributes[index].Name == name;
			if (!DecodeValue(cursor, record->Unit, entry->Attributes[index].Form, current, requested))
				return DwarfLookupResult::Error;
			if (requested) { value = current; return DwarfLookupResult::Success; }
		}
		return DwarfLookupResult::Absent;
	}

	DwarfLookupResult DirectAddress(const DwarfValue& value,
		uint8 address_size, uint64& address, DwarfSectionKind section = DwarfSectionKind::Info)
	{
		if (!value.size) return DwarfLookupResult::Absent;
		uint64 origin = static_cast<uint64>(value.data - Sections[static_cast<unsigned>(section)].data);
		Cursor expression(*this, section, value.data, value.size, origin);
		uint64 op, result;
		if (!expression.Read(1, op)) return DwarfLookupResult::Error;
		if (op != DW_OP_addr) return DwarfLookupResult::Unsupported;
		if (!expression.Read(address_size, result)) return DwarfLookupResult::Error;
		if (expression.Position != expression.End) return DwarfLookupResult::Unsupported;
		address = result;
		return DwarfLookupResult::Success;
	}
};

DwarfReader::DwarfReader() : State(new Implementation) {}
DwarfReader::~DwarfReader() { delete State; }

bool DwarfReader::Initialize(DwarfInputInterface& input,
	const DwarfReadConfiguration& configuration)
{
	delete State;
	State = new Implementation;
	State->Input = &input;
	State->Configuration = configuration;
	if (!configuration.maximum_depth || configuration.maximum_depth > 65536 ||
		!configuration.maximum_abbreviations || !configuration.maximum_attributes)
		return State->Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Info, 0,
			"Invalid DWARF reader limits");
	const DwarfSectionKind required[] = { DwarfSectionKind::Info, DwarfSectionKind::Abbrev };
	for (DwarfSectionKind kind : required) {
		if (State->LoadSection(kind) != DwarfLookupResult::Success)
			return State->Fail(DwarfReadError::InvalidInput, kind, 0, "Missing or unsupported required DWARF section");
	}
	State->Parents = new uint64[configuration.maximum_depth];
	return true;
}

const DwarfReadDiagnostic& DwarfReader::getDiagnostic() const { return State->Diagnostic; }

DwarfReadResult DwarfReader::NextUnit(DwarfUnit& unit)
{
	Implementation& state = *State;
	if (state.Diagnostic.code != DwarfReadError::None) return DwarfReadResult::Error;
	if (!state.Input || !state.UnitFinished) {
		state.Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Info,
			state.DieOffset, "Finish the current DIE traversal before requesting another unit");
		return DwarfReadResult::Error;
	}
	uint64 size = state.Sections[static_cast<unsigned>(DwarfSectionKind::Info)].size;
	if (state.NextUnitOffset == size) return DwarfReadResult::End;
	Implementation::Cursor cursor(state, DwarfSectionKind::Info, state.NextUnitOffset, size);
	DwarfUnit parsed {};
	parsed.offset = cursor.Position;
	uint64 length, version, address_size;
	if (!cursor.Read(4, length)) return DwarfReadResult::Error;
	parsed.offset_size = 4;
	if (length == UINT32_MAX) {
		parsed.offset_size = 8;
		if (!cursor.Read(8, length)) return DwarfReadResult::Error;
	}
	else if (length >= 0xfffffff0) {
		cursor.Fail(DwarfReadError::InvalidData, "Reserved DWARF initial length");
		return DwarfReadResult::Error;
	}
	if (!cursor.Require(length)) return DwarfReadResult::Error;
	parsed.end_offset = cursor.Position + length;
	cursor.End = parsed.end_offset;
	if (!cursor.Read(2, version)) return DwarfReadResult::Error;
	if (version < 2 || version > 4) {
		cursor.Fail(DwarfReadError::UnsupportedVersion, "DWARF reader supports ordinary version 2, 3 and 4 units");
		return DwarfReadResult::Error;
	}
	parsed.version = static_cast<uint16>(version);
	if (!cursor.Read(parsed.offset_size, parsed.abbreviation_offset) || !cursor.Read(1, address_size))
		return DwarfReadResult::Error;
	if (address_size != 4 && address_size != 8) {
		cursor.Fail(DwarfReadError::UnsupportedEncoding, "DWARF reader supports 4-byte and 8-byte addresses");
		return DwarfReadResult::Error;
	}
	parsed.address_size = static_cast<uint8>(address_size);
	parsed.entries_offset = cursor.Position;
	Implementation::AbbreviationTable* table = state.LoadTable(parsed.abbreviation_offset);
	if (!table) return DwarfReadResult::Error;
	Implementation::UnitRecord* record = new Implementation::UnitRecord { parsed, table, nullptr };
	*state.UnitTail = record;
	state.UnitTail = &record->Next;
	state.Current = record;
	state.NextUnitOffset = parsed.end_offset;
	state.DieOffset = parsed.entries_offset;
	state.Depth = 0;
	state.RootSeen = false;
	state.UnitFinished = false;
	unit = parsed;
	return DwarfReadResult::Success;
}

DwarfReadResult DwarfReader::NextDie(DwarfDie& die)
{
	Implementation& state = *State;
	if (state.Diagnostic.code != DwarfReadError::None) return DwarfReadResult::Error;
	if (!state.Current) {
		state.Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Info, 0, "No current DWARF unit");
		return DwarfReadResult::Error;
	}
	if (state.UnitFinished) return DwarfReadResult::End;
	const DwarfUnit& unit = state.Current->Unit;
	Implementation::Cursor cursor(state, DwarfSectionKind::Info, state.DieOffset, unit.end_offset);
	while (cursor.Position < cursor.End) {
		uint64 offset = cursor.Position, code;
		if (!cursor.Uleb(code)) return DwarfReadResult::Error;
		if (!code) {
			if (!state.Depth) {
				cursor.Fail(DwarfReadError::InvalidData, "Unexpected null DIE");
				return DwarfReadResult::Error;
			}
			--state.Depth;
			state.DieOffset = cursor.Position;
			continue;
		}
		if (state.RootSeen && !state.Depth) {
			cursor.Fail(DwarfReadError::InvalidData, "Multiple roots in one DWARF unit");
			return DwarfReadResult::Error;
		}
		Implementation::Abbreviation* entry = Implementation::FindAbbreviation(state.Current->Table, code);
		if (!entry) {
			cursor.Fail(DwarfReadError::InvalidData, "Undefined DIE abbreviation code");
			return DwarfReadResult::Error;
		}
		DwarfDie parsed { offset, unit.offset, state.Depth ? state.Parents[state.Depth - 1] : 0,
			cursor.Position, code, entry->Tag, state.Depth, entry->Children };
		if (!state.RootSeen && entry->Tag != DW_TAG_compile_unit) {
			cursor.Fail(DwarfReadError::UnsupportedEncoding, "Unsupported information-unit root tag");
			return DwarfReadResult::Error;
		}
		for (uint32 index = 0; index < entry->Count; ++index) {
			DwarfValue value;
			if (!state.DecodeValue(cursor, unit, entry->Attributes[index].Form, value, false))
				return DwarfReadResult::Error;
		}
		if (entry->Children) {
			if (state.Depth == state.Configuration.maximum_depth) {
				cursor.Fail(DwarfReadError::LimitExceeded, "DWARF DIE nesting limit exceeded");
				return DwarfReadResult::Error;
			}
			state.Parents[state.Depth++] = offset;
		}
		state.RootSeen = true;
		state.DieOffset = cursor.Position;
		die = parsed;
		return DwarfReadResult::Success;
	}
	if (state.Depth || !state.RootSeen) {
		cursor.Fail(DwarfReadError::InvalidData, "Unclosed or missing DWARF unit root");
		return DwarfReadResult::Error;
	}
	state.UnitFinished = true;
	return DwarfReadResult::End;
}

DwarfLookupResult DwarfReader::ReadAttribute(const DwarfDie& die, uint64 attribute, DwarfValue& value)
{
	return State->Attribute(die, attribute, value);
}

DwarfLookupResult DwarfReader::ReadUnsigned(const DwarfDie& die, uint64 attribute, uint64& value)
{
	DwarfValue result;
	DwarfLookupResult status = ReadAttribute(die, attribute, result);
	if (status != DwarfLookupResult::Success) return status;
	if (result.kind == DwarfValueKind::Unsigned || result.kind == DwarfValueKind::Flag) {
		value = result.unsigned_value;
		return DwarfLookupResult::Success;
	}
	if (result.kind == DwarfValueKind::Signed && result.signed_value >= 0) {
		value = static_cast<uint64>(result.signed_value);
		return DwarfLookupResult::Success;
	}
	return DwarfLookupResult::Unsupported;
}

DwarfLookupResult DwarfReader::ReadSigned(const DwarfDie& die, uint64 attribute, int64& value)
{
	DwarfValue result;
	DwarfLookupResult status = ReadAttribute(die, attribute, result);
	if (status != DwarfLookupResult::Success) return status;
	if (result.kind == DwarfValueKind::Signed) {
		value = result.signed_value;
		return DwarfLookupResult::Success;
	}
	if (result.kind == DwarfValueKind::Unsigned && result.unsigned_value <= static_cast<uint64>(INT64_MAX)) {
		value = static_cast<int64>(result.unsigned_value);
		return DwarfLookupResult::Success;
	}
	return DwarfLookupResult::Unsupported;
}

DwarfLookupResult DwarfReader::ReadString(const DwarfDie& die, uint64 attribute, const char*& value)
{
	DwarfValue result;
	DwarfLookupResult status = ReadAttribute(die, attribute, result);
	if (status != DwarfLookupResult::Success) return status;
	if (result.kind != DwarfValueKind::String) return DwarfLookupResult::Unsupported;
	value = reinterpret_cast<const char*>(result.data);
	return DwarfLookupResult::Success;
}

DwarfLookupResult DwarfReader::ReadReference(const DwarfDie& die, uint64 attribute, uint64& offset)
{
	DwarfValue result;
	DwarfLookupResult status = ReadAttribute(die, attribute, result);
	if (status != DwarfLookupResult::Success) return status;
	if (result.kind != DwarfValueKind::Reference) return DwarfLookupResult::Unsupported;
	offset = result.unsigned_value;
	return DwarfLookupResult::Success;
}

DwarfLookupResult DwarfReader::ReadMemberOffset(const DwarfDie& die, uint64& offset)
{
	DwarfValue value;
	DwarfLookupResult status = ReadAttribute(die, DW_AT_data_member_location, value);
	if (status != DwarfLookupResult::Success) return status;
	if (value.kind == DwarfValueKind::Unsigned) {
		offset = value.unsigned_value;
		return DwarfLookupResult::Success;
	}
	if (value.kind == DwarfValueKind::Signed && value.signed_value >= 0) {
		offset = static_cast<uint64>(value.signed_value);
		return DwarfLookupResult::Success;
	}
	if (value.kind != DwarfValueKind::Block) return DwarfLookupResult::Unsupported;
	// DWARF 4, sections 2.5 and 5.5.6: evaluate only constant member displacements.
	uint64 origin = static_cast<uint64>(value.data - State->Sections[static_cast<unsigned>(DwarfSectionKind::Info)].data);
	Implementation::Cursor cursor(*State, DwarfSectionKind::Info, value.data, value.size, origin);
	uint64 stack[32] {};
	unsigned count = 1; // The containing object's base is represented by zero.
	while (cursor.Position < cursor.End) {
		uint64 op, operand;
		if (!cursor.Read(1, op)) return DwarfLookupResult::Error;
		if (op == DW_OP_plus_uconst) {
			if (!cursor.Uleb(operand)) return DwarfLookupResult::Error;
			if (!count || operand > UINT64_MAX - stack[count - 1]) return DwarfLookupResult::Unsupported;
			stack[count - 1] += operand;
		}
		else if (op == DW_OP_plus) {
			if (count < 2 || stack[count - 1] > UINT64_MAX - stack[count - 2])
				return DwarfLookupResult::Unsupported;
			stack[count - 2] += stack[count - 1];
			--count;
		}
		else {
			if (op >= DW_OP_lit0 && op <= DW_OP_lit31) operand = op - DW_OP_lit0;
			else if (op == DW_OP_constu) { if (!cursor.Uleb(operand)) return DwarfLookupResult::Error; }
			else if (op == DW_OP_consts) {
				int64 signed_value;
				if (!cursor.Sleb(signed_value)) return DwarfLookupResult::Error;
				if (signed_value < 0) return DwarfLookupResult::Unsupported;
				operand = static_cast<uint64>(signed_value);
			}
			else return DwarfLookupResult::Unsupported;
			if (count == 32) return DwarfLookupResult::Unsupported;
			stack[count++] = operand;
		}
	}
	if (!value.size || count != 1) return DwarfLookupResult::Unsupported;
	offset = stack[0];
	return DwarfLookupResult::Success;
}

DwarfLookupResult DwarfReader::ReadStaticAddress(const DwarfDie& die, uint64& address)
{
	DwarfValue value;
	DwarfLookupResult status = ReadAttribute(die, DW_AT_location, value);
	if (status != DwarfLookupResult::Success) return status;
	Implementation::UnitRecord* record = State->FindUnit(die);
	if (!record) return DwarfLookupResult::Error;
	const DwarfUnit& unit = record->Unit;
	if (value.kind == DwarfValueKind::Block)
		return State->DirectAddress(value, unit.address_size, address);
	bool legacy_offset = unit.version < 4 && (value.form == DW_FORM_data4 || value.form == DW_FORM_data8);
	if (value.kind != DwarfValueKind::SectionOffset && !legacy_offset)
		return DwarfLookupResult::Unsupported;
	status = State->LoadSection(DwarfSectionKind::Loc);
	if (status == DwarfLookupResult::Absent) {
		State->Fail(DwarfReadError::InvalidInput, DwarfSectionKind::Loc,
			value.unsigned_value, "Missing referenced location-list section");
		return DwarfLookupResult::Error;
	}
	if (status != DwarfLookupResult::Success) return status;
	Implementation::Cursor cursor(*State, DwarfSectionKind::Loc, value.unsigned_value,
		State->Sections[static_cast<unsigned>(DwarfSectionKind::Loc)].size);
	uint64 candidate = 0;
	bool found = false, unsupported = false;
	uint64 maximum = unit.address_size == 4 ? UINT32_MAX : UINT64_MAX;
	// DWARF 4, section 2.6.2: consume the entire list, including base-address entries.
	for (;;) {
		uint64 low, high, length;
		if (!cursor.Read(unit.address_size, low) || !cursor.Read(unit.address_size, high))
			return DwarfLookupResult::Error;
		if (!low && !high) break;
		if (low == maximum) continue;
		if (high < low) {
			cursor.Fail(DwarfReadError::InvalidData, "Reversed location-list range");
			return DwarfLookupResult::Error;
		}
		if (!cursor.Read(2, length)) return DwarfLookupResult::Error;
		DwarfValue expression {};
		if (!cursor.Block(length, expression)) return DwarfLookupResult::Error;
		uint64 current;
		status = State->DirectAddress(expression, unit.address_size, current, DwarfSectionKind::Loc);
		if (status == DwarfLookupResult::Error) return status;
		if (low == high) continue;
		if (status != DwarfLookupResult::Success) unsupported = true;
		else {
			if (found && candidate != current) unsupported = true;
			candidate = current;
			found = true;
		}
	}
	if (unsupported) return DwarfLookupResult::Unsupported;
	if (!found) return DwarfLookupResult::Absent;
	address = candidate;
	return DwarfLookupResult::Success;
}

}
