// ASCII C TAB4 CRLF
// Docutitle: (Format.Executable) ELF32
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Bit-32mode Non-Dependence
// Copyright: UNISYM, under Apache License 2.0; Dosconio Mecocoa, BSD 3-Clause License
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
#ifndef _MCCA

// ---- ---- AASM ---- ---- //
#define ELFBIT 32

#include "../../../../inc/c/stdinc.h"
#include "../../../../inc/c/strbuff.h"
#include "../../../../inc/cpp/Datype/Map/SparseMap.hpp"
#include "../../../../inc/c/format/ELF.h"
#include "../../../../inc/cpp/endian"
#include "../../../../inc/cpp/Format/Code.hpp"
#include "../../../../inc/cpp/Format/Debug.hpp"
#include "../../../../inc/cpp/Format/Debug/DWARF.hpp"
#include "../../../../inc/cpp/Format/Code/ELF/ELF-riscv.hpp"
#include "../../../../asm/inc/aasm.h"
#include "../../../../asm/inc/rbtree.hpp"

struct ELF32SymbolEntry {
	LitEndian<uint32_t, true> Name;
	LitEndian<uint32_t, true> Value;
	LitEndian<uint32_t, true> Size;
	uint8_t Info;
	uint8_t Other;
	LitEndian<uint16_t, true> Section;
};

struct ELF32RelocationEntry {
	LitEndian<uint32_t, true> Address;
	LitEndian<uint32_t, true> Info;
	LitEndian<uint32_t, true> Addend;
};

struct ELF32RelEntry {
	LitEndian<uint32_t, true> Address;
	LitEndian<uint32_t, true> Info;
};

static_assert(sizeof(ELF32SymbolEntry) == 16);
static_assert(sizeof(ELF32RelocationEntry) == 12);
static_assert(sizeof(ELF32RelEntry) == 8);

static const struct elf_known_section elf_known_sections[] = {
	{ ".text",    SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR,     16 },
	{ ".rodata",  SHT_PROGBITS, SHF_ALLOC,                    4 },
	{ ".lrodata", SHT_PROGBITS, SHF_ALLOC,                    4 },
	{ ".data",    SHT_PROGBITS, SHF_ALLOC | SHF_WRITE,          4 },
	{ ".ldata",   SHT_PROGBITS, SHF_ALLOC | SHF_WRITE,          4 },
	{ ".bss",     SHT_NOBITS,   SHF_ALLOC | SHF_WRITE,          4 },
	{ ".lbss",    SHT_NOBITS,   SHF_ALLOC | SHF_WRITE,          4 },
	{ ".tdata",   SHT_PROGBITS, SHF_ALLOC | SHF_WRITE | SHF_TLS,  4 },
	{ ".tbss",    SHT_NOBITS,   SHF_ALLOC | SHF_WRITE | SHF_TLS,  4 },
	{ ".comment", SHT_PROGBITS, 0,                            1 },
	{ NULL,       SHT_PROGBITS, SHF_ALLOC,                    1 } /* default */
};

/*
 * Relocation types.
 */
struct Reloc {
	struct Reloc* next;
	int32_t address;               /* relative to _start_ of section */
	int32_t symbol;                /*  symbol index */
	int32_t offset;                /* symbol addend for RELA */
	int type;                   /* type of relocation */
	bool symbol_by_location;
	int32_t symbol_section;
	int32_t symbol_offset;
	bool symbol_global;
};

struct Symbol {
	struct rbtree symv;	       /* symbol value and symbol rbtree */
	int32_t strpos;	       /* string table position of name */
	int32_t section;	       /* section ID of the symbol */
	int type;                  /* symbol type */
	int other;		       /* symbol visibility */
	bool weak;
	int32_t size;	       /* size of symbol */
	int32_t globnum;	       /* symbol table offset if global */
	struct Symbol* nextfwd;    /* list of unresolved-size symbols */
	char* name;		       /* used temporarily if in above list */
	bool arm_thumb;
};

struct Section {
	Strbuff* data;
	uint32_t len, size, nrelocs;
	int32_t index;
	int type;                   /* SHT_PROGBITS or SHT_NOBITS */
	uint32_t align;             /* alignment: power of two */
	uint32_t flags;		/* section flags */
	char* name;
	Strbuff* rel;
	int32_t rellen;
	struct Reloc* head, ** tail;
	struct rbtree* gsyms;       /* global symbols in section */
	uint8_t arm_mapping;
};

enum {
	ARM_MAPPING_NONE,
	ARM_MAPPING_A32,
	ARM_MAPPING_T32,
	ARM_MAPPING_DATA
};

#define SECT_DELTA 32
static struct Section** sects;
static int nsects, sectlen;

#define SHSTR_DELTA 256
static char* shstrtab;
static int shstrtablen, shstrtabsize;

static Strbuff* syms;
static uint32_t nlocals, nglobs, ndebugs; /* Symbol counts */

static int32_t def_seg;

static uni::SparseMap bsym;

static Strbuff* strs;
static uint32_t strslen;

static FILE* elffp;

static evalfunc evaluate;

static struct Symbol* fwds;

static char elf_module[FILENAME_MAX];

static uint8_t elf_osabi = 0;	/* Default OSABI = 0 (System V or Linux) */
static uint8_t elf_abiver = 0;	/* Current ABI version */
static uint16_t elf_machine = EM_386;
static uint32_t elf_flags = 0;
static uint32_t elf_arm_core = 0;
static uint32_t elf_arm_instruction_set = 0;
static uni::RISCVELFTarget riscv_target;
static struct Section* riscv_attributes = NULL;
static struct Section* arm_attributes = NULL;
static void elf_sect_write(struct Section*, const uint8_t*, uint32_t);
static void elf32_ensure_architecture_sections();

static void elf32_write_arm_attributes()
{
	if (!arm_attributes) return;
	static const uint8_t arm_data[] = {
		0x41, 0x1a, 0x00, 0x00, 0x00,
		'a', 'e', 'a', 'b', 'i', 0x00,
		0x01, 0x10, 0x00, 0x00, 0x00,
		0x05, '7', '-', 'A', 0x00,
		0x06, 0x0a,
		0x07, 'A',
		0x08, 0x01
	};
	static const uint8_t thumb_data[] = {
		0x41, 0x1b, 0x00, 0x00, 0x00,
		'a', 'e', 'a', 'b', 'i', 0x00,
		0x01, 0x11, 0x00, 0x00, 0x00,
		0x05, '7', 'E', '-', 'M', 0x00,
		0x06, 0x0d, 0x07, 'M', 0x09, 0x02
	};
	StrbuffFree(arm_attributes->data);
	arm_attributes->data = StrbuffNew(1L);
	arm_attributes->len = 0;
	if (elf_arm_core && elf_arm_instruction_set == 1)
		elf_sect_write(arm_attributes, thumb_data, sizeof(thumb_data));
	else
		elf_sect_write(arm_attributes, arm_data, sizeof(arm_data));
}

static bool elf_uses_rela()
{
	return elf_machine == EM_RISCV;
}

void elf32_set_architecture(uni::lango::ArchitectureKind architecture)
{
	uint16_t previous_machine = elf_machine;
	switch (architecture) {
	case uni::lango::ArchitectureKind::X86:
		elf_machine = EM_386;
		break;
	case uni::lango::ArchitectureKind::RISCV:
		elf_machine = EM_RISCV;
		break;
	case uni::lango::ArchitectureKind::ARM32:
		elf_machine = EM_ARM;
		break;
	default:
		elf_machine = EM_NONE;
		aasm_log(_LOG_PANIC,
			"unsupported architecture reached ELF32 output");
		return;
	}
	elf_flags = elf_machine == EM_ARM ? EF_ARM_EABI_VER5 : 0;
	elf_arm_core = 0;
	elf_arm_instruction_set = 0;
	if (elf_machine != previous_machine && elf_machine == EM_RISCV)
		riscv_target.Reset(32);
	// Source directives can select the machine after generic ELF initialization.
	if (sects) elf32_ensure_architecture_sections();
}

void elf32_configure_target(const uni::lango::AssemblyTargetProfile& target)
{
	if (elf_machine == EM_ARM &&
		target.architecture == uni::lango::ArchitectureKind::ARM32) {
		elf_arm_core = target.core;
		elf_arm_instruction_set = target.instruction_set;
		elf32_write_arm_attributes();
	}
	if (elf_machine == EM_RISCV &&
		target.architecture == uni::lango::ArchitectureKind::RISCV &&
		!riscv_target.Update(target.bits,
		target.cpu, target.abi, target.abi_explicit))
		aasm_log(_LOG_ERROR,
			"RISC-V ELF output cannot contain multiple ABI selections");
}

_ESYM_C struct outffmt of_elf32;
_ESYM_C struct outffmt of_elf;


static struct ELF_SECTDATA {
	void* data;
	int32_t len;
	bool is_saa;
} *elf_sects;
static int elf_nsect, nsections;
static int32_t elf_foffs;

static void elf_write(void);
static int elf_make_section(char*, int, int, int);
static void elf_sect_write(struct Section*, const uint8_t*,
	uint32_t);
static void elf_section_header(int, int, int, void*, bool, int32_t, int, int,
	int, int);
static void elf_write_sections(void);
static Strbuff* elf_build_symtab(int32_t*, int32_t*);
static Strbuff* elf_build_reltab(int32_t*, struct Reloc*);
static void add_sectname(rostr, rostr);

struct stabentry {
	LitEndian<uint32_t, true> n_strx;
	uint8_t n_type;
	uint8_t n_other;
	LitEndian<uint16_t, true> n_desc;
	LitEndian<uint32_t, true> n_value;
};

static_assert(sizeof(stabentry) == 12);

struct erel {
	int offset, info;
};

struct symlininfo {
	int offset;
	int section;                /* section index */
	char* name;                 /* shallow-copied pointer of section name */
};

struct linelist {
	struct symlininfo info;
	int line;
	char* filename;
	struct linelist* next;
	struct linelist* last;
};

/* common debug variables */
static int currentline = 1;
static int debug_immcall = 0;

/* stabs debug variables */
static struct linelist* stabslines = 0;
static int numlinestabs = 0;
static char* stabs_filename = 0;
static uint8_t* stabbuf = 0, * stabstrbuf = 0, * stabrelbuf = 0;
static int stablen, stabStrLength, stabrellen;


static bool elf_find_reloc_symbol(int32_t, int32_t, bool, int32_t&);
namespace {

/* Container storage for independently generated DWARF sections. */
static constexpr unsigned DwarfSectionCount =
	static_cast<unsigned>(uni::DwarfSectionKind::Loc) + 1;
struct DwarfContainerSection {
	byte* Data;
	uint64 Size;
	uint64 Alignment;
	bool Present;
	int Index;
	int SymbolIndex;
	Reloc* Head;
	Reloc* Last;
	Strbuff* Relocations;
	int32 RelocationSize;
};
struct DwarfPendingReference {
	uni::DwarfReference Value;
	DwarfPendingReference* Next;
};
static DwarfContainerSection dwarf_sections[DwarfSectionCount] {};
static DwarfPendingReference* dwarf_references = 0;
static DwarfPendingReference* dwarf_last_reference = 0;
static uni::DebuginfoInterface* debug_backend = 0;
static uni::DebuginfoDiagnostic dwarf_diagnostic {};
static bool dwarf_prepared = false;

}

