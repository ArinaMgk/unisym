// UTF-8 
// @ArinaMgk
// OutFileFormat

#include "../inc/c/stdinc.h"
#include "inc/aasm.h"
#include "../inc/cpp/Format/Code.hpp"
#include "../inc/cpp/Format/Debug.hpp"
#include "../inc/cpp/Format/Debug/DWARF.hpp"
#include "../inc/c/file.h"
#include "../inc/cpp/Lango/Archend.hpp"

void elf32_set_architecture(uni::lango::ArchitectureKind architecture);
void elf64_set_architecture(uni::lango::ArchitectureKind architecture);
void elf32_configure_target(const uni::lango::AssemblyTargetProfile& target);
void elf64_configure_target(const uni::lango::AssemblyTargetProfile& target);
void elf32_emit_fixup(const uni::CodeFixup& fixup);
void elf64_emit_fixup(const uni::CodeFixup& fixup);
void elf32_note_output(const uni::CodeendOutput& output);
void elf64_note_output(const uni::CodeendOutput& output);
bool elf32_dwarf_submit_section(const uni::DwarfSectionData& section);
bool elf64_dwarf_submit_section(const uni::DwarfSectionData& section);
bool elf32_dwarf_submit_reference(const uni::DwarfReference& reference);
bool elf64_dwarf_submit_reference(const uni::DwarfReference& reference);
void elf32_set_debuginfo(uni::DebuginfoInterface* backend);
void elf64_set_debuginfo(uni::DebuginfoInterface* backend);
void elf32_describe_debug_sections(uni::DebuginfoInterface& backend);
void elf64_describe_debug_sections(uni::DebuginfoInterface& backend);
void elf32_set_symbol_info(const uni::CodeSymbolInfo& info);
void elf64_set_symbol_info(const uni::CodeSymbolInfo& info);
bool elf32_finalize_dwarf(uni::DebuginfoDiagnostic& diagnostic);
bool elf64_finalize_dwarf(uni::DebuginfoDiagnostic& diagnostic);
const uni::DebuginfoDiagnostic* elf32_dwarf_diagnostic();
const uni::DebuginfoDiagnostic* elf64_dwarf_diagnostic();
void bin_emit_fixup(const uni::CodeFixup& fixup);

outffmt* OutfileFormat::crt_format = NULL;

#ifndef OF_DEFAULT
#define OF_DEFAULT of_bin
#endif

namespace {

struct DwarfFormatChoice {
	const char* Name;
	uni::DwarfVersion Version;
	const char* Description;
};

const DwarfFormatChoice DwarfFormats[] = {
	{ "dwarf", uni::DefaultDwarfVersion, "DWARF (default version)" },
	{ "dwarf2", uni::DwarfVersion::V2, "DWARF version 2" },
	{ "dwarf3", uni::DwarfVersion::V3, "DWARF version 3" }
};

const DwarfFormatChoice* FindDwarfFormat(const char* name)
{
	for (const DwarfFormatChoice& format : DwarfFormats)
		if (!StrCompare(name, format.Name)) return &format;
	return nullptr;
}

bool IsELF(const outffmt* driver)
{
	return driver == &of_elf32 || driver == &of_elf || driver == &of_elf64;
}

enum class AasmDebugBackend : uint8 {
	None,
	Legacy,
	Dwarf
};

void ConfigureDebugTarget(outffmt* driver,
	const uni::lango::AssemblyTargetProfile& target);

uni::CodeendFlag CodeendFlags(outffmt& driver)
{
	uni::CodeendFlag flags = (driver.flags & OFMT_TEXT) ?
		uni::CodeendFlag::Text : uni::CodeendFlag::None;
	if (&driver == &of_bin)
		flags = flags | uni::CodeendFlag::MultipleArchitectures;
	return flags;
}

class AasmDwarfOutput final : public uni::DwarfOutputInterface {
private:
	outffmt* Driver;

public:
	explicit AasmDwarfOutput(outffmt& driver) : Driver(&driver) {}

