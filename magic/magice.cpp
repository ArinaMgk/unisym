// ASCII C++ TAB4 LF
// Docutitle: Magice Compiler
// Datecheck: 20240416 ~ .
// Developer: @dosconio, @ArinaMgk
// Attribute: [Allocate]
// Reference: None
// Dependens: None
// Descriptn: C expression source -> AST or Clover IR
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
#define _CRT_SECURE_NO_WARNINGS 1

#include "./magice.hpp"


#include "../inc/c/uctype.h"
#include "../inc/c/file.h"

#include "../inc/cpp/vector"

_ESYM_C char* getenv(const char* name);


class MagicSourceInput : public uni::IstreamTrait {
public:
	const char* source;
	MagicSourceInput(const char* text) : source(text) {}
	virtual int inn() {
		return *source ? (unsigned char)*source++ : -1;
	}
};

static void PrintMagicOption(const char* option, const char* description) {
	uni::Console.OutFormat("  %s", option);
	stduint length = StrLength(option);
	while (length++ < 28) uni::Console.OutChar(' ');
	uni::Console.OutFormat("%s\n", description);
}

static void PrintMagicHelp() {
	uni::Console.OutFormat("Usage: mgc [options] input...\n");
	uni::Console.OutFormat("Options:\n");
	PrintMagicOption("--emit-ir", "Emit Clover IR");
	PrintMagicOption("--emit-ast", "Emit the parsed AST");
	PrintMagicOption("--relocation-model=MODEL", "Record static, pic, or pie in Clover IR");
	PrintMagicOption("-g", "Add source locations and comments to Clover IR");
	PrintMagicOption("--lango=NAME", "Select the source-language frontend");
	PrintMagicOption("--std=NAME", "Pass the language standard to the frontend");
	PrintMagicOption("-march=ARCH", "Select architecture: x86, riscv, arm32, arm64");
	PrintMagicOption("-mbits=WIDTH", "Select target machine width");
	PrintMagicOption("-minst=ISA", "Select target instruction set");
	PrintMagicOption("-mabi=ABI", "Select target ABI");
	PrintMagicOption("-Ipath, -I path", "Add one header search directory");
	PrintMagicOption("-Fname[=value]", "Pass one option to the selected frontend");
	PrintMagicOption("-Fdata-model=MODEL", "C model: ilp32, lp64, or llp64");
	PrintMagicOption("-o output", "Write output to a file");
	PrintMagicOption("-v", "Print the version");
	PrintMagicOption("-h, --help", "Print this help");
	uni::Console.OutFormat("\n");
	PrintFrontendInformation(uni::Console);
	uni::Console.OutFormat("\n");
	PrintDocumentBackendInformation(uni::Console);
}

static bool ParseFrontendLanguageOption(const char* argument,
	uni::lango::FrontendLanguageOption& option) {
	const char* text = argument + 2;
	while (*text && *text != '=') option.name << *text++;
	if (!option.name.getByteCount()) return false;
	if (*text == '=') {
		option.has_value = true;
		text++;
		while (*text) option.value << *text++;
	}
	return true;
}

static bool ParseArchitecture(const char* value,
	uni::lango::ArchitectureKind& architecture) {
	if (!StrCompare(value, "x86"))
		architecture = uni::lango::ArchitectureKind::X86;
	else if (!StrCompare(value, "riscv"))
		architecture = uni::lango::ArchitectureKind::RISCV;
	else if (!StrCompare(value, "arm32"))
		architecture = uni::lango::ArchitectureKind::ARM32;
	else if (!StrCompare(value, "arm64"))
		architecture = uni::lango::ArchitectureKind::ARM64;
	else return false;
	return true;
}