static const char* DwarfSectionName(unsigned kind)
{
	switch (static_cast<uni::DwarfSectionKind>(kind)) {
	case uni::DwarfSectionKind::Aranges: return ".debug_aranges";
	case uni::DwarfSectionKind::Pubnames: return ".debug_pubnames";
	case uni::DwarfSectionKind::Info: return ".debug_info";
	case uni::DwarfSectionKind::Abbrev: return ".debug_abbrev";
	case uni::DwarfSectionKind::Line: return ".debug_line";
	case uni::DwarfSectionKind::Frame: return ".debug_frame";
	case uni::DwarfSectionKind::Loc: return ".debug_loc";
	default: return "";
	}
}

void elf32_set_debuginfo(uni::DebuginfoInterface* backend)
{
	debug_backend = backend;
}

void elf32_describe_debug_sections(uni::DebuginfoInterface& backend)
{
	for (int index = 0; index < nsects; ++index)
		backend.setSection({ sects[index]->index, sects[index]->len,
			!!(sects[index]->flags & SHF_EXECINSTR) });
}

const uni::DebuginfoDiagnostic* elf32_dwarf_diagnostic()
{
	return dwarf_diagnostic.code == uni::DebuginfoErrorCode::None ? nullptr : &dwarf_diagnostic;
}

static bool FailDwarf(uni::DebuginfoErrorCode code, const char* message,
	int32 section = -1, uint64 offset = 0)
{
	if (dwarf_diagnostic.code == uni::DebuginfoErrorCode::None)
		dwarf_diagnostic = { code, message, section, offset };
	return false;
}

static void CleanupDwarfSections()
{
	debug_backend = 0;
	dwarf_diagnostic = {};
	dwarf_prepared = false;
	for (unsigned index = 0; index < DwarfSectionCount; ++index) {
		DwarfContainerSection& section = dwarf_sections[index];
		delete[] section.Data;
		if (section.Relocations) StrbuffFree(section.Relocations);
		while (section.Head) {
			Reloc* relocation = section.Head;
			section.Head = relocation->next;
			memf(relocation);
		}
		section = {};
	}
	while (dwarf_references) {
		DwarfPendingReference* reference = dwarf_references;
		dwarf_references = reference->Next;
		delete reference;
	}
	dwarf_last_reference = 0;
}

bool elf32_dwarf_submit_section(const uni::DwarfSectionData& value)
{
	unsigned kind = static_cast<unsigned>(value.kind);
	if (dwarf_prepared || kind >= DwarfSectionCount || dwarf_sections[kind].Present ||
		value.size > INT32_MAX || (value.size && !value.data) ||
		!value.alignment || (value.alignment & (value.alignment - 1)) ||
		value.alignment > SEG_ALIGN_1 + 1)
		return FailDwarf(uni::DebuginfoErrorCode::OutputRejected,
			"invalid, duplicate, or late DWARF section");
	DwarfContainerSection& section = dwarf_sections[kind];
	section.Data = new byte[value.size ? value.size : 1];
	for (uint64 index = 0; index < value.size; ++index)
		section.Data[index] = value.data[index];
	section.Size = value.size;
	section.Alignment = value.alignment;
	section.Present = true;
	return true;
}

static bool EnsureDwarfLocation(const uni::DwarfCodeLocation& location)
{
	int section_index = 0;
	for (int index = 0; index < nsects; ++index)
		if (sects[index]->index == location.section) {
			if (location.offset > sects[index]->len)
				return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
					"DWARF address exceeds the code section size", location.section, location.offset);
			section_index = index + 1;
			break;
		}
	if (!section_index || location.offset > UINT32_MAX)
		return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
			"DWARF code section or offset is invalid", location.section, location.offset);
	if (elf_machine != EM_RISCV) return true;
	int32 existing;
	if (!elf_find_reloc_symbol(location.section,
		static_cast<int32>(location.offset), false, existing)) {
		Symbol* symbol = static_cast<Symbol*>(StrbuffEalloc(syms));
		MemSet(symbol, 0, sizeof(*symbol));
		symbol->section = section_index;
		symbol->type = STT_NOTYPE;
		symbol->other = STV_DEFAULT;
		symbol->symv.key = static_cast<int32>(location.offset);
		nlocals++;
	}
	return true;
}

bool elf32_dwarf_submit_reference(const uni::DwarfReference& reference)
{
	if (dwarf_prepared || static_cast<unsigned>(reference.source_section) >= DwarfSectionCount ||
		!reference.storage_bits || reference.storage_bits > 64 ||
		reference.storage_bits % 8 || !reference.value_bits ||
		reference.value_bits > reference.storage_bits || reference.bit_offset)
		return FailDwarf(uni::DebuginfoErrorCode::UnsupportedOperation,
			"unsupported or late DWARF reference encoding");
	switch (reference.kind) {
	case uni::DwarfReferenceKind::DebugSectionOffset:
		if (static_cast<unsigned>(reference.target_section) >= DwarfSectionCount)
			return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
				"invalid DWARF target section kind");
		break;
	case uni::DwarfReferenceKind::CodeAddress:
		if (!EnsureDwarfLocation(reference.first_location)) return false;
		break;
	case uni::DwarfReferenceKind::AddressDifference:
	case uni::DwarfReferenceKind::AddressRange:
		if (reference.first_location.section != reference.second_location.section ||
			reference.first_location.offset < reference.second_location.offset ||
			!EnsureDwarfLocation(reference.first_location) ||
			!EnsureDwarfLocation(reference.second_location))
			return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
				"invalid DWARF address range", reference.first_location.section,
				reference.first_location.offset);
		break;
	default:
		return FailDwarf(uni::DebuginfoErrorCode::UnsupportedOperation,
			"unsupported DWARF reference kind");
	}
	DwarfPendingReference* pending = new DwarfPendingReference { reference, 0 };
	if (dwarf_last_reference) dwarf_last_reference->Next = pending;
	else dwarf_references = pending;
	dwarf_last_reference = pending;
	return true;
}

static bool PatchDwarfValue(DwarfContainerSection& section,
	const uni::DwarfReference& reference, uint64 value)
{
	unsigned size = reference.storage_bits / 8;
	if (reference.source_offset > section.Size ||
		size > section.Size - reference.source_offset)
		return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
			"DWARF reference lies outside its source section");
	uint64 mask = reference.value_bits == 64 ? UINT64_MAX :
		(uint64(1) << reference.value_bits) - 1;
	if (value & ~mask)
		return FailDwarf(uni::DebuginfoErrorCode::UnsupportedOperation,
			"DWARF reference value does not fit its field");
	for (unsigned index = 0; index < size; ++index) {
		uint8 part_mask = static_cast<uint8>(mask >> (index * 8));
		byte& part = section.Data[reference.source_offset + index];
		part = (part & ~part_mask) | (static_cast<uint8>(value >> (index * 8)) & part_mask);
	}
	return true;
}

static int DwarfRelocationType(uni::CodeFixupKind kind,
	const uni::DwarfReference& reference)
{
	if (elf_machine == EM_RISCV) {
		uni::CodeFixup fixup {};
		fixup.kind = kind;
		fixup.encoding.storage_bits = reference.storage_bits;
		fixup.encoding.value_bits = reference.value_bits;
		return uni::RISCVRelocationType(fixup);
	}
	if (kind != uni::CodeFixupKind::Absolute ||
		reference.value_bits != reference.storage_bits) return -1;
	if (reference.storage_bits == 32) {
		if (elf_machine == EM_386) return R_386_32;
		if (elf_machine == EM_ARM) return R_ARM_ABS32;
	}
	return -1;
}

static bool AddDwarfRelocation(DwarfContainerSection& section,
	const uni::DwarfReference& reference, uni::CodeFixupKind kind,
	const uni::DwarfCodeLocation& location, bool debug_section = false)
{
	int type = DwarfRelocationType(kind, reference);
	if (type < 0)
		return FailDwarf(uni::DebuginfoErrorCode::UnsupportedOperation,
			"target does not support this DWARF relocation");
	Reloc* relocation = malcof(Reloc);
	MemSet(relocation, 0, sizeof(*relocation));
	relocation->address = reference.source_offset;
	relocation->type = type;
	relocation->offset = kind == uni::CodeFixupKind::Subtract ? 0 : reference.addend;
	if (debug_section) {
		const DwarfContainerSection& target = dwarf_sections[
			static_cast<unsigned>(reference.target_section)];
		if (!target.Present || reference.target_offset > target.Size) {
			memf(relocation);
			return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
				"DWARF relocation target section or offset does not exist");
		}
		relocation->symbol = target.SymbolIndex;
		relocation->offset += reference.target_offset;
	}
	else if (elf_machine == EM_RISCV) {
		relocation->symbol_by_location = true;
		relocation->symbol_section = location.section;
		relocation->symbol_offset = location.offset;
	}
	else {
		for (int index = 0; index < nsects; ++index)
			if (sects[index]->index == location.section) {
				relocation->symbol = index + 2;
				break;
			}
		if (!relocation->symbol) {
			memf(relocation);
			return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
				"DWARF relocation target code section does not exist", location.section, location.offset);
		}
		relocation->offset += location.offset;
	}
	if (!elf_uses_rela() && !PatchDwarfValue(section, reference,
		static_cast<uint64>(relocation->offset))) {
		memf(relocation);
		return false;
	}
	if (section.Last) section.Last->next = relocation;
	else section.Head = relocation;
	section.Last = relocation;
	return true;
}

bool elf32_finalize_dwarf(uni::DebuginfoDiagnostic& diagnostic)
{
	if (dwarf_diagnostic.code != uni::DebuginfoErrorCode::None) {
		diagnostic = dwarf_diagnostic;
		return false;
	}
	if (dwarf_prepared) return true;
	auto prepare = [&]() -> bool {
		ndebugs = 0;
		for (unsigned index = 0; index < DwarfSectionCount; ++index)
			if (dwarf_sections[index].Present)
				dwarf_sections[index].SymbolIndex = nsects + nlocals + 2 + ndebugs++;
		for (DwarfPendingReference* pending = dwarf_references; pending; pending = pending->Next) {
			const uni::DwarfReference& reference = pending->Value;
			DwarfContainerSection& section = dwarf_sections[
				static_cast<unsigned>(reference.source_section)];
			if (!section.Present || reference.source_offset > section.Size ||
				reference.storage_bits / 8 > section.Size - reference.source_offset)
				return FailDwarf(uni::DebuginfoErrorCode::InvalidLocation,
					"DWARF reference source section or offset does not exist");
			if (reference.kind == uni::DwarfReferenceKind::DebugSectionOffset) {
				if (!AddDwarfRelocation(section, reference,
					uni::CodeFixupKind::Absolute, {}, true)) return false;
			}
			else if (reference.kind == uni::DwarfReferenceKind::CodeAddress) {
				if (!AddDwarfRelocation(section, reference,
					uni::CodeFixupKind::Absolute, reference.first_location)) return false;
			}
			else if (elf_machine == EM_RISCV) {
				// RISC-V psABI: SET/SUB advances and ADD/SUB ranges survive relaxation.
				uni::CodeFixupKind first = reference.kind == uni::DwarfReferenceKind::AddressDifference ?
					uni::CodeFixupKind::Set : uni::CodeFixupKind::Add;
				if (!AddDwarfRelocation(section, reference, first, reference.first_location) ||
					!AddDwarfRelocation(section, reference, uni::CodeFixupKind::Subtract,
						reference.second_location)) return false;
			}
			else if (!PatchDwarfValue(section, reference,
				reference.first_location.offset - reference.second_location.offset + reference.addend))
				return false;
		}
		return true;
	};
	bool result = prepare();
	if (result) dwarf_prepared = true;
	else {
		if (dwarf_diagnostic.code == uni::DebuginfoErrorCode::None)
			FailDwarf(uni::DebuginfoErrorCode::OutputRejected, "unable to resolve DWARF references");
		diagnostic = dwarf_diagnostic;
	}
	return result;
}