	bool SubmitSection(const uni::DwarfSectionData& section) override
	{
		if (Driver == &of_elf32 || Driver == &of_elf)
			return elf32_dwarf_submit_section(section);
		if (Driver == &of_elf64)
			return elf64_dwarf_submit_section(section);
		return false;
	}

	bool SubmitReference(const uni::DwarfReference& reference) override
	{
		if (Driver == &of_elf32 || Driver == &of_elf)
			return elf32_dwarf_submit_reference(reference);
		if (Driver == &of_elf64)
			return elf64_dwarf_submit_reference(reference);
		return false;
	}
};

class AasmDebuginfo final : public uni::DebuginfoInterface {
private:
	outffmt* Driver;
	AasmDwarfOutput DwarfOutput;
	uni::DwarfDebuginfo* Dwarf;
	uni::DwarfVersion Version;
	const char* SelectedName;
	const char* ModuleName;
	uni::lango::AssemblyTargetProfile Target;
	AasmDebugBackend Backend;
	uni::DebuginfoDiagnostic Diagnostic {};

public:
	explicit AasmDebuginfo(outffmt& driver)
		: Driver(&driver), DwarfOutput(driver), Dwarf(0),
		Version(uni::DefaultDwarfVersion), SelectedName("dwarf"), ModuleName(""), Target {},
		Backend(driver.current_dfmt == &null_debug_form ? AasmDebugBackend::None : AasmDebugBackend::Legacy) {}
	~AasmDebuginfo() override { delete Dwarf; }
	bool Matches(outffmt* driver) const { return Driver == driver; }

	void setTarget(const uni::lango::AssemblyTargetProfile& target) { Target = target; }
	void setModuleName(const char* name) { ModuleName = name; }
	void setDwarfFormat(const DwarfFormatChoice& choice)
	{
		Version = choice.Version;
		SelectedName = choice.Name;
		Backend = AasmDebugBackend::Dwarf;
		Driver->current_dfmt = &null_debug_form;
	}
	const char* getDwarfFormat() const { return SelectedName; }
	bool IsDwarf() const { return Backend == AasmDebugBackend::Dwarf; }
	void setLegacy(dbgffmt* format)
	{
		Driver->current_dfmt = format;
		Backend = format == &null_debug_form ? AasmDebugBackend::None : AasmDebugBackend::Legacy;
	}

	bool Supports(uni::DebuginfoFeature feature) const override
	{
		if (feature == uni::DebuginfoFeature::CallFrame) return IsELF(Driver);
		if (IsDwarf()) return feature == uni::DebuginfoFeature::SourceLines;
		if (Backend != AasmDebugBackend::Legacy) return false;
		switch (feature) {
		case uni::DebuginfoFeature::SourceLines:
			return Driver->current_dfmt->linenum != null_debug_linenum;
		case uni::DebuginfoFeature::Symbols:
			return Driver->current_dfmt->debug_deflabel != null_debug_deflabel;
		case uni::DebuginfoFeature::Types:
			return Driver->current_dfmt->debug_typevalue != null_debug_typevalue;
		default:
			return false;
		}
	}

	const uni::DebuginfoDiagnostic* getDiagnostic() const override
	{
		if (Diagnostic.code != uni::DebuginfoErrorCode::None) return &Diagnostic;
		const uni::DebuginfoDiagnostic* output_error = Driver == &of_elf64 ?
			elf64_dwarf_diagnostic() : IsELF(Driver) ? elf32_dwarf_diagnostic() : nullptr;
		if (output_error) return output_error;
		return Dwarf ? Dwarf->getDiagnostic() : nullptr;
	}

	void SaveDiagnostic(const char* fallback)
	{
		if (const uni::DebuginfoDiagnostic* error = getDiagnostic()) Diagnostic = *error;
		else Diagnostic = { uni::DebuginfoErrorCode::InvalidState, fallback, -1, 0 };
	}

	void NotifyLegacyType(int32 type)
	{
		if (Backend == AasmDebugBackend::Legacy)
			Driver->current_dfmt->debug_typevalue(type);
	}