int magic(int argc, char** argv) {
	using namespace uni;
	HostFile* output_file = nullptr;
	OstreamTrait* output = &Console;
	bool request_ir = false;
	bool request_ast = false;
	bool debug_symbols = false;
	clover::RelocationModel relocation_model = clover::RelocationModel::Static;
	rostr language_standard = nullptr;
	MagicFrontend selected_frontend = MagicFrontend::C;
	bool frontend_explicit = false;
	bool systemverilog_explicit = false;
	bool has_systemverilog_suffix = false;
	bool language_standard_explicit = false;
	bool relocation_model_explicit = false;
	bool inferred_frontend_available = false;
	bool conflicting_inferred_frontends = false;
	MagicFrontend inferred_frontend = MagicFrontend::C;
	bool options_ended = false;
	bool has_source_suffix = false;
	rostr output_path = nullptr;
	Vector<rostr> inputs;
	Vector<String> include_paths;
	Vector<lango::FrontendLanguageOption> frontend_language_options;
	lango::TargetInfo target;
	bool architecture_seen = false;
	bool bits_seen = false;
	bool instruction_set_seen = false;
	bool abi_seen = false;
	for (int i = 1; i < argc; i++) {
		if (!options_ended && !StrCompare(argv[i], "--")) {
			options_ended = true;
		}
		else if (!options_ended && !StrCompare(argv[i], "--emit-ir")) {
			request_ir = true;
		}
		else if (!options_ended && !StrCompare(argv[i], "--emit-ast")) {
			request_ast = true;
		}
		else if (!options_ended && !StrCompare(argv[i], "-g")) {
			debug_symbols = true;
		}
		else if (!options_ended && !StrCompareN(argv[i], "--relocation-model=", 19)) {
			relocation_model_explicit = true;
			const char* value = argv[i] + 19;
			if (!StrCompare(value, "static")) relocation_model = clover::RelocationModel::Static;
			else if (!StrCompare(value, "pic")) relocation_model = clover::RelocationModel::PIC;
			else if (!StrCompare(value, "pie")) relocation_model = clover::RelocationModel::PIE;
			else {
				plogerro("unsupported relocation model %s; expected static, pic, or pie", value);
				return 1;
			}
		}
		else if (!options_ended && !StrCompareN(argv[i], "--lango=", 8)) {
			if (!FrontendFromName(argv[i] + 8, selected_frontend)) {
				plogerro("unsupported frontend %s", argv[i] + 8);
				return 1;
			}
			frontend_explicit = true;
			systemverilog_explicit = selected_frontend == MagicFrontend::Verilog &&
				StrCompare(argv[i] + 8, "verilog");
		}
		else if (!options_ended && !StrCompareN(argv[i], "--std=", 6)) {
			language_standard = argv[i] + 6;
			language_standard_explicit = true;
		}
		else if (!options_ended && !StrCompareN(argv[i], "-march=", 7)) {
			if (architecture_seen || !ParseArchitecture(argv[i] + 7,
				target.architecture)) {
				plogerro("invalid or duplicate -march value: %s", argv[i] + 7);
				return 1;
			}
			architecture_seen = true;
		}
		else if (!options_ended && !StrCompareN(argv[i], "-mbits=", 7)) {
			const char* value = argv[i] + 7;
			if (bits_seen || (StrCompare(value, "32") && StrCompare(value, "64"))) {
				plogerro("invalid or duplicate -mbits value: %s", value);
				return 1;
			}
			bits_seen = true;
			target.machine_bits = StrCompare(value, "32") ? 64 : 32;
			target.register_bits = target.machine_bits;
			target.pointer_bits = target.machine_bits;
		}
		else if (!options_ended && !StrCompareN(argv[i], "-minst=", 7)) {
			if (instruction_set_seen || !argv[i][7]) {
				plogerro("invalid or duplicate -minst value");
				return 1;
			}
			instruction_set_seen = true;
			target.instruction_set = argv[i] + 7;
		}
		else if (!options_ended && !StrCompareN(argv[i], "-mabi=", 6)) {
			if (abi_seen || !argv[i][6]) {
				plogerro("invalid or duplicate -mabi value");
				return 1;
			}
			abi_seen = true;
			target.abi = argv[i] + 6;
		}
		else if (!options_ended && !StrCompare(argv[i], "-I")) {
			if (++i >= argc || !argv[i][0]) {
				plogerro("expected directory after -I");
				return 1;
			}
			include_paths.Append(String(argv[i]));
		}
		else if (!options_ended && !StrCompareN(argv[i], "-I", 2)) {
			if (!argv[i][2]) {
				plogerro("expected directory after -I");
				return 1;
			}
			include_paths.Append(String(argv[i] + 2));
		}
		else if (!options_ended && !StrCompareN(argv[i], "-F", 2)) {
			lango::FrontendLanguageOption option;
			if (!ParseFrontendLanguageOption(argv[i], option)) {
				plogerro("invalid frontend option %s", argv[i]);
				return 1;
			}
			frontend_language_options.Append(option);
		}
		else if (!options_ended &&
			(!StrCompare(argv[i], "-h") || !StrCompare(argv[i], "--help"))) {
			PrintMagicHelp();
			return 0;
		}
		else if (!options_ended && !StrCompare(argv[i], "-v")) {
			uni::Console.OutFormat("[1.0]\n");
			return 0;
		}
		else if (!options_ended && !StrCompare(argv[i], "-o")) {
			if (++i >= argc) {
				plogerro("expected filename after -o");
				return 1;
			}
			output_path = argv[i];
		}
		else if (!options_ended && argv[i][0] == '-' && argv[i][1]) {
			plogerro("unknown option %s", argv[i]);
			return 1;
		}
		else {
			inputs.Append(argv[i]);
			MagicFrontend suffix_frontend;
			if (FrontendFromPath(argv[i], suffix_frontend)) {
				has_source_suffix = true;
				stduint input_length = StrLength(argv[i]);
				if (suffix_frontend == MagicFrontend::Verilog && input_length >= 3 &&
					!StrCompareInsensitive(argv[i] + input_length - 3, ".sv"))
					has_systemverilog_suffix = true;
				if (!inferred_frontend_available) {
					inferred_frontend = suffix_frontend;
					inferred_frontend_available = true;
				}
				else if (inferred_frontend != suffix_frontend)
					conflicting_inferred_frontends = true;
			}
		}
	}
	if (!frontend_explicit) {
		if (conflicting_inferred_frontends) {
			plogerro("input suffixes select different frontends; use --lango explicitly");
			return 1;
		}
		if (inferred_frontend_available) selected_frontend = inferred_frontend;
	}
	if (!bits_seen && target.architecture == lango::ArchitectureKind::ARM32) {
		target.machine_bits = 32;
		target.register_bits = 32;
		target.pointer_bits = 32;
	}
	else if (!bits_seen && target.architecture == lango::ArchitectureKind::ARM64) {
		target.machine_bits = 64;
		target.register_bits = 64;
		target.pointer_bits = 64;
	}
	if ((target.architecture == lango::ArchitectureKind::ARM32 &&
		bits_seen && target.machine_bits != 32) ||
		(target.architecture == lango::ArchitectureKind::ARM64 &&
		bits_seen && target.machine_bits != 64)) {
		plogerro("-mbits is incompatible with the selected -march architecture");
		return 1;
	}
	const MagicFrontendInfo& frontend_info = FrontendInformation(selected_frontend);
	if (!language_standard_explicit) language_standard = frontend_info.default_standard;
	if (!language_standard_explicit && selected_frontend == MagicFrontend::Verilog &&
		has_source_suffix && !has_systemverilog_suffix && !systemverilog_explicit)
		language_standard = "verilog-subset";
	if (selected_frontend == MagicFrontend::C) {
		const char* unisym_include_root = getenv("uincpath");
		if (unisym_include_root && unisym_include_root[0]) {
			String standard_include_path(unisym_include_root);
			standard_include_path += "/c/ISO_IEC_STD";
			include_paths.Append(standard_include_path);
		}
	}
	if (relocation_model_explicit && frontend_info.ir_class != clover::IRClass::Soft) {
		plogerro("--relocation-model is only valid for Soft IR frontends");
		return 1;
	}

	if (request_ir && request_ast) {
		plogerro("--emit-ir and --emit-ast cannot be used together");
		return 1;
	}

	if (inputs.isEmpty()) {
		PrintMagicHelp();
		return 0;
	}
	bool emit_ast = request_ast || (!request_ir && has_source_suffix);

	if (output_path) {
		output_file = new HostFile(output_path, FileOpenType::Write);
		if (!*output_file) {
			plogerro("cannot open output file %s", output_path);
			delete output_file;
			return 1;
		}
		output = output_file;
	}

	String source;
	const char* source_name = inputs.Count() == 1 ? "<command-line>" : "<multiple-inputs>";
	for (rostr input : inputs) {
		HostFile input_file(input, FileOpenType::Read);
		if (input_file) {
			if (inputs.Count() == 1) source_name = input;
			String input_source;
			input_file >> input_source;
			source += input_source;
		}
		else {
			String input_source(input);
			source += input_source;
		}
		source << '\n';
	}

	{
		MagicSourceInput input(source.reference());
		lango::FrontendOptions frontend_options;
		frontend_options.debug_source = debug_symbols;
		frontend_options.source_name = source_name;
		frontend_options.target = target;
		frontend_options.language_standard = language_standard;
		frontend_options.include_paths = include_paths;
		frontend_options.language_options = frontend_language_options;
		if (emit_ast) {
			if (!FrontendPrintAST(selected_frontend, input, *output, frontend_options)) {
				if (output_file) delete output_file;
				return 1;
			}
		}
		else {
			lango::FrontendInterface* frontend = FrontendCreate(selected_frontend);
			if (!frontend) {
				if (output_file) delete output_file;
				return 1;
			}
			clover::Module module;
			bool success = frontend->Generate(input, module, frontend_options);
			if (module.ir_class == clover::IRClass::Soft)
				module.relocation_model = relocation_model;
			success = success && clover::Print(module, *output);
			delete frontend;
			if (!success) {
				if (output_file) delete output_file;
				return 1;
			}
		}
	}

	if (output_file) delete output_file;
	return 0;
}

