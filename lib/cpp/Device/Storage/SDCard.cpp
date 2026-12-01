// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: (Stroage) SDCard
// Codifiers: @dosconio: 20250107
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

#include "../../../../inc/cpp/Device/SD.hpp"
#include "../../../../inc/cpp/Device/Storage/SD-PARA.h"
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/GPIO"
#include "../../../../inc/cpp/Device/SysTick"
#include "../../../../inc/c/driver/interrupt/GIC.h"
#include "../../../../inc/cpp/MCU/_ADDRESS/ADDR-STM32.h"

#define BLOCKSIZE 512
static const _TEMP stduint block_bytes { BLOCKSIZE };

#define bitmatch(bits,mask) (((bits) & (mask)) == (mask))
#define statin inline static

//[refer]
// - stm32mp13xx_hal_sd.c
// - stm32mp13xx_hal_sd_ex.c
// - stm32mp13xx_ll_sdmmc.c


#define SDMMC_MAX_VOLT_TRIAL               ((uint32_t)0x0000FFFFU)

#define SDMMC_MAX_TRIAL                    ((uint32_t)0x0000FFFFU)

#define SD_INIT_FREQ           400000U // Initialization phase : 400 kHz max
#define SD_NORMAL_SPEED_FREQ 25000000U // Normal speed phase : 25 MHz max
#define SD_HIGH_SPEED_FREQ   50000000U // High speed phase : 50 MHz max

#define SDMMC_CMDTIMEOUT                   ((uint32_t)5000U)      // Command send and response timeout
#define SDMMC_MAXERASETIMEOUT              ((uint32_t)63000U)     // Max erase Timeout 63 s
#define SDMMC_STOPTRANSFERTIMEOUT          ((uint32_t)100000000U) // Timeout for STOP TRANSMISSION command

extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;

namespace uni {
#if defined(_MPU_STM32MP13) || defined(_MCU_STM32H7x)
#if defined(_MPU_STM32MP13)
	static const uint32 _REFADDR_SDMMC[] = { nil,
		AHB6_PERIPH_BASE + 0x5000UL,
		AHB6_PERIPH_BASE + 0x7000UL,
	};
#elif defined(_MCU_STM32H7x)
	static const uint32 _REFADDR_SDMMC[] = { nil,
		D1_AHB1PERIPH_BASE + 0x7000UL,// SDMMC1
		D2_AHB2PERIPH_BASE + 0x2400UL,// SDMMC2
	};
#endif

	SecureDigitalCard_t SDCard1(1);
	SecureDigitalCard_t SDCard2(2);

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

	static bool sdmmc_getClockGate(byte id, RCCReg::RCCReg& reg, unsigned& bit) {
		switch (id) {
		case 1: reg = RCCReg::AHB3ENR; bit = 16; return true;// SDMMC1EN
		case 2: reg = RCCReg::AHB2ENR; bit = 9; return true;// SDMMC2EN
		default: return false;
		}
	}

	stduint SDMMC_t::getAddress() const {
		return getID() <= 2 ? _REFADDR_SDMMC[getID()] : 0;
	}

	Request_t SDMMC_t::getRequest() const {
		return getID() == 1 ? IRQ_SDMMC1 : IRQ_SDMMC2;
	}

	bool SDMMC_t::isAble() const {
		RCCReg::RCCReg reg;
		unsigned bit;
		return sdmmc_getClockGate(getID(), reg, bit) && RCC[reg].bitof(bit);
	}

	void SDMMC_t::enClock(bool enable) const {
		RCCReg::RCCReg reg;
		unsigned bit;
		if (sdmmc_getClockGate(getID(), reg, bit)) RCC[reg].setof(bit, enable);
	}

	bool SDMMC_t::enDelayBlock(bool enable) {
		return DelayBlockEnable(getID(), enable);
	}
	bool SDMMC_t::isDelayBlockEnabled() const {
		return DelayBlockEnabled(getID());
	}
#endif

