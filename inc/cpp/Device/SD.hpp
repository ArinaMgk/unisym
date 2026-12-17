// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: (Stroage) Secure Digital Card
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


#ifndef _INCPP_Storage_SDMMC
#define _INCPP_Storage_SDMMC

#include "../unisym"

#ifdef _INC_CPP

#include "../trait/StorageTrait.hpp"
#include "../interrupt"
#include "../string"
#if defined(_MCU_STM32H7x)
#include "../atomic"
#endif

#if defined(_MPU_STM32MP13) || defined(_MCU_STM32H7x)
//{TODO} now SysTick Freq Fixed on 1kHz
//    search `SysTick::get...` for more

namespace uni {

	#include "Storage/SD-DEPEND.h"

	enum class SDReg {
		POWER, CLKCR, ARG, CMD,
		RESPCMD, RESP1, RESP2, RESP3,
		RESP4, DTIMER, DLEN, DCTRL,
		DCOUNT, STA, ICR, MASK,
		ACKTIME,
		IDMACTRL = 0x50 / 4, IDMABSIZE, IDMABASER,
	#if defined(_MPU_STM32MP13)
		IDMALAR = 0x64 / 4, IDMABAR,
	#elif defined(_MCU_STM32H7x)
		IDMABASE1 = 0x5C / 4,
	#endif
		FIFO_Start = 0x80 / 4, // 0x80 - 0xBC
	#if defined(_MPU_STM32MP13)
		VERR = 0x3F4 / 4, IPIDR, SIDR
	#elif defined(_MCU_STM32H7x)
		IPVR = 0x3FC / 4
	#endif
	};

#if defined(_MPU_STM32MP13)
	// for SDMMC 1 and 2
	enum class SDMMC_CLKSRC { HCLK6 = 0b00, PLL3, PLL4, HSI };
#elif defined(_MCU_STM32H7x)
	// SDMMC1 kernel clock source (RCC_D1CCIPR.SDMMCSEL, 1 bit)
	enum class SDMMC1_CLKSRC { PLL1Q = 0b0, PLL2R = 0b1 };
	// SDMMC2 kernel clock source (RCC_D1CCIPR.CKPERSEL, 2 bits)
	enum class SDMMC2_CLKSRC { HCLK = 0b00, PLL1Q = 0b01, PLL2R = 0b10, HSI48 = 0b11 };
	// SD internal DMA double-buffer selection (IDMABASE0 / IDMABASE1)
	enum class SDMMC_DMABuffer { Buffer0 = 0b0, Buffer1 = 0b1 };
#endif

	// Interrupt handler shared by SD and MMC card drivers (defined in interrupt_sd.cpp).
	template <typename T> void _HandlerIRQ_SDMMCx(T& sd);

