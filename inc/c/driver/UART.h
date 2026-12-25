// ASCII CPL TAB4 CRLF
// Docutitle: [Device] Universal (Synchronous) Asynchronous Receiver Transmitter
// Datecheck: 20260731
// Developer: @ArinaMgk, @dosconio
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Reference: <Reference>
// Dependens: <Dependence>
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

#if !defined(_INC_STANDARD_UART)
#define _INC_STANDARD_UART

#include "../stdinc.h"
#ifdef _WinNT
#define UNICODE
#define _INC_USTDBOOL
#endif

#include "../../c/consio.h"
#include "../../cpp/string"
#include "../../cpp/trait/XstreamTrait.hpp"
#include "_predefine/predef.xart.hpp"

#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
void _HandlerIRQ_XART(byte art_id);
#endif

namespace uni {
	enum class UARTCheck {
		None, Odd, Even, Mark
	};
	enum class UARTStopBit {
		Half, One, OneHalf, Two
	};

	class DMAStream; // forward declaration for UART DMA integration
#if defined(_MCU_STM32H7x)
	class SMARTCARD_t;
	class IRDA_t;
#endif
#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
	// AKA HAL_UART_StateTypeDef
	enum class XARTState : byte {
		Reset,
		Ready,
		BusyTX,
		BusyRX,
		BusyTxRx,
		Error
	};
	// AKA UART_MODE_LIN / UART_MODE_MULTIPROCESSOR / UART_ADVFEATURE_DRIVER_ENABLE_INIT
	enum class XartModeEx : byte {
		Normal,          // standard async UART (default)
		LIN,             // LIN mode
		MultiProcessor,  // multiprocessor addressing mode
		RS485            // RS485 driver enable mode (DE pin)
	};
#endif
}

#if defined(_MPU_STM32MP13)
namespace uni {
	enum class XARTReceiveReason : byte { Idle, Half, Complete, Error, Aborted };
	// Offsets and lengths are bytes in the caller-owned DMA receive buffer.
	struct XARTReceiveEvent {
		XARTReceiveReason reason;
		stduint offset;
		stduint length;
		XARTReceiveEvent(XARTReceiveReason cause = XARTReceiveReason::Complete, stduint start = 0, stduint bytes = 0)
			: reason(cause), offset(start), length(bytes) {}
	};
}
#endif

/// UART
#if defined(_MCU_Intel8051)

// We need to know the frequency like 9600bps@11.0592MHz
extern void (*RoutineINT4)(void);// Keil will consider this as a define but a declaration? Haruno RFR19.
void UART_Init(void);
void UART_Init11W(void);
void UART_Out(unsigned char Byte);

/* Example
	void RINT4(void)
	{
		//
	} void (*RoutineINT4)(void) = RINT4;
*/

#elif defined(_MCU_STM32) || \
	(defined(_WinNT) || defined(_Linux)) || \
	(defined(_MCCA) && \
		((_MCCA & 0xFF00) == 0x1000 || (_MCCA & 0xFF00) == 0x8600) \
	)