	bool Initialize(uni::HostFile* output) override
	{
		Diagnostic = {};
		if (!output || !*output || !Driver->current_dfmt) {
			SaveDiagnostic("invalid debug output file");
			return false;
		}
		if (Driver == &of_elf64) elf64_set_debuginfo(nullptr);
		else if (IsELF(Driver)) elf32_set_debuginfo(nullptr);
		delete Dwarf;
		Dwarf = 0;
		if (Backend == AasmDebugBackend::Legacy)
			Driver->current_dfmt->init(Driver, NULL, static_cast<FILE*>(output->fptr));
		if (IsELF(Driver)) {
			unsigned address_size = Driver == &of_elf64 ? 8 : 4;
			uni::DwarfConfiguration configuration {};
			configuration.version = Version;
			configuration.address_size = static_cast<uint8>(address_size);
			configuration.offset_size = 4;
			configuration.little_endian = true;
			configuration.code_alignment = 1;
			configuration.data_alignment = -static_cast<int64>(address_size);
			configuration.source_debug = IsDwarf();
			configuration.module_name = ModuleName;
			configuration.producer = aasm_signature;
			// Register numbers follow the RISC-V, x86, and Arm DWARF ABIs.
			switch (Target.architecture) {
			case uni::lango::ArchitectureKind::RISCV:
				configuration.return_register = 1;
				configuration.cfa_register = 2;
				break;
			case uni::lango::ArchitectureKind::X86:
				configuration.return_register = address_size == 8 ? 16 : 8;
				configuration.cfa_register = address_size == 8 ? 7 : 4;
				configuration.initial_cfa_offset = address_size;
				break;
			case uni::lango::ArchitectureKind::ARM32:
				configuration.return_register = 14;
				configuration.cfa_register = 13;
				break;
			case uni::lango::ArchitectureKind::ARM64:
				configuration.return_register = 30;
				configuration.cfa_register = 31;
				break;
			default:
				Diagnostic = { uni::DebuginfoErrorCode::InvalidConfiguration,
					"debug information does not support this architecture", -1, 0 };
				return false;
			}
			Dwarf = new uni::DwarfDebuginfo(configuration, DwarfOutput);
			if (!Dwarf->Initialize(output)) {
				SaveDiagnostic("unable to initialize DWARF");
				delete Dwarf;
				Dwarf = 0;
				return false;
			}
			if (Driver == &of_elf64) elf64_set_debuginfo(Dwarf);
			else elf32_set_debuginfo(Dwarf);
		}
		return true;
	}

	void DefineSymbol(char* name, int32 section, int64 value,
		int binding, char* attributes) override
	{
		if (Dwarf && IsDwarf() && Dwarf->Supports(uni::DebuginfoFeature::Symbols))
			Dwarf->DefineSymbol(name, section, value, binding, attributes);
		if (Backend == AasmDebugBackend::Legacy)
			Driver->current_dfmt->debug_deflabel(name, section, value, binding, attributes);
	}

	void ProcessDirective(const uni::DebugDirective& directive) override
	{
		if (Dwarf) Dwarf->ProcessDirective(directive);
		if (Backend == AasmDebugBackend::Legacy)
			Driver->current_dfmt->debug_directive(directive.name, directive.parameters);
	}

	void setLine(const char* filename, int32_t line,
		int32_t section) override
	{
		if (Dwarf && IsDwarf()) Dwarf->setLine(filename, line, section);
		else if (Backend == AasmDebugBackend::Legacy)
			Driver->current_dfmt->linenum(filename, line, section);
	}

	void setCodePosition(const uni::DebugCodePosition& position) override
	{
		if (Dwarf) Dwarf->setCodePosition(position);
	}

	void setSection(const uni::DebugSectionInfo& section) override
	{
		if (Dwarf) Dwarf->setSection(section);
	}

