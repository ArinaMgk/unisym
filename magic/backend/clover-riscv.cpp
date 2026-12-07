// ASCII C++11 TAB4 LF
// Docutitle: Clover IR to RISC-V Compiler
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

#include "../../inc/c/file.h"
#include "../../inc/c/consio.h"
#include "../../inc/cpp/Lango/CloverIR.hpp"
#include "../../inc/cpp/Lango/Backend/Backend-riscv.hpp"

// Print command syntax and the target features implemented by this backend.
static void PrintHelp() {
	uni::Console.OutFormat("Usage: clover-riscv input.ir [options]\n");
	uni::Console.OutFormat("Options:\n");
	uni::Console.OutFormat("  -o output.s   Write assembly to output.s\n");
	uni::Console.OutFormat("  -g            Emit source line directives when present in IR\n");
	uni::Console.OutFormat("  --asm=gcc     Emit GCC-compatible GNU assembly syntax\n");
	uni::Console.OutFormat("  --asm=aasm    Emit Unisym assembler syntax\n");
	uni::Console.OutFormat("  Relocation model is read from the Clover IR module\n");
	uni::Console.OutFormat("  -mbits=32|64  Select register width\n");
	uni::Console.OutFormat("  -minst=ISA    Select a canonical ISA string (for example im or imfd)\n");
	uni::Console.OutFormat("  -mabi=ABI     Select ilp32{,f,d} or lp64{,f,d}\n");
	uni::Console.OutFormat("  -h, --help    Print this help\n");
	uni::Console.OutFormat("Supported bits: 32, 64\n");
	uni::Console.OutFormat("Supported ABI: ilp32, ilp32f, ilp32d, lp64, lp64f, lp64d\n");
	uni::Console.OutFormat("RV32 code generation currently supports integer scalars up to i32 and ptr\n");
	uni::Console.OutFormat("Supported asm: gcc, aasm\n");
	uni::Console.OutFormat("Default target: -mbits=64 -minst=im -mabi=lp64 --asm=gcc\n");
}

int main(int argc, char** argv) {
	using namespace uni;

	rostr input_path = nullptr;
	rostr output_path = nullptr;
	uni::lango::RISCVTargetInfo target;
	uni::lango::RISCVBackendOptions backend_options;
	for (int index = 1; index < argc; index++) {
		if (!StrCompare(argv[index], "-h") || !StrCompare(argv[index], "--help")) {
			PrintHelp();
			return 0;
		}
		else if (!StrCompare(argv[index], "-o")) {
			if (++index >= argc) {
				plogerro("clover-riscv: expected filename after -o");
				return 1;
			}
			output_path = argv[index];
		}
		else if (!StrCompare(argv[index], "-g")) {
			backend_options.debug_symbols = true;
		}
		else if (!StrCompareN(argv[index], "--asm=", 6)) {
			rostr value = argv[index] + 6;
			if (!StrCompare(value, "gcc"))
				backend_options.assembly_syntax = uni::lango::RISCVAssemblySyntax::GCC;
			else if (!StrCompare(value, "aasm"))
				backend_options.assembly_syntax = uni::lango::RISCVAssemblySyntax::AASM;
			else {
				plogerro("clover-riscv: unsupported --asm=%s; supported values: gcc, aasm", value);
				return 1;
			}
		}
		else if (!StrCompareN(argv[index], "-mbits=", 7)) {
			rostr value = argv[index] + 7;
			if (!StrCompare(value, "32")) target.bits = 32;
			else if (!StrCompare(value, "64")) target.bits = 64;
			else {
				plogerro("clover-riscv: unsupported -mbits=%s; supported bits: 32, 64", value);
				return 1;
			}
			target.bits_explicit = true;
			if (!target.abi_explicit)
				target.abi = uni::lango::DefaultRISCVABI(target.bits);
		}
		else if (!StrCompareN(argv[index], "-minst=", 7)) {
			rostr value = argv[index] + 7;
			if (!uni::lango::ParseRISCVInstructionSet(value, target.extensions)) {
				plogerro("clover-riscv: unsupported or non-canonical -minst=%s", value);
				return 1;
			}
			target.extensions_explicit = true;
		}
		else if (!StrCompareN(argv[index], "-mabi=", 6)) {
			rostr value = argv[index] + 6;
			if (!uni::lango::ParseRISCVABI(value, target.abi)) {
				plogerro("clover-riscv: unsupported -mabi=%s", value);
				return 1;
			}
			target.abi_explicit = true;
		}
		else if (argv[index][0] == '-') {
			plogerro("clover-riscv: unknown option %s", argv[index]);
			return 1;
		}
		else if (!input_path) input_path = argv[index];
		else {
			plogerro("clover-riscv: only one input file is supported");
			return 1;
		}
	}

	if (!input_path) {
		PrintHelp();
		return 0;
	}

	HostFile input(input_path, FileOpenType::Read);
	if (!input) {
		plogerro("clover-riscv: cannot open input file %s", input_path);
		return 1;
	}

	HostFile* output_file = nullptr;
	OstreamTrait* output = &Console;
	if (output_path) {
		output_file = new HostFile(output_path, FileOpenType::Write);
		if (!*output_file) {
			plogerro("clover-riscv: cannot open output file %s", output_path);
			delete output_file;
			return 1;
		}
		output = output_file;
	}

	clover::Module module;
	bool success = clover::Parse(input, module);
	if (success) {
		if (module.target_arch.getByteCount() &&
			StrCompare(module.target_arch.reference(), "riscv")) {
			plogerro("clover-riscv: IR target architecture is not RISC-V");
			success = false;
		}
		if (success && module.target_bits) {
			if (target.bits_explicit && target.bits != module.target_bits) {
				plogerro("clover-riscv: -mbits conflicts with IR target bits");
				success = false;
			}
			else if (!target.bits_explicit) {
				target.bits = module.target_bits;
				if (!target.abi_explicit)
					target.abi = uni::lango::DefaultRISCVABI(target.bits);
			}
		}
		if (success && module.target_instruction_set.getByteCount()) {
			uint32_t ir_extensions;
			if (!uni::lango::ParseRISCVInstructionSet(
				module.target_instruction_set.reference(), ir_extensions)) {
				plogerro("clover-riscv: IR has an unsupported RISC-V instruction set");
				success = false;
			}
			else if (target.extensions_explicit && target.extensions != ir_extensions) {
				plogerro("clover-riscv: -minst conflicts with IR target instruction set");
				success = false;
			}
			else if (!target.extensions_explicit) target.extensions = ir_extensions;
		}
		if (success && module.target_abi.getByteCount()) {
			uni::lango::RISCVABI ir_abi;
			if (!uni::lango::ParseRISCVABI(module.target_abi.reference(), ir_abi)) {
				plogerro("clover-riscv: IR has an unsupported RISC-V ABI");
				success = false;
			}
			else if (target.abi_explicit && target.abi != ir_abi) {
				plogerro("clover-riscv: -mabi conflicts with IR target ABI");
				success = false;
			}
			else if (!target.abi_explicit) target.abi = ir_abi;
		}
	}
	if (success) {
		uni::lango::BackendRISCV backend(target, backend_options);
		success = backend.Generate(module, *output);
	}
	if (output_file) delete output_file;
	return success ? 0 : 1;
}