namespace uni {
	class UART_t :
		#if !defined(_WinNT) && !defined(_Linux) && !defined(_ACCM)// hosted
		public RuptTrait,
		#endif
		public Console_t
	{
	#if defined(_MCU_STM32H7x)
	private:
		friend class SMARTCARD_t;
		friend class IRDA_t;
	#endif
	#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
	private:
		friend void ::_HandlerIRQ_XART(byte art_id);
	#endif
	#if defined(_MCU_STM32H7x)
		// Claim this hardware only when ordinary transfers are idle; do not change its registers.
		// Serialize mode changes on the owning core; claim only a disabled, idle UART/USART.
		bool AcquireMode(pureptr_t owner, void (*handler)(pureptr_t));
		// Stop mode-specific transfers and disable its interrupt sources before releasing ownership.
		// The owner must stop its transfers and interrupts before releasing the hardware.
		bool ReleaseMode(pureptr_t owner);
		// Return true when the interrupt belongs to the mode owner.
		static bool DispatchMode(byte id);
	protected:
		pureptr_t getModeOwner() const;
	#endif
	public:
		#if defined(_MCU_STM32)
		bool auto_setmode_apio = true;// Configure default GPIO during mode initialization.
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		Slice rx_buffer = { 0, 0 };
		Slice tx_buffer = { 0, 0 };
		rostr error = NULL;
		const DMAStream* hdmatx = nullptr;
		const DMAStream* hdmarx = nullptr;
		bool lock_r = false;
		bool lock_t = false;
		#endif
	#if defined(_MPU_STM32MP13)
	private:
		friend class USART_t;
		uint32 dma_paused = 0;
		byte dma_active = 0;
		byte dma_done = 0;
		byte dma_circular = 0;
		byte dma_pending = 0;
		byte dma_stop_paths = 0;
		bool dma_sync = false;
		bool dma_idle = false;
		bool dma_wire_done = false;
		bool dma_stop_notify = false;
		bool dma_saved_overrun = false;
		bool dma_transmit_only = false;
		bool dma_rx_stop_boundary = false;
		uint32 dma_generation = 0;
		uint64 dma_rx_cycle = 0;
		uint64 dma_rx_reported = 0;
		XARTReceiveReason dma_stop_reason = XARTReceiveReason::Aborted;
		int StartDMA(const char* tx, char* rx, stduint bytes, bool synchronous, bool idle);
		bool StopDMA(byte paths);
		bool AbortDMA(byte paths, XARTReceiveReason reason, bool notify);
		void DMAComplete(bool transmit, bool half);
		void DMAStopped(bool transmit);
		void DMAError(bool transmit);
		void FinishDMA();
		void PublishDMAReceive(uint64 end, XARTReceiveReason reason);
		bool HandleDMAInterrupt();
	#endif
	protected:
		#if defined(_MCU_STM32) \
		|| (defined(_WinNT) || defined(_Linux)) \
		|| (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000))
		stduint baudrate = 1;
		#endif

