// ASCII C++11 TAB4 LF
// Docutitle: AASM RISC-V Architecture Assembler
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

#ifndef UNISYM_LANGO_ARCHEND_RISCV_HPP
#define UNISYM_LANGO_ARCHEND_RISCV_HPP

#include "../Archend.hpp"

namespace uni::lango {

class ArchendRISCV : public ArchendInterface {
public:
	virtual const ArchendInfo& DumpArchend() const override;
	virtual uint32_t DefaultCpu() const override;
	virtual bool ParseCpu(const char* name, uint32_t& cpu) const override;
	virtual bool FormatInstructionSetName(uint32_t cpu, uint32_t core, uint32_t set, char* output, size_t capacity) const override;
	virtual bool ValidateBits(int bits, uint32_t cpu) const override;
	virtual uint32_t DefaultAbi(int bits, uint32_t cpu) const override;
	virtual bool ParseAbi(const char* name, uint32_t& abi) const override;
	virtual bool ValidateAbi(int bits, uint32_t cpu, uint32_t abi) const override;
	virtual bool ProcessDefault(char* value) const override;
	virtual void Initialize(AssemblySession& session) override;
	virtual void BeginPass(AssemblySession& session,
		int parse_pass, int output_pass) override;
	virtual bool ProcessArchitectureStatement(AssemblySession& session,
		char* source, int64_t repeat, int parse_pass, int output_pass,
		ArchendLineResult& result) override;
	virtual bool IsArchitectureStatementStart(const char* word) const override;
	virtual bool IsInstructionStart(const char* word) const override;
	virtual ArchendLineResult ProcessInstruction(AssemblySession& session,
		char* source, int64_t repeat,
		int parse_pass, int output_pass) override;
	virtual void EndPass(AssemblySession& session) override;
	virtual void Cleanup(AssemblySession& session) override;
};

ArchendInterface& RISCVArchend();

}

#endif