	bool Finalize() override
	{
		if (!Dwarf) return true;
		if (Driver == &of_elf64) {
			elf64_describe_debug_sections(*Dwarf);
			elf64_set_debuginfo(nullptr);
		}
		else {
			elf32_describe_debug_sections(*Dwarf);
			elf32_set_debuginfo(nullptr);
		}
		bool result = Dwarf->Finalize();
		if (result) result = Driver == &of_elf64 ?
			elf64_finalize_dwarf(Diagnostic) : elf32_finalize_dwarf(Diagnostic);
		if (!result) SaveDiagnostic("unable to finalize DWARF");
		delete Dwarf;
		Dwarf = 0;
		return result;
	}
};

class AasmCodeend final : public uni::CodeendInterface {
private:
	outffmt* Driver;
	uni::CodeendInfo Info;
	char* SymbolName;
	int32 SymbolSection;
	int64 SymbolOffset;

public:
	explicit AasmCodeend(outffmt& driver)
		: Driver(&driver), Info {
			driver.fullname,
			driver.shortname,
			CodeendFlags(driver)
		}, SymbolName(nullptr), SymbolSection(NO_SEG), SymbolOffset(0)
	{
	}

	~AasmCodeend() override { memf(SymbolName); }

	void UpdateSymbolType(int32 type)
	{
		uint64 size = 0;
		switch (TYM_TYPE(type)) {
		case TY_BYTE: size = 1; break;
		case TY_WORD: size = 2; break;
		case TY_DWORD: case TY_FLOAT: size = 4; break;
		case TY_QWORD: size = 8; break;
		case TY_TBYTE: size = 10; break;
		case TY_OWORD: size = 16; break;
		case TY_YWORD: size = 32; break;
		default: break;
		}
		if (SymbolName && size)
			setSymbolInfo({ SymbolName, SymbolSection, SymbolOffset,
				uni::CodeSymbolKind::Object, size });
	}

	virtual const uni::CodeendInfo& DumpCodeend() const override
	{
		return Info;
	}

	virtual bool SupportsArchitecture(
		uni::lango::ArchitectureKind architecture) const override
	{
		switch (architecture) {
		case uni::lango::ArchitectureKind::X86:
			return true;
		case uni::lango::ArchitectureKind::RISCV:
			return Driver == &of_bin || Driver == &of_elf32 ||
				Driver == &of_elf || Driver == &of_elf64;
		case uni::lango::ArchitectureKind::ARM32:
			return Driver == &of_bin || Driver == &of_elf32 ||
				Driver == &of_elf;
		case uni::lango::ArchitectureKind::ARM64:
			return Driver == &of_bin || Driver == &of_elf64;
		default:
			return false;
		}
	}

	virtual bool SupportsBitWidth(
		uni::lango::ArchitectureKind architecture, int bits) const override
	{
		if (!SupportsArchitecture(architecture)) return false;
		switch (architecture) {
		case uni::lango::ArchitectureKind::X86:
			return true;
		case uni::lango::ArchitectureKind::RISCV:
			if (Driver == &of_bin) return bits == 32 || bits == 64;
			if (Driver == &of_elf32 || Driver == &of_elf) return bits == 32;
			return Driver == &of_elf64 && bits == 64;
		case uni::lango::ArchitectureKind::ARM32:
			return (Driver == &of_bin || Driver == &of_elf32 ||
				Driver == &of_elf) && bits == 32;
		case uni::lango::ArchitectureKind::ARM64:
			return (Driver == &of_bin || Driver == &of_elf64) && bits == 64;
		default:
			return false;
		}
	}

	virtual const unsigned char* StandardMacros() const override
	{
		return Driver->stdmac;
	}

	virtual void PrepareFilename(char* input_name, char* output_name) override
	{
		Driver->filename(input_name, output_name);
	}

	virtual void Initialize(FILE* output,
		const uni::lango::AssemblyTargetProfile& target) override
	{
		uni::lango::AssemblyTargetProfile initial = target;
		// Keep ELF provisional until the first source output commits its target.
		if (Driver == &of_elf32 || Driver == &of_elf || Driver == &of_elf64)
			initial.architecture = uni::lango::ArchitectureKind::X86;
		if (Driver == &of_elf32 || Driver == &of_elf)
			elf32_set_architecture(initial.architecture);
		else if (Driver == &of_elf64)
			elf64_set_architecture(initial.architecture);
		Driver->init(output,
			static_cast<ldfunc>(&Labelsys::Define), eval_evaluate);
		memf(SymbolName);
		SymbolName = nullptr;
	}

