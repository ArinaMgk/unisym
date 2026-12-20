// UTF-8 CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) MMU
// Codifiers: @dosconio: 20241209 ~ <Last-check> 
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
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

#include "../../../inc/cpp/Device/MMU"

#ifdef _MPU_STM32MP13
#include "../../../inc/c/proctrl/ARM/cortex_a7.h"

#define statin inline static

// TLB Invalidate All
statin void __set_TLBIALL(uint32 value)
{
	__set_CP(15, 0, value, 8, 7, 0);
}

namespace uni {
	MMU_t MMU;

	void MMU_t::enAble(bool ena) const {
		uint32 sctlr = __get_SCTLR();
		if (ena) sctlr |= 1u;
		else sctlr &= ~1u;
		__DSB();
		__set_SCTLR(sctlr);
		__DSB();
		__ISB();
	}

	bool MMU_t::PrepareShortDescriptor() const {
		uint32 sctlr = __get_SCTLR();
		if (sctlr & 1u) return false;
		sctlr = (sctlr | (1u << 23)) & ~((1u << 28) | (1u << 29));
		__set_SCTLR(sctlr);
		const uint32 ttbcr = 0;
		__set_CP(15, 0, ttbcr, 2, 0, 2);
		__DSB();
		__ISB();
		return PagingARM32MemoryTypesEnabled();
	}

	bool MMU_t::InitializeShortDescriptor(const PageEntry* level1_table, uint32 ttbr0_attributes, uint32 domain_access) const {
		constexpr uint32 ttbr0_attribute_mask = 0x7B;
		if (!level1_table || (_IMM(level1_table) & 0x3FFF) ||
			(ttbr0_attributes & ~ttbr0_attribute_mask) ||
			!PagingARM32MemoryTypesEnabled() || (__get_SCTLR() & 1u)) return false;

		const uint32 ttbcr = 0;
		const uint32 ttbr0 = uint32(_IMM(level1_table)) | ttbr0_attributes;
		__set_CP(15, 0, ttbcr, 2, 0, 2);
		__set_CP(15, 0, ttbr0, 2, 0, 0);
		__set_CP(15, 0, domain_access, 3, 0, 0);
		InvalidateTLB();
		enAble(true);
		return (__get_SCTLR() & 1u) != 0;
	}

	void MMU_t::InvalidateTLB() const {
		__set_TLBIALL(0);
		__DSB();// ensure completion of the invalidation
		__ISB();// ensure instruction fetch path sees new state
	}
	
}

#endif