/* stabs debugging routines */
static void stabs32_linenum(const char* filename, int32_t linenumber, int32_t);
static void stabs32_output(int, void*);
static void stabs32_generate(void);
static void stabs32_cleanup(void);

static struct dbgffmt df_stabs = {
	"ELF32 (i386) stabs debug format for Linux/Unix",
	"stabs",
	null_debug_init,
	stabs32_linenum,
	null_debug_deflabel,
	null_debug_routine,
	null_debug_typevalue,
	stabs32_output,
	stabs32_cleanup
};

struct dbgffmt* elf32_debugs_arr[2] = { &df_stabs, NULL };
_ESYM_C macros_t elf_stdmac[];
static void elf_init(FILE* fp, ldfunc ldef, evalfunc eval);
static void elf_init_hack(FILE* fp, ldfunc ldef, evalfunc eval);
static int elf_set_info(enum geninfo type, char** val);
static int elf_make_section(char*, int, int, int);
static void elf_out(int32_t segto, const void* data, out_type type, uint64_t size, int32_t segment, int32_t wrt);
static void elf_deflabel(char* name, int32_t segment, int64_t offset, int is_global, char* special);
static int32_t elf_section_names(rostr name, int pass, int* bits);
static int32_t elf_segbase(int32_t segment);
static int elf_directive(char* directive, char* value, int pass);
static void elf_filename(char* inname, char* outname);
static void elf_cleanup(int debuginfo);

static void elf32_ensure_architecture_sections()
{
	if (elf_machine == EM_RISCV && !riscv_attributes) {
		int index = elf_make_section((char*)".riscv.attributes",
			SHT_RISCV_ATTRIBUTES, 0, 1);
		riscv_attributes = sects[index];
	}
	else if (elf_machine == EM_ARM && !arm_attributes) {
		int index = elf_make_section((char*)".ARM.attributes",
			SHT_ARM_ATTRIBUTES, 0, 1);
		arm_attributes = sects[index];
		elf32_write_arm_attributes();
	}
}

_ESYM_C
struct outffmt of_elf32 = {
	"ELF32 object files (e.g. Linux)",
	"elf32",
	0,
	elf32_debugs_arr,
	&df_stabs,
	elf_stdmac,
	elf_init,
	elf_set_info,
	elf_out,
	elf_deflabel,
	elf_section_names,
	elf_segbase,
	elf_directive,
	elf_filename,
	elf_cleanup
};

_ESYM_C
struct outffmt of_elf = {
	"ELF (short name for ELF32)",
	"elf",
	0,
	elf32_debugs_arr,
	&df_stabs,
	elf_stdmac,
	elf_init_hack,
	elf_set_info,
	elf_out,
	elf_deflabel,
	elf_section_names,
	elf_segbase,
	elf_directive,
	elf_filename,
	elf_cleanup
};
/* again, the stabs debugging stuff (code) */

/*
 * Special NASM section numbers which are used to define ELF special
 * symbols, which can be used with WRT to provide PIC and TLS
 * relocation types.
 */
static int32_t elf_gotpc_sect, elf_gotoff_sect;
static int32_t elf_got_sect, elf_plt_sect;
static int32_t elf_sym_sect, elf_tlsie_sect;

static void elf_init(FILE* fp, ldfunc ldef, evalfunc eval)
{
	elffp = fp;
	evaluate = eval;
	(void)ldef;                 /* placate optimisers */
	sects = NULL;
	nsects = sectlen = 0;
	syms = StrbuffNew((int32_t)sizeof(struct Symbol));
	nlocals = nglobs = ndebugs = 0;
	CleanupDwarfSections();
	bsym.Clear();
	strs = StrbuffNew(1L);
	StrbuffSend(strs, (pureptr_t)"\0", 1L);
	StrbuffSend(strs, (pureptr_t)elf_module, StrLength(elf_module) + 1);
	strslen = 2 + StrLength(elf_module);
	shstrtab = NULL;
	shstrtablen = shstrtabsize = 0;;
	add_sectname("", "");

	fwds = NULL;

	elf_gotpc_sect = SegAlloc();
	ldef("..gotpc", elf_gotpc_sect + 1, 0L, NULL, false, false, &of_elf32
	);
	elf_gotoff_sect = SegAlloc();
	ldef("..gotoff", elf_gotoff_sect + 1, 0L, NULL, false, false, &of_elf32
	);
	elf_got_sect = SegAlloc();
	ldef("..got", elf_got_sect + 1, 0L, NULL, false, false, &of_elf32
	);
	elf_plt_sect = SegAlloc();
	ldef("..plt", elf_plt_sect + 1, 0L, NULL, false, false, &of_elf32
	);
	elf_sym_sect = SegAlloc();
	ldef("..sym", elf_sym_sect + 1, 0L, NULL, false, false, &of_elf32
	);
	elf_tlsie_sect = SegAlloc();
	ldef("..tlsie", elf_tlsie_sect + 1, 0L, NULL, false, false, &of_elf32
	);

	def_seg = SegAlloc();
	riscv_attributes = NULL;
	arm_attributes = NULL;
	if (elf_machine == EM_RISCV) {
		int index = elf_make_section((char*)".riscv.attributes",
			SHT_RISCV_ATTRIBUTES, 0, 1);
		riscv_attributes = sects[index];
	}
	else if (elf_machine == EM_ARM) {
		int index = elf_make_section((char*)".ARM.attributes",
			SHT_ARM_ATTRIBUTES, 0, 1);
		arm_attributes = sects[index];
		elf32_write_arm_attributes();
	}
}

static void elf_init_hack(FILE* fp, ldfunc ldef, evalfunc eval)
{
	of_elf32.current_dfmt = of_elf.current_dfmt; /* Sync debugging format */
	elf_init(fp, ldef, eval);
}

static void elf_cleanup(int debuginfo)
{
	struct Reloc* r;
	int i;

	(void)debuginfo;

	elf_write();
	fclose(elffp);
	for (i = 0; i < nsects; i++) {
		if (sects[i]->type != SHT_NOBITS)
			StrbuffFree(sects[i]->data);
		if (sects[i]->head)
			StrbuffFree(sects[i]->rel);
		while (sects[i]->head) {
			r = sects[i]->head;
			sects[i]->head = sects[i]->head->next;
			memf(r);
		}
	}
	memf(sects);
	StrbuffFree(syms);
	bsym.Clear();
	StrbuffFree(strs);
	if (of_elf32.current_dfmt) {
		of_elf32.current_dfmt->cleanup();
	}
	CleanupDwarfSections();
}

static void add_sectname(rostr firsthalf, rostr secondhalf)
{
	int len = StrLength(firsthalf) + StrLength(secondhalf);
	while (shstrtablen + len + 1 > shstrtabsize)
		shstrtab = (char*)aasm_realloc(shstrtab, (shstrtabsize += SHSTR_DELTA));
	StrCopy(shstrtab + shstrtablen, firsthalf);
	StrAppend(shstrtab + shstrtablen, secondhalf);
	shstrtablen += len + 1;
}

static int elf_make_section(char* name, int type, int flags, int align)
{
	struct Section* s;

	s = (Section*)malc(sizeof(*s));

	if (type != SHT_NOBITS)
		s->data = StrbuffNew(1L);
	s->head = NULL;
	s->tail = &s->head;
	s->len = s->size = 0;
	s->nrelocs = 0;
	if (!StrCompare(name, ".text"))
		s->index = def_seg;
	else
		s->index = SegAlloc();
	add_sectname("", name);
	s->name = (char*)malc(1 + StrLength(name));
	StrCopy(s->name, name);
	s->type = type;
	s->flags = flags;
	s->align = align;
	s->gsyms = NULL;
	s->arm_mapping = ARM_MAPPING_NONE;

	if (nsects >= sectlen)
		sects = (Section**)aasm_realloc(sects, (sectlen += SECT_DELTA) * sizeof(*sects));
	sects[nsects++] = s;

	return nsects - 1;
}

//{TODO} name is readonly
static int32_t elf_section_names(rostr name, int pass, int* bits)
{
	char* p;
	uint32_t flags, flags_and, flags_or;
	uint32_t align;
	int type, i;

	/*
	 * Default is 32 bits.
	 */
	if (!name) {
		*bits = 32;
		return def_seg;
	}

	p = (char*)name;
	while (*p && !ascii_isspace(*p))
		p++;
	if (*p)
		*p++ = '\0';
	flags_and = flags_or = type = align = 0;

	while (*p && ascii_isspace(*p))
		p++;
	while (*p) {
		char* q = p;
		while (*p && !ascii_isspace(*p))
			p++;
		if (*p)
			*p++ = '\0';
		while (*p && ascii_isspace(*p))
			p++;

		if (!StrCompareNInsensitive(q, "align=", 6)) {
			align = atoins(q + 6);
			if (align == 0)
				align = 1;
			if ((align - 1) & align) {  /* means it's not a power of two */
				//--auto clean flag
				aasm_log(_LOG_ERROR, "section alignment %d is not a power of two", align);
				align = 1;
			}
		}
		else if (!StrCompareInsensitive(q, "alloc")) {
			flags_and |= SHF_ALLOC;
			flags_or |= SHF_ALLOC;
		}
		else if (!StrCompareInsensitive(q, "noalloc")) {
			flags_and |= SHF_ALLOC;
			flags_or &= ~SHF_ALLOC;
		}
		else if (!StrCompareInsensitive(q, "exec")) {
			flags_and |= SHF_EXECINSTR;
			flags_or |= SHF_EXECINSTR;
		}
		else if (!StrCompareInsensitive(q, "noexec")) {
			flags_and |= SHF_EXECINSTR;
			flags_or &= ~SHF_EXECINSTR;
		}
		else if (!StrCompareInsensitive(q, "write")) {
			flags_and |= SHF_WRITE;
			flags_or |= SHF_WRITE;
		}
		else if (!StrCompareInsensitive(q, "tls")) {
			flags_and |= SHF_TLS;
			flags_or |= SHF_TLS;
		}
		else if (!StrCompareInsensitive(q, "nowrite")) {
			flags_and |= SHF_WRITE;
			flags_or &= ~SHF_WRITE;
		}
		else if (!StrCompareInsensitive(q, "progbits")) {
			type = SHT_PROGBITS;
		}
		else if (!StrCompareInsensitive(q, "nobits")) {
			type = SHT_NOBITS;
		}
		else if (pass == 1) {
			//--auto clean flag
			aasm_log(_LOG_WARN, "Unknown section attribute '%s' ignored on declaration of section `%s'", q, name);
		}
	}

	if (!StrCompare(name, ".shstrtab") ||
		!StrCompare(name, ".symtab") ||
		!StrCompare(name, ".strtab")) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "attempt to redefine reserved section name `%s'", name);
		return NO_SEG;
	}

	for (i = 0; i < nsects; i++)
		if (!StrCompare(name, sects[i]->name))
			break;
	if (i == nsects) {
		const struct elf_known_section* ks = elf_known_sections;

		while (ks->name) {
			if (!StrCompare(name, ks->name))
				break;
			ks++;
		}

		type = type ? type : ks->type;
		align = align ? align : ks->align;
		flags = (ks->flags & ~flags_and) | flags_or;

		i = elf_make_section((char*)name, type, flags, align);
	}
	else if (pass == 1) {
		if ((type && sects[i]->type != type)
			|| (align && sects[i]->align != align)
			|| (flags_and && ((sects[i]->flags & flags_and) != flags_or))) {
			//--auto clean flag
			aasm_log(_LOG_WARN, "section attributes ignored on redeclaration of section `%s'", name);
		}
	}

	return sects[i]->index;
}

