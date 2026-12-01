// UTF-8 CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) Flexible Memory Controller
// Codifiers: @dosconio: 20240715~;
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
// Dependens: RCC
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

#include "../../../inc/cpp/Device/FMC"

extern "C" char _IDN_BOARD[16];

namespace uni {

#if defined(_MCU_STM32H7x)

	namespace {
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		FMC_SDRAM_t* sdram_owners[2] = { nullptr, nullptr };
		constexpr uint32 GlobalControlMask = (1U << _FMC_BCR1_FMCEN) | (3U << _FMC_BCR1_POS_BMAP) |
			(1U << _SRAM_BCR_POS_CCLKEN) | (1U << _SRAM_BCR_POS_WFDIS);
		constexpr uint32 SharedSDCRMask = (3U << _SDRAM_SDCR_POS_SDCLK) | (1U << _SDRAM_SDCR_POS_RBURST) | (3U << _SDRAM_SDCR_POS_RPIPE);
		constexpr uint32 SharedSDTRMask = (15U << _SDRAM_SDTR_POS_TRC) | (15U << _SDRAM_SDTR_POS_TRP);
		bool Available() {
			if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
			const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
			return (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
				(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
				(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
				(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		}
		Reference Control(SRAMBank bank) { return Reference(FMC_Bank1_R_BASE + (uint32(bank) << 3)); }
		Reference Timing(SRAMBank bank) { return Reference(FMC_Bank1_R_BASE + (uint32(bank) << 3) + 4); }
		Reference WriteTiming(SRAMBank bank) { return Reference(FMC_Bank1E_R_BASE + (uint32(bank) << 3)); }
		bool BanksActive() {
			if (!Control(SRAMBank::Bank1).bitof(_FMC_BCR1_FMCEN)) return false;
			for (byte i = 0; i < 4; ++i) if (Control(SRAMBank(i)).bitof(_SRAM_BCR_POS_MBKEN)) return true;
			return false;
		}
		bool ValidTiming(const FMCNORSRAMTiming_t& t) {
			return t.address_setup <= 15 && t.address_hold >= 1 && t.address_hold <= 15 && t.data_setup >= 1 &&
				t.bus_turn_around <= 15 && byte(t.access_mode) <= byte(SRAMAccess::ModeD) &&
				(t.clock_divider == 0 || (t.clock_divider >= 2 && t.clock_divider <= 16)) && t.data_latency >= 2 && t.data_latency <= 17;
		}
		uint32 EncodeTiming(const FMCNORSRAMTiming_t& t) {
			return uint32(t.address_setup) | (uint32(t.address_hold) << _SRAM_BTR_POS_ADDHLD) |
				(uint32(t.data_setup) << _SRAM_BTR_POS_DATAST) | (uint32(t.bus_turn_around) << _SRAM_BTR_POS_BUSTURN) |
				(uint32(t.access_mode) << _SRAM_BTR_POS_ACCMOD);
		}
	}

	bool FMC_t::enClock(bool enable) {
		if (!Available()) return false;
		RegisterGuard guard;
		RCC[RCCReg::AHB3ENR].setof(_FMC_CLOCK_ENABLE_POSITION, enable);
		return RCC[RCCReg::AHB3ENR].bitof(_FMC_CLOCK_ENABLE_POSITION) == enable;
	}
	bool FMC_t::setNORSRAMMode(const FMCNORSRAMConfig_t& c, const FMCNORSRAMTiming_t& t, const FMCNORSRAMTiming_t& w) {
		if (byte(c.bank) > 3 || byte(c.memory) > 2 || byte(c.data_width) > 2 || !ValidTiming(t) || (c.extended_mode && !ValidTiming(w))) return false;
		uint32 page;
		switch (c.page_size) {
		case 0: page = 0; break;
		case 128: page = 1; break;
		case 256: page = 2; break;
		case 512: page = 3; break;
		case 1024: page = 4; break;
		default: return false;
		}
		if (!enClock()) return false;
		RegisterGuard guard;
		const bool continuous = Control(SRAMBank::Bank1).bitof(_SRAM_BCR_POS_CCLKEN);
		const byte divider = byte(Timing(SRAMBank::Bank1).masof(_SRAM_BTR_POS_CLKDIV, 4)) + 1;
		if (continuous && (divider < 2 || (t.clock_divider && t.clock_divider != divider))) return false;
		if (!continuous && (c.burst_read || c.write_burst) && !t.clock_divider) return false;
		uint32 timing = EncodeTiming(t) | (uint32(t.data_latency - 2) << _SRAM_BTR_POS_DATLAT);
		const byte encoded_divider = continuous ? divider - 1 : (t.clock_divider ? t.clock_divider - 1 : 0);
		timing |= uint32(encoded_divider) << _SRAM_BTR_POS_CLKDIV;
		uint32 control = (uint32(c.data_address_mux) << _SRAM_BCR_POS_MUXEN) | (uint32(c.memory) << _SRAM_BCR_POS_MTYP) |
			(uint32(c.data_width) << _SRAM_BCR_POS_MWID) | (uint32(c.memory == FMCNORSRAMMemory::NOR) << _SRAM_BCR_POS_FACCEN) |
			(uint32(c.burst_read) << _SRAM_BCR_POS_BURSTEN) | (uint32(c.wait_signal_high) << _SRAM_BCR_POS_WAITPOL) |
			(uint32(!c.wait_before) << _SRAM_BCR_POS_WAITCFG) | (uint32(c.write_operation) << _SRAM_BCR_POS_WREN) |
			(uint32(c.wait_signal) << _SRAM_BCR_POS_WAITEN) | (uint32(c.extended_mode) << _SRAM_BCR_POS_EXTMOD) |
			(uint32(c.asynchronous_wait) << _SRAM_BCR_POS_ASYNCWAIT) | (page << _SRAM_BCR_POS_CPSIZE) |
			(uint32(c.write_burst) << _SRAM_BCR_POS_CBURSTRW);
		const uint32 config_mask = (1U << _SRAM_BCR_POS_MBKEN) | (1U << _SRAM_BCR_POS_MUXEN) | (3U << _SRAM_BCR_POS_MTYP) |
			(3U << _SRAM_BCR_POS_MWID) | (1U << _SRAM_BCR_POS_FACCEN) | (1U << _SRAM_BCR_POS_BURSTEN) |
			(1U << _SRAM_BCR_POS_WAITPOL) | (1U << _SRAM_BCR_POS_WAITCFG) | (1U << _SRAM_BCR_POS_WREN) |
			(1U << _SRAM_BCR_POS_WAITEN) | (1U << _SRAM_BCR_POS_EXTMOD) | (1U << _SRAM_BCR_POS_ASYNCWAIT) |
			(7U << _SRAM_BCR_POS_CPSIZE) | (1U << _SRAM_BCR_POS_CBURSTRW);
		control |= uint32(Control(c.bank)) & ~config_mask;
		// RM0433: configure a disabled bank; shared BCR1 and reserved fields retain their values.
		Control(c.bank).rstof(_SRAM_BCR_POS_MBKEN);
		Control(c.bank) = control;
		Timing(c.bank) = (uint32(Timing(c.bank)) & 0xC0000000U) | timing;
		const uint32 write_mask = (15U << _SRAM_BTR_POS_ADDSET) | (15U << _SRAM_BTR_POS_ADDHLD) |
			(255U << _SRAM_BTR_POS_DATAST) | (15U << _SRAM_BTR_POS_BUSTURN) | (3U << _SRAM_BTR_POS_ACCMOD);
		WriteTiming(c.bank) = c.extended_mode ? ((uint32(WriteTiming(c.bank)) & ~write_mask) | EncodeTiming(w)) : _FMC_TIMING_RESET;
		Control(c.bank).setof(_SRAM_BCR_POS_MBKEN);
		Control(SRAMBank::Bank1).setof(_FMC_BCR1_FMCEN);
		return true;
	}
	bool FMC_t::canNORSRAMMode(SRAMBank bank) {
		if (byte(bank) > 3 || !enClock()) return false;
		RegisterGuard guard;
		const uint32 global = uint32(Control(SRAMBank::Bank1)) & GlobalControlMask;
		const uint32 divider = uint32(Timing(bank)) & (15U << _SRAM_BTR_POS_CLKDIV);
		uint32 reset = bank == SRAMBank::Bank1 ? _FMC_BANK1_RESET : _FMC_BANK_RESET;
		reset &= ~(1U << _SRAM_BCR_POS_MBKEN);
		if (bank == SRAMBank::Bank1) reset = (reset & ~GlobalControlMask) | global;
		Control(bank) = reset;
		uint32 timing = _FMC_TIMING_RESET;
		if (bank == SRAMBank::Bank1 && (global & (1U << _SRAM_BCR_POS_CCLKEN))) timing = (timing & ~(15U << _SRAM_BTR_POS_CLKDIV)) | divider;
		Timing(bank) = timing; WriteTiming(bank) = _FMC_TIMING_RESET;
		return true;
	}
	bool FMC_t::setNORSRAMWriteOperation(SRAMBank bank, bool enable) {
		if (byte(bank) > 3 || !enClock()) return false;
		RegisterGuard guard;
		Control(bank).setof(_SRAM_BCR_POS_WREN, enable); return true;
	}
	bool FMC_t::setNORSRAMClock(bool continuous, byte clock_divider) {
		if (clock_divider < 2 || clock_divider > 16 || !enClock()) return false;
		RegisterGuard guard;
		if (Control(SRAMBank::Bank1).bitof(_SRAM_BCR_POS_CCLKEN) == continuous &&
			Timing(SRAMBank::Bank1).masof(_SRAM_BTR_POS_CLKDIV, 4) == uint32(clock_divider - 1)) return true;
		if (BanksActive()) return false;
		Timing(SRAMBank::Bank1).maset(_SRAM_BTR_POS_CLKDIV, 4, clock_divider - 1);
		Control(SRAMBank::Bank1).setof(_SRAM_BCR_POS_CCLKEN, continuous); return true;
	}
	bool FMC_t::setWriteFIFO(bool enable) {
		if (!enClock()) return false;
		RegisterGuard guard;
		if (Control(SRAMBank::Bank1).bitof(_SRAM_BCR_POS_WFDIS) == !enable) return true;
		if (BanksActive()) return false;
		Control(SRAMBank::Bank1).setof(_SRAM_BCR_POS_WFDIS, !enable); return true;
	}

	// AKA HAL_SDRAM_Init + FMC_SDRAM_Init + FMC_SDRAM_Timing_Init + __FMC_ENABLE
	bool FMC_SDRAM_t::setMode(const SDRAMInit& _init, const SDRAMTiming& timing) {
		if (State == SDRAMState::Busy || baseaddr != FMC_Bank5_6_R_BASE || byte(_init.bank) > 1 || byte(_init.column) > 3 ||
			byte(_init.row) > 2 || byte(_init.dataWidth) > 2 || byte(_init.bankNum) > 1 || byte(_init.cas) < 1 || byte(_init.cas) > 3 ||
			(byte(_init.clockPeriod) != 0 && byte(_init.clockPeriod) != 2 && byte(_init.clockPeriod) != 3) || byte(_init.readPipe) > 2) return false;
		const byte cycles[] = { timing.loadToActive, timing.exitSelfRefresh, timing.selfRefreshTime, timing.rowCycle,
			timing.writeRecovery, timing.rpDelay, timing.rcdDelay };
		for (byte value : cycles) if (value < 1 || value > 16) return false;
		if (!FMC.enClock()) return false;
		RegisterGuard guard;
		const byte bank = byte(_init.bank), other = bank ^ 1;
		if (sdram_owners[bank] && sdram_owners[bank] != this) return false;
		const uint32 shared_control = (uint32(_init.clockPeriod) << _SDRAM_SDCR_POS_SDCLK) |
			(uint32(_init.readBurst) << _SDRAM_SDCR_POS_RBURST) | (uint32(_init.readPipe) << _SDRAM_SDCR_POS_RPIPE);
		const uint32 shared_timing = (uint32(timing.rowCycle - 1) << _SDRAM_SDTR_POS_TRC) | (uint32(timing.rpDelay - 1) << _SDRAM_SDTR_POS_TRP);
		if (sdram_owners[other] && ((uint32(self[FMC_SDRAMReg::SDCR1]) & SharedSDCRMask) != shared_control ||
			(uint32(self[FMC_SDRAMReg::SDTR1]) & SharedSDTRMask) != shared_timing)) return false;
		Init = _init;
		sdram_owners[bank] = this;

		State = SDRAMState::Busy;

		if (Init.bank != SDRAMBank::Bank2) {
			// FMC_SDRAM_Init (bank1): all fields to SDCR1
			Reference sdcr1 = self[FMC_SDRAMReg::SDCR1];
			sdcr1.maset(_SDRAM_SDCR_POS_NC, 2, (stduint)Init.column);
			sdcr1.maset(_SDRAM_SDCR_POS_NR, 2, (stduint)Init.row);
			sdcr1.maset(_SDRAM_SDCR_POS_MWID, 2, (stduint)Init.dataWidth);
			sdcr1.maset(_SDRAM_SDCR_POS_NB, 1, (stduint)Init.bankNum);
			sdcr1.maset(_SDRAM_SDCR_POS_CAS, 2, (stduint)Init.cas);
			sdcr1.setof(_SDRAM_SDCR_POS_WP, Init.writeProtection);
			sdcr1.maset(_SDRAM_SDCR_POS_SDCLK, 2, (stduint)Init.clockPeriod);
			sdcr1.setof(_SDRAM_SDCR_POS_RBURST, Init.readBurst);
			sdcr1.maset(_SDRAM_SDCR_POS_RPIPE, 2, (stduint)Init.readPipe);
		} else {
			// FMC_SDRAM_Init (bank2): SDCLK/RBURST/RPIPE shared to SDCR1, rest to SDCR2
			Reference sdcr1 = self[FMC_SDRAMReg::SDCR1];
			Reference sdcr2 = self[FMC_SDRAMReg::SDCR2];
			sdcr1.maset(_SDRAM_SDCR_POS_SDCLK, 2, (stduint)Init.clockPeriod);
			sdcr1.setof(_SDRAM_SDCR_POS_RBURST, Init.readBurst);
			sdcr1.maset(_SDRAM_SDCR_POS_RPIPE, 2, (stduint)Init.readPipe);
			sdcr2.maset(_SDRAM_SDCR_POS_NC, 2, (stduint)Init.column);
			sdcr2.maset(_SDRAM_SDCR_POS_NR, 2, (stduint)Init.row);
			sdcr2.maset(_SDRAM_SDCR_POS_MWID, 2, (stduint)Init.dataWidth);
			sdcr2.maset(_SDRAM_SDCR_POS_NB, 1, (stduint)Init.bankNum);
			sdcr2.maset(_SDRAM_SDCR_POS_CAS, 2, (stduint)Init.cas);
			sdcr2.setof(_SDRAM_SDCR_POS_WP, Init.writeProtection);
		}

		// FMC_SDRAM_Timing_Init
		if (Init.bank != SDRAMBank::Bank2) {
			Reference sdtr1 = self[FMC_SDRAMReg::SDTR1];
			sdtr1.maset(_SDRAM_SDTR_POS_TMRD, 4, (stduint)(timing.loadToActive - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TXSR, 4, (stduint)(timing.exitSelfRefresh - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TRAS, 4, (stduint)(timing.selfRefreshTime - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TRC, 4, (stduint)(timing.rowCycle - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TWR, 4, (stduint)(timing.writeRecovery - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TRP, 4, (stduint)(timing.rpDelay - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TRCD, 4, (stduint)(timing.rcdDelay - 1));
		} else {
			Reference sdtr1 = self[FMC_SDRAMReg::SDTR1];
			Reference sdtr2 = self[FMC_SDRAMReg::SDTR2];
			sdtr1.maset(_SDRAM_SDTR_POS_TRC, 4, (stduint)(timing.rowCycle - 1));
			sdtr1.maset(_SDRAM_SDTR_POS_TRP, 4, (stduint)(timing.rpDelay - 1));
			sdtr2.maset(_SDRAM_SDTR_POS_TMRD, 4, (stduint)(timing.loadToActive - 1));
			sdtr2.maset(_SDRAM_SDTR_POS_TXSR, 4, (stduint)(timing.exitSelfRefresh - 1));
			sdtr2.maset(_SDRAM_SDTR_POS_TRAS, 4, (stduint)(timing.selfRefreshTime - 1));
			sdtr2.maset(_SDRAM_SDTR_POS_TWR, 4, (stduint)(timing.writeRecovery - 1));
			sdtr2.maset(_SDRAM_SDTR_POS_TRCD, 4, (stduint)(timing.rcdDelay - 1));
		}

		// __FMC_ENABLE: FMC_Bank1->BTCR[0] |= FMC_BCR1_FMCEN
		Reference(FMC_R_BASE).setof(_FMC_BCR1_FMCEN, true);

		State = SDRAMState::Ready;
		return true;
	}

	// AKA HAL_SDRAM_DeInit + FMC_SDRAM_DeInit
	bool FMC_SDRAM_t::canMode() {
		if (State == SDRAMState::Busy || baseaddr != FMC_Bank5_6_R_BASE || !FMC.enClock()) return false;
		RegisterGuard guard;
		bool closed = false;
		for (byte bank = 0; bank < 2; ++bank) {
			if (sdram_owners[bank] != this) continue;
			const uint32 shared_control = uint32(self[FMC_SDRAMReg::SDCR1]) & SharedSDCRMask;
			const uint32 shared_timing = uint32(self[FMC_SDRAMReg::SDTR1]) & SharedSDTRMask;
			self[FMC_SDRAMReg(byte(FMC_SDRAMReg::SDCR1) + bank)] = 0x000002D0U;
			self[FMC_SDRAMReg(byte(FMC_SDRAMReg::SDTR1) + bank)] = _FMC_TIMING_RESET;
			sdram_owners[bank] = nullptr; closed = true;
			if (bank == 0 && sdram_owners[1]) {
				self[FMC_SDRAMReg::SDCR1] = (uint32(self[FMC_SDRAMReg::SDCR1]) & ~SharedSDCRMask) | shared_control;
				self[FMC_SDRAMReg::SDTR1] = (uint32(self[FMC_SDRAMReg::SDTR1]) & ~SharedSDTRMask) | shared_timing;
			}
		}
		if (closed && !sdram_owners[0] && !sdram_owners[1]) {
			self[FMC_SDRAMReg::SDCMR] = 0;
			self[FMC_SDRAMReg::SDRTR] = 0;
			self[FMC_SDRAMReg::SDSR] = 0;
		}
		State = SDRAMState::Reset; return true;
	}

	// AKA HAL_SDRAM_Read_8b/16b/32b + HAL_SDRAM_Read_DMA
	bool FMC_SDRAM_t::Read(pureptr_t addr, pureptr_t buf, stduint size, SDRAMWidth w, IOMethod method) {
		if (State == SDRAMState::Busy || State == SDRAMState::Precharged) return false;
		if (method == IOMethod::DMA) {
			// HAL_SDRAM_Read_DMA: 32-bit words only
			if (w != SDRAMWidth::Bits32) return false;
			return MDMA[mdmaChannel].Transfer(addr, buf, size * 4, 1, IOMethod::Rupt);
		}
		if (method != IOMethod::Loop) return false; // Rupt N/A for SDRAM
		switch (w) {
		case SDRAMWidth::Bits8: {
			volatile byte* p = (volatile byte*)addr;
			byte* d = (byte*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		case SDRAMWidth::Bits16: {
			volatile uint16* p = (volatile uint16*)addr;
			uint16* d = (uint16*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		case SDRAMWidth::Bits32: {
			volatile uint32* p = (volatile uint32*)addr;
			uint32* d = (uint32*)buf;
			for (stduint i = 0; i < size; i++) d[i] = p[i];
			return true;
		}
		}
		return false;
	}

	// AKA HAL_SDRAM_Write_8b/16b/32b + HAL_SDRAM_Write_DMA
	bool FMC_SDRAM_t::Write(pureptr_t addr, pureptr_t buf, stduint size, SDRAMWidth w, IOMethod method) {
		if (State == SDRAMState::Busy || State == SDRAMState::Precharged || State == SDRAMState::WriteProtected)
			return false;
		if (method == IOMethod::DMA) {
			// HAL_SDRAM_Write_DMA: 32-bit words only
			if (w != SDRAMWidth::Bits32) return false;
			return MDMA[mdmaChannel].Transfer(buf, addr, size * 4, 1, IOMethod::Rupt);
		}
		if (method != IOMethod::Loop) return false; // Rupt N/A for SDRAM
		switch (w) {
		case SDRAMWidth::Bits8: {
			volatile byte* p = (volatile byte*)addr;
			const byte* s = (const byte*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		case SDRAMWidth::Bits16: {
			volatile uint16* p = (volatile uint16*)addr;
			const uint16* s = (const uint16*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		case SDRAMWidth::Bits32: {
			volatile uint32* p = (volatile uint32*)addr;
			const uint32* s = (const uint32*)buf;
			for (stduint i = 0; i < size; i++) p[i] = s[i];
			return true;
		}
		}
		return false;
	}

	// AKA HAL_SDRAM_WriteProtection_Enable/Disable
	bool FMC_SDRAM_t::setWriteProtection(bool ena) {
		if (State == SDRAMState::Busy) return false;
		State = SDRAMState::Busy;
		self[(FMC_SDRAMReg)((stduint)FMC_SDRAMReg::SDCR1 + (stduint)Init.bank)].setof(_SDRAM_SDCR_POS_WP, ena);
		State = ena ? SDRAMState::WriteProtected : SDRAMState::Ready;
		return true;
	}

	// AKA HAL_SDRAM_SendCommand + FMC_SDRAM_SendCommand
	bool FMC_SDRAM_t::setCommand(const SDRAMCommand& cmd) {
		if (State == SDRAMState::Busy || uint32(cmd.mode) > 6 ||
			(cmd.target != SDRAMTarget::Bank1 && cmd.target != SDRAMTarget::Bank2 && cmd.target != SDRAMTarget::Both) ||
			cmd.autoRefreshNumber < 1 || cmd.autoRefreshNumber > 16 || cmd.modeRegister > 0x1FFFU) return false;
		State = SDRAMState::Busy;
		self[FMC_SDRAMReg::SDCMR] =
			(stduint)cmd.mode | (stduint)cmd.target |
			((stduint)(cmd.autoRefreshNumber - 1) << _SDRAM_SDCMR_POS_NRFS) |
			((stduint)cmd.modeRegister << _SDRAM_SDCMR_POS_MRD);
		State = (cmd.mode == SDRAMCmd::PALL) ? SDRAMState::Precharged : SDRAMState::Ready;
		return true;
	}

	// AKA HAL_SDRAM_ProgramRefreshRate + FMC_SDRAM_ProgramRefreshRate
	//（HAL 用 |= 会累积旧值，此处按正确语义清后写）
	bool FMC_SDRAM_t::setRefreshRate(uint32 rate) {
		if (State == SDRAMState::Busy || rate > 0x1FFFU) return false;
		State = SDRAMState::Busy;
		self[FMC_SDRAMReg::SDRTR].maset(_SDRAM_SDRTR_POS_COUNT, 13, rate);// COUNT[12:0] @ bit1
		State = SDRAMState::Ready;
		return true;
	}

	// AKA HAL_SDRAM_SetAutoRefreshNumber + FMC_SDRAM_SetAutoRefreshNumber
	//（HAL 漏了 -1 且用 |=；此处统一为 N-1、清后写，与 SendCommand 的 (N-1)<<5 一致）
	bool FMC_SDRAM_t::setAutoRefreshNumber(uint32 n) {
		if (State == SDRAMState::Busy || n < 1 || n > 16) return false;
		State = SDRAMState::Busy;
		self[FMC_SDRAMReg::SDCMR].maset(_SDRAM_SDCMR_POS_NRFS, 4, n - 1);// NRFS[3:0] @ bit5
		State = SDRAMState::Ready;
		return true;
	}

	// AKA HAL_SDRAM_GetModeStatus + FMC_SDRAM_GetModeStatus
	uint32 FMC_SDRAM_t::getModeStatus() {
		if (Init.bank == SDRAMBank::Bank1)
			return self[FMC_SDRAMReg::SDSR].masof(_SDRAM_SDSR_POS_MODES1, 2);
		else
			return self[FMC_SDRAMReg::SDSR].masof(_SDRAM_SDSR_POS_MODES2, 2);
	}

	// AKA HAL_SDRAM_IRQHandler
	void FMC_SDRAM_t::IRQHandler() {
		if (self[FMC_SDRAMReg::SDSR].bitof(_SDRAM_SDSR_POS_RE)) {
			if (RefreshErrorCallback) RefreshErrorCallback();
			self[FMC_SDRAMReg::SDRTR].setof(_SDRAM_SDRTR_POS_CRE, true);// clear refresh error
		}
	}

	FMC_t FMC;

	bool FMC_t::isAble() const {
		return Available() && RCC[RCCReg::AHB3ENR].bitof(_FMC_CLOCK_ENABLE_POSITION);
	}

	// AKA HAL_SetFMCMemorySwappingConfig (global FMC bank mapping, BTCR[0].BMAP)
	void FMC_t::setMemorySwapping(stduint bank_map) {
		Reference(FMC_Bank1_R_BASE).maset(_FMC_BCR1_POS_BMAP, 2, bank_map);
	}

	// AKA HAL_GetFMCMemorySwappingConfig
	stduint FMC_t::getMemorySwapping() {
		return Reference(FMC_Bank1_R_BASE).masof(_FMC_BCR1_POS_BMAP, 2);
	}

#endif // _MCU_STM32H7x

}
