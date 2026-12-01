// ASCII CPP TAB4 CRLF
// Docutitle: (Driver) SRAM
// Codifiers: @dosconio: 20240723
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

#include "../../../inc/c/driver/SRAM.h"

#ifdef _MPU_STM32MP13
#include "../../../inc/c/proctrl/ARM/cortex_a7.h"
#include "../../../inc/cpp/Device/RCC/RCC"
#include "../../../inc/cpp/MCU/_ADDRESS/ADDR-STM32.h"
namespace uni {
	BKPSRAM_t BKPSRAM;

	#define impl(x) x BKPSRAM_t
	

	impl(stduint)::getAddress() const {
		return AHB5_PERIPH_BASE;
	}
	
	impl(void)::enClock(bool ena) const {
		RCC[ena ? RCCReg::MP_AHB5ENSETR : RCCReg::MP_AHB5ENCLRR] = _IMM1S(8);// BKPSRAMEN
	}




}
#endif

// ---- H7 external SRAM (FMC NORSRAM Bank1~4) ----
#ifdef _MCU_STM32H7x
#include "../../../inc/cpp/Device/SRAM"
#include "../../../inc/cpp/Device/FMC"
#include "../../../inc/cpp/Device/RCC/RCC"
#include "../../../inc/cpp/MCU/_ADDRESS/ADDR-STM32.h"

namespace uni {

	SRAM_t SRAM(FMC_Bank1_R_BASE, FMC_Bank1E_R_BASE);

	// AKA HAL_SRAM_Init + FMC_NORSRAM_Init + FMC_NORSRAM_Timing_Init + FMC_NORSRAM_Extended_Timing_Init + __FMC_NORSRAM_ENABLE + __FMC_ENABLE
	bool SRAM_t::setMode(const SRAMInit& _init, const SRAMTiming& timing, const SRAMTiming& extTiming) {
		if (State == SRAMState::Busy || baseaddr != FMC_Bank1_R_BASE || extaddr != FMC_Bank1E_R_BASE) return false;
		if (byte(_init.memory) > byte(SRAMMemory::PSRAM)) return false;
		FMCNORSRAMConfig_t control;
		control.bank = _init.bank; control.memory = FMCNORSRAMMemory(byte(_init.memory));
		control.data_width = _init.dataWidth; control.data_address_mux = _init.dataAddressMux;
		control.write_operation = _init.writeOperation; control.extended_mode = _init.extendedMode;
		control.burst_read = _init.burst_read;
		control.write_burst = _init.write_burst;
		control.wait_signal = _init.wait_signal;
		control.wait_signal_high = _init.wait_signal_high;
		control.wait_before = _init.wait_before;
		control.asynchronous_wait = _init.asynchronous_wait;
		control.page_size = _init.page_size;
		FMCNORSRAMTiming_t read_timing, write_timing;
		read_timing.address_setup = timing.addressSetup;
		read_timing.address_hold = timing.addressHold;
		read_timing.data_setup = timing.dataSetup;
		read_timing.bus_turn_around = timing.busTurnAround;
		read_timing.access_mode = timing.accessMode;
		read_timing.clock_divider = timing.clock_divider;
		read_timing.data_latency = timing.data_latency;
		write_timing.address_setup = extTiming.addressSetup;
		write_timing.address_hold = extTiming.addressHold;
		write_timing.data_setup = extTiming.dataSetup;
		write_timing.bus_turn_around = extTiming.busTurnAround;
		write_timing.access_mode = extTiming.accessMode;
		write_timing.clock_divider = extTiming.clock_divider;
		write_timing.data_latency = extTiming.data_latency;
		if (!FMC.setNORSRAMMode(control, read_timing, write_timing)) return false;
		Init = _init;
		State = SRAMState::Ready; return true;
	}

	// AKA HAL_SRAM_DeInit + FMC_NORSRAM_DeInit
	bool SRAM_t::canMode() {
		if (State == SRAMState::Busy || !FMC.canNORSRAMMode(Init.bank)) return false;
		State = SRAMState::Reset; return true;
	}

	// AKA HAL_SRAM_Read_8b/16b/32b + HAL_SRAM_Read_DMA
	bool SRAM_t::Read(pureptr_t addr, pureptr_t buf, stduint size, SRAMWidth w, IOMethod method) {
		// H7 HAL Read 不查状态, 此处按更严谨语义拒绝 Busy
		if (State == SRAMState::Busy) return false;
		if (method == IOMethod::DMA) {
			// HAL_SRAM_Read_DMA: 32-bit words only, byte count = size*4
			if (w != SRAMWidth::Bits32) return false;
			return MDMA[mdmaChannel].Transfer(addr, buf, size * 4, 1, IOMethod::Rupt);
		}
		if (method != IOMethod::Loop) return false;// Rupt N/A for SRAM
		switch (w) {
		case SRAMWidth::Bits8: {
			volatile byte* p = (volatile byte*)addr;
			byte* d = (byte*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		case SRAMWidth::Bits16: {
			volatile uint16* p = (volatile uint16*)addr;
			uint16* d = (uint16*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		case SRAMWidth::Bits32: {
			volatile uint32* p = (volatile uint32*)addr;
			uint32* d = (uint32*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		}
		return false;
	}

	// AKA HAL_SRAM_Write_8b/16b/32b + HAL_SRAM_Write_DMA
	bool SRAM_t::Write(pureptr_t addr, pureptr_t buf, stduint size, SRAMWidth w, IOMethod method) {
		if (State == SRAMState::Busy || State == SRAMState::Protected) return false;
		if (method == IOMethod::DMA) {
			if (w != SRAMWidth::Bits32) return false;
			return MDMA[mdmaChannel].Transfer(buf, addr, size * 4, 1, IOMethod::Rupt);
		}
		if (method != IOMethod::Loop) return false;
		switch (w) {
		case SRAMWidth::Bits8: {
			volatile byte* p = (volatile byte*)addr;
			const byte* s = (const byte*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		case SRAMWidth::Bits16: {
			volatile uint16* p = (volatile uint16*)addr;
			const uint16* s = (const uint16*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		case SRAMWidth::Bits32: {
			volatile uint32* p = (volatile uint32*)addr;
			const uint32* s = (const uint32*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		}
		return false;
	}

	// AKA HAL_SRAM_WriteOperation_Enable/Disable
	bool SRAM_t::setWriteOperation(bool ena) {
		if (State == SRAMState::Busy || !FMC.setNORSRAMWriteOperation(Init.bank, ena)) return false;
		State = ena ? SRAMState::Ready : SRAMState::Protected;
		return true;
	}

}
#endif