static void elf_deflabel(char* name, int32_t segment, int64_t offset,
	int is_global, char* special)
{
	int pos = strslen;
	struct Symbol* sym;
	bool special_used = false;
	bool tls_symbol = false;

#if defined(DEBUG) && DEBUG>2
	fprintf(stderr,
		" elf_deflabel: %s, seg=%ld, off=%ld, is_global=%d, %s\n",
		name, segment, offset, is_global, special);
#endif
	if (name[0] == '.' && name[1] == '.' && name[2] != '@') {
		/*
		 * This is a NASM special symbol. We never allow it into
		 * the ELF symbol table, even if it's a valid one. If it
		 * _isn't_ a valid one, we should barf immediately.
		 */
		if (StrCompare(name, "..gotpc") && StrCompare(name, "..gotoff") &&
			StrCompare(name, "..got") && StrCompare(name, "..plt") &&
			StrCompare(name, "..sym") && StrCompare(name, "..tlsie")) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "unrecognised special symbol `%s'", name);
		}
		return;
	}

	if (is_global == 3) {
		struct Symbol** s;
		/*
		 * Fix up a forward-reference symbol size from the first
		 * pass.
		 */
		for (s = &fwds; *s; s = &(*s)->nextfwd)
			if (!StrCompare((*s)->name, name)) {
				struct tokenval tokval;
				expr* e;
				char* p = special;

				while (*p && !ascii_isspace(*p))
					p++;
				while (*p && ascii_isspace(*p))
					p++;
				stdscan_reset();
				stdscan_bufptr = p;
				tokval.t_type = TOKEN_INVALID;
				e = evaluate(stdscan, NULL, &tokval, NULL, 1, NULL);
				if (e) {
					if (!is_simple(e)) {
						//--auto clean flag
						aasm_log(_LOG_ERROR, "cannot use relocatable expression as symbol size");
					}
					else
						(*s)->size = reloc_value(e);
				}

				/*
				 * Remove it from the list of unresolved sizes.
				 */
				memf((*s)->name);
				*s = (*s)->nextfwd;
				return;
			}
		return;                 /* it wasn't an important one */
	}

	StrbuffSend(strs, name, (int32_t)(1 + StrLength(name)));
	strslen += 1 + StrLength(name);

	sym = (Symbol*)StrbuffEalloc(syms);

	MemSet(&sym->symv, 0, sizeof(struct rbtree));

	sym->strpos = pos;
	sym->type = is_global ? SYM_GLOBAL : 0;
	sym->other = STV_DEFAULT;
	sym->weak = false;
	sym->arm_thumb = false;
	sym->size = 0;
	if (segment == NO_SEG)
		sym->section = SHN_ABS;
	else {
		int i;
		sym->section = SHN_UNDEF;
		if (nsects == 0 && segment == def_seg) {
			int tempint;
			if (segment != elf_section_names((char*)".text", 2, &tempint)) {
				//--auto clean flag
				aasm_log(_LOG_PANIC, "strange segment conditions in ELF driver");
			}
			sym->section = nsects;
		}
		else {
			for (i = 0; i < nsects; i++)
				if (segment == sects[i]->index) {
					sym->section = i + 1;
					break;
				}
		}
	}

	if (is_global == 2) {
		sym->size = offset;
		sym->symv.key = 0;
		sym->section = SHN_COMMON;
		/*
		 * We have a common variable. Check the special text to see
		 * if it's a valid number and power of two; if so, store it
		 * as the alignment for the common variable.
		 */
		if (special) {
			bool err = 0;
			sym->symv.key = readnum(special, &err);
			if (err) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "alignment constraint `%s' is not a valid number", special);
			}
			else if ((sym->symv.key | (sym->symv.key - 1))
				!= 2 * sym->symv.key - 1) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "alignment constraint `%s' is not a power of two", special);
			}
		}
		special_used = true;
	}
	else
		sym->symv.key = (sym->section == SHN_UNDEF ? 0 : offset);
	if (elf_machine == EM_ARM && elf_arm_instruction_set == 1 &&
		sym->section > 0 && sym->section <= nsects &&
		(sects[sym->section - 1]->flags & SHF_EXECINSTR) &&
		(sym->type & SYM_GLOBAL))
		sym->arm_thumb = true;

	if (sym->type == SYM_GLOBAL && sym->section == SHN_UNDEF && special) {
		while (*special) {
			while (ascii_isspace(*special)) ++special;
			int n = StrSpanExclude(special, " \t");
			if (!n) break;
			if (!StrCompareNInsensitive(special, "weak", n))
				sym->weak = true;
			else if (!StrCompareNInsensitive(special, "tls", n))
				tls_symbol = true;
			else if (!StrCompareNInsensitive(special, "hidden", n))
				sym->other = STV_HIDDEN;
			else if (!StrCompareNInsensitive(special, "protected", n))
				sym->other = STV_PROTECTED;
			else if (!StrCompareNInsensitive(special, "internal", n))
				sym->other = STV_INTERNAL;
			else break;
			special_used = true;
			special += n;
		}
	}

	if (sym->type == SYM_GLOBAL) {
		/*
		 * If sym->section == SHN_ABS, then the first line of the
		 * else section would cause a core dump, because its a reference
		 * beyond the end of the section array.
		 * This behaviour is exhibited by this code:
		 *     GLOBAL crash_aasm
		 *     crash_aasm equ 0
		 * To avoid such a crash, such requests are silently discarded.
		 * This may not be the best solution.
		 */
		if (sym->section == SHN_UNDEF || sym->section == SHN_COMMON) {
			if (!bsym.Set(segment, nglobs))
				aasm_log(_LOG_FATAL, "unable to store an ELF32 symbol mapping");
		}
		else if (sym->section != SHN_ABS) {
			/*
			 * This is a global symbol; so we must add it to the rbtree
			 * of global symbols in its section.
			 *
			 * In addition, we check the special text for symbol
			 * type and size information.
			 */
			sects[sym->section - 1]->gsyms = rbtree::rb_insert(sects[sym->section - 1]->gsyms, &sym->symv);

			if (special) {
				int n = StrSpanExclude(special, " \t");

				if (!StrCompareNInsensitive(special, "function", n))
					sym->type |= STT_FUNC;
				else if (!StrCompareNInsensitive(special, "data", n) ||
					!StrCompareNInsensitive(special, "object", n))
					sym->type |= STT_OBJECT;
				else if (!StrCompareNInsensitive(special, "notype", n))
					sym->type |= STT_NOTYPE;
				else if (!StrCompareNInsensitive(special, "tls", n))
					tls_symbol = true;
				else {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "unrecognised symbol type `%.*s'", n, special);
				}
				special += n;

				while (ascii_isspace(*special))
					++special;
				if (*special) {
					n = StrSpanExclude(special, " \t");
					if (!StrCompareNInsensitive(special, "default", n))
						sym->other = STV_DEFAULT;
					else if (!StrCompareNInsensitive(special, "internal", n))
						sym->other = STV_INTERNAL;
					else if (!StrCompareNInsensitive(special, "hidden", n))
						sym->other = STV_HIDDEN;
					else if (!StrCompareNInsensitive(special, "protected", n))
						sym->other = STV_PROTECTED;
					else
						n = 0;
					special += n;
				}
				while (ascii_isspace(*special)) ++special;
				n = StrSpanExclude(special, " \t");
				if (n == 4 && !StrCompareNInsensitive(special, "weak", n)) {
					sym->weak = true;
					special += n;
				}

				if (*special) {
					struct tokenval tokval;
					expr* e;
					int fwd = 0;
					char* saveme = stdscan_bufptr;      /* bugfix? fbk 8/10/00 */

					while (special[n] && ascii_isspace(special[n]))
						n++;
					/*
					 * We have a size expression; attempt to
					 * evaluate it.
					 */
					stdscan_reset();
					stdscan_bufptr = special + n;
					tokval.t_type = TOKEN_INVALID;
					e = evaluate(stdscan, NULL, &tokval, &fwd, 0, NULL);
					if (fwd) {
						sym->nextfwd = fwds;
						fwds = sym;
						sym->name = StrHeap(name);
					}
					else if (e) {
						if (!is_simple(e)) {
							//--auto clean flag
							aasm_log(_LOG_ERROR, "cannot use relocatable expression as symbol size");
						}
						else
							sym->size = reloc_value(e);
					}
					stdscan_bufptr = saveme;    /* bugfix? fbk 8/10/00 */
				}
				special_used = true;
			}
		}
		sym->globnum = nglobs;
		nglobs++;
	}
	else
		nlocals++;

	if (special && !special_used) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "no special symbol features supported here");
	}
	if (tls_symbol || (sym->section > 0 && sym->section <= nsects &&
		(sects[sym->section - 1]->flags & SHF_TLS)))
		sym->type = (sym->type & 0xf0) | STT_TLS;
}

static struct Section* elf_find_section(int32_t segment)
{
	for (int index = 0; index < nsects; index++)
		if (sects[index]->index == segment) return sects[index];
	return NULL;
}

static void elf_add_mapping_symbol(struct Section* section, const char* name)
{
	int section_number = 0;
	for (int index = 0; index < nsects; index++)
		if (sects[index] == section) {
			section_number = index + 1;
			break;
		}
	if (!section_number) {
		aasm_log(_LOG_PANIC, "ARM ELF32 mapping symbol has no section");
		return;
	}
	int pos = strslen;
	StrbuffSend(strs, (pureptr_t)name,
		static_cast<int32_t>(StrLength(name) + 1));
	strslen += StrLength(name) + 1;
	struct Symbol* symbol = (Symbol*)StrbuffEalloc(syms);
	MemSet(symbol, 0, sizeof(*symbol));
	symbol->strpos = pos;
	symbol->section = section_number;
	symbol->other = STV_DEFAULT;
	symbol->symv.key = section->len;
	nlocals++;
}

static void elf_note_arm_mapping(struct Section* section,
	uni::CodeendOutputType type, bool thumb)
{
	if (elf_machine != EM_ARM || section->type != SHT_PROGBITS ||
		!(section->flags & SHF_EXECINSTR)) return;
	uint8_t mapping = type != uni::CodeendOutputType::Instruction ?
		ARM_MAPPING_DATA :
		(thumb ? ARM_MAPPING_T32 : ARM_MAPPING_A32);
	if (mapping == section->arm_mapping) return;
	elf_add_mapping_symbol(section,
		mapping == ARM_MAPPING_DATA ? "$d" :
		(mapping == ARM_MAPPING_T32 ? "$t" : "$a"));
	section->arm_mapping = mapping;
}

void elf32_note_output(const uni::CodeendOutput& output)
{
	if (elf_machine != EM_ARM) return;
	struct Section* section = elf_find_section(output.section);
	if (!section && output.section == def_seg) {
		int bits;
		elf_section_names((char*)".text", 2, &bits);
		section = elf_find_section(output.section);
	}
	if (!section) {
		aasm_log(_LOG_PANIC, "ARM ELF32 output has an invalid section");
		return;
	}
	elf_note_arm_mapping(section, output.type,
		elf_arm_instruction_set == 1);
}

static struct Reloc* elf_add_reloc_at(struct Section* sect, uint32_t address,
	int32_t segment, int type, int32_t offset = 0)
{
	struct Reloc* r;

	r = *sect->tail = malcof(Reloc);
	sect->tail = &r->next;
	r->next = NULL;

	r->address = address;
	if (segment == NO_SEG)
		r->symbol = 0;
	else {
		int i;
		r->symbol = 0;
		for (i = 0; i < nsects; i++)
			if (segment == sects[i]->index)
				r->symbol = i + 2;
		if (!r->symbol)
			r->symbol = GLOBAL_TEMP_BASE + bsym.Get(segment);
	}
	r->type = type;
	r->offset = offset;
	r->symbol_by_location = false;
	r->symbol_section = NO_SEG;
	r->symbol_offset = 0;
	r->symbol_global = false;

	sect->nrelocs++;
	return r;
}