		#if (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000)) \
		|| (defined(_WinNT) || defined(_Linux)) \
		|| (!defined(_MCU_STM32H7x) && !defined(_MPU_STM32MP13) && defined(_MCU_STM32)) // ???
		stduint databits = 8;
		#endif

		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		XARTParity_E parity = XARTParity_E::None;
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		uint8_t mppAddr = 0;   // MultiProcessor node address (CR2.ADD[7:0])
		uint32_t mppWakeUp = 0; // MultiProcessor wakeup method (CR1.WAKE)
		uint32_t rs485Polarity = 0;        // RS485 DE polarity (CR3.DEP): 0 = active high, 1 = active low
		uint32_t rs485AssertionTime = 0;   // RS485 DE assertion time (CR1.DEAT[4:0]), in bit-time units
		uint32_t rs485DeassertionTime = 0; // RS485 DE deassertion time (CR1.DEDT[4:0]), in bit-time units
		#endif
		#if defined(_MCU_STM32H7x)
		stduint status = ERR_UART_NONE;    // AKA HAL ErrorCode: error mask (ERR_UART_*), read via getError()
		#elif (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000)) \
		|| (defined(_WinNT) || defined(_Linux))
		UARTCheck parity;
		#endif

		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13) || (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000)) \
		|| (defined(_WinNT) || defined(_Linux))
		UARTStopBit stopbits = UARTStopBit::One;
		#endif

		#if defined(_MCU_STM32)
		byte XART_ID;
		#elif defined(_MCCA) && ((_MCCA & 0xFF00) == 0x8600)
		stduint baseaddr = 0x03F8;
		#else
		PORTNAME_TYPE portname;// "\\\\.\\COM10" or "ttyUSB0"
		#endif





		#if defined(_MCU_STM32)
		#if !defined(_MCU_STM32H7x) && defined(_MCU_STM32) // ???
		stduint baseaddr = nil;
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		stduint rx_pointer = 0;// should < rx_buffer.length
		stduint tx_pointer = 0;// should < tx_buffer.length
		#endif




		#if !defined(_MCU_STM32H7x) && !defined(_MPU_STM32MP13) && defined(_MCU_STM32) // ???
		UARTCheck check = UARTCheck::None;
		UARTStopBit stopbit = UARTStopBit::One;
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		uint32 polling_timeout_ms = XART_POLLING_TIMEOUT_DEFAULT_MS;
		WordLength_E wordlen = WordLength_E::Bits8;
		
		XARTHwFlowCtl_E hwflow = XARTHwFlowCtl_E::None;
		XARTFIFOThreshold_E tx_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		XARTFIFOThreshold_E rx_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		bool oversampling8 = false;
		bool onebit_sampling = false;
		bool fifo_mode = false;
		stduint mask = 0xFF;
		#endif
		#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
		void Delay_unit();
		#endif
		#endif

		#if (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000)) \
		|| (defined(_WinNT) || defined(_Linux))
		bool state;
	public:
		bool sync;
		#endif
	public:
		#if defined(_MCU_STM32) \
		|| (defined(_WinNT) || defined(_Linux)) \
		|| (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000))
		stduint getBaudRate() const { return baudrate; }
		#endif
		#ifdef _WinNT
		HANDLE pHandle;
		#elif defined(_Linux)
		int pHandle;
		#endif

	public:// interface
		// Rupt
		#if defined(_MCU_STM32) || defined(_MCCA)
		_COM_DEF_Interrupt_Interface();
		#endif
		// Console
		virtual int inn() override;
		virtual int out(const char* str, stduint len) override;
	//



	public:

		bool operator>> (int& res) { return (res = inn()) >= 0; }
		bool operator<< (stduint dat);
		UART_t& operator<< (const char* p) {
			while (*p) {
				if (!operator<<(*p++)) break;
				// F1/F4: Delay_unit();
			}
			return self;
		}

	public:

		// Init
		#if defined(_MCU_STM32)
		UART_t(byte _XART_ID) : XART_ID(_XART_ID) {}
		#if !defined(_MCU_STM32H7x) && defined(_MCU_STM32) // ???
		UART_t(stduint _baseaddr, byte _XART_ID) : baseaddr(_baseaddr), XART_ID(_XART_ID) {}
		#endif
		#elif (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000)) \
		|| (defined(_WinNT) || defined(_Linux))
		UART_t(PORTNAME_TYPE portname, stduint baudrate = 115200) :
			baudrate(baudrate), state(false), databits(8), parity(UARTCheck::None)
			, portname(portname)
			, sync(true)
		{
		}
		~UART_t();
		#elif defined(_MCCA) && ((_MCCA & 0xFF00) == 0x8600)
		UART_t(stduint _baseaddr = 0x03F8) : baseaddr(_baseaddr) {}
		#endif

		// setMode Family
		bool setMode(stduint band_rate = 115200);

		// REG
		#if defined(_MCU_STM32)
		#if defined(_MCU_STM32H7x)
		Reference operator[](XARTReg::USARTReg idx) const;// 32b
		Reference_T<uint16> operator[](XARTReg::USARTReg16 idx) const;// 16b
		#else
		Reference operator[](XARTReg::USARTReg idx) const {
			#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
			return baseaddr + _IMMx4(idx);
			#else
			return getAddress() + _IMM(idx);
			#endif
		}
		#endif
		#elif (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000))
		constexpr // constexpr & consteval(C++11)
			byte& operator[](XARTReg reg) const {
			return *((byte*)ADDR_VIRT_UART0 + _IMM(reg));
		}
		#endif

		// is_transmit_empty
		#if defined(_MCCA) && ((_MCCA & 0xFF00) == 0x8600)
		bool is_transmit_empty() { return innpb(baseaddr + 5) & 0x20; }
		stduint getAddress() const { return baseaddr; }
		#endif

		#if defined(_MCU_STM32)
		byte getID() const { return XART_ID; }
		Request_t getRequest() const;
		#if defined(_MCU_STM32H7x)
		stduint getAddress() const;
		#else
		stduint getAddress() const { return baseaddr; }
		#endif


		bool enAble(bool ena = true);
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		bool isAble() const;// RCC clock gate state.
		#endif
		virtual bool enClock(bool ena = true);


		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		UART_t& setDataBits(stduint bits);
		UARTCheck getCheck() const;
		UART_t& setCheck(UARTCheck val);
		stduint getStopHalfBits() const;
		// not apply immediately
		UART_t& setStopBit(UARTStopBit val);
		#else
		UART_t& setDataBits(stduint bits) { databits = bits; return self; }
		UART_t& setCheck(UARTCheck val) { check = val; return self; }
		UART_t& setStopBit(UARTStopBit val) { stopbit = val; return self; }
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		// Milliseconds per polling operation: zero never waits; FOREVER explicitly disables the deadline.
		UART_t& setPollingTimeout(uint32 milliseconds) { polling_timeout_ms = milliseconds; return self; }
		// A running operation uses the value captured at its entry.
		uint32 getPollingTimeout() const { return polling_timeout_ms; }
		WordLength_E getWordLength() const { return wordlen; }
		stduint getWordLengthBits() {
			switch (wordlen) {
			case WordLength_E::Bits7: return 7;
			case WordLength_E::Bits8: return 8;
			case WordLength_E::Bits9: return 9;
			default: return 0;
			}
		}
		UART_t& setWordLength(WordLength_E val) { wordlen = val; return self; }
		XARTParity_E getParity() const { return parity; }
		UART_t& setParity(XARTParity_E val) { parity = val; return self; }
		UARTStopBit getStopBits() const { return stopbits; }
		// UART_t& setStopBits(XARTStopBits_E val) { stopbits = val; return self; }
		UART_t& setHardwareFlowControl(XARTHwFlowCtl_E val) { hwflow = val; return self; }
		UART_t& setOverSampling8(bool ena = true) { oversampling8 = ena; return self; }
		UART_t& setOneBitSampling(bool ena = true) { onebit_sampling = ena; return self; }
		UART_t& setFIFOMode(bool ena = true) { fifo_mode = ena; return self; }
		UART_t& setTXFIFOThreshold(XARTFIFOThreshold_E val) { tx_fifo_threshold = val; return self; }
		UART_t& setRXFIFOThreshold(XARTFIFOThreshold_E val) { rx_fifo_threshold = val; return self; }
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		void abortReceive();
		void abortTransmit();
		bool isReady() {
			return !lock_r && !lock_t;
		}
		void ClearBuffer() { rx_pointer = nil; }
		stduint getBufferPointer() { return rx_pointer; }
		#endif
		#if defined(_MCU_STM32H7x)
		void innHandlerByInterrupt();
		void outHandlerByInterrupt();
		void outDoneHandlerByInterrupt();
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		// Deinitialize the peripheral. Call setMode() before using it again.
		bool canMode();
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		int out(const char* str, stduint len, IOMethod method);
		stduint Receive(char* rx_data, stduint size, IOMethod method = IOMethod::Loop);
		void PauseDMA();
		void ResumeDMA();
		void StopDMA();
		stduint getDMARequestID(bool is_tx) const;
		#endif
		#if defined(_MPU_STM32MP13)
		// DMA only. Success returns capacity; receive events report newly available byte spans.
		// The buffer must be DMA-accessible and cache-coherent. Circular data is borrowed until overwritten.
		stduint ReceiveToIdle(char* data, stduint capacity, IOMethod method = IOMethod::DMA);
		// Called in interrupt context; copy the event before rearming or stopping this peripheral.
		void (*handler_receive)(UART_t&, const XARTReceiveEvent&) = nullptr;
		XARTReceiveEvent receive_event;
		#endif
		#if defined(_MCU_STM32H7x)
		// Read the selected UART/USART kernel clock source without modifying the peripheral.
		UART_CLKSRC getClockSource() const;
		#endif
		#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		// AKA HAL_UART_Abort (blocking): disable all IE + DMA, release locks
		bool Abort();
		// AKA HAL_UART_Abort_IT (non-blocking): disable all IE, release locks; DMA abort via AbortRupt
		bool AbortRupt();
		// AKA HAL_UART_GetState: derive state from lock_r/lock_t/error
		XARTState getState() const;
		// AKA HAL_HalfDuplex_Init: configure HDSEL mode
		bool setModeHalfDuplex();
		// AKA HAL_HalfDuplex_EnableTransmitter: clear TE+RE, set TE
		void enableTransmitter();
		// AKA HAL_HalfDuplex_EnableReceiver: clear TE+RE, set RE
		void enableReceiver();
		// Extended mode init (LIN, MultiProcessor) — AKA HAL_LIN_Init / HAL_MultiProcessor_Init
		bool setMode(stduint band_rate, XartModeEx mode);
		// AKA HAL_LIN_SendBreak: trigger LIN break via RQR
		bool LIN_SendBreak();
		// AKA HAL_MultiProcessor_EnableMuteMode / DisableMuteMode: set/clear CR1.MME
		void MultiProcessor_EnableMuteMode(bool ena = true);
		// AKA HAL_MultiProcessor_EnterMuteMode: request entering mute mode via RQR.MMRQ
		void MultiProcessor_EnterMuteMode();
		// AKA HAL_UART_AbortTransmit_IT: abort TX only (non-blocking)
		bool AbortTransmitRupt();
		// AKA HAL_UART_AbortReceive_IT: abort RX only (non-blocking)
		bool AbortReceiveRupt();
		// AKA HAL_RS485Ex_Init: enter RS485 driver enable mode via setMode(baud, XartModeEx::RS485)
		// DE polarity / assertion / deassertion times are set via rs485Polarity / rs485AssertionTime / rs485DeassertionTime fields before calling setMode
		// AKA HAL_MultiProcessorEx_AddressLength_Set: set CR2.ADDM7
		void setAddressLength(stduint AddressLength);
		// AKA HAL_UARTEx_StopModeWakeUpSourceConfig: config wake-up event source
		void StopModeWakeUpSourceConfig(uint32_t WakeUpEvent, uint16_t Address, uint32_t AddressLength);
		// AKA HAL_UARTEx_EnableStopMode / DisableStopMode: set/clear CR1.UESM
		void EnableStopMode(bool ena = true);
	#endif
		#endif
	};
}
#endif