	// ---- SDMMC peripheral interface (aka HAL LL layer: stm32xx_ll_sdmmc) ----
	// Shared by SD card and MMC/eMMC device drivers.
	class SDMMC_t : public RuptTrait
	{
	protected:
		byte SDMMC_ID;
	public:
		SDMMC_t(byte _SDMMC_ID) : SDMMC_ID(_SDMMC_ID) {}
		byte getID() const { return SDMMC_ID; }
#if defined(_MCU_STM32H7x)
		stduint getAddress() const;
		Request_t getRequest() const;
		bool isAble() const;
		void enClock(bool enable = true) const;
		// Foreground calibration while command/data paths and IDMA are off; the caller supplies the kernel clock.
		bool enDelayBlock(bool enable = true);
		// Query the calibrated delay block without enabling the parent clock.
		bool isDelayBlockEnabled() const;
#endif
		Reference operator[](SDReg idx) const;
		// ---- RuptTrait ----
		virtual void setInterrupt(Handler_t _func) const override { _TODO }
		virtual void setInterruptPriority(byte preempt, byte sub_priority) const override { _TODO }
		virtual void enInterrupt(bool enable = true) const override { _TODO }
		// ---- command types ----
		enum class WaitForInterrupt_E {
			None, Interrupt = 0b01, Pending = 0b10
		};
		struct CmdInitType {
			stduint argument;// Specifies the SDMMC command argument which is sent to a card as part of a command message. If a command contains an argument, it must be loaded into this register before writing the command to the command register
			stduint CmdIndex;// Specifies the SDMMC command index. It must be Min_Data = 0 and Max_Data = 64
			stduint Response;// Specifies the SDMMC response type.
			WaitForInterrupt_E WaitForInterrupt;// self[CMD]. Specifies whether SDMMC wait for interrupt request is enabled or disabled.
			bool CPSM;// SDMMC_CMD_CPSMEN. Specifies whether SDMMC Command path state machine (CPSM) is enabled or disabled.
		};// AKA SDMMC_CmdInitTypeDef
		bool SDMMC_SendCommand(const CmdInitType& cit) const;
		bool SDMMC_SendCommand(
			stduint argument,
			stduint cmdindex,
			byte response,
			WaitForInterrupt_E waitforinterrupt = WaitForInterrupt_E::None,
			bool cpsm = true
			) const;
		bool SDMMC_GetCmdError() const;
		bool SDMMC_ConfigData(const SDMMC_DataInitTypeDef& Data);
		// ---- commands ----
		bool SDMMC_CmdBlockLength(uint32 BlockSize, uint32* feedback = nullptr) const;
		bool SDMMC_CmdGoIdleState() const;
		bool SDMMC_CmdOperCond() const;
		bool SDMMC_CmdSendCID(uint32* feedback) const;
		bool SDMMC_CmdSendCSD(uint32 Argument, uint32* feedback) const;
		bool SDMMC_CmdSetRelAdd(uint16* pRCA, uint32* feedback) const;
		// [17 18] Read Single/Multi Block
		uint32 SDMMC_CmdReadSingleBlock(uint32 ReadAdd, uint32* feedback);
		uint32 SDMMC_CmdReadMultiBlock(uint32 ReadAdd, uint32* feedback);
		// [24 25] Write Single/Multi Block
		uint32 SDMMC_CmdWriteSingleBlock(uint32 ReadAdd, uint32* feedback);
		uint32 SDMMC_CmdWriteMultiBlock(uint32 ReadAdd, uint32* feedback);
		// [32 35]
		bool SDMMC_CmdSDEraseStartAdd(uint32 StartAdd, uint32* feedback);
		bool SDMMC_CmdEraseStartAdd(uint32 StartAdd, uint32* feedback);
		// [33 36]
		bool SDMMC_CmdSDEraseEndAdd(uint32 EndAdd, uint32* feedback);
		bool SDMMC_CmdEraseEndAdd(uint32 EndAdd, uint32* feedback);
		bool SDMMC_CmdErase(uint32 EraseType, uint32* feedback);
		bool SDMMC_CmdStopTransfer(uint32* feedback);
		bool SDMMC_CmdBusWidth(uint32 BusWidth, uint32* feedback);
		bool SDMMC_CmdSelDesel(uint32 Addr, uint32* feedback) const;
		bool SDMMC_CmdSendSCR(uint32* feedback);
		bool SDMMC_CmdSetRelAddMmc(uint16 RCA, uint32* feedback);
		uint32 SDMMC_CmdSleepMmc(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdSendStatus(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdStatusRegister(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdOpCondition(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdSwitch(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdVoltageSwitch(uint32* feedback);
		bool SDMMC_CmdSendEXTCSD(uint32 Argument, uint32* feedback);
		bool SDMMC_CmdAppCommand(uint32 Argument, uint32* feedback) const;
		bool SDMMC_CmdAppOperCommand(uint32 Argument, uint32* feedback) const;
		// ---- response ----
		bool SDMMC_GetCmdResp1(uint8 SD_CMD, uint32 Timeout, uint32* feedback) const;
		bool SDMMC_GetCmdResp2(uint32* feedback) const;
		bool SDMMC_GetCmdResp3(uint32* feedback) const;
		bool SDMMC_GetCmdResp6(uint8 SD_CMD, uint16* pRCA, uint32* feedback) const;
		bool SDMMC_GetCmdResp7() const;
		// ---- LL primitives (was statin free functions, deduplicated) ----
		uint8 SDMMC_GetCommandResponse() const { return self[SDReg::RESPCMD]; }
		uint32 SDMMC_GetResponse(uint32 response) const {
			if (--response >= 4) return 0;// 1 ~ 4
			return (&self[SDReg::RESP1])[response];
		}
		uint32 SDMMC_ReadFIFO() const { return self[SDReg::FIFO_Start]; }
		void SDMMC_WriteFIFO(uint32* data) { self[SDReg::FIFO_Start] = *data; }
		void SDMMC_PowerState_Cycle() const { self[SDReg::POWER].setof(1, true);// PWRCTRL b1
		}
		void SDMMC_PowerState_OFF() const { self[SDReg::POWER].maset(0, 2, nil);// PWRCTRL
		}
		uint32 SDMMC_GetDataCounter() const { return self[SDReg::DCOUNT]; }
		void SDMMC_SetSDMMCReadWaitMode(bool clk_else_data2) const { self[SDReg::DCTRL].setof(10, clk_else_data2);// RWMOD
		}
		uint32 SDMMC_GetPowerState() const { return self[SDReg::POWER].masof(0, 2);// PWRCTRL
		}
		// ---- clock ----
#if defined(_MPU_STM32MP13)
		// AKA __HAL_RCC_GET_SDMMC1_SOURCE = __HAL_RCC_GET_SDIO_SOURCE
		SDMMC_CLKSRC getClockSource() const;
		// AKA __HAL_RCC_SDMMC1_CONFIG
		void setClockSource(SDMMC_CLKSRC clk_src) const;
#elif defined(_MCU_STM32H7x)
		// AKA __HAL_RCC_GET_SDMMC1_SOURCE
		SDMMC1_CLKSRC getClockSource() const;
		// AKA __HAL_RCC_SDMMC1_CONFIG
		void setClockSource(SDMMC1_CLKSRC clk_src) const;
		// AKA __HAL_RCC_GET_SDMMC2_SOURCE (SDMMC2 uses CKPERSEL)
		SDMMC2_CLKSRC getClockSource2() const;
		// AKA __HAL_RCC_SDMMC2_CONFIG
		void setClockSource2(SDMMC2_CLKSRC clk_src) const;
#endif
		// AKA HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SDMMCx)
		stduint getFrequency() const;
		// ---- CLKCR bit ops (static) ----
		inline static void setClockEdge(Reference& reg, bool clock_edge) {
			reg.setof(16, !clock_edge);// NEGEDGE
		}
		inline static void setClockPowerSave(Reference& reg, bool powersave_enable) {
			reg.setof(12, powersave_enable);// PWRSAV
		}
		inline static void setBusWide(Reference& reg, SDMMC_BusWidth bus_width) {
			reg.maset(14, 2, _IMM(bus_width));// WIDBUS
		}
		inline static void setHardwareFlowControl(Reference& reg, bool hardflow_control) {
			reg.setof(17, hardflow_control);// HWFC_EN
		}
		inline static void setClockDiv(Reference& reg, stduint Init_ClockDiv) {
			reg.maset(0, 10, Init_ClockDiv);// CLKDIV
		}
	};

	// ---- SD card device driver (aka HAL layer: stm32xx_hal_sd) ----
	class SecureDigitalCard_t : public SDMMC_t, public StorageTrait
	{
		template <typename T> friend void _HandlerIRQ_SDMMCx(T& sd);
		bool Inner_Rupt_Handler;
	protected:
		Slice TxBuff;// pTxBuffPtr + TxXferSize
		Slice RxBuff;// pRxBuffPtr + RxXferSize
	public:
		pureptr_t roleaddr;// for operator[](uint64 bytid)
		SecureDigitalCard_t(byte _SDMMC_ID) : SDMMC_t(_SDMMC_ID) {}
		using SDMMC_t::operator[];// unhide SDReg register access from SDMMC_t
		// ---- StorageTrait ----
		// - stduint Block_Size;
		// - void* Block_buffer;
		// //{TODO} Constantly Read/Write
		virtual bool Read(stduint BlockIden, void* Dest, stduint Times = 1) override;
		virtual bool Write(stduint BlockIden, const void* Sors, stduint Times = 1) override;
		virtual stduint getUnits() override { return CardInfo.LogBlockNbr; }// 512B logical blocks
		//
		virtual int operator[](uint64 bytid) override { return _TODO false; }// byte read
		// ---- callbacks (Handler_t, AKA HAL weak callbacks) ----
		Handler_t TxCpltHandler = 0;       // AKA HAL_SD_TxCpltCallback
		Handler_t RxCpltHandler = 0;       // AKA HAL_SD_RxCpltCallback
		Handler_t ErrorHandler = 0;        // AKA HAL_SD_ErrorCallback
		Handler_t AbortCpltHandler = 0;    // AKA HAL_SD_AbortCallback
#if defined(_MCU_STM32H7x)
		bool auto_setmode_apio = true;// Configure default GPIO during mode initialization.
		Handler_t Read_DMADoubleBuffer0CpltHandler = 0;// AKA HAL_SDEx_Read_DMADoubleBuffer0CpltCallback
		Handler_t Read_DMADoubleBuffer1CpltHandler = 0;
		Handler_t Write_DMADoubleBuffer0CpltHandler = 0;
		Handler_t Write_DMADoubleBuffer1CpltHandler = 0;
#elif defined(_MPU_STM32MP13)
		Handler_t Read_DMALnkLstBufCpltHandler = 0;    // AKA HAL_SDEx_Read_DMALnkLstBufCpltCallback
		Handler_t Write_DMALnkLstBufCpltHandler = 0;   // AKA HAL_SDEx_Write_DMALnkLstBufCpltCallback
#endif
		// clock_edge: true for posedge
	#if defined(_MPU_STM32MP13)
		bool setMode(
			SDMMC_CLKSRC clk_src = SDMMC_CLKSRC::HCLK6,
			bool clock_edge = false,
			bool powersave_enable = false,
			SDMMC_BusWidth bus_width = SDMMC_BusWidth::Bits4,
			bool hardware_flow_control_enable = false);
	#elif defined(_MCU_STM32H7x)
		bool setMode(
			SDMMC1_CLKSRC clk_src = SDMMC1_CLKSRC::PLL1Q,
			bool clock_edge = false,
			bool powersave_enable = false,
			SDMMC_BusWidth bus_width = SDMMC_BusWidth::Bits4,
			bool hardware_flow_control_enable = false);
	#endif

		// AKA HAL_SD_DeInit
		bool canMode();


	protected:
		// AKA HAL_SD_InitCard
		bool setModeSub();
	_TEMP public:
		bool CARD_V2X_else_V1X;// CardVersion
	public:
		enum class CardType_E {
			SDSC = 0,// SD Standard Capacity <2Go
			SDHC_SDXC = 1,// SD High Capacity <32Go, SD Extended Capacity <2To
			SECURED = 3,
		};
	public:
		CardType_E CardType;
		SDContext Context;
		IOMethod storage_method = IOMethod::Loop;// transfer mode of the StorageTrait Read/Write
		uint32 storage_timeout = 1000;// ms, 1kHz SysTick
		// ----: SD_HandleTypeDef :----
		uint32 CSD[4];// SD card specific data table
		uint32 CID[4];// SD card identification number table
#if defined(_MCU_STM32H7x)
	private:
		static constexpr uint32 dma_interrupts = _IMM1S(1) | _IMM1S(3) | _IMM1S(4) | _IMM1S(5) | _IMM1S(8);
		static constexpr uint32 dma_data_flags = dma_interrupts | _IMM1S(9) | _IMM1S(10) | _IMM1S(11) | _IMM1S(27) | _IMM1S(28);
		static constexpr uint32 dma_command_flags = _IMM1S(0) | _IMM1S(2) | _IMM1S(6) | _IMM1S(7) | _IMM1S(21);
		uint32 dma_error = 0;
		Atomic<bool> dma_completed{true};
#endif
	protected:

	_TEMP public:
		
		struct HAL_SD_CardInfoTypeDef
		{
			uint32 Class;
			uint32 RelCardAdd;// Relative Card Address
			//uint32 CardType;
			// uint32 CardVersion;
			uint32 BlockSize;
			uint32 BlockNbr;// Card Capacity in blocks
			uint32 LogBlockSize;
			uint32 LogBlockNbr;
			uint32 CardSpeed;
		} CardInfo;
	
		//
		// Identify card operating voltage
		// Enquires cards about their operating voltage and configures clock controls and stores SD information that will be needed in future in the SD handle.
		bool SD_PowerON(uint32* feedback);
		bool SD_InitCard(uint32* feedback);
		//

		//{TODO} use bit-field to redo the impl: 

		//
		bool HAL_SD_GetCardCSD(HAL_SD_CardCSDTypeDef* pCSD);
		// @brief  Returns information the information of the card which are stored on the CID register.
		void HAL_SD_GetCardCID(HAL_SD_CardCIDTypeDef* pCID);
		// @brief  Gets the SD card info.
		void HAL_SD_GetCardInfo(HAL_SD_CardInfoTypeDef* pCardInfo) {
			// pCardInfo->CardType = (hsd->SdCard.CardType);
			// pCardInfo->CardVersion = (hsd->SdCard.CardVersion);
			pCardInfo->Class = (CardInfo.Class);
			pCardInfo->RelCardAdd = (CardInfo.RelCardAdd);
			pCardInfo->BlockNbr = (CardInfo.BlockNbr);
			pCardInfo->BlockSize = (CardInfo.BlockSize);
			pCardInfo->LogBlockNbr = (CardInfo.LogBlockNbr);
			pCardInfo->LogBlockSize = (CardInfo.LogBlockSize);
		}

	_Comment("Chores") protected:

		// pSDstatus: Pointer to the buffer that will contain the SD card status SD Status register
		bool SD_SendSDStatus(uint32* pSDstatus, uint32* write_times, uint32* feedback);

	_Comment("IO functions") public:

		// HAL_SD_ReadBlocks*
		// Read block(s) from a specified address. Transfer mode is selected by `method`
		// (Loop = polling, Rupt = interrupt, DMA = internal DMA); Timeout only applies to Loop.
		bool Read(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, IOMethod method, uint32 Timeout = 0, uint32* feedback = nullptr);

		// HAL_SD_WriteBlocks*
		// Write block(s) to a specified address. Transfer mode is selected by `method`.
		bool Write(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, IOMethod method, uint32 Timeout = 0, uint32* feedback = nullptr);

		// like Read/Write with IOMethod::DMA, but wait for completion and keep the D-cache coherent
		bool ReadDMA_Blocking(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout = 0, uint32* feedback = nullptr);
		bool WriteDMA_Blocking(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout = 0, uint32* feedback = nullptr);

		// Erases the specified memory area of the given SD card.
		// This API should be followed by a check on the card state through HAL_SD_GetCardState().
		bool HAL_SD_Erase(uint32 BlockStartAdd, uint32 BlockEndAdd, uint32* feedback);

#if defined(_MCU_STM32H7x)
		// ---- H7 internal DMA double-buffer (aka HAL_SDEx_*) ----
		// Configures Buffer0 and Buffer1 base address and buffer size (in blocks).
		bool HAL_SDEx_ConfigDMAMultiBuffer(uint32* pDataBuffer0, uint32* pDataBuffer1, uint32 BufferSize);
		// Reads block(s) into the double-buffer. Buffers must be configured by ConfigDMAMultiBuffer first.
		bool HAL_SDEx_ReadBlocksDMAMultiBuffer(uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		// Writes block(s) from the double-buffer.
		bool HAL_SDEx_WriteBlocksDMAMultiBuffer(uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		// Changes Buffer0 or Buffer1 address on the fly.
		bool HAL_SDEx_ChangeDMABuffer(SDMMC_DMABuffer Buffer, uint32* pDataBuffer);
#endif



	_Comment("IO functions") protected:

		// Polling / interrupt / DMA transfer implementations (dispatched by Read/Write).
		bool ReadLoop(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout, uint32* feedback);
		bool WriteLoop(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout, uint32* feedback);
		bool ReadRupt(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool WriteRupt(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool ReadDMA(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool WriteDMA(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool WaitDMA(uint32 Timeout, uint32* feedback);
		bool WaitCardTransfer();

		// Wrap up reading in non-blocking mode.
		void SD_Read_IT();

		// Wrap up writing in non-blocking mode.
		void SD_Write_IT();


#if defined(_MPU_STM32MP13)
	_Comment("Linked List functions") public:

		// AKA HAL_SDEx_DMALinkedList_BuildNode
		void SDMMC_DMALinkedList_BuildNode(SDMMC_DMALinkNode* pNode, Slice* pNodeConf)
		{
			uint32&& SDMMC_IDMALAR_ULS = _IMM1S(30);
			uint32&& SDMMC_IDMALAR_ABR = _IMM1S(29);
			if ((!pNode) || (!pNodeConf)) return;
			pNode->IDMABASER = pNodeConf->address;
			pNode->IDMABSIZE = pNodeConf->length;
			pNode->IDMALAR = SDMMC_IDMALAR_ULS | SDMMC_IDMALAR_ABR;
		}

		// AKA HAL_SDEx_DMALinkedList_InsertNode = SDMMC_DMALinkedList_InsertNode
		bool SDMMC_DMALinkedList_InsertNode(SDMMC_DMALinkedList* pLinkedList, SDMMC_DMALinkNode* pPrevNode, SDMMC_DMALinkNode* pNode);

		// AKA HAL_SDEx_DMALinkedList_RemoveNode
		bool SDMMC_DMALinkedList_RemoveNode(SDMMC_DMALinkedList* pLinkedList, SDMMC_DMALinkNode* pNode);

		// AKA HAL_SDEx_...
		void SDMMC_DMALinkedList_LockNode(SDMMC_DMALinkNode* pNode) {
			Reference(&pNode->IDMALAR).setof(29, false); // ABR
		}
		void SDMMC_DMALinkedList_UnlockNode(SDMMC_DMALinkNode* pNode) {
			Reference(&pNode->IDMALAR).setof(29, true); // ABR
		}

		// enable/disable circular mode
		// AKA HAL_SDEx_DMALinkedList_EnableCircularMode or HAL_SDEx_DMALinkedList_DisableCircularMode
		void SDMMC_DMALinkedList_EnableCircularMode(SDMMC_DMALinkedList* pLinkedList, bool ena = true) {
			Reference(&pLinkedList->pTailNode->IDMALAR).setof(31, ena); // ULA
			if (ena) {
				Reference(&pLinkedList->pTailNode->IDMALAR).maset(2, 14, nil);// IDMALA
			}
		}

		// Reads block(s) from a specified address in a card. The received Data will be stored in linked list buffers.  linked list should be prepared before call this function .
		bool HAL_SDEx_DMALinkedList_ReadBlocks(SDMMC_DMALinkedList* pLinkedList, uint32 BlockAddr, uint32 NumberOfBlocks, uint32* feedback = nullptr);

		// Write block(s) to a specified address in a card. The transferred Data are stored linked list nodes buffers .  linked list should be prepared before call this function 
		bool HAL_SDEx_DMALinkedList_WriteBlocks(SDMMC_DMALinkedList* pLinkedList, uint32 BlockAddr, uint32 NumberOfBlocks, uint32* feedback = nullptr);
#endif

	_Comment("Peripheral Control functions") protected:

		// Gets the SD status info.( shall be called if there is no SD transaction ongoing )
		bool HAL_SD_GetCardStatus(HAL_SD_CardStatusTypeDef* pStatus, uint32* feedback);

		_TEMP public:
		bool SD_FindSCR(uint32* pSCR, uint32* feedback);
		protected:
		bool SD_WideBus_Enable(bool ena, uint32* feedback);

		// Enables wide bus operation for the requested card if supported by card.
		bool HAL_SD_ConfigWideBusOperation(bool clock_edge, bool powersave_enable, SDMMC_BusWidth bus_width, bool hardware_flow_control_enable, uint32* feedback);

		// Returns the current card's status
		bool SD_SendStatus(uint32* pCardStatus, uint32* feedback);
		// Gets the current sd card data state
		HAL_SD_CardStateTypeDef HAL_SD_GetCardState();

		// Switches the SD card to High Speed mode.
		// This API must be used after "Transfer State"; This operation should be followed by the configuration of PLL to have SDMMCCK clock between 25 and 50 MHz
		// @param  SwitchSpeedMode: SD speed mode( SDMMC_SDR12_SWITCH_PATTERN, SDMMC_SDR25_SWITCH_PATTERN)
		bool SD_SwitchSpeed(uint32 SwitchSpeedMode, uint32* feedback);
		// Configure the speed bus mode
		bool HAL_SD_ConfigSpeedBusOperation(SDMMC_SPEED_MODE SpeedMode);

		// Abort the current transfer and disable the SD.
		bool HAL_SD_Abort();

		// Abort the current transfer and disable the SD (IT mode).
		bool HAL_SD_Abort_IT();

	public://[debug]
		inline bool SendCommand(stduint argument, stduint cmdindex, byte response) {
			return SDMMC_SendCommand(argument, cmdindex, response, WaitForInterrupt_E::None, true);
		}
	_TEMP protected:
		stduint last_ClockDiv;
			_TEMP public:		stduint temp_ClockDiv;

	};
	typedef SecureDigitalCard_t SDCard_t;
	extern SecureDigitalCard_t SDCard1;
	extern SecureDigitalCard_t SDCard2;

	// ---- MMC/eMMC card device driver (aka HAL layer: stm32xx_hal_mmc) ----
	class MultiMediaCard_t : public SDMMC_t, public StorageTrait
	{
		template <typename T> friend void _HandlerIRQ_SDMMCx(T& sd);
		bool Inner_Rupt_Handler;
	protected:
		Slice TxBuff;// pTxBuffPtr + TxXferSize
		Slice RxBuff;// pRxBuffPtr + RxXferSize
	public:
		pureptr_t roleaddr;// for operator[](uint64 bytid)
		MultiMediaCard_t(byte _SDMMC_ID) : SDMMC_t(_SDMMC_ID) {}
		using SDMMC_t::operator[];// unhide SDReg register access from SDMMC_t
		// ---- StorageTrait ----
		virtual bool Read(stduint BlockIden, void* Dest, stduint Times = 1) override;
		virtual bool Write(stduint BlockIden, const void* Sors, stduint Times = 1) override;
		virtual stduint getUnits() override { return _TODO 0; }
		virtual int operator[](uint64 bytid) override { return _TODO false; }// byte read
		// ---- callbacks (Handler_t, AKA HAL weak callbacks) ----
		Handler_t TxCpltHandler = 0;       // AKA HAL_MMC_TxCpltCallback
		Handler_t RxCpltHandler = 0;       // AKA HAL_MMC_RxCpltCallback
		Handler_t ErrorHandler = 0;        // AKA HAL_MMC_ErrorCallback
		Handler_t AbortCpltHandler = 0;    // AKA HAL_MMC_AbortCallback
#if defined(_MCU_STM32H7x)
		Handler_t Read_DMADoubleBuffer0CpltHandler = 0;// AKA HAL_MMCEx_Read_DMADoubleBuffer0CpltCallback
		Handler_t Read_DMADoubleBuffer1CpltHandler = 0;
		Handler_t Write_DMADoubleBuffer0CpltHandler = 0;
		Handler_t Write_DMADoubleBuffer1CpltHandler = 0;
#elif defined(_MPU_STM32MP13)
		Handler_t Read_DMALnkLstBufCpltHandler = 0;    // AKA HAL_MMCEx_Read_DMALnkLstBufCpltCallback
		Handler_t Write_DMALnkLstBufCpltHandler = 0;
#endif
		// clock_edge: true for posedge
	#if defined(_MPU_STM32MP13)
		bool setMode(
			SDMMC_CLKSRC clk_src = SDMMC_CLKSRC::HCLK6,
			bool clock_edge = false,
			bool powersave_enable = false,
			SDMMC_BusWidth bus_width = SDMMC_BusWidth::Bits1,
			bool hardware_flow_control_enable = false);
	#elif defined(_MCU_STM32H7x)
		bool setMode(
			SDMMC1_CLKSRC clk_src = SDMMC1_CLKSRC::PLL1Q,
			bool clock_edge = false,
			bool powersave_enable = false,
			SDMMC_BusWidth bus_width = SDMMC_BusWidth::Bits1,
			bool hardware_flow_control_enable = false);
	#endif

		// AKA HAL_MMC_DeInit
		bool canMode();

	protected:
		// AKA HAL_MMC_InitCard (card identification + EXT_CSD + block length + wide bus)
		bool setModeSub();

	public:
		enum class CardType_E {
			LOW_CAPACITY = 0,// MMC card <= 2GB
			HIGH_CAPACITY = 1,// MMC/eMMC card > 2GB (sector addressing)
		};
		CardType_E CardType;
		SDContext Context;
		uint32 CSD[4];// MMC card specific data table
		uint32 CID[4];// MMC card identification number table
		uint32 Ext_CSD[128];// EXT_CSD register (512 bytes)
		struct HAL_MMC_CardInfoTypeDef
		{
			uint32 CardType;
			uint32 Class;
			uint32 RelCardAdd;
			uint32 BlockNbr;
			uint32 BlockSize;
			uint32 LogBlockNbr;
			uint32 LogBlockSize;
		} CardInfo;

		// Identify card operating voltage (CMD0 + CMD1 loop).
		bool MMC_PowerON(uint32* feedback);
		// Send CID/CSD/EXT_CSD commands and select the card (CMD2/3/9/7/8).
		bool MMC_InitCard(uint32* feedback);

	_Comment("IO functions") public:

		bool HAL_MMC_ReadBlocks(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout, uint32* feedback);
		bool HAL_MMC_WriteBlocks(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32 Timeout, uint32* feedback);
		bool HAL_MMC_Erase(uint32 BlockStartAdd, uint32 BlockEndAdd, uint32* feedback);
		bool HAL_MMC_ReadBlocks_IT(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool HAL_MMC_WriteBlocks_IT(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool HAL_MMC_ReadBlocks_DMA(uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
		bool HAL_MMC_WriteBlocks_DMA(const uint8_t* pData, uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback);
#if defined(_MCU_STM32H7x)
		// ---- H7 internal DMA double-buffer (aka HAL_MMCEx_*) ----
		bool HAL_MMCEx_ConfigDMAMultiBuffer(uint32* pDataBuffer0, uint32* pDataBuffer1, uint32 BufferSize);
		bool HAL_MMCEx_ReadBlocksDMAMultiBuffer(uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		bool HAL_MMCEx_WriteBlocksDMAMultiBuffer(uint32 BlockAdd, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		bool HAL_MMCEx_ChangeDMABuffer(SDMMC_DMABuffer Buffer, uint32* pDataBuffer);
#endif
#if defined(_MPU_STM32MP13)
		// ---- MP13 internal DMA linked-list (aka HAL_MMCEx_*) ----
		bool HAL_MMCEx_DMALinkedList_ReadBlocks(SDMMC_DMALinkedList* pLinkedList, uint32 BlockAddr, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		bool HAL_MMCEx_DMALinkedList_WriteBlocks(SDMMC_DMALinkedList* pLinkedList, uint32 BlockAddr, uint32 NumberOfBlocks, uint32* feedback = nullptr);
		// ---- eMMC advanced features (MP13) ----
		bool HAL_MMC_GetCardExtCSD(uint32* pExtCSD, uint32 Timeout);
		bool HAL_MMC_EraseSequence(uint32 EraseType, uint32 BlockStartAdd, uint32 BlockEndAdd, uint32* feedback);
		bool HAL_MMC_Sanitize(uint32* feedback);
		bool HAL_MMC_ConfigSecRemovalType(uint32 SRTMode, uint32* feedback);
		bool HAL_MMC_GetSupportedSecRemovalType(uint32* SupportedSRT);
		bool HAL_MMC_SleepDevice(uint32* feedback);
		bool HAL_MMC_AwakeDevice(uint32* feedback);
		bool HAL_MMC_ConfigSpeedBusOperation(SDMMC_SPEED_MODE SpeedMode);
#endif

	_Comment("IO helpers") protected:
		// Wrap up reading in non-blocking mode (AKA MMC_Read_IT).
		void SD_Read_IT();
		// Wrap up writing in non-blocking mode (AKA MMC_Write_IT).
		void SD_Write_IT();

	_Comment("Card info") public:

		bool HAL_MMC_GetCardCSD(HAL_SD_CardCSDTypeDef* pCSD);
		void HAL_MMC_GetCardCID(HAL_SD_CardCIDTypeDef* pCID);
		void HAL_MMC_GetCardInfo(HAL_MMC_CardInfoTypeDef* pCardInfo);
		HAL_SD_CardStateTypeDef HAL_MMC_GetCardState();

	_Comment("Peripheral Control") public:

		// Enables wide bus operation via EXT_CSD BUS_WIDTH field (1/4/8-bit).
		bool HAL_MMC_ConfigWideBusOperation(SDMMC_BusWidth bus_width, uint32* feedback);

		// Abort the current transfer and disable the MMC.
		bool HAL_MMC_Abort();
		bool HAL_MMC_Abort_IT();

	};
	typedef MultiMediaCard_t MMC_t;
	extern MultiMediaCard_t MMC1;
	extern MultiMediaCard_t MMC2;
	


	
}
#endif

#endif

#endif