	Reference SDMMC_t::operator[](SDReg idx) const {
#if defined(_MCU_STM32H7x)
		return getAddress() + _IMMx4(idx);
#else
		return _REFADDR_SDMMC[getID()] + _IMMx4(idx);
#endif
	}

#if defined(_MPU_STM32MP13)
	SDMMC_CLKSRC SDMMC_t::getClockSource() const {
		return (SDMMC_CLKSRC)RCC[RCCReg::SDMMC12CKSELR].masof(3 * (getID() - 1), 3);
	}
	void SDMMC_t::setClockSource(SDMMC_CLKSRC clk_src) const {
		RCC[RCCReg::SDMMC12CKSELR].maset(3 * (getID() - 1), 3, _IMM(clk_src));
	}
	stduint SDMMC_t::getFrequency() const {
		stduint frequency = 0;
		switch (getClockSource()) {
		case SDMMC_CLKSRC::HCLK6:
			// AKA HAL_RCC_GetHCLK5/6Freq = HAL_RCC_GetACLKFreq
			if (true) // AKA HAL_RCC_GetACLKFreq
			{
				using namespace RCCReg;
				uint32 axidiv = RCC[AXIDIVR].masof(0, 3) & 0b011;// AXIDIV
				frequency = RCC.AXIS.getFrequency() / (axidiv + 1);
			}
			break;
		case SDMMC_CLKSRC::PLL3:
			frequency = RCC.PLL3.getFrequencyR();
			break;
		case SDMMC_CLKSRC::PLL4:
			frequency = RCC.PLL4.getFrequencyP();
			break;
		case SDMMC_CLKSRC::HSI:
			frequency = RCC.HSI.getFrequency();
			break;
		default: break;
		}
		return frequency;
	}
#elif defined(_MCU_STM32H7x)
	// AKA __HAL_RCC_GET_SDMMC1_SOURCE
	SDMMC1_CLKSRC SDMMC_t::getClockSource() const {
		return (SDMMC1_CLKSRC)RCC[RCCReg::D1CCIPR].bitof(16);// SDMMCSEL
	}
	void SDMMC_t::setClockSource(SDMMC1_CLKSRC clk_src) const {
		RCC[RCCReg::D1CCIPR].setof(16, _IMM(clk_src));// SDMMCSEL
	}
	// AKA __HAL_RCC_GET_SDMMC2_SOURCE
	SDMMC2_CLKSRC SDMMC_t::getClockSource2() const {
		return (SDMMC2_CLKSRC)RCC[RCCReg::D1CCIPR].masof(28, 2);// CKPERSEL
	}
	void SDMMC_t::setClockSource2(SDMMC2_CLKSRC clk_src) const {
		RCC[RCCReg::D1CCIPR].maset(28, 2, _IMM(clk_src));// CKPERSEL
	}
	stduint SDMMC_t::getFrequency() const {
		stduint frequency = 0;
		if (getID() == 1) {
			switch (getClockSource()) {
			case SDMMC1_CLKSRC::PLL1Q:
				frequency = RCC.PLL1.getFrequencyQ();
				break;
			case SDMMC1_CLKSRC::PLL2R:
				frequency = RCC.PLL2.getFrequencyR();
				break;
			default: break;
			}
		}
		else {
			switch (getClockSource2()) {
			case SDMMC2_CLKSRC::HCLK:
				frequency = RCC.getFrequencyHCLK();
				break;
			case SDMMC2_CLKSRC::PLL1Q:
				frequency = RCC.PLL1.getFrequencyQ();
				break;
			case SDMMC2_CLKSRC::PLL2R:
				frequency = RCC.PLL2.getFrequencyR();
				break;
			case SDMMC2_CLKSRC::HSI48:
				frequency = 48000000U;// HSI48 fixed 48 MHz
				break;
			default: break;
			}
		}
		return frequency;
	}
#endif