/// USART
#ifdef _MCU_STM32
namespace uni {

	class USART_t : public UART_t {
	#if defined(_MPU_STM32MP13)
	public:
		// Master receive DMA repeatedly transmits this caller-owned byte/halfword with TX MINC disabled.
		// Keep it DMA-accessible, cache-coherent and alive until completion or confirmed abort.
		const uint16* dma_dummy = nullptr;
	#endif
	#if defined(_MCU_STM32H7x)
	protected:
		bool dma_tcv_active = false; // Transceive DMA: true while dual DMA active
	#endif
	public:
		USART_t(byte _XART_ID) : UART_t(_XART_ID) {}
	#if !defined(_MCU_STM32H7x)
		USART_t(stduint _baseaddr, byte _XART_ID) : UART_t(_baseaddr, _XART_ID) {}
	#endif
		int operator>> (int& res) { return (res = inn()) >= 0; }
		USART_t& operator<< (stduint dat) { UART_t::operator<<(dat); return self; }
		USART_t& operator<< (const char* p) { out(p, StrLength(p)); return self; }
	#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		bool setModeSync(stduint band_rate = 115200, bool clock_polarity = false, bool clock_phase = false, bool lastbit_ena = false, bool slave_ena = false);
	#endif
		virtual bool enClock(bool ena = true) override;
	#if defined(_MCU_STM32H7x)
		UART_CLKSRC getClockSource();
	#endif
	#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		bool canMode();
	#endif
	#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
		stduint Transmit(const char* tx_data, stduint size, IOMethod method = IOMethod::Loop);
		stduint Receive(char* rx_data, stduint size, IOMethod method = IOMethod::Loop);
		stduint Transceive(const char* tx_data, char* rx_data, stduint size, IOMethod method = IOMethod::Loop);
	#endif
	};