	virtual void ConfigureTarget(
		const uni::lango::AssemblyTargetProfile& target) override
	{
		if (Driver == &of_elf32 || Driver == &of_elf)
			elf32_configure_target(target);
		else if (Driver == &of_elf64)
			elf64_configure_target(target);
	}

	virtual bool CommitTarget(
		const uni::lango::AssemblyTargetProfile& target) override
	{
		if (Driver == &of_elf32 || Driver == &of_elf)
			elf32_set_architecture(target.architecture);
		else if (Driver == &of_elf64)
			elf64_set_architecture(target.architecture);
		ConfigureTarget(target);
		ConfigureDebugTarget(Driver, target);
		return true;
	}

	virtual void Cleanup(bool debug_info) override
	{
		Driver->cleanup(debug_info);
	}

	virtual int32_t SelectSection(
		const char* name, int pass, int& bits) override
	{
		return Driver->section(name, pass, &bits);
	}

	virtual void DefineSymbol(char* name, int32_t section,
		int64_t value, int binding, char* attributes) override
	{
		Driver->symdef(name, section, value, binding, attributes);
		memf(SymbolName);
		SymbolName = name ? StrHeap(name) : nullptr;
		SymbolSection = section;
		SymbolOffset = value;
	}

	void setSymbolInfo(const uni::CodeSymbolInfo& info) override
	{
		if (Driver == &of_elf64) elf64_set_symbol_info(info);
		else if (Driver == &of_elf32 || Driver == &of_elf) elf32_set_symbol_info(info);
	}

	virtual bool ProcessDirective(
		char* directive, char* value, int pass) override
	{
		return Driver->directive(directive, value, pass);
	}

	virtual bool ProcessOption(char** option) override
	{
		return Driver->setinfo(GI_SWITCH, option);
	}

	virtual void Emit(const uni::CodeendOutput& output) override
	{
		out_type type;
		if (Driver == &of_elf32 || Driver == &of_elf)
			elf32_note_output(output);
		else if (Driver == &of_elf64)
			elf64_note_output(output);

		switch (output.type) {
		case uni::CodeendOutputType::RawData:
		case uni::CodeendOutputType::Instruction:
			type = OUT_RAWDATA;
			break;
		case uni::CodeendOutputType::Reserve:
			type = OUT_RESERVE;
			break;
		default:
			aasm_log(_LOG_PANIC, "invalid Codeend output type");
			return;
		}

		Driver->output(output.section, output.data, type, output.size,
			NO_SEG, NO_SEG);
	}

