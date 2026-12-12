// ASCII C++11 TAB4 LF
// Docutitle: Lango C Frontend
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

#ifndef UNISYM_LANGO_FRONTEND_C_HPP
#define UNISYM_LANGO_FRONTEND_C_HPP

#include "../Frontend.hpp"

namespace uni::lango {

// Language revisions currently recognized by the C frontend.
enum class FrontendCStandard {
	C99,
	C11
};

// Standard-dependent language features queried by semantic analysis.
enum class FrontendCFeature {
	AnonymousRecordMember,
	AlignmentSpecifier
};

// One entry in the centralized C standard feature map.
struct FrontendCFeatureRequirement {
	FrontendCFeature feature;
	FrontendCStandard minimum_standard;
};

constexpr FrontendCStandard FrontendCLatestStandard = FrontendCStandard::C11;
constexpr const char* FrontendCLatestStandardName = "c11";

// Return whether one C revision provides the requested language feature.
bool FrontendCSupports(FrontendCStandard standard, FrontendCFeature feature);

// Conventional C integer and pointer width families selected by an ABI.
enum class CDataModel {
	ILP32, // int, long, and pointers are 32-bit.
	LP64,  // int is 32-bit; long and pointers are 64-bit.
	LLP64  // int and long are 32-bit; long long and pointers are 64-bit.
};

// C-specific type sizes and alignments derived from a target ABI data model.
struct FrontendCTargetInfo {
	CDataModel data_model = CDataModel::LP64;
	ArchitectureKind architecture = ArchitectureKind::Unknown;
	unsigned machine_bits = 0;
	uni::String instruction_set;
	uni::String abi;
	unsigned char_bits = 8;
	unsigned short_bits = 16;
	unsigned int_bits = 32;
	unsigned long_bits = 64;
	unsigned long_long_bits = 64;
	unsigned float_bits = 32;
	unsigned double_bits = 64;
	unsigned long_double_bits = 128;
	unsigned pointer_bits = 64;
	unsigned char_align_bits = 8;
	unsigned short_align_bits = 16;
	unsigned int_align_bits = 32;
	unsigned long_align_bits = 64;
	unsigned long_long_align_bits = 64;
	unsigned float_align_bits = 32;
	unsigned double_align_bits = 64;
	unsigned long_double_align_bits = 128;
	unsigned pointer_align_bits = 64;
	bool char_is_signed = true;

	static FrontendCTargetInfo FromTarget(const TargetInfo& target);
	static FrontendCTargetInfo FromDataModel(CDataModel data_model);
};

inline FrontendCTargetInfo FrontendCTargetInfo::FromDataModel(
	CDataModel selected_data_model) {
	FrontendCTargetInfo info;
	info.data_model = selected_data_model;
	if (selected_data_model == CDataModel::ILP32) {
		info.long_bits = 32;
		info.pointer_bits = 32;
		info.long_align_bits = 32;
		info.pointer_align_bits = 32;
	}
	else if (selected_data_model == CDataModel::LLP64) {
		info.long_bits = 32;
		info.long_align_bits = 32;
	}
	return info;
}

inline FrontendCTargetInfo FrontendCTargetInfo::FromTarget(const TargetInfo& target) {
	FrontendCTargetInfo info = FrontendCTargetInfo::FromDataModel(
		target.pointer_bits == 32 ? CDataModel::ILP32 : CDataModel::LP64);
	info.architecture = target.architecture;
	info.machine_bits = target.machine_bits;
	info.instruction_set = target.instruction_set;
	info.abi = target.abi;
	info.char_bits = target.byte_bits;
	info.char_align_bits = target.byte_bits;
	info.pointer_bits = target.pointer_bits;
	info.pointer_align_bits = target.pointer_bits;
	return info;
}

// C source frontend producing Clover IR.
class FrontendC : public FrontendInterface {
public:
	// Parse C source and lower the complete translation unit to Clover IR.
	virtual bool Generate(uni::IstreamTrait& input, clover::Module& module,
		const FrontendOptions& options = FrontendOptions()) override;

	// Parse C source and print its frontend-specific syntax tree.
	bool PrintAST(uni::IstreamTrait& input, uni::OstreamTrait& output,
		const FrontendOptions& options = FrontendOptions());
};

}

#endif