static void elf_add_reloc(struct Section* sect, int32_t segment, int type,
	int32_t offset = 0)
{
	elf_add_reloc_at(sect, sect->len, segment, type, offset);
}

static bool elf_find_reloc_symbol(int32_t segment, int32_t offset,
	bool global, int32_t& result)
{
	int32_t section = SHN_UNDEF;
	for (int index = 0; index < nsects; index++)
		if (segment == sects[index]->index) {
			section = index + 1;
			break;
		}
	if (section == SHN_UNDEF) return false;

	int32_t local = 0;
	struct Symbol* symbol;
	StrbuffRewind(syms);
	while ((symbol = (Symbol*)StrbuffEread(syms))) {
		bool symbol_global = !!(symbol->type & SYM_GLOBAL);
		if (symbol_global == global && symbol->section == section &&
			symbol->symv.key == offset) {
			result = symbol_global ?
				GLOBAL_TEMP_BASE + symbol->globnum : -(local + 1);
			return true;
		}
		if (!symbol_global) local++;
	}
	return false;
}

static int32_t elf_find_local_reloc_symbol(int32_t segment, int32_t offset)
{
	int32_t symbol = 0;
	return elf_find_reloc_symbol(segment, offset, false, symbol) ? symbol : 0;
}

static bool elf_add_local_reloc(struct Section* sect, uint32_t address,
	int32_t segment, int32_t offset, int type)
{
	int32_t symbol = elf_find_local_reloc_symbol(segment, offset);
	if (!symbol) {
		aasm_log(_LOG_PANIC,
			"RISC-V ELF32 low relocation has no matching local anchor");
		return false;
	}
	struct Reloc* relocation = *sect->tail = malcof(Reloc);
	sect->tail = &relocation->next;
	relocation->next = NULL;
	relocation->address = address;
	relocation->symbol = symbol;
	relocation->type = type;
	relocation->offset = 0;
	relocation->symbol_by_location = false;
	relocation->symbol_section = NO_SEG;
	relocation->symbol_offset = 0;
	relocation->symbol_global = false;
	sect->nrelocs++;
	return true;
}

static void elf_add_riscv_relax_reloc(
	struct Section* sect, uint32_t address)
{
	elf_add_reloc_at(sect, address, NO_SEG, R_RISCV_RELAX, 0);
}

static uint64_t arm32_field_mask(unsigned bits)
{
	return bits >= 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
}

static int arm32_reloc_type(const uni::CodeFixup& fixup)
{
	if (fixup.kind == uni::CodeFixupKind::Absolute) {
		if (fixup.encoding.storage_bits == 8) return R_ARM_ABS8;
		if (fixup.encoding.storage_bits == 16) return R_ARM_ABS16;
		if (fixup.encoding.storage_bits == 32) return R_ARM_ABS32;
	}
	if (fixup.kind == uni::CodeFixupKind::Branch &&
		fixup.encoding.storage_bits == 32 &&
		fixup.encoding.value_bits == 26) return R_ARM_JUMP24;
	if (fixup.kind == uni::CodeFixupKind::Branch &&
		fixup.encoding.storage_bits == 16 &&
		fixup.encoding.value_bits == 12) return R_ARM_THM_JUMP11;
	if (fixup.kind == uni::CodeFixupKind::Branch &&
		fixup.encoding.storage_bits == 16 &&
		fixup.encoding.value_bits == 9) return R_ARM_THM_JUMP8;
	if (fixup.kind == uni::CodeFixupKind::Call &&
		fixup.encoding.storage_bits == 32 &&
		fixup.encoding.value_bits == 26) return R_ARM_CALL;
	if (fixup.kind == uni::CodeFixupKind::Low &&
		fixup.encoding.storage_bits == 32 &&
		fixup.encoding.value_bits == 32) return R_ARM_MOVW_ABS_NC;
	if (fixup.kind == uni::CodeFixupKind::High &&
		fixup.encoding.storage_bits == 32 &&
		fixup.encoding.value_bits == 32) return R_ARM_MOVT_ABS;
	return -1;
}

static bool arm32_encode_addend(const uni::CodeFixup& fixup,
	uint64_t& storage)
{
	const uni::CodeFixupEncoding& encoding = fixup.encoding;
	int64_t value;
	switch (fixup.kind) {
	case uni::CodeFixupKind::Absolute:
	case uni::CodeFixupKind::Low:
		value = fixup.addend;
		break;
	case uni::CodeFixupKind::High:
		value = fixup.addend >> 16;
		break;
	case uni::CodeFixupKind::Branch:
	case uni::CodeFixupKind::Call:
		value = fixup.addend - fixup.pc_bias;
		break;
	default:
		return false;
	}
	if (encoding.right_shift) {
		uint64_t alignment = UINT64_C(1) << encoding.right_shift;
		if (static_cast<uint64_t>(value) & (alignment - 1)) {
			aasm_log(_LOG_ERROR, "ARM32 relocation addend is unaligned");
			return false;
		}
		value >>= encoding.right_shift;
	}
	if (encoding.field_count) {
		for (unsigned index = 0; index < encoding.field_count; index++) {
			const uni::CodeFixupEncoding::Field& field = encoding.fields[index];
			uint64_t mask = arm32_field_mask(field.value_bits);
			storage &= ~(mask << field.bit_offset);
			storage |= ((static_cast<uint64_t>(value) >> field.value_offset) &
				mask) << field.bit_offset;
		}
	}
	else {
		uint64_t mask = arm32_field_mask(encoding.storage_bits);
		storage = static_cast<uint64_t>(value) & mask;
	}
	return true;
}

static void elf32_emit_arm_fixup(const uni::CodeFixup& fixup)
{
	struct Section* section = elf_find_section(fixup.section);
	if (!section) {
		aasm_log(_LOG_PANIC, "ARM ELF32 fixup has an invalid section");
		return;
	}
	if (section->len != fixup.offset) {
		aasm_log(_LOG_PANIC, "ARM ELF32 fixup is not at the section end");
		return;
	}
	if (fixup.target_section == NO_SEG || fixup.legacy_wrt != NO_SEG) {
		aasm_log(_LOG_ERROR, "ARM ELF32 fixup has an invalid target");
		return;
	}
	if (fixup.kind == uni::CodeFixupKind::Low &&
		(fixup.pair.role != uni::CodeFixupPairRole::Head ||
		fixup.pair.section != fixup.section ||
		fixup.pair.offset != fixup.offset)) {
		aasm_log(_LOG_PANIC, "ARM ELF32 low relocation has an invalid pair");
		return;
	}
	if (fixup.kind == uni::CodeFixupKind::High &&
		(fixup.pair.role != uni::CodeFixupPairRole::Tail ||
		fixup.pair.section != fixup.section ||
		fixup.pair.offset >= fixup.offset)) {
		aasm_log(_LOG_PANIC, "ARM ELF32 high relocation has an invalid pair");
		return;
	}
	int type = arm32_reloc_type(fixup);
	if (type < 0) {
		aasm_log(_LOG_ERROR, "unsupported ARM ELF32 relocation");
		return;
	}
	uint64_t storage = fixup.initial_value;
	if (!arm32_encode_addend(fixup, storage)) return;
	LitEndian<uint64_t, true> bytes;
	bytes = storage;
	elf_note_arm_mapping(section,
		fixup.kind == uni::CodeFixupKind::Absolute ?
			uni::CodeendOutputType::RawData :
			uni::CodeendOutputType::Instruction,
		elf_arm_instruction_set == 1);
	elf_add_reloc(section, fixup.target_section, type);
	elf_sect_write(section, bytes.v, fixup.encoding.storage_bits / 8);
}

static void elf32_emit_riscv_fixup(const uni::CodeFixup& fixup)
{
	struct Section* section = NULL;
	for (int index = 0; index < nsects; index++)
		if (sects[index]->index == fixup.section) {
			section = sects[index];
			break;
		}
	if (!section) {
		aasm_log(_LOG_PANIC, "RISC-V ELF32 fixup has an invalid section");
		return;
	}
	if (fixup.kind == uni::CodeFixupKind::Alignment) {
		if (fixup.placement != uni::CodeFixupPlacement::AppendStorage ||
			section->len != fixup.offset) {
			aasm_log(_LOG_PANIC,
				"RISC-V ELF32 alignment fixup is not at the section end");
			return;
		}
		if (fixup.addend <= 0 ||
			(fixup.initial_value != 2 && fixup.initial_value != 4) ||
			fixup.addend % static_cast<int64_t>(fixup.initial_value)) {
			aasm_log(_LOG_ERROR, "invalid RISC-V alignment relocation");
			return;
		}
		elf_add_reloc_at(section, static_cast<uint32_t>(fixup.offset),
			NO_SEG, R_RISCV_ALIGN,
			static_cast<int32_t>(fixup.addend));
		uint8_t padding[256];
		size_t instruction_size = static_cast<size_t>(fixup.initial_value);
		for (size_t index = 0; index < sizeof(padding); index += instruction_size) {
			padding[index] = instruction_size == 2 ? 0x01 : 0x13;
			padding[index + 1] = 0;
			if (instruction_size == 4) {
				padding[index + 2] = 0;
				padding[index + 3] = 0;
			}
		}
		for (int64_t remaining = fixup.addend; remaining > 0;) {
			size_t chunk = remaining < static_cast<int64_t>(sizeof(padding)) ?
				static_cast<size_t>(remaining) : sizeof(padding);
			elf_sect_write(section, padding, chunk);
			remaining -= chunk;
		}
		return;
	}
	if (fixup.target_section == NO_SEG || fixup.legacy_wrt != NO_SEG) {
		aasm_log(_LOG_ERROR, "RISC-V ELF32 fixup has an invalid target");
		return;
	}
	int type = uni::RISCVRelocationType(fixup);
	if (type < 0) {
		aasm_log(_LOG_ERROR, "unsupported RISC-V ELF32 relocation");
		return;
	}
	if ((type == R_RISCV_PCREL_HI20 || type == R_RISCV_GOT_HI20 ||
		type == R_RISCV_TLS_GD_HI20 || type == R_RISCV_TLS_GOT_HI20) &&
		(fixup.pair.role != uni::CodeFixupPairRole::Head ||
		fixup.pair.section != fixup.section ||
		fixup.pair.offset != fixup.offset)) {
		aasm_log(_LOG_PANIC, "RISC-V ELF32 high relocation has an invalid pair");
		return;
	}
	if ((type == R_RISCV_PCREL_LO12_I ||
		type == R_RISCV_PCREL_LO12_S) &&
		(fixup.pair.role != uni::CodeFixupPairRole::Tail ||
		fixup.pair.section != fixup.section ||
		fixup.pair.offset >= fixup.offset)) {
		aasm_log(_LOG_PANIC, "RISC-V ELF32 low relocation has an invalid pair");
		return;
	}
	bool unsigned_leb128 = fixup.encoding.form ==
		uni::CodeFixupEncodingForm::UnsignedLeb128;
	if (unsigned_leb128 &&
		fixup.placement != uni::CodeFixupPlacement::ExistingStorage) {
		aasm_log(_LOG_PANIC,
			"RISC-V ELF32 ULEB128 relocation must reference existing storage");
		return;
	}
	if (unsigned_leb128 && fixup.kind == uni::CodeFixupKind::Subtract &&
		fixup.addend != 0) {
		aasm_log(_LOG_ERROR,
			"RISC-V ELF32 SUB_ULEB128 relocation has a non-zero addend");
		return;
	}
	LitEndian<uint64_t, true> bytes;
	bytes = fixup.initial_value;
	size_t size = fixup.encoding.storage_bits / 8;
	if (fixup.placement == uni::CodeFixupPlacement::AppendStorage) {
		if (section->len != fixup.offset) {
			aasm_log(_LOG_PANIC,
				"RISC-V ELF32 fixup is not at the section end");
			return;
		}
	}
	else if (fixup.offset > section->len ||
		size > section->len - fixup.offset) {
		aasm_log(_LOG_PANIC,
			"RISC-V ELF32 fixup does not reference existing storage");
		return;
	}
	if (unsigned_leb128) {
		uint8_t encoded[10];
		StrbuffPopx(section->data, fixup.offset, encoded, size);
		for (size_t index = 0; index < size; index++) {
			bool continuation = !!(encoded[index] & 0x80);
			if (continuation != (index + 1 < size)) {
				aasm_log(_LOG_PANIC,
					"RISC-V ELF32 ULEB128 relocation has invalid storage");
				return;
			}
		}
	}
	uint32_t address = static_cast<uint32_t>(fixup.offset);
	if (type == R_RISCV_PCREL_LO12_I ||
		type == R_RISCV_PCREL_LO12_S) {
		if (!elf_add_local_reloc(section, address, fixup.pair.section,
			static_cast<int32_t>(fixup.pair.offset), type)) return;
	}
	else {
		struct Reloc* relocation = elf_add_reloc_at(section, address,
			fixup.target_section, type, static_cast<int32_t>(fixup.addend));
		if (fixup.target.kind == uni::CodeFixupTargetKind::Symbol) {
			relocation->symbol_by_location = true;
			relocation->symbol_section = fixup.target.section;
			relocation->symbol_offset = static_cast<int32_t>(fixup.target.offset);
			relocation->symbol_global = fixup.target.global;
		}
	}
	if (fixup.relaxable && uni::RISCVFixupSupportsRelaxation(fixup))
		elf_add_riscv_relax_reloc(section, address);
	if (fixup.placement == uni::CodeFixupPlacement::AppendStorage)
		elf_sect_write(section, bytes.v, size);
}