	virtual void EmitFixup(const uni::CodeFixup& fixup) override
	{
		if (fixup.architecture_kind == static_cast<uint32_t>(
				uni::lango::ArchitectureKind::ARM32)) {
			if (Driver == &of_bin) {
				bin_emit_fixup(fixup);
				return;
			}
			if (Driver == &of_elf32 || Driver == &of_elf) {
				elf32_emit_fixup(fixup);
				return;
			}
			aasm_log(_LOG_ERROR,
				"output format `%s' does not support ARM32 relocation",
				Info.shortname);
			return;
		}
		if (fixup.architecture_kind == static_cast<uint32_t>(
				uni::lango::ArchitectureKind::ARM64)) {
			if (Driver == &of_bin) {
				bin_emit_fixup(fixup);
				return;
			}
			if (Driver == &of_elf64) {
				elf64_emit_fixup(fixup);
				return;
			}
			aasm_log(_LOG_ERROR,
				"output format `%s' does not support ARM64 relocation",
				Info.shortname);
			return;
		}
		if (fixup.architecture_kind == static_cast<uint32_t>(
			uni::lango::ArchitectureKind::RISCV)) {
			if (Driver == &of_elf32 || Driver == &of_elf) {
				elf32_emit_fixup(fixup);
				return;
			}
			if (Driver == &of_elf64) {
				elf64_emit_fixup(fixup);
				return;
			}
			aasm_log(_LOG_ERROR,
				"output format `%s' does not support RISC-V relocation",
				Info.shortname);
			return;
		}
		const uni::CodeFixupEncoding& encoding = fixup.encoding;
		if (encoding.bit_offset || encoding.right_shift ||
			encoding.value_bits != encoding.storage_bits ||
			(encoding.storage_bits != 16 && encoding.storage_bits != 32 &&
			encoding.storage_bits != 64)) {
			aasm_log(_LOG_PANIC, "unsupported fixup encoding");
			return;
		}

		out_type type;
		uint64_t size;
		switch (fixup.kind) {
		case uni::CodeFixupKind::Absolute:
			type = OUT_ADDRESS;
			size = encoding.storage_bits / 8;
			break;
		case uni::CodeFixupKind::PcRelative:
		case uni::CodeFixupKind::Branch:
		case uni::CodeFixupKind::Call:
			switch (encoding.storage_bits) {
			case 16: type = OUT_REL2ADR; break;
			case 32: type = OUT_REL4ADR; break;
			case 64: type = OUT_REL8ADR; break;
			default:
				aasm_log(_LOG_PANIC, "unsupported relative fixup width");
				return;
			}
			if (fixup.pc_bias < 0) {
				aasm_log(_LOG_PANIC, "negative fixup PC bias");
				return;
			}
			size = static_cast<uint64_t>(fixup.pc_bias);
			break;
		default:
			aasm_log(_LOG_PANIC, "unsupported fixup kind");
			return;
		}

		int64_t addend = fixup.addend;
		Driver->output(fixup.section, &addend, type, size,
			fixup.target_section, fixup.legacy_wrt);
	}

	virtual int32_t ResolveSegmentBase(int32_t section) override
	{
		return Driver->segbase(section);
	}

	virtual void* NativeHandle() const override
	{
		return Driver;
	}
};

AasmCodeend Drivers[] = {
	AasmCodeend(of_bin),
	AasmCodeend(of_ith),
	AasmCodeend(of_srec),
	AasmCodeend(of_aout),
	AasmCodeend(of_aoutb),
	AasmCodeend(of_coff),
	AasmCodeend(of_elf32),
	AasmCodeend(of_elf),
	AasmCodeend(of_elf64),
	AasmCodeend(of_as86),
	AasmCodeend(of_obj),
	AasmCodeend(of_win32),
	AasmCodeend(of_win64),
	AasmCodeend(of_ieee),
	AasmCodeend(of_macho32),
	AasmCodeend(of_macho),
	AasmCodeend(of_macho64),
	AasmCodeend(of_dbg)
};

AasmDebuginfo DebugDrivers[] = {
	AasmDebuginfo(of_bin),
	AasmDebuginfo(of_ith),
	AasmDebuginfo(of_srec),
	AasmDebuginfo(of_aout),
	AasmDebuginfo(of_aoutb),
	AasmDebuginfo(of_coff),
	AasmDebuginfo(of_elf32),
	AasmDebuginfo(of_elf),
	AasmDebuginfo(of_elf64),
	AasmDebuginfo(of_as86),
	AasmDebuginfo(of_obj),
	AasmDebuginfo(of_win32),
	AasmDebuginfo(of_win64),
	AasmDebuginfo(of_ieee),
	AasmDebuginfo(of_macho32),
	AasmDebuginfo(of_macho),
	AasmDebuginfo(of_macho64),
	AasmDebuginfo(of_dbg)
};

AasmDebuginfo& FindDebugDriver(outffmt* driver)
{
	for (AasmDebuginfo& backend : DebugDrivers)
		if (backend.Matches(driver)) return backend;
	aasm_log(_LOG_PANIC, "debug format adapter not found");
	return DebugDrivers[0];
}

void ConfigureDebugTarget(outffmt* driver,
	const uni::lango::AssemblyTargetProfile& target)
{
	FindDebugDriver(driver).setTarget(target);
}

AasmCodeend& FindDefaultCodeend()
{
	for (AasmCodeend& codeend : Drivers) {
		if (codeend.NativeHandle() == &OF_DEFAULT) return codeend;
	}
	aasm_log(_LOG_PANIC, "No default output driver given at compile time");
	return Drivers[0];
}

}