	class XART_SOFT {
		_TODO byte todo;
	};
}
#endif



#if defined(_MCU_STM32F1x)
//{TODO} apply and check
//{TODO} Now only accept USART1
namespace uni {
	extern USART_t XART1, XART2, XART3;
	extern UART_t  XART4, XART5;
}

#elif defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
// F4: Now only accept USART1

namespace uni {
	extern USART_t XART1, XART2, XART3, XART6;
	#if defined(_MCU_STM32H7x)
	extern UART_t XART9; // Available only on the corresponding H72/73 and H7A/B models.
	extern USART_t XART10; // Check getAddress() before using a model-dependent instance.
	#endif
	extern UART_t  XART4, XART5, XART7, XART8;
}

#endif

#if defined(_MCU_STM32)
namespace uni {
	static struct {
		#if defined(_MCU_STM32H7x)
		static constexpr stduint Count() { return 8; }
		#endif
		pureptr_t operator[](byte id) {
			switch (id) {
			case 1: return (pureptr_t)&XART1;
			case 2: return (pureptr_t)&XART2;
			case 3: return (pureptr_t)&XART3;
			case 4: return (pureptr_t)&XART4;
			case 5: return (pureptr_t)&XART5;
			#if defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
			case 6: return (pureptr_t)&XART6;
			case 7: return (pureptr_t)&XART7;
			case 8: return (pureptr_t)&XART8;
			#if defined(_MCU_STM32H7x)
			case 9: return XART9.getAddress() ? (pureptr_t)&XART9 : nullptr;
			case 10: return XART10.getAddress() ? (pureptr_t)&XART10 : nullptr;
			#endif
			#endif
			default: return 0;
			}
		}
		static bool isSync(byte id) {
			return id == 1 || id == 2 || id == 3
			#if defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
				|| id == 6
				#if defined(_MCU_STM32H7x)
				|| (id == 10 && XART10.getAddress())
				#endif
			#endif
				;
		}
	} XART;
}
#elif (defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000))
// for QEMUVIRT-RV UART0
namespace uni {
    extern UART_t UART0;
}
#endif

#endif