void elf32_emit_fixup(const uni::CodeFixup& fixup)
{
	if (debug_backend && fixup.placement == uni::CodeFixupPlacement::AppendStorage)
		debug_backend->setCodePosition({ fixup.section, fixup.offset });
	switch (static_cast<uni::lango::ArchitectureKind>(
		fixup.architecture_kind)) {
	case uni::lango::ArchitectureKind::RISCV:
		elf32_emit_riscv_fixup(fixup);
		break;
	case uni::lango::ArchitectureKind::ARM32:
		elf32_emit_arm_fixup(fixup);
		break;
	default:
		aasm_log(_LOG_PANIC, "invalid architecture reached ELF32 fixup output");
		break;
	}
}

/*
 * This routine deals with ..got and ..sym relocations: the more
 * complicated kinds. In shared-library writing, some relocations
 * with respect to global symbols must refer to the precise symbol
 * rather than referring to an offset from the base of the section
 * _containing_ the symbol. Such relocations call to this routine,
 * which searches the symbol list for the symbol in question.
 *
 * R_386_GOT32 references require the _exact_ symbol address to be
 * used; R_386_32 references can be at an offset from the symbol.
 * The boolean argument `exact' tells us this.
 *
 * Return value is the adjusted value of `addr', having become an
 * offset from the symbol rather than the section. Should always be
 * zero when returning from an exact call.
 *
 * Limitation: if you define two symbols at the same place,
 * confusion will occur.
 *
 * Inefficiency: we search, currently, using a linked list which
 * isn't even necessarily sorted.
 */
static int32_t elf_add_gsym_reloc(struct Section* sect,
	int32_t segment, uint32_t offset,
	int type, bool exact)
{
	struct Reloc* r;
	struct Section* s;
	struct Symbol* sym;
	struct rbtree* srb;
	int i;

	/*
	 * First look up the segment/offset pair and find a global
	 * symbol corresponding to it. If it's not one of our segments,
	 * then it must be an external symbol, in which case we're fine
	 * doing a normal elf_add_reloc after first sanity-checking
	 * that the offset from the symbol is zero.
	 */
	s = NULL;
	for (i = 0; i < nsects; i++)
		if (segment == sects[i]->index) {
			s = sects[i];
			break;
		}
	if (!s) {
		if (exact && offset != 0) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "unable to find a suitable global symbol for this reference");
		}
		else
			elf_add_reloc(sect, segment, type);
		return offset;
	}

	srb = s->gsyms->rb_search(offset);
	if (!srb || (exact && srb->key != offset)) {
		//--auto clean flag
		aasm_log(_LOG_ERROR, "unable to find a suitable global symbol for this reference");
		return 0;
	}
	sym = container_of(srb, struct Symbol, symv);

	r = *sect->tail = malcof(Reloc);
	sect->tail = &r->next;
	r->next = NULL;

	r->address = sect->len;
	r->symbol = GLOBAL_TEMP_BASE + sym->globnum;
	r->offset = 0;
	r->type = type;
	r->symbol_by_location = false;
	r->symbol_section = NO_SEG;
	r->symbol_offset = 0;
	r->symbol_global = false;

	sect->nrelocs++;

	return offset - sym->symv.key;
}

static void elf_out(int32_t segto, const void* data,
	enum out_type type, uint64_t size,
	int32_t segment, int32_t wrt)
{
	struct Section* s;
	int32_t addr;
	LitEndian<uint32_t, true> mydata;
	int i;
	static struct symlininfo sinfo;

	/*
	 * handle absolute-assembly (structure definitions)
	 */
	if (segto == NO_SEG) {
		if (type != OUT_RESERVE) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "attempt to assemble code in [ABSOLUTE] space");
		}
		return;
	}

	s = NULL;
	for (i = 0; i < nsects; i++)
		if (segto == sects[i]->index) {
			s = sects[i];
			break;
		}
	if (!s) {
		int tempint;            /* ignored */
		if (segto != elf_section_names((char*)".text", 2, &tempint)) {
			//--auto clean flag
			aasm_log(_LOG_PANIC, "strange segment conditions in ELF driver");
		}
		else {
			s = sects[nsects - 1];
			i = nsects - 1;
		}
	}

	/* again some stabs debugging stuff */
	if (debug_backend) debug_backend->setCodePosition({ segto, s->len });
	if (of_elf32.current_dfmt) {
		sinfo.offset = s->len;
		sinfo.section = i;
		sinfo.name = s->name;
		of_elf32.current_dfmt->debug_output(TY_STABSSYMLIN, &sinfo);
	}
	/* end of debugging stuff */

	if (s->type == SHT_NOBITS && type != OUT_RESERVE) {
		//--auto clean flag
		aasm_log(_LOG_WARN, "attempt to initialize memory in BSS section `%s': ignored", s->name);
		s->len += realsize(type, size);
		return;
	}

	if (type == OUT_RESERVE) {
		if (s->type == SHT_PROGBITS) {
			//--auto clean flag
			aasm_log(_LOG_WARN, "uninitialized space declared in non-BSS section `%s': zeroing", s->name);
			elf_sect_write(s, NULL, size);
		}
		else
			s->len += size;
	}
	else if (type == OUT_RAWDATA) {
		if (segment != NO_SEG) {
			//--auto clean flag
			aasm_log(_LOG_PANIC, "OUT_RAWDATA with other than NO_SEG");
		}
		elf_sect_write(s, (uint8*)data, size);
	}
	else if (type == OUT_ADDRESS) {
		bool gnu16 = false;
		addr = *(int64_t*)data;
		if (segment != NO_SEG) {
			if (segment % 2) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "ELF format does not support segment base references");
			}
			else {
				if (wrt == NO_SEG) {
					if (size == 2) {
						gnu16 = true;
						elf_add_reloc(s, segment, R_386_16);
					}
					else {
						elf_add_reloc(s, segment, R_386_32);
					}
				}
				else if (wrt == elf_gotpc_sect + 1) {
					/*
					 * The user will supply GOT relative to $$. ELF
					 * will let us have GOT relative to $. So we
					 * need to fix up the data item by $-$$.
					 */
					addr += s->len;
					elf_add_reloc(s, segment, R_386_GOTPC);
				}
				else if (wrt == elf_gotoff_sect + 1) {
					elf_add_reloc(s, segment, R_386_GOTOFF);
				}
				else if (wrt == elf_tlsie_sect + 1) {
					addr = elf_add_gsym_reloc(s, segment, addr,
						R_386_TLS_IE, true);
				}
				else if (wrt == elf_got_sect + 1) {
					addr = elf_add_gsym_reloc(s, segment, addr,
						R_386_GOT32, true);
				}
				else if (wrt == elf_sym_sect + 1) {
					if (size == 2) {
						gnu16 = true;
						addr = elf_add_gsym_reloc(s, segment, addr,
							R_386_16, false);
					}
					else {
						addr = elf_add_gsym_reloc(s, segment, addr,
							R_386_32, false);
					}
				}
				else if (wrt == elf_plt_sect + 1) {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "ELF format cannot produce non-PC-relative PLT references");
				}
				else {
					//--auto clean flag
					aasm_log(_LOG_ERROR, "ELF format does not support this use of WRT");
					wrt = NO_SEG;       /* we can at least _try_ to continue */
				}
			}
		}
		if (gnu16) {
			//--auto clean flag
			log_warnt = ERR_WARN_GNUELF;
			aasm_log(_LOG_WARN, "16-bit relocations in ELF is a GNU extension");
			mydata = addr;
		}
		else {
			if (size != 4 && segment != NO_SEG) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "Unsupported non-32-bit ELF relocation");
			}
			mydata = addr;
		}
		elf_sect_write(s, mydata.v, size);
	}
	else if (type == OUT_REL2ADR) {
		if (segment == segto) {
			//--auto clean flag
			aasm_log(_LOG_PANIC, "intra-segment OUT_REL2ADR");
		}
		if (segment != NO_SEG && segment % 2) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "ELF format does not support segment base references");
		}
		else {
			//--auto clean flag
			if (wrt == NO_SEG) {
				log_warnt = ERR_WARN_GNUELF;
				aasm_log(_LOG_WARN, "16-bit relocations in ELF is a GNU extension");
				elf_add_reloc(s, segment, R_386_PC16);
			}
			else {
				aasm_log(_LOG_ERROR, "Unsupported non-32-bit ELF relocation");
			}
		}
		mydata = *(int64_t*)data - size;
		elf_sect_write(s, mydata.v, 2L);
	}
	else if (type == OUT_REL4ADR) {
		if (segment == segto) {
			//--auto clean flag
			aasm_log(_LOG_PANIC, "intra-segment OUT_REL4ADR");
		}
		if (segment != NO_SEG && segment % 2) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "ELF format does not support segment base references");
		}
		else {
			if (wrt == NO_SEG) {
				elf_add_reloc(s, segment, R_386_PC32);
			}
			else if (wrt == elf_plt_sect + 1) {
				elf_add_reloc(s, segment, R_386_PLT32);
			}
			else if (wrt == elf_gotpc_sect + 1 ||
				wrt == elf_gotoff_sect + 1 ||
				wrt == elf_got_sect + 1) {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "ELF format cannot produce PC-relative GOT references");
			}
			else {
				//--auto clean flag
				aasm_log(_LOG_ERROR, "ELF format does not support this use of WRT");
				wrt = NO_SEG;   /* we can at least _try_ to continue */
			}
		}
		mydata = *(int64_t*)data - size;
		elf_sect_write(s, mydata.v, 4L);
	}
}