	bool SecureDigitalCard_t::Read(stduint BlockIden, void* Dest, stduint Times) {
		// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_STATIC_DATA_FLAGS)
		self[SDReg::ICR] = (_IMM1S(1U)) | (_IMM1S(3U)) | (_IMM1S(4U)) | (_IMM1S(5U)) | (_IMM1S(8U)) | (_IMM1S(9U)) | (_IMM1S(10U)) | (_IMM1S(11U)) | (_IMM1S(27U)) | (_IMM1S(28U));
		//[1] (? How to Use)
		// Slice LinkNodeConf{
		// 	.address = _IMM(Dest),// not roleaddr
		// 	.length = block_bytes,
		// };
		// SDMMC_DMALinkNode pLinkNode = { 0 };
		// SDMMC_DMALinkedList Read_LinkedList = { 0 };
		// SDMMC_DMALinkedList_BuildNode(&pLinkNode, &LinkNodeConf);
		// SDMMC_DMALinkedList_InsertNode(&Read_LinkedList, NULL, &pLinkNode);
		// SDMMC_DMALinkedList_EnableCircularMode(&Read_LinkedList, false);
		// HAL_SDEx_DMALinkedList_ReadBlocks(&Read_LinkedList, BlockIden, 1);
		//[2]
		bool ok = (storage_method == IOMethod::DMA)
			? ReadDMA_Blocking((uint8_t*)Dest, BlockIden, Times, storage_timeout, nullptr)
			: Read((uint8_t*)Dest, BlockIden, Times, storage_method, storage_timeout, nullptr);
		if (!ok) return false;
		return WaitCardTransfer();
	}

	bool SecureDigitalCard_t::Write(stduint BlockIden, const void* Sors, stduint Times) {
		// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_STATIC_DATA_FLAGS)
		self[SDReg::ICR] = (_IMM1S(1U)) | (_IMM1S(3U)) | (_IMM1S(4U)) | (_IMM1S(5U)) | (_IMM1S(8U)) | (_IMM1S(9U)) | (_IMM1S(10U)) | (_IMM1S(11U)) | (_IMM1S(27U)) | (_IMM1S(28U));
		//[1] single node case (? Unchk)
		// HAL_SDEx_DMALinkedList_BuildNode(&pLinkNode[0], &LinkNodeConf);
		// HAL_SDEx_DMALinkedList_InsertNode(&Write_LinkedList, NULL, &pLinkNode[0]);
		// /*Enable Circular Linked list mode */
		// HAL_SDEx_DMALinkedList_EnableCircularMode(&Write_LinkedList);
		// TxLnkLstBufCplt = 0;
		// TxNodeBufCplt = 0;
		// /* Write 24MB  on uSD card using DMA transfer */
		// HAL_SDEx_DMALinkedList_WriteBlocks(&hsd1, &Write_LinkedList, DATA_ADDRESS, DATA_SIZE / BLOCKSIZE);
		// // (here) HAL_SDEx_DMALinkedList_LockNode .. R/W Operations for Buffer .. HAL_SDEx_DMALinkedList_UnlockNode
		// /* Remove write nodes, remove node on the right then left */
		// HAL_SDEx_DMALinkedList_RemoveNode(&Write_LinkedList, &pLinkNode[0]);
		//[2]
		stduint timeo = storage_timeout ? storage_timeout : 1000;// assume 1kHz SysTick
		bool ok = (storage_method == IOMethod::DMA)
			? WriteDMA_Blocking((const uint8_t*)Sors, BlockIden, Times, timeo, nullptr)
			: Write((const uint8_t*)Sors, BlockIden, Times, storage_method, timeo, nullptr);
		if (!ok) return false;
		return WaitCardTransfer();
	}

	bool SecureDigitalCard_t::WaitCardTransfer() {
		stduint timeo = storage_timeout ? storage_timeout : 1000;
		uint32 tickstart = SysTick::getTick();
		while (HAL_SD_GetCardState() != HAL_SD_CardStateTypeDef::TRANSFER) {
			if ((SysTick::getTick() - tickstart) >= timeo) return false;
		}
		return true;
	}


#endif
}