namespace uni {

CodeendInterface& DefaultCodeend()
{
	return FindDefaultCodeend();
}

CodeendInterface* FindCodeend(const char* name)
{
	for (AasmCodeend& codeend : Drivers)
		if (!StrCompare(name, codeend.DumpCodeend().shortname)) return &codeend;
	return nullptr;
}

void SelectCodeend(CodeendInterface& codeend)
{
	OutfileFormat::crt_format = static_cast<outffmt*>(codeend.NativeHandle());
}

void ListCodeends(const CodeendInterface& selected, FILE* output)
{
	static const char* architecture_names[] = {
		"x86", "riscv", "arm32", "arm64"
	};

	for (AasmCodeend& codeend : Drivers) {
		const CodeendInfo& info = codeend.DumpCodeend();
		fprintf(output, "  %c %-10s%s\n",
			&codeend == &selected ? '*' : ' ',
			info.shortname, info.fullname);
		fputs("      Architectures:", output);
		bool first_architecture = true;
		for (const char* name : architecture_names) {
			lango::ArchendInterface* archend = lango::FindArchend(name);
			if (!archend || !codeend.SupportsArchitecture(
				archend->DumpArchend().architecture)) continue;

			if (first_architecture) {
				fputc(' ', output);
				first_architecture = false;
			}
			else fputs(", ", output);
			fputs(name, output);
		}
		if (first_architecture) fputs(" none", output);
		fputc('\n', output);
	}
}

DebuginfoInterface& DebugInfoFor(CodeendInterface& codeend)
{
	outffmt* driver = static_cast<outffmt*>(codeend.NativeHandle());
	for (stduint index = 0;
		index < sizeof(DebugDrivers) / sizeof(DebugDrivers[0]); ++index)
		if (DebugDrivers[index].Matches(driver)) return DebugDrivers[index];
	aasm_log(_LOG_PANIC, "debug format adapter not found");
	return DebugDrivers[0];
}

bool SelectDebugFormat(CodeendInterface& codeend, const char* name)
{
	outffmt* driver = static_cast<outffmt*>(codeend.NativeHandle());
	if (const DwarfFormatChoice* choice = FindDwarfFormat(name)) {
		if (!IsELF(driver)) return false;
		FindDebugDriver(driver).setDwarfFormat(*choice);
		return true;
	}
	for (dbgffmt** format = driver->debug_formats; *format; ++format)
		if (!StrCompare(name, (*format)->shortname)) {
			FindDebugDriver(driver).setLegacy(*format);
			return true;
		}
	return false;
}

void ListDebugFormats(const CodeendInterface& codeend, HostFile* output)
{
	outffmt* driver = static_cast<outffmt*>(codeend.NativeHandle());
	if (!output || !*output) return;
	const AasmDebuginfo& backend = FindDebugDriver(driver);
	if (IsELF(driver)) {
		for (const DwarfFormatChoice& choice : DwarfFormats) {
			char mark = backend.IsDwarf() &&
				!StrCompare(backend.getDwarfFormat(), choice.Name) ? '*' : ' ';
			if (!StrCompare(choice.Name, "dwarf"))
				output->OutFormat("  %c %-10sDWARF (default: dwarf%u)\n",
					mark, choice.Name, static_cast<unsigned>(choice.Version));
			else output->OutFormat("  %c %-10s%s\n", mark, choice.Name, choice.Description);
		}
	}
	for (dbgffmt** format = driver->debug_formats; *format; ++format)
		output->OutFormat("  %c %-10s%s\n",
			!backend.IsDwarf() && *format == driver->current_dfmt ? '*' : ' ',
			(*format)->shortname, (*format)->fullname);
}

void DisableDebugFormat(CodeendInterface& codeend)
{
	FindDebugDriver(static_cast<outffmt*>(codeend.NativeHandle())).setLegacy(&null_debug_form);
}

}