static void elf_write(void)
{
	int align;
	char* p;
	int i;

	Strbuff* symtab;
	int32_t symtablen, symtablocal;
	if (riscv_attributes) {
		uint8_t attributes[512];
		size_t length = riscv_target.BuildAttributes(
			attributes, sizeof(attributes));
		if (!length)
			aasm_log(_LOG_PANIC, "unable to build RISC-V ELF attributes");
		else {
			StrbuffSend(riscv_attributes->data, attributes, length);
			riscv_attributes->len += length;
		}
		elf_flags = riscv_target.Flags();
	}

	/*
	 * Work out how many sections we will have. We have SHN_UNDEF,
	 * then the flexible user sections, then the fixed sections
	 * `.shstrtab', `.symtab' and `.strtab', then optionally
	 * relocation sections for the user sections.
	 */
	nsections = sec_numspecial + 1;
	add_sectname("", ".shstrtab");
	add_sectname("", ".symtab");
	add_sectname("", ".strtab");
	for (i = 0; i < nsects; ++i) {
		++nsections;
		if (sects[i]->head) {
			++nsections;
			add_sectname((elf_uses_rela() ? ".rela" : ".rel"), sects[i]->name);
		}
	}
	for (unsigned kind = 0; kind < DwarfSectionCount; ++kind) {
		DwarfContainerSection& section = dwarf_sections[kind];
		if (!section.Present) continue;
		section.Index = nsections++;
		add_sectname("", DwarfSectionName(kind));
		if (section.Head) {
			++nsections;
			add_sectname((elf_uses_rela() ? ".rela" : ".rel"), DwarfSectionName(kind));
		}
	}
	if (of_elf32.current_dfmt == &df_stabs) {
		nsections += 3;
		add_sectname("", ".stab");
		add_sectname("", ".stabstr");
		add_sectname(".rel", ".stab");
	}

	/*
	 * Output the ELF header.
	 */
	fwrite("\177ELF\1\1\1", 7, 1, elffp);
	fputc(elf_osabi, elffp);
	fputc(elf_abiver, elffp);
	fwritezero(7, elffp);
	fwriteint16_t(1, elffp);      /* ET_REL relocatable file */
	fwriteint16_t(elf_machine, elffp);      /* processor ID */
	fwriteint32_t(1L, elffp);      /* EV_CURRENT file format version */
	fwriteint32_t(0L, elffp);      /* no entry point */
	fwriteint32_t(0L, elffp);      /* no program header table */
	fwriteint32_t(0x40L, elffp);   /* section headers straight after
					* ELF header plus alignment */
	fwriteint32_t(elf_flags, elffp);      /* processor flags */
	fwriteint16_t(0x34, elffp);   /* size of ELF header */
	fwriteint16_t(0, elffp);      /* no program header table, again */
	fwriteint16_t(0, elffp);      /* still no program header table */
	fwriteint16_t(0x28, elffp);   /* size of section header */
	fwriteint16_t(nsections, elffp);      /* number of sections */
	fwriteint16_t(sec_shstrtab, elffp);   /* string table section index for
					   * section header table */
	fwriteint32_t(0L, elffp);      /* align to 0x40 bytes */
	fwriteint32_t(0L, elffp);
	fwriteint32_t(0L, elffp);

	/*
	 * Build the symbol table and relocation tables.
	 */
	symtab = elf_build_symtab(&symtablen, &symtablocal);
	for (i = 0; i < nsects; i++)
		if (sects[i]->head)
			sects[i]->rel = elf_build_reltab(&sects[i]->rellen,
				sects[i]->head);
	for (unsigned kind = 0; kind < DwarfSectionCount; ++kind) {
		DwarfContainerSection& section = dwarf_sections[kind];
		if (section.Head)
			section.Relocations = elf_build_reltab(&section.RelocationSize, section.Head);
	}

	/*
	 * Now output the section header table.
	 */

	elf_foffs = 0x40 + 0x28 * nsections;
	align = ((elf_foffs + SEG_ALIGN_1) & ~SEG_ALIGN_1) - elf_foffs;
	elf_foffs += align;
	elf_nsect = 0;
	elf_sects = (ELF_SECTDATA*)malc(sizeof(*elf_sects) * nsections);

	/* SHN_UNDEF */
	elf_section_header(0, SHT_NULL, 0, NULL, false, 0, SHN_UNDEF, 0, 0, 0);
	p = shstrtab + 1;

	/* The normal sections */
	for (i = 0; i < nsects; i++) {
		elf_section_header(p - shstrtab, sects[i]->type, sects[i]->flags,
			(sects[i]->type != SHT_NOBITS ?
				sects[i]->data : NULL), true,
			sects[i]->len, 0, 0, sects[i]->align, 0);
		p += StrLength(p) + 1;
	}

	/* .shstrtab */
	elf_section_header(p - shstrtab, SHT_STRTAB, 0, shstrtab, false,
		shstrtablen, 0, 0, 1, 0);
	p += StrLength(p) + 1;

	/* .symtab */
	elf_section_header(p - shstrtab, SHT_SYMTAB, 0, symtab, true,
		symtablen, sec_strtab, symtablocal, 4, 16);
	p += StrLength(p) + 1;

	/* .strtab */
	elf_section_header(p - shstrtab, SHT_STRTAB, 0, strs, true,
		strslen, 0, 0, 1, 0);
	p += StrLength(p) + 1;

	/* The relocation sections */
	for (i = 0; i < nsects; i++)
		if (sects[i]->head) {
			bool rela = elf_uses_rela();
			elf_section_header(p - shstrtab, rela ? SHT_RELA : SHT_REL, 0,
				sects[i]->rel, true, sects[i]->rellen, sec_symtab, i + 1, 4,
				rela ? 12 : 8);
			p += StrLength(p) + 1;

		}
	for (unsigned kind = 0; kind < DwarfSectionCount; ++kind) {
		DwarfContainerSection& section = dwarf_sections[kind];
		if (!section.Present) continue;
		elf_section_header(p - shstrtab, SHT_PROGBITS, 0, section.Data,
			false, section.Size, 0, 0, section.Alignment, 0);
		p += StrLength(p) + 1;
		if (section.Head) {
			elf_section_header(p - shstrtab, (elf_uses_rela() ? SHT_RELA : SHT_REL), 0,
				section.Relocations, true, section.RelocationSize,
				sec_symtab, section.Index, 4, (elf_uses_rela() ? 12 : 8));
			p += StrLength(p) + 1;
		}
	}

	if (of_elf32.current_dfmt == &df_stabs) {
		/* for debugging information, create the last three sections
		   which are the .stab , .stabstr and .rel.stab sections respectively */

		   /* this function call creates the stab sections in memory */
		stabs32_generate();

		if (stabbuf && stabstrbuf && stabrelbuf) {
			elf_section_header(p - shstrtab, SHT_PROGBITS, 0, stabbuf, false,
				stablen, sec_stabstr, 0, 4, 12);
			p += StrLength(p) + 1;

			elf_section_header(p - shstrtab, SHT_STRTAB, 0, stabstrbuf, false,
				stabStrLength, 0, 0, 4, 0);
			p += StrLength(p) + 1;

			/* link -> symtable  info -> section to refer to */
			elf_section_header(p - shstrtab, SHT_REL, 0, stabrelbuf, false,
				stabrellen, sec_symtab, sec_stab, 4, 8);
			p += StrLength(p) + 1;
		}
	}

	fwritezero(align, elffp);

	/*
	 * Now output the sections.
	 */
	elf_write_sections();

	memf(elf_sects);
	StrbuffFree(symtab);
}

static Strbuff* elf_build_symtab(int32_t* len, int32_t* local)
{
	Strbuff* s = StrbuffNew(1L);
	struct Symbol* sym;
	ELF32SymbolEntry entry {};
	int i;

	*len = *local = 0;

	/*
	 * First, an all-zeros entry, required by the ELF spec.
	 */
	StrbuffSend(s, NULL, 16L);   /* null symbol table entry */
	*len += 16;
	(*local)++;

	/*
	 * Next, an entry for the file name.
	 */
	entry.Name = 1;             /* we know it's 1st entry in strtab */
	entry.Info = STT_FILE;
	entry.Section = SHN_ABS;
	StrbuffSend(s, &entry, sizeof(entry));
	*len += 16;
	(*local)++;

	/*
	 * Now some standard symbols defining the segments, for relocation
	 * purposes.
	 */
	for (i = 1; i <= nsects; i++) {
		entry = {};
		entry.Info = STT_SECTION;
		entry.Section = i;
		StrbuffSend(s, &entry, sizeof(entry));
		*len += 16;
		(*local)++;
	}

	/*
	 * Now the other local symbols.
	 */
	StrbuffRewind(syms);
	while ((sym = (Symbol*)StrbuffEread(syms))) {
		if (sym->type & SYM_GLOBAL)
			continue;
		entry.Name = sym->strpos;
		entry.Value = sym->symv.key | (sym->arm_thumb ? 1u : 0u);
		entry.Size = sym->size;
		entry.Info = (sym->type & 0x0f) |
			(sym->weak ? STB_WEAK << 4 : (sym->type & 0xf0));
		entry.Other = sym->other;
		entry.Section = sym->section;
		StrbuffSend(s, &entry, sizeof(entry));
		*len += 16;
		(*local)++;
	}
	for (unsigned kind = 0; kind < DwarfSectionCount; ++kind) {
		const DwarfContainerSection& section = dwarf_sections[kind];
		if (!section.Present) continue;
		entry = {};
		entry.Info = STT_SECTION;
		entry.Section = section.Index;
		StrbuffSend(s, &entry, sizeof(entry));
		*len += sizeof(entry);
		++*local;
	}

	/*
	 * Now the global symbols.
	 */
	StrbuffRewind(syms);
	while ((sym = (Symbol*)StrbuffEread(syms))) {
		if (!(sym->type & SYM_GLOBAL))
			continue;
		entry.Name = sym->strpos;
		entry.Value = sym->symv.key | (sym->arm_thumb ? 1u : 0u);
		entry.Size = sym->size;
		entry.Info = (sym->type & 0x0f) |
			(sym->weak ? STB_WEAK << 4 : (sym->type & 0xf0));
		entry.Other = sym->other;
		entry.Section = sym->section;
		StrbuffSend(s, &entry, sizeof(entry));
		*len += 16;
	}

	return s;
}

static Strbuff* elf_build_reltab(int32_t* len, struct Reloc* r)
{
	Strbuff* s;
	ELF32RelocationEntry entry {};
	int32_t global_offset;

	if (!r)
		return NULL;

	s = StrbuffNew(1L);
	*len = 0;

	/*
	 * How to onvert from a global placeholder to a real symbol index;
	 * the +2 refers to the two special entries, the null entry and
	 * the filename entry.
	 */
	global_offset = -GLOBAL_TEMP_BASE + nsects + nlocals + ndebugs + 2;

	while (r) {
		int32_t sym = r->symbol;
		if (r->symbol_by_location && !elf_find_reloc_symbol(
			r->symbol_section, r->symbol_offset,
			r->symbol_global, sym)) {
			aasm_log(_LOG_PANIC,
				"RISC-V ELF32 relocation target symbol was not emitted");
			sym = 0;
		}

		/*
		 * Create a real symbol index; the +2 refers to the two special
		 * entries, the null entry and the filename entry.
		 */
		if (sym < 0)
			sym = nsects + 2 + (-sym - 1);
		else if (sym >= GLOBAL_TEMP_BASE)
			sym += global_offset;

		entry.Address = r->address;
		entry.Info = (sym << 8) + r->type;
		if (elf_uses_rela()) {
			entry.Addend = r->offset;
			StrbuffSend(s, &entry, sizeof(entry));
			*len += 12;
		}
		else {
			StrbuffSend(s, &entry, 8L);
			*len += 8;
		}

		r = r->next;
	}

	return s;
}

