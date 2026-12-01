// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) Quad Serial Peripheral Interface, QSPI
// Codifiers: @ArinaMgk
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

#include "../../../inc/cpp/Device/SPI-Quad.hpp"
#include "../../../inc/cpp/Device/SysTick"
#include "../../../inc/cpp/Device/NVIC"
#include "../../../inc/cpp/Device/Interrupt/interrupt_tab.h"
#include "Interrupt/interrupt_qspi.hpp"

extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;

namespace uni {
#if defined(_MCU_STM32H7x)
	namespace {
		volatile byte busy_ports = 0;
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		class PortGuard {
			byte mask;
		public:
			explicit PortGuard(byte port) : mask(byte(1U << port)) {
				RegisterGuard guard;
				if (busy_ports & mask) mask = 0;
				else busy_ports |= mask;
			}
			~PortGuard() { RegisterGuard guard; busy_ports &= byte(~mask); }
			bool isAble() const { return mask != 0; }
		};
		bool ClockEnabled(byte port) {
			switch (port) {
			case _DLYB_PORT_SDMMC1: return RCC[RCCReg::AHB3ENR].bitof(_DLYB_SDMMC1_RCC_POS);
			case _DLYB_PORT_SDMMC2: return RCC[RCCReg::AHB2ENR].bitof(_DLYB_SDMMC2_RCC_POS);
			case _DLYB_PORT_QUADSPI: return RCC[RCCReg::AHB3ENR].bitof(_DLYB_QUADSPI_RCC_POS);
			default: return false;
			}
		}
		bool Idle(byte port) {
			if (port == _DLYB_PORT_QUADSPI) {
				return !Reference(_DLYB_QUADSPI_PARENT_BASE + _DLYB_QSPI_SR).bitof(_DLYB_QSPI_SR_POS_BUSY) &&
					!Reference(_DLYB_QUADSPI_PARENT_BASE + _DLYB_QSPI_CR).bitof(_DLYB_QSPI_CR_POS_DMAEN) &&
					Reference(_DLYB_QUADSPI_PARENT_BASE + _DLYB_QSPI_CCR).masof(_DLYB_QSPI_CCR_POS_FMODE, 2) != _DLYB_QSPI_FMODE_MEMORY_MAPPED;
			}
			const stduint base = port == _DLYB_PORT_SDMMC1 ? _DLYB_SDMMC1_PARENT_BASE : _DLYB_SDMMC2_PARENT_BASE;
			return !Reference(base + _DLYB_SD_STA).bitof(_DLYB_SD_STA_POS_DPSMACT) &&
				!Reference(base + _DLYB_SD_STA).bitof(_DLYB_SD_STA_POS_CPSMACT) &&
				!Reference(base + _DLYB_SD_CMD).bitof(_DLYB_SD_CMD_POS_CPSMEN) &&
				!Reference(base + _DLYB_SD_DCTRL).bitof(_DLYB_SD_DCTRL_POS_DTEN) &&
				!Reference(base + _DLYB_SD_IDMACTRL).bitof(_DLYB_SD_IDMA_POS_ENABLE);
		}
		bool CanWait() {
			stduint exception, mask, priority, fault;
			_ASM volatile("mrs %0, ipsr" : "=r"(exception));
			_ASM volatile("mrs %0, primask" : "=r"(mask));
			_ASM volatile("mrs %0, basepri" : "=r"(priority));
			_ASM volatile("mrs %0, faultmask" : "=r"(fault));
			const stduint hz = SysTick::getFreq();
			return !exception && !mask && !priority && !fault && hz && hz <= _DLYB_MILLISECONDS_PER_SECOND &&
				_DLYB_MILLISECONDS_PER_SECOND % hz == 0 && uwTickStep == _DLYB_MILLISECONDS_PER_SECOND / hz &&
				(SysTick::ref().CTRL & 3U) == 3U;
		}
		bool Settle() {
			const uint32 start_ms = uint32(SysTick::getTick());
			// Add one tick quantum so a call just before an interrupt still waits at least SETTLE_MS.
			const uint32 wait_ms = _DLYB_SETTLE_MS + uwTickStep;
			while (uint32(uint32(SysTick::getTick()) - start_ms) < wait_ms) {
				if (!CanWait()) return false;
			}
			return true;
		}
	stduint DelayBlockAddress(byte port) {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return 0;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		const bool quad = (a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7'));
		const bool octal = (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		if (!quad && !octal) return 0;
		switch (port) {
		case _DLYB_PORT_SDMMC1: return _DLYB_SDMMC1_BASE;
		case _DLYB_PORT_SDMMC2: return _DLYB_SDMMC2_BASE;
		case _DLYB_PORT_QUADSPI: return quad ? _DLYB_QUADSPI_BASE : 0;
		default: return 0;
		}
	}
	bool DelayBlockEnable(byte port, bool enable) {
		const stduint base = DelayBlockAddress(port);
		if (!base || !ClockEnabled(port)) return false;
		PortGuard guard(port);
		if (!guard.isAble() || !Idle(port)) return false;
		Reference control(base + _DLYB_CR), config(base + _DLYB_CFGR);
		if (!enable) { control = 0; return true; }
		if (!CanWait()) { control = 0; return false; }
		control = (1U << _DLYB_CR_DEN_POS) | (1U << _DLYB_CR_SEN_POS);
		// RM0433 DLYB tuning: measure the delay line, then select the middle output phase.
		for (uint32 unit = 0; unit < _DLYB_UNIT_COUNT; ++unit) {
			config = _DLYB_MEASUREMENT_PHASE | (unit << _DLYB_CFGR_UNIT_POS);
			if (!Settle() || !ClockEnabled(port)) break;
			const uint32 length = config.masof(_DLYB_CFGR_LNG_POS, _DLYB_CFGR_LNG_WIDTH);
			if (!config.bitof(_DLYB_CFGR_LNGF_POS) || !length || length == _DLYB_INVALID_LENGTH) continue;
			uint32 top = _DLYB_LENGTH_SEARCH_TOP;
			while (top && !(length >> top)) --top;
			if (!top) break;
			config.maset(_DLYB_CFGR_SEL_POS, _DLYB_CFGR_SEL_WIDTH, top / 2 + 1);
			control = 1U << _DLYB_CR_DEN_POS;
			return true;
		}
		if (ClockEnabled(port)) control = 0;
		return false;
	}
	bool DelayBlockEnabled(byte port) {
		const stduint base = DelayBlockAddress(port);
		return base && ClockEnabled(port) && Reference(base + _DLYB_CR).bitof(_DLYB_CR_DEN_POS) &&
			!Reference(base + _DLYB_CR).bitof(_DLYB_CR_SEN_POS);
	}
	}


	#define _QSPI_FMODE_INDIRECT_WRITE 0x00000000U
	#define _QSPI_FMODE_INDIRECT_READ  0x00000001U  // CCR.FMODE_0
	#define _QSPI_FMODE_AUTO_POLLING   0x00000002U  // CCR.FMODE_1
	#define _QSPI_FMODE_MEMORY_MAPPED  0x00000003U  // CCR.FMODE

	QSPI QSPI1;

	bool QSPI::enDelayBlock(bool enable) {
		if (state != QSPIState::Ready) return false;
		state = QSPIState::Busy;
		const bool ready = DelayBlockEnable(_DLYB_PORT_QUADSPI, enable);
		state = QSPIState::Ready;
		return ready;
	}
	bool QSPI::isDelayBlockEnabled() const {
		return DelayBlockEnabled(_DLYB_PORT_QUADSPI);
	}

	// AKA QSPI_WaitFlagStateUntilTimeout
	// NOTE: plain loop-counter timeout — getTick()/uwTick freeze inside high-prio ISRs
	// (SysTick can't preempt a same-or-higher USB ISR), which used to hang QSPI waits.
	bool QSPI::waitFlag(stduint flag_pos, bool expect, uint64 tickstart) {
		(void)tickstart;
		volatile stduint guard = 8000000;              // bounded poll, no SysTick dependency
		while (self[QSPIReg::SR].bitof(flag_pos) != expect) {
			if (!--guard) {
				error_code |= _QSPI_ERROR_TIMEOUT;
				return false;
			}
		}
		return true;
	}

	// AKA QSPI_Config: build CCR from command + functional mode (8 branches)
	static void _QSPI_Config(QSPI& q, const QSPI_Command& cmd, stduint fmode) {
		if (cmd.data_mode != QSPIDataMode::None && fmode != _QSPI_FMODE_MEMORY_MAPPED) {
			q[QSPIReg::DLR] = cmd.nb_data - 1;
		}
		stduint instr = (stduint)cmd.instruction;
		stduint imode = (stduint)cmd.instruction_mode << _QSPI_CCR_POS_IMODE;
		stduint admode = (stduint)cmd.address_mode << _QSPI_CCR_POS_ADMODE;
		stduint adsize = (stduint)cmd.address_size << _QSPI_CCR_POS_ADSIZE;
		stduint abmode = (stduint)cmd.alternate_byte_mode << _QSPI_CCR_POS_ABMODE;
		stduint absize = (stduint)cmd.alternate_bytes_size << _QSPI_CCR_POS_ABSIZE;
		stduint dcyc = cmd.dummy_cycles << _QSPI_CCR_POS_DCYC;
		stduint dmode = (stduint)cmd.data_mode << _QSPI_CCR_POS_DMODE;
		stduint ddr = (stduint)cmd.ddr_mode << _QSPI_CCR_POS_DDRM;
		stduint dhhc = (stduint)cmd.ddr_hold_half_cycle << _QSPI_CCR_POS_DHHC;
		stduint sioo = (stduint)cmd.sioo_mode << _QSPI_CCR_POS_SIOO;
		stduint base = ddr | dhhc | sioo | dmode | dcyc;

		if (cmd.instruction_mode != QSPIInstrMode::None) {
			if (cmd.alternate_byte_mode != QSPIAlternateMode::None) {
				q[QSPIReg::ABR] = cmd.alternate_bytes;
				if (cmd.address_mode != QSPIAddrMode::None) {
					q[QSPIReg::CCR] = base | absize | abmode | adsize | admode | imode | instr | fmode;
					if (fmode != _QSPI_FMODE_MEMORY_MAPPED) q[QSPIReg::AR] = cmd.address;
				} else {
					q[QSPIReg::CCR] = base | absize | abmode | admode | imode | instr | fmode;
				}
			} else {
				if (cmd.address_mode != QSPIAddrMode::None) {
					q[QSPIReg::CCR] = base | abmode | adsize | admode | imode | instr | fmode;
					if (fmode != _QSPI_FMODE_MEMORY_MAPPED) q[QSPIReg::AR] = cmd.address;
				} else {
					q[QSPIReg::CCR] = base | abmode | admode | imode | instr | fmode;
				}
			}
		} else {
			if (cmd.alternate_byte_mode != QSPIAlternateMode::None) {
				q[QSPIReg::ABR] = cmd.alternate_bytes;
				if (cmd.address_mode != QSPIAddrMode::None) {
					q[QSPIReg::CCR] = base | absize | abmode | adsize | admode | imode | fmode;
					if (fmode != _QSPI_FMODE_MEMORY_MAPPED) q[QSPIReg::AR] = cmd.address;
				} else {
					q[QSPIReg::CCR] = base | absize | abmode | admode | imode | fmode;
				}
			} else {
				if (cmd.address_mode != QSPIAddrMode::None) {
					q[QSPIReg::CCR] = base | abmode | adsize | admode | imode | fmode;
					if (fmode != _QSPI_FMODE_MEMORY_MAPPED) q[QSPIReg::AR] = cmd.address;
				} else {
					if (cmd.data_mode != QSPIDataMode::None) {
						q[QSPIReg::CCR] = base | abmode | admode | imode | fmode;
					}
				}
			}
		}
	}

	// AKA HAL_MDMA_Init for QSPI DMA: fixed QSPI request/trigger, direction-flipped increments.
	// bufferLen == FIFO threshold (ST: buffer transfer length == bytes in FIFO).
	static bool _QSPI_MDMAConfig(const MDMAChannel* ch, stduint fifo_threshold, bool is_tx) {
		return ch->setMode(
			MDMA_REQUEST_QUADSPI_FIFO_TH, MDMATrigger::Buffer,
			is_tx ? MDMAInc::IncByte : MDMAInc::Fixed,
			is_tx ? MDMAInc::Fixed : MDMAInc::IncByte,
			MDMASize::Byte, MDMASize::Byte,
			MDMAAlign::Right, MDMABurst::Single, MDMABurst::Single,
			fifo_threshold);
	}

	// AKA QSPI_DMATxCplt: MDMA pushed all bytes into DR; finish on QSPI TC interrupt.
	void QSPI::MDMATxCplt() {
		QSPI1.tx_count = 0;
		QSPI1[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
	}

	// AKA QSPI_DMARxCplt: MDMA drained all bytes from DR; finish on QSPI TC interrupt.
	void QSPI::MDMARxCplt() {
		QSPI1.rx_count = 0;
		QSPI1[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
	}

	// AKA QSPI_DMAError: clear DMAEN then abort (AbortRupt takes the non-DMA branch).
	void QSPI::MDMAError() {
		QSPI1.tx_count = 0;
		QSPI1.rx_count = 0;
		QSPI1.error_code |= _QSPI_ERROR_DMA;
		QSPI1[QSPIReg::CR].rstof(_QSPI_CR_POS_DMAEN);
		QSPI1.AbortRupt();
	}

	// AKA QSPI_DMAAbortCplt: MDMA abort finished; trigger QSPI abort, or error if not aborting.
	void QSPI::MDMAAbortCplt() {
		QSPI1.tx_count = 0;
		QSPI1.rx_count = 0;
		if (QSPI1.state == QSPIState::Abort) {
			QSPI1[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
			QSPI1[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
			QSPI1[QSPIReg::CR].setof(_QSPI_CR_POS_ABORT);
		} else {
			QSPI1.state = QSPIState::Ready;
			if (QSPI1.ErrorHandler) QSPI1.ErrorHandler();
		}
	}

	// AKA HAL_QSPI_Init
	bool QSPI::setMode() {
		if (state != QSPIState::Reset) return false;
		enClock();
		// FIFO threshold (CR.FTHRES = threshold - 1)
		self[QSPIReg::CR].maset(_QSPI_CR_POS_FTHRES, 4, init.fifo_threshold - 1);
		uint64 tickstart = SysTick::getTick();
		if (!waitFlag(_QSPI_SR_POS_BUSY, false, tickstart)) return false;
		// clock prescaler + sample shift + flash select + dual flash
		self[QSPIReg::CR].maset(_QSPI_CR_POS_PRESCALER, 8, init.clock_prescaler);
		self[QSPIReg::CR].setof(_QSPI_CR_POS_SSHIFT, (stduint)init.sample_shifting);
		self[QSPIReg::CR].setof(_QSPI_CR_POS_FSEL, (stduint)init.flash_select);
		self[QSPIReg::CR].setof(_QSPI_CR_POS_DFM, (stduint)init.dual_flash);
		// flash size + CS high time + clock mode
		self[QSPIReg::DCR].maset(_QSPI_DCR_POS_FSIZE, 5, init.flash_size);
		self[QSPIReg::DCR].maset(_QSPI_DCR_POS_CSHT, 3, (stduint)init.chip_select_high_time);
		self[QSPIReg::DCR].setof(_QSPI_DCR_POS_CKMODE, (stduint)init.clock_mode);
		enAble(true);
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::Ready;
		return true;
	}

	// AKA HAL_QSPI_DeInit
	void QSPI::canMode() {
		enAble(false);
		enClock(false);
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::Reset;
	}

	// AKA __HAL_QSPI_ENABLE / DISABLE (CR.EN)
	void QSPI::enAble(bool ena) {
		self[QSPIReg::CR].setof(_QSPI_CR_POS_EN, ena);
	}

	// RCC AHB3ENR.QSPIEN (bit 14)
	void QSPI::enClock(bool ena) {
		Reference(_RCC_AHB3ENR_ADDR).setof(14, ena);
	}

	// AKA HAL_QSPI_Command / Command_IT
	bool QSPI::Command(const QSPI_Command& cmd, IOMethod method) {
		if (state != QSPIState::Ready) return false;
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::Busy;
		uint64 tickstart = SysTick::getTick();
		if (!waitFlag(_QSPI_SR_POS_BUSY, false, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		_QSPI_Config(*this, cmd, _QSPI_FMODE_INDIRECT_WRITE);
		if (cmd.data_mode == QSPIDataMode::None) {
			if (method == IOMethod::Rupt) {
				// clear TE/TC, arm TC+TE IT
				self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTEF);
				self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
				self[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
				self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
				return true;
			}
			// blocking: wait TC then clear
			if (!waitFlag(_QSPI_SR_POS_TCF, true, tickstart)) {
				state = QSPIState::Error;
				return false;
			}
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
			state = QSPIState::Ready;
		} else {
			state = QSPIState::Ready;
		}
		return true;
	}

	// AKA HAL_QSPI_Transmit / Transmit_IT / Transmit_DMA
	bool QSPI::Transmit(byte* data, stduint size, IOMethod method) {
		if (state != QSPIState::Ready) return false;
		if (!data) { error_code |= _QSPI_ERROR_INVALID_PARAM; return false; }
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::BusyIndirectTx;
		tx_buff = data;
		tx_count = self[QSPIReg::DLR] + 1;
		tx_size = tx_count;
		// functional mode = indirect write
		self[QSPIReg::CCR].maset(_QSPI_CCR_POS_FMODE, 2, _QSPI_FMODE_INDIRECT_WRITE);
		self[QSPIReg::DLR] = tx_count - 1;// re-assert data length right before the transfer
		uint64 tickstart = SysTick::getTick();
		if (method == IOMethod::Rupt) {
			// arm FT + TC + TE interrupts; data pumped in ISR
			self[QSPIReg::CR].setof(_QSPI_CR_POS_FTIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
			return true;
		}
		if (method == IOMethod::DMA) {
			// AKA HAL_QSPI_Transmit_DMA: MDMA memory -> DR, triggered by FIFO threshold.
			if (!hmdma) { error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false; }
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTEF);
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
			if (!_QSPI_MDMAConfig(hmdma, init.fifo_threshold, true)) {
				error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false;
			}
			byte id = hmdma->getID();
			MDMA.XferCpltCallback[id] = &QSPI::MDMATxCplt;
			MDMA.XferErrorCallback[id] = &QSPI::MDMAError;
			MDMA.XferAbortCallback[id] = 0;
			if (!hmdma->Transfer((pureptr_t)tx_buff, (pureptr_t)(_QSPI_ADDR + _IMMx4(QSPIReg::DR)), tx_size, 1, IOMethod::Rupt)) {
				error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false;
			}
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
			return true;
		}
		// blocking: poll FT (threshold reached = room available), write DR byte-wise
		Reference_T<byte> qdr(_QSPI_ADDR + _IMMx4(QSPIReg::DR));
		while (tx_count > 0) {
			if (!waitFlag(_QSPI_SR_POS_FTF, true, tickstart)) {
				state = QSPIState::Error;
				return false;
			}
			qdr = *tx_buff++;
			tx_count--;
		}
		if (!waitFlag(_QSPI_SR_POS_TCF, true, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
		state = QSPIState::Ready;
		return true;
	}

	// AKA HAL_QSPI_Receive / Receive_IT / Receive_DMA
	bool QSPI::Receive(byte* data, stduint size, IOMethod method) {
		if (state != QSPIState::Ready) return false;
		if (!data) { error_code |= _QSPI_ERROR_INVALID_PARAM; return false; }
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::BusyIndirectRx;
		rx_buff = data;
		// clear stale TC/FT flags FIRST (before touching CCR): a leftover TCF from a
		// previous transfer would make the poll drain an empty FIFO of zeros
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTEF);
		rx_count = self[QSPIReg::DLR] + 1;
		rx_size = rx_count;
		stduint addr = self[QSPIReg::AR];
		// functional mode = indirect read
		self[QSPIReg::CCR].maset(_QSPI_CCR_POS_FMODE, 2, _QSPI_FMODE_INDIRECT_READ);
		self[QSPIReg::DLR] = rx_count - 1;// (demo11 original: re-assert DLR before start)
		self[QSPIReg::AR] = addr;// restart transfer
		// DR must be accessed byte-wise (8-bit): the 32-bit-wide FIFO packs up to 4
		// received bytes per entry, so a 32-bit read would pop them all at once.
		Reference_T<byte> qdr(_QSPI_ADDR + _IMMx4(QSPIReg::DR));
		uint64 tickstart = SysTick::getTick();
		if (method == IOMethod::Rupt) {
			self[QSPIReg::CR].setof(_QSPI_CR_POS_FTIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
			return true;
		}
		if (method == IOMethod::DMA) {
			// AKA HAL_QSPI_Receive_DMA: MDMA DR -> memory; DMAEN gates the receive FIFO request.
			if (!hmdma) { error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false; }
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTEF);
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
			if (!_QSPI_MDMAConfig(hmdma, init.fifo_threshold, false)) {
				error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false;
			}
			byte id = hmdma->getID();
			MDMA.XferCpltCallback[id] = &QSPI::MDMARxCplt;
			MDMA.XferErrorCallback[id] = &QSPI::MDMAError;
			MDMA.XferAbortCallback[id] = 0;
			if (!hmdma->Transfer((pureptr_t)(_QSPI_ADDR + _IMMx4(QSPIReg::DR)), (pureptr_t)rx_buff, rx_size, 1, IOMethod::Rupt)) {
				error_code |= _QSPI_ERROR_DMA; state = QSPIState::Error; return false;
			}
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_DMAEN);
			return true;
		}
		while (rx_count > 0) {
			// wait until FT (threshold reached = data available) OR TC (transfer done)
			volatile stduint guard2 = 8000000;
			while (!(self[QSPIReg::SR].bitof(_QSPI_SR_POS_FTF)
				|| self[QSPIReg::SR].bitof(_QSPI_SR_POS_TCF))) {
				if (!--guard2) {
					error_code |= _QSPI_ERROR_TIMEOUT;
					state = QSPIState::Error;
					return false;
				}
			}
			*rx_buff++ = (byte)qdr;
			rx_count--;
		}
		if (!waitFlag(_QSPI_SR_POS_TCF, true, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
		state = QSPIState::Ready;
		return true;
	}

	// AKA HAL_QSPI_AutoPolling / AutoPolling_IT
	bool QSPI::AutoPolling(const QSPI_Command& cmd, const QSPI_AutoPolling& cfg, IOMethod method) {
		if (state != QSPIState::Ready) return false;
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::BusyAutoPolling;
		uint64 tickstart = SysTick::getTick();
		if (!waitFlag(_QSPI_SR_POS_BUSY, false, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::PSMAR] = cfg.match;
		self[QSPIReg::PSMKR] = cfg.mask;
		self[QSPIReg::PIR] = cfg.interval;
		// PMM + APMS (automatic stop always enabled in blocking mode)
		self[QSPIReg::CR].setof(_QSPI_CR_POS_PMM, (stduint)cfg.match_mode);
		self[QSPIReg::CR].setof(_QSPI_CR_POS_APMS, true);
		QSPI_Command cmd2 = cmd;
		cmd2.nb_data = cfg.status_bytes_size;
		_QSPI_Config(*this, cmd2, _QSPI_FMODE_AUTO_POLLING);
		if (method == IOMethod::Rupt) {
			// arm SM + TE interrupts
			self[QSPIReg::CR].setof(_QSPI_CR_POS_SMIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TEIE);
			return true;
		}
		if (!waitFlag(_QSPI_SR_POS_SMF, true, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CSMF);
		state = QSPIState::Ready;
		return true;
	}

	// AKA HAL_QSPI_MemoryMapped
	bool QSPI::MemoryMapped(const QSPI_Command& cmd, const QSPI_MemoryMapped& cfg) {
		if (state != QSPIState::Ready) return false;
		error_code = _QSPI_ERROR_NONE;
		state = QSPIState::BusyMemMapped;
		uint64 tickstart = SysTick::getTick();
		if (!waitFlag(_QSPI_SR_POS_BUSY, false, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::CR].setof(_QSPI_CR_POS_TCEN, (stduint)cfg.timeout_activation);
		if (cfg.timeout_activation == QSPITimeoutActivation::Enable) {
			self[QSPIReg::LPTR] = cfg.timeout_period;
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTOF);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TOIE);
		}
		_QSPI_Config(*this, cmd, _QSPI_FMODE_MEMORY_MAPPED);
		return true;
	}

	// AKA HAL_QSPI_Abort
	bool QSPI::Abort() {
		if (!((stduint)state & 0x2)) return true;// not busy
		uint64 tickstart = SysTick::getTick();
		if (self[QSPIReg::CR].bitof(_QSPI_CR_POS_DMAEN)) {
			self[QSPIReg::CR].rstof(_QSPI_CR_POS_DMAEN);
			if (hmdma) hmdma->Abort();
		}
		self[QSPIReg::CR].setof(_QSPI_CR_POS_ABORT);
		if (!waitFlag(_QSPI_SR_POS_TCF, true, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
		if (!waitFlag(_QSPI_SR_POS_BUSY, false, tickstart)) {
			state = QSPIState::Error;
			return false;
		}
		state = QSPIState::Ready;
		return true;
	}

	// AKA HAL_QSPI_Abort_IT
	bool QSPI::AbortRupt() {
		if (!((stduint)state & 0x2)) return true;
		state = QSPIState::Abort;
		// disable all interrupts
		self[QSPIReg::CR].rstof(_QSPI_CR_POS_TOIE);
		self[QSPIReg::CR].rstof(_QSPI_CR_POS_SMIE);
		self[QSPIReg::CR].rstof(_QSPI_CR_POS_FTIE);
		self[QSPIReg::CR].rstof(_QSPI_CR_POS_TCIE);
		self[QSPIReg::CR].rstof(_QSPI_CR_POS_TEIE);
		if (self[QSPIReg::CR].bitof(_QSPI_CR_POS_DMAEN)) {
			self[QSPIReg::CR].rstof(_QSPI_CR_POS_DMAEN);
			if (hmdma) {
				MDMA.XferAbortCallback[hmdma->getID()] = &QSPI::MDMAAbortCplt;
				hmdma->AbortRupt();
			}
		} else {
			self[QSPIReg::FCR].setof(_QSPI_FCR_POS_CTCF);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_TCIE);
			self[QSPIReg::CR].setof(_QSPI_CR_POS_ABORT);
		}
		return true;
	}

	// AKA HAL_QSPI_SetFifoThreshold
	bool QSPI::setFifoThreshold(stduint threshold) {
		if (state != QSPIState::Ready) return false;
		if (threshold < 1 || threshold > _QSPI_FIFO_THRESHOLD_MAX) return false;
		init.fifo_threshold = threshold;
		self[QSPIReg::CR].maset(_QSPI_CR_POS_FTHRES, 4, threshold - 1);
		return true;
	}

	// AKA HAL_QSPI_GetFifoThreshold
	stduint QSPI::getFifoThreshold() {
		return self[QSPIReg::CR].masof(_QSPI_CR_POS_FTHRES, 4) + 1;
	}

	// ---- RuptTrait (NVIC + IRQ_QUADSPI) ----
	void QSPI::setInterrupt(Handler_t f) const {
		FUNC_QSPI[0] = f;
	}
	void QSPI::setInterruptPriority(byte preempt, byte sub_priority) const {
		NVIC.setPriority(IRQ_QUADSPI, preempt, sub_priority);
	}
	void QSPI::enInterrupt(bool enable) const {
		NVIC.setAble(IRQ_QUADSPI, enable);
	}

#endif // _MCU_STM32H7x
}