bool ParseDebugFormat(AssemblerOptions& options, const char* name)
{
	if (const DwarfFormatChoice* choice = FindDwarfFormat(name)) {
		options.DebugFormatName = choice->Name;
		return true;
	}
	for (AasmCodeend& codeend : Drivers) {
		outffmt* driver = static_cast<outffmt*>(codeend.NativeHandle());
		for (dbgffmt** format = driver->debug_formats; *format; ++format)
			if (!StrCompare(name, (*format)->shortname)) {
				options.DebugFormatName = (*format)->shortname;
				return true;
			}
	}
	return false;
}

void ConfigureDebugInfo(const AssemblerOptions& options)
{
	outffmt* driver = static_cast<outffmt*>(options.Target.Codeend().NativeHandle());
	FindDebugDriver(driver).setModuleName(options.InputName);
}

bool ApplyDebugFormat(const AssemblerOptions& options)
{
	return !options.DebugFormatName ||
		uni::SelectDebugFormat(options.Target.Codeend(), options.DebugFormatName);
}

void SetAssemblySymbolType(uni::CodeendInterface& codeend, int32 type)
{
	for (AasmCodeend& driver : Drivers)
		if (driver.NativeHandle() == codeend.NativeHandle()) {
			driver.UpdateSymbolType(type);
			break;
		}
	FindDebugDriver(static_cast<outffmt*>(codeend.NativeHandle())).NotifyLegacyType(type);
}

void ReportDebugFailure(const uni::DebuginfoInterface& backend, const char* fallback)
{
	const uni::DebuginfoDiagnostic* diagnostic = backend.getDiagnostic();
	if (diagnostic && diagnostic->message) {
		if (diagnostic->section >= 0)
			aasm_log(_LOG_FATAL, "debug information: %s (section %d, offset %llu)",
				diagnostic->message, static_cast<int>(diagnostic->section),
				static_cast<unsigned long long>(diagnostic->offset));
		else aasm_log(_LOG_FATAL, "debug information: %s", diagnostic->message);
	}
	else aasm_log(_LOG_FATAL, "%s", fallback);
}

uint64_t realsize(enum out_type type, uint64_t size)
{
	switch (type) {
	case OUT_REL2ADR:
		return 2;
	case OUT_REL4ADR:
		return 4;
	case OUT_REL8ADR:
		return 8;
	default:
		return size;
	}
}

struct outffmt* ofmt_find(char* name)
{
	uni::CodeendInterface* codeend = uni::FindCodeend(name);
	return codeend ? static_cast<outffmt*>(codeend->NativeHandle()) : NULL;
}

void ofmt_list(struct outffmt* deffmt, FILE* fp)
{
	uni::CodeendInterface* selected = &uni::DefaultCodeend();
	for (AasmCodeend& codeend : Drivers)
		if (codeend.NativeHandle() == deffmt) selected = &codeend;
	uni::ListCodeends(*selected, fp);
}
void dfmt_list(struct outffmt* ofmt, FILE* fp)
{
	for (AasmCodeend& codeend : Drivers)
		if (codeend.NativeHandle() == ofmt) {
			uni::HostFile output(fp, uni::FileOpenType::WriteText);
			uni::ListDebugFormats(codeend, &output);
			return;
		}
}

struct outffmt* ofmt_register()
{
	uni::CodeendInterface& codeend = uni::DefaultCodeend();
	uni::SelectCodeend(codeend);
	return static_cast<outffmt*>(codeend.NativeHandle());
}

// ----

// register_output_formats = ofmt_register
void OutfileFormat::setMode() {
	crt_format = ofmt_register();
}

_ESYM_C struct outffmt** ofmt_f() {
	return &OutfileFormat::crt_format;
}