static void elf_section_header(int name, int type, int flags,
	void* data, bool is_saa, int32_t datalen,
	int link, int info, int align, int eltsize)
{
	elf_sects[elf_nsect].data = data;
	elf_sects[elf_nsect].len = datalen;
	elf_sects[elf_nsect].is_saa = is_saa;
	elf_nsect++;

	fwriteint32_t((int32_t)name, elffp);
	fwriteint32_t((int32_t)type, elffp);
	fwriteint32_t((int32_t)flags, elffp);
	fwriteint32_t(0L, elffp);      /* no address, ever, in object files */
	fwriteint32_t(type == 0 ? 0L : elf_foffs, elffp);
	fwriteint32_t(datalen, elffp);
	if (data)
		elf_foffs += (datalen + SEG_ALIGN_1) & ~SEG_ALIGN_1;
	fwriteint32_t((int32_t)link, elffp);
	fwriteint32_t((int32_t)info, elffp);
	fwriteint32_t((int32_t)align, elffp);
	fwriteint32_t((int32_t)eltsize, elffp);
}

static void elf_write_sections(void)
{
	int i;
	for (i = 0; i < elf_nsect; i++)
		if (elf_sects[i].data) {
			int32_t len = elf_sects[i].len;
			int32_t reallen = (len + SEG_ALIGN_1) & ~SEG_ALIGN_1;
			int32_t align = reallen - len;
			if (elf_sects[i].is_saa)
				StrbuffSendFile((StrBuff*)elf_sects[i].data, elffp);
			else
				fwrite(elf_sects[i].data, len, 1, elffp);
			fwritezero(align, elffp);
		}
}

static void elf_sect_write(struct Section* sect,
	const uint8_t* data, uint32_t len)
{
	StrbuffSend(sect->data, (pureptr_t)data, len);
	sect->len += len;
}

static int32_t elf_segbase(int32_t segment)
{
	return segment;
}

static int elf_directive(char* directive, char* value, int pass)
{
	bool err = 0;
	int64_t n;
	char* p;

	if (!StrCompare(directive, "osabi")) {
		if (pass == 2)
			return 1;		/* ignore in pass 2 */

		n = readnum(value, &err);
		if (err) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "`osabi' directive requires a parameter");
			return 1;
		}
		if (n < 0 || n > 255) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "valid osabi numbers are 0 to 255");
			return 1;
		}
		elf_osabi = n;
		elf_abiver = 0;

		if ((p = (char*)StrIndexChar(value, ',')) == NULL)
			return 1;

		n = readnum(p + 1, &err);
		if (err || n < 0 || n > 255) {
			//--auto clean flag
			aasm_log(_LOG_ERROR, "invalid ABI version number (valid: 0 to 255)");
			return 1;
		}

		elf_abiver = n;
		return 1;
	}

	return 0;
}

static void elf_filename(char* inname, char* outname)
{
	StrCopy(elf_module, inname);
	standard_extension(inname, outname, ".o");
}



static int elf_set_info(enum geninfo type, char** val)
{
	(void)type;
	(void)val;
	return 0;
}


static void stabs32_linenum(const char* filename, int32_t linenumber,
	int32_t segto)
{
	(void)segto;

	if (!stabs_filename) {
		stabs_filename = (char*)malc(StrLength(filename) + 1);
		StrCopy(stabs_filename, filename);
	}
	else {
		if (StrCompare(stabs_filename, filename)) {
			/* yep, a memory leak...this program is one-shot anyway, so who cares...
			   in fact, this leak comes in quite handy to maintain a list of files
			   encountered so far in the symbol lines... */

			   /* why not memf(stabs_filename); we're done with the old one */

			stabs_filename = (char*)malc(StrLength(filename) + 1);
			StrCopy(stabs_filename, filename);
		}
	}
	debug_immcall = 1;
	currentline = linenumber;
}

void elf32_set_symbol_info(const uni::CodeSymbolInfo& info)
{
	if (!info.name || info.kind != uni::CodeSymbolKind::Object || info.size > INT32_MAX) return;
	int32 section = info.section == NO_SEG ? SHN_ABS : SHN_UNDEF;
	for (int index = 0; index < nsects; ++index)
		if (sects[index]->index == info.section) {
			section = index + 1;
			break;
		}
	if (section == SHN_UNDEF) return;
	stduint length = StrLength(info.name) + 1;
	char* name = new char[length];
	StrbuffRewind(syms);
	while (Symbol* symbol = static_cast<Symbol*>(StrbuffEread(syms))) {
		if (symbol->section != section || symbol->symv.key != info.offset ||
			symbol->strpos <= 0 || static_cast<uint64>(symbol->strpos) >= strslen ||
			length > strslen - symbol->strpos) continue;
		StrbuffPopx(strs, symbol->strpos, name, length);
		if (MemCompare(name, info.name, length)) continue;
		// Preserve the legacy rule: explicit attributes and global binding take precedence.
		if (!symbol->type) {
			symbol->size = static_cast<int32>(info.size);
			symbol->type = STT_OBJECT;
		}
		break;
	}
	delete[] name;
}

static void stabs32_output(int type, void* param)
{
	struct symlininfo* s;
	struct linelist* el;
	if (type == TY_STABSSYMLIN) {
		if (debug_immcall) {
			s = (struct symlininfo*)param;
			if (!(sects[s->section]->flags & SHF_EXECINSTR))
				return;         /* we are only interested in the text stuff */
			numlinestabs++;
			el = (struct linelist*)malc(sizeof(struct linelist));
			el->info.offset = s->offset;
			el->info.section = s->section;
			el->info.name = s->name;
			el->line = currentline;
			el->filename = stabs_filename;
			el->next = 0;
			if (stabslines) {
				stabslines->last->next = el;
				stabslines->last = el;
			}
			else {
				stabslines = el;
				stabslines->last = el;
			}
		}
	}
	debug_immcall = 0;
}

/* for creating the .stab , .stabstr and .rel.stab sections in memory */

static void stabs32_generate(void)
{
	int i, numfiles, strsize, numstabs = 0, currfile, mainfileindex;
	uint8_t* sbuf, * ssbuf, * rbuf, * sptr, * rptr;
	struct stabentry* stab;
	ELF32RelEntry* relocation;
	char** allfiles;
	int* fileidx;

	struct linelist* ptr;

	ptr = stabslines;

	allfiles = (char**)malc(numlinestabs * sizeof(char*));
	for (i = 0; i < numlinestabs; i++)
		allfiles[i] = 0;
	numfiles = 0;
	while (ptr) {
		if (numfiles == 0) {
			allfiles[0] = ptr->filename;
			numfiles++;
		}
		else {
			for (i = 0; i < numfiles; i++) {
				if (!StrCompare(allfiles[i], ptr->filename))
					break;
			}
			if (i >= numfiles) {
				allfiles[i] = ptr->filename;
				numfiles++;
			}
		}
		ptr = ptr->next;
	}
	strsize = 1;
	fileidx = (int*)malc(numfiles * sizeof(int));
	for (i = 0; i < numfiles; i++) {
		fileidx[i] = strsize;
		strsize += StrLength(allfiles[i]) + 1;
	}
	mainfileindex = 0;
	for (i = 0; i < numfiles; i++) {
		if (!StrCompare(allfiles[i], elf_module)) {
			mainfileindex = i;
			break;
		}
	}

	/* worst case size of the stab buffer would be:
	   the sourcefiles changes each line, which would mean 1 SOL, 1 SYMLIN per line
	 */
	sbuf =
		(uint8_t*)malc((numlinestabs * 2 + 3) *
			sizeof(struct stabentry));

	ssbuf = (uint8_t*)malc(strsize);

	rbuf = (uint8_t*)malc(numlinestabs * 8 * (2 + 3));
	rptr = rbuf;

	for (i = 0; i < numfiles; i++) {
		StrCopy((char*)ssbuf + fileidx[i], allfiles[i]);
	}
	ssbuf[0] = 0;

	stabStrLength = strsize;       /* set global variable for length of stab strings */

	sptr = sbuf;
	ptr = stabslines;
	numstabs = 0;

	if (ptr) {
		/* this is the first stab, its strx points to the filename of the
		the source-file, the n_desc field should be set to the number
		of remaining stabs
		*/
		stab = (struct stabentry*)sptr;
		stab->n_strx = fileidx[0];
		stab->n_type = 0;
		stab->n_other = 0;
		stab->n_desc = 0;
		stab->n_value = StrLength(allfiles[0] + 12);
		sptr += sizeof(*stab);

		/* this is the stab for the main source file */
		stab = (struct stabentry*)sptr;
		stab->n_strx = fileidx[mainfileindex];
		stab->n_type = N_SO;
		stab->n_other = 0;
		stab->n_desc = 0;
		stab->n_value = 0;
		sptr += sizeof(*stab);

		/* relocation table entry */

		/* Since the symbol table has two entries before */
		/* the section symbols, the index in the info.section */
		/* member must be adjusted by adding 2 */

		relocation = (ELF32RelEntry*)rptr;
		relocation->Address = (sptr - sbuf) - 4;
		relocation->Info = ((ptr->info.section + 2) << 8) | R_386_32;
		rptr += sizeof(*relocation);

		numstabs++;
		currfile = mainfileindex;
	}

	while (ptr) {
		if (StrCompare(allfiles[currfile], ptr->filename)) {
			/* oops file has changed... */
			for (i = 0; i < numfiles; i++)
				if (!StrCompare(allfiles[i], ptr->filename))
					break;
			currfile = i;
			stab = (struct stabentry*)sptr;
			stab->n_strx = fileidx[currfile];
			stab->n_type = N_SOL;
			stab->n_other = 0;
			stab->n_desc = 0;
			stab->n_value = ptr->info.offset;
			sptr += sizeof(*stab);
			numstabs++;

			/* relocation table entry */
			relocation = (ELF32RelEntry*)rptr;
			relocation->Address = (sptr - sbuf) - 4;
			relocation->Info = ((ptr->info.section + 2) << 8) | R_386_32;
			rptr += sizeof(*relocation);
		}

		stab = (struct stabentry*)sptr;
		stab->n_strx = 0;
		stab->n_type = N_SLINE;
		stab->n_other = 0;
		stab->n_desc = ptr->line;
		stab->n_value = ptr->info.offset;
		sptr += sizeof(*stab);
		numstabs++;

		/* relocation table entry */

		relocation = (ELF32RelEntry*)rptr;
		relocation->Address = (sptr - sbuf) - 4;
		relocation->Info = ((ptr->info.section + 2) << 8) | R_386_32;
		rptr += sizeof(*relocation);

		ptr = ptr->next;

	}

	((struct stabentry*)sbuf)->n_desc = numstabs;

	memf(allfiles);
	memf(fileidx);

	stablen = (sptr - sbuf);
	stabrellen = (rptr - rbuf);
	stabrelbuf = rbuf;
	stabbuf = sbuf;
	stabstrbuf = ssbuf;
}

static void stabs32_cleanup(void)
{
	struct linelist* ptr, * del;
	if (!stabslines)
		return;
	ptr = stabslines;
	while (ptr) {
		del = ptr;
		ptr = ptr->next;
		memf(del);
	}
	if (stabbuf)
		memf(stabbuf);
	if (stabrelbuf)
		memf(stabrelbuf);
	if (stabstrbuf)
		memf(stabstrbuf);
}

#endif