const char* mgc_top_file_path = nullptr;

int main(int argc, char** argv)
{
	using namespace uni;
	int stat = 0;
	bool stop_options = false;
	for (int i = 1; i < argc; i++) {
		if (!stop_options && !StrCompare(argv[i], "--")) stop_options = true;
		else if (!stop_options &&
			(!StrCompare(argv[i], "-h") || !StrCompare(argv[i], "--help") ||
			 !StrCompare(argv[i], "-v")))
			return magic(argc, argv);
	}

	bool is_mark = false;

	int file_arg_idx = 1;
	for (int i = 1; i < argc; i++) {
		if (argv[i][0] == '-') {
			if (!StrCompare(argv[i], "-f") || !StrCompare(argv[i], "-o")) {
				i++;
			}
		} else {
			file_arg_idx = i;
			break;
		}
	}
	if (file_arg_idx < argc) {
		// judge "mgc XXX.mgc"
		mgc_top_file_path = argv[file_arg_idx];
		HostFile file(argv[file_arg_idx], FileOpenType::Read);
		if (file) {
			String buf(String::Charset::UTF8, 22);
			for (stduint i = 0; i < 21; i++) {
				int ch = file.inn();
				if (ch == EOF) break;
				else buf << ch;
			}
			if (!StrCompare(buf.reference(), "#UTF-8 MAgicRK(1) . ."))
				is_mark = true;
		}
	}
	if (!is_mark) stat = magic(argc, argv);
	else stat = mark(argc, argv);
	if (malc_count) plogerro("Memory Leak %[u]", malc_count);
	return stat;
}
