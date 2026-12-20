#define _MCU_XART_TEMP
#define _MCU_RCC_TEMP
#include "../../../inc/c/driver/UART.h"
#include "../../../inc/cpp/Device/RCC/RCC"

#ifdef _WinNT
namespace uni {
	UART_t::~UART_t() {
		HANDLE hCom = *(HANDLE*)pHandle;
		CloseHandle(hCom);
	}

	int UART_t::inn() {
		int32 res = -1;
		HANDLE hCom = pHandle;
		byte buf[4];
		dword dwBytesWritten;
		if (sync) {
			BOOL bReadStat = ReadFile(hCom, buf, 1, (LPDWORD)&dwBytesWritten, NULL/*sync*/);
			res = buf[0];// -52 is the EOF
		}
		else {
			DWORD dwErrorFlags;
			COMSTAT comStat;
			OVERLAPPED m_osRead = { 0 };
			m_osRead.hEvent = CreateEvent(NULL, TRUE, FALSE,
			#ifndef _DEV_GCC
				(LPCWSTR)L"ReadEvent"
			#else
				(LPCWSTR)"ReadEvent"
			#endif
				);
			ClearCommError(hCom, &dwErrorFlags, &comStat);
			if (!comStat.cbInQue) return -1;
			BOOL bReadStat = ReadFile(hCom, buf, 1, (LPDWORD)&dwBytesWritten, &m_osRead);
			if (!bReadStat) {
				if (GetLastError() == ERROR_IO_PENDING)
					GetOverlappedResult(hCom, &m_osRead, (LPDWORD)&dwBytesWritten, TRUE);// wait until read is done
				else {
					ClearCommError(hCom, &dwErrorFlags, &comStat);
					CloseHandle(m_osRead.hEvent);
					return -1;
				}
				res = buf[0];// -52 is the EOF
			}
		}
		return res;
	}
	
	int UART_t::out(const char* str, stduint len) {
		HANDLE hCom = pHandle;
		dword dwBytesWritten;
		if (sync) {
			BOOL bWriteStat = WriteFile(hCom, str, len, (LPDWORD)&dwBytesWritten, NULL/*sync*/);
			if (!bWriteStat) return _TEMP 0;
		}
		else {
			DWORD dwErrorFlags;
			COMSTAT comStat;
			OVERLAPPED m_osWrite = { 0 };
			m_osWrite.hEvent = CreateEvent(NULL, TRUE, FALSE,
			#ifndef _DEV_GCC
				(LPCWSTR)L"WriteEvent"
			#else
				(LPCWSTR)"WriteEvent"
			#endif
				);
			ClearCommError(hCom, &dwErrorFlags, &comStat);
			BOOL bWriteStat = WriteFile(hCom, str, len, (LPDWORD)&dwBytesWritten, &m_osWrite);
			if (!bWriteStat) {
				if (GetLastError() == ERROR_IO_PENDING)
					WaitForSingleObject(m_osWrite.hEvent, 1000);// wait 1000ms
				else {
					ClearCommError(hCom, &dwErrorFlags, &comStat);
					CloseHandle(m_osWrite.hEvent);
					return _TEMP 0;
				}
			}
		}
		return dwBytesWritten;
	}
	
}

#elif defined(_Linux)
namespace uni {
	UART_t::~UART_t() {
		if (state) close(pHandle);
		state = false;
	}

	int UART_t::inn() {
		char buf;
		fd_set readfds;
		FD_ZERO(&readfds);
		FD_SET(pHandle, &readfds);
		int loc_state = select(pHandle + 1, &readfds, NULL, NULL, NULL);
		if (loc_state == -1) {// wait for data, may block caller
			return -1;
		}
		else if (loc_state > 0 && FD_ISSET(pHandle, &readfds)) {
			int bytes_read = read(pHandle, &buf, 1);
			return bytes_read > 0 ? buf : -1;
		}
		return -1;
	}

	int UART_t::out(const char* str, stduint len) {
		int written = write(pHandle, str, len);
		return written > 0;
	}

}

#elif defined(_MCCA) && ((_MCCA & 0xFF00) == 0x8600)
namespace uni {
	int UART_t::inn() {
		return innpb(baseaddr) & 0xFFu;
	}

	bool UART_t::operator<< (stduint dat) {
		return out((const char*)&dat, 1);
	}
	int UART_t::out(const char* str, stduint len) {
		for0(i, len) {
			while (!is_transmit_empty());
			outpb(baseaddr, str[i]);
		}
		out_count += len;
		return len;
	}

	void UART_t::setInterrupt(Handler_t _func) const { _TODO }
	void UART_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		_TODO
	}
	void UART_t::enInterrupt(bool enable) const {
		_TODO
	}

}
#elif defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000) // for QEMUVIRT-RV UART0
namespace uni {
	UART_t UART0(0, _TEMP 115200);
	
	UART_t::~UART_t() {}

	// waiting-method. another method return false when no data
	int UART_t::inn() {
		while (!(self[XARTReg::LSR] & _IMM1S(_BITPOS_LSR_RX_READY)));
		return self[XARTReg::RHR];
	}
	// waiting-method
	bool UART_t::operator<< (stduint dat) {
		while (!(self[XARTReg::LSR] & _IMM1S(_BITPOS_LSR_TX_IDLE)));
		self[XARTReg::THR] = dat;
		return true;
	}
	int UART_t::out(const char* str, stduint len) {
		for0(i, len) {
			while (!(self[XARTReg::LSR] & _IMM1S(_BITPOS_LSR_TX_IDLE)));
			self[XARTReg::THR] = (byte)str[i];
		}
		return len;
	}
	void UART_t::setInterrupt(Handler_t _func) const { _TODO }
	void UART_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		InterruptControl::setPriority(IRQ_UART0, preempt);
	}
	void UART_t::enInterrupt(bool enable) const {
		// receive interrupts
		Reference_T<uint8> ier(&(self[XARTReg::IER]));
		ier.setof(0, enable);
		//
		InterruptControl::setAble(IRQ_UART0, enable);
	}

}
#endif

_Comment("Interrupt") namespace uni {
	#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
	void UART_t::setInterrupt(Handler_t f) const {
		FUNC_XART[XART_ID] = f;
	}
	static Request_t XART_Request_list[] = { Request_None,
		IRQ_USART1, IRQ_USART2, IRQ_USART3, IRQ_UART4,
		IRQ_UART5,
		#ifdef _MCU_STM32F4x
		IRQ_USART6, Request_None, Request_None
		#endif
	};
	Request_t UART_t::getRequest() const {
		return XART_ID < sizeof(XART_Request_list) / sizeof(XART_Request_list[0])
			? XART_Request_list[XART_ID] : Request_None;
	}
	void UART_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		NVIC.setPriority(XART_Request_list[XART_ID], preempt, sub_priority);
	}
	#endif
}


#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
#ifndef APB1PERIPH_BASE
#define APB1PERIPH_BASE 0x40000000U
#endif
#ifndef APB2PERIPH_BASE
#define APB2PERIPH_BASE 0x40010000U
#endif
namespace uni {
	#if defined(_MCU_STM32F1x)
	USART_t XART1(APB2PERIPH_BASE + 0x3800, 1),
		XART2(APB1PERIPH_BASE + 0x4400, 2),
		XART3(APB1PERIPH_BASE + 0x4800, 3);
	UART_t XART4(APB1PERIPH_BASE + 0x4C00, 4),
		XART5(APB1PERIPH_BASE + 0x5000, 5);
	#elif defined(_MCU_STM32F4x)
	USART_t XART1(APB2PERIPH_BASE + 0x1000, 1),
		XART2(APB1PERIPH_BASE + 0x4400, 2),
		XART3(APB1PERIPH_BASE + 0x4800, 3),
		XART6(APB2PERIPH_BASE + 0x1400, 6);
	UART_t XART4(APB1PERIPH_BASE + 0x4C00, 4),
		XART5(APB1PERIPH_BASE + 0x5000, 5),
		XART7(APB1PERIPH_BASE + 0x7800, 7),
		XART8(APB1PERIPH_BASE + 0x7C00, 8);
	#endif

	//aka HAL_UART_Receive
	int UART_t::inn() {
		int res;
		using namespace XARTReg;
		bool len9b = databits == 9;// or 8b
		bool parity_enable = check != UARTCheck::None;
		stduint mask = len9b ?
			(parity_enable ? 0xFF : 0x1FF) :
			(parity_enable ? 0x7F : 0xFF);
		int d = int(self[DR]);
		return res = d & mask;
	}

	int UART_t::out(const char* str, stduint len) {
		for0(i, len) self << stduint(str[i]);
		return len;
	}

	void UART_t::Delay_unit() {
		for (volatile stduint i = 0; i < SystemCoreClock / baudrate; i++);
	}

	//aka HAL_UART_Transmit
	bool UART_t::operator<< (stduint dat) {
		using namespace XARTReg;
		bool len9b = databits == 9;// or 8b
		while (!self[SR].bitof(7));// TXE
		self[DR] = dat & (len9b ? 0x1FF : 0x0FF);
		return true;
	}

	bool UART_t::enAble(bool ena) {
		using namespace XARTReg;
		self[CR1].setof(13, ena);// 13 is USART_CR1_UE_Pos
		return true;
	}

	bool UART_t::enClock(bool ena) {
		using namespace RCCReg;
		switch (XART_ID) {
		case 4:
			RCC[APB1ENR].setof(19, ena);
			return RCC[APB1ENR].bitof(19) == ena;
		case 5:
			RCC[APB1ENR].setof(20, ena);
			return RCC[APB1ENR].bitof(20) == ena;
		#if defined(_MCU_STM32F4x)
		case 7:
			RCC[APB1ENR].setof(30, ena);
			return RCC[APB1ENR].bitof(30) == ena;
		case 8:
			RCC[APB1ENR].setof(31, ena);
			return RCC[APB1ENR].bitof(31) == ena;
		#endif
		default:
			return false;
		}
	}

	bool USART_t::enClock(bool ena) {
		using namespace RCCReg;
		switch (XART_ID) {
		case 1:
			RCC[APB2ENR].setof(_RCC_APB2ENR_POSI_ENCLK_USART1, ena);
			return RCC[APB2ENR].bitof(_RCC_APB2ENR_POSI_ENCLK_USART1) == ena;
		case 2:
			RCC[APB1ENR].setof(17, ena);
			return RCC[APB1ENR].bitof(17) == ena;
		case 3:
			RCC[APB1ENR].setof(18, ena);
			return RCC[APB1ENR].bitof(18) == ena;
		#if defined(_MCU_STM32F4x)
		case 6:
			RCC[APB2ENR].setof(_RCC_APB2ENR_POSI_ENCLK_USART6, ena);
			return RCC[APB2ENR].bitof(_RCC_APB2ENR_POSI_ENCLK_USART6) == ena;
		#endif
		default:
			return false;
		}
	}

	// ---- ---- INTSYS ---- ----



	void UART_t::enInterrupt(bool enable) const {
		using namespace XARTReg;
		if (enable)
		{
			NVIC.setAble(XART_Request_list[XART_ID]);
			stduint val = (_IMM1 << 28U | 0x00000020);// _TEMP only UART_IT_RXNE aka ((uint32_t)(UART_CR1_REG_INDEX << 28U | USART_CR1_RXNEIE)) aka this
			stduint UART_IT_MASK = 0x0000FFFFU;
			(((val >> 28U) == 1/*UART_CR1_REG_INDEX*/) ? (self[CR1] |= (val & UART_IT_MASK)) :
				((val >> 28U) == 2/*UART_CR2_REG_INDEX*/) ? (self[CR2] |= (val & UART_IT_MASK)) :
				(self[CR3] |= (val & UART_IT_MASK)));//aka __HAL_UART_ENABLE_IT
		}
		else _TODO;
	}
}
#endif
#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
namespace uni {

	// XART1 through XART8 use the same DMAMUX1 request IDs on STM32H7 and MP13.
	static stduint xart_dmaRequestID(byte xart_id, bool is_tx) {
		static const stduint req_tbl[2][8] = {
			{ 41, 43, 45, 63, 65, 71, 79, 81 }, // RX
			{ 42, 44, 46, 64, 66, 72, 80, 82 }  // TX
		};
		if (!Ranglin(xart_id, 1, 8)) return 0;
		return req_tbl[is_tx ? 1 : 0][xart_id - 1];
	}

	static stduint xart_rxUnit(WordLength_E wordlen, bool parity_enable) {
		return (wordlen == WordLength_E::Bits9 && !parity_enable) ? 2 : 1;
	}
}
#endif

#if defined(_MPU_STM32MP13)

#include "../../../inc/c/driver/interrupt/GIC.h"
#include "../../../inc/cpp/Device/SysTick"
#include "../../../inc/cpp/Device/DMA"

namespace uni {
	USART_t XART1(APB6_PERIPH_BASE + 0x0000, 1),
		XART2(APB6_PERIPH_BASE + 0x1000, 2),
		XART3(APB1_PERIPH_BASE + 0xF000, 3),
		XART6(APB2_PERIPH_BASE + 0x3000, 6);
	UART_t XART4(APB1_PERIPH_BASE + 0x10000, 4),
		XART5(APB1_PERIPH_BASE + 0x11000, 5),
		XART7(APB1_PERIPH_BASE + 0x18000, 7),
		XART8(APB1_PERIPH_BASE + 0x19000, 8);

	static Request_t XART_Request_list[] = {
		Request_None,
		IRQ_USART1, IRQ_USART2, IRQ_USART3, IRQ_UART4,
		IRQ_UART5, IRQ_USART6, IRQ_UART7, IRQ_UART8,
	};

	static constexpr uint32 milliseconds_per_second = 1000;

	constexpr XartClock xart_clocks[] = {
		{ RCCReg::UART12CKSELR, RCCReg::MP_APB6ENSETR, RCCReg::MP_APB6ENCLRR, 0, 0 },
		{ RCCReg::UART12CKSELR, RCCReg::MP_APB6ENSETR, RCCReg::MP_APB6ENCLRR, XART_MP13_USART2_SOURCE_POS, 1 },
		{ RCCReg::UART35CKSELR, RCCReg::MP_APB1ENSETR, RCCReg::MP_APB1ENCLRR, 0, 15 },
		{ RCCReg::UART4CKSELR,  RCCReg::MP_APB1ENSETR, RCCReg::MP_APB1ENCLRR, 0, 16 },
		{ RCCReg::UART35CKSELR, RCCReg::MP_APB1ENSETR, RCCReg::MP_APB1ENCLRR, 0, 17 },
		{ RCCReg::UART6CKSELR,  RCCReg::MP_APB2ENSETR, RCCReg::MP_APB2ENCLRR, 0, 13 },
		{ RCCReg::UART78CKSELR, RCCReg::MP_APB1ENSETR, RCCReg::MP_APB1ENCLRR, 0, 18 },
		{ RCCReg::UART78CKSELR, RCCReg::MP_APB1ENSETR, RCCReg::MP_APB1ENCLRR, 0, 19 },
	};

	static bool xart_mp13_setClock(byte xart_id, bool ena) {
		if (!Ranglin(xart_id, 1, numsof(xart_clocks))) return false;
		const auto& clock = xart_clocks[xart_id - 1];
		RCC[ena ? clock.gate_set : clock.gate_clear] = _IMM1S(clock.gate_pos);
		return RCC[clock.gate_set].bitof(clock.gate_pos) == ena;
	}

	void UART_t::setInterrupt(Handler_t f) const {
		FUNC_XART[XART_ID] = f;
	}
	Request_t UART_t::getRequest() const {
		return XART_ID < sizeof(XART_Request_list) / sizeof(XART_Request_list[0])
			? XART_Request_list[XART_ID] : Request_None;
	}
	void UART_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		(void)sub_priority;
		GIC.setPriority(XART_Request_list[XART_ID], preempt);
	}
	void UART_t::enInterrupt(bool enable) const {
		GIC.enInterrupt(XART_Request_list[XART_ID], enable);
		self[XARTReg::CR1].setof(5, enable);// RXNEIE_RXFNEIE
	}
	int UART_t::inn() {
		if (!getAddress() || !isAble() || lock_r) return -1;
		return int(self[XARTReg::RDR] & mask);
	}
	int UART_t::out(const char* str, stduint len) {
		if (!getAddress() || !isAble() || !self[XARTReg::CR1].bitof(0) || lock_t || !str) return 0;
		for0(i, len) {
			while (!self[XARTReg::ISR].bitof(7));// TXE_TXFNF
			self[XARTReg::TDR] = uint8(str[i]);
		}
		return len;
	}
	bool UART_t::operator<< (stduint dat) {
		if (!getAddress() || !isAble() || !self[XARTReg::CR1].bitof(0) || lock_t) return false;
		while (!self[XARTReg::ISR].bitof(7));// TXE_TXFNF
		self[XARTReg::TDR] = dat & mask;
		return true;
	}
	bool UART_t::enAble(bool ena) {
		if (!getAddress() || !isAble()) return false;
		self[XARTReg::CR1].setof(0, ena);
		if (self[XARTReg::CR1].bitof(0) != ena) return false;
		if (!ena) return true;

		const uint64 timeout_ticks =
			(uint64(XART_MP13_ENABLE_TIMEOUT_MS) * SysTickHz + milliseconds_per_second - 1)
			/ milliseconds_per_second;
		const uint32 ack =
			(_IMM(USART_CR1_TE(self)) ? _IMM1S(XART_MP13_ISR_TEACK_POS) : 0) |
			(_IMM(USART_CR1_RE(self)) ? _IMM1S(XART_MP13_ISR_REACK_POS) : 0);
		if ((self[XARTReg::ISR] & ack) != ack) {
			const auto timer_source = RCC[RCCReg::STGENCKSELR].masof(0, 2);
			const stduint timer_hz = timer_source == 0 ? HSI_VALUE : timer_source == 1 ? HSE_VALUE : 0;
			if (!timeout_ticks || SysTickHz > timer_hz) {
				return false;
			}
			const uint64 start = SysTick::getTick();
			while ((self[XARTReg::ISR] & ack) != ack) {
				if (SysTick::getTick() - start >= timeout_ticks) {
					return false;
				}
			}
		}
		return true;
	}
	bool UART_t::isAble() const {
		if (!Ranglin(XART_ID, 1, numsof(xart_clocks))) return false;
		const auto& clock = xart_clocks[XART_ID - 1];
		return RCC[clock.gate_set].bitof(clock.gate_pos);
	}
	bool UART_t::enClock(bool ena) {
		return xart_mp13_setClock(XART_ID, ena);
	}
	bool USART_t::enClock(bool ena) {
		return xart_mp13_setClock(XART_ID, ena);
	}
}

#endif

#if defined(_MCU_STM32H7x)

#include "../../../inc/cpp/Device/SysTick"
#include "../../../inc/cpp/Device/DMA"

extern "C" char _IDN_BOARD[16];
namespace uni {
	USART_t XART1(1), XART2(2), XART3(3), XART6(6), XART10(10);
	UART_t  XART4(4), XART5(5), XART7(7), XART8(8), XART9(9);

	// RM0468/RM0455: UART9/USART10 are available on H72/73 and H7A/B, but not H74/75.
	static bool xart_hasExtraInstances() {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return (a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
	}
	static bool xart_valid(byte id) {
		return Ranglin(id, 1, 8) || ((id == 9 || id == 10) && xart_hasExtraInstances());
	}
	struct XartOwner {
		pureptr_t owner;
		void (*handler)(pureptr_t);
	};
	static XartOwner xart_owners[11] = {};
	class XartRegisterGuard {
		stduint mask;
	public:
		XartRegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
		~XartRegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
	};
	pureptr_t UART_t::getModeOwner() const {
		return xart_valid(XART_ID) ? xart_owners[XART_ID].owner : nullptr;
	}
	bool UART_t::AcquireMode(pureptr_t owner, void (*handler)(pureptr_t)) {
		if (!owner || !handler || !xart_valid(XART_ID)) return false;
		XartRegisterGuard guard;
		if (xart_owners[XART_ID].owner) return false;
		UART_t* uart = (UART_t*)XART[XART_ID];
		if (!uart || uart->lock_r || uart->lock_t || lock_r || lock_t) return false;
		if (isAble()) {
			if (self[XARTReg::CR1].bitof(0)) return false; // USART enable.
			if (self[XARTReg::CR3] & (USART_CR3_DMAT | USART_CR3_DMAR)) return false;
			if (_IMM(USART_CR1_RXNEIE(self)) || _IMM(USART_CR1_PEIE(self)) ||
				(self[XARTReg::CR1] & (USART_CR1_TXEIE | USART_CR1_TCIE | USART_CR1_IDLEIE))) return false;
			if (_IMM(USART_CR3_EIE(self)) || _IMM(USART_CR3_RXFTIE(self)) ||
				(self[XARTReg::CR3] & USART_CR3_TXFTIE)) return false;
			if (_IMM(USART_CR1_TE(self)) && !_IMM(USART_ISR_TC(self))) return false;
		}
		xart_owners[XART_ID].handler = handler;
		xart_owners[XART_ID].owner = owner;
		return true;
	}
	bool UART_t::ReleaseMode(pureptr_t owner) {
		if (!owner || !xart_valid(XART_ID)) return false;
		XartRegisterGuard guard;
		if (xart_owners[XART_ID].owner != owner) return false;
		xart_owners[XART_ID] = {};
		return true;
	}
	bool UART_t::DispatchMode(byte id) {
		if (!xart_valid(id)) return false;
		pureptr_t owner = xart_owners[id].owner;
		void (*handler)(pureptr_t) = xart_owners[id].handler;
		if (!owner) return false;
		if (handler) handler(owner);
		return true;
	}

	// AKA HAL_UART_TIMEOUT_VALUE
	static constexpr uint32 XART_TIMEOUT_VALUE = 0x1FFFFFFU;

	// AKA UART_WaitOnFlagUntilTimeout
	// Returns true if flag matched, false if timeout
	static bool xart_waitFlag(stduint address, byte flag_bit, bool expected, uint64 tickstart, uint32 timeout_ms) {
		while (Reference(address + _IMM(XARTReg::ISR)).bitof(flag_bit) != expected) {
			if ((SysTick::getTick() - tickstart) > timeout_ms)
				return false;
		}
		return true;
	}

	static const stduint xart_addr[XART.Count()]{
	D2_APB2PERIPH_BASE + 0x1000, D2_APB1PERIPH_BASE + 0x4400, D2_APB1PERIPH_BASE + 0x4800, D2_APB1PERIPH_BASE + 0x4C00,
	D2_APB1PERIPH_BASE + 0x5000, D2_APB2PERIPH_BASE + 0x1400, D2_APB1PERIPH_BASE + 0x7800, D2_APB1PERIPH_BASE + 0x7C00,
	};

	static Request_t XART_Request_list[] = {
		Request_None,
		IRQ_USART1, IRQ_USART2, IRQ_USART3, IRQ_UART4,
		IRQ_UART5, IRQ_USART6, IRQ_UART7, IRQ_UART8,
	};

	static Request_t xart_getRequest(byte xart_id) {
		if (xart_id == 9 && xart_hasExtraInstances())
			return _IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B' ? IRQ_UART9_AB : IRQ_UART9;
		if (xart_id == 10 && xart_hasExtraInstances())
			return _IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B' ? IRQ_USART10_AB : IRQ_USART10;
		return Ranglin(xart_id, 1, XART.Count()) ? XART_Request_list[xart_id] : Request_None;
	}

	// Resolve the RCC register and enable bit shared by enClock() and isAble(), without register access.
	static bool xart_getClockGate(byte xart_id, RCCReg::RCCReg& reg, byte& bit) {
		if (!xart_valid(xart_id)) return false;
		reg = RCCReg::APB1LENR;
		switch (xart_id) {
		case 1: reg = RCCReg::APB2ENR; bit = 4; break;
		case 2: bit = RCC_APB1LENR_USART2EN_Pos; break;
		case 3: bit = RCC_APB1LENR_USART3EN_Pos; break;
		case 4: bit = RCC_APB1LENR_UART4EN_Pos; break;
		case 5: bit = RCC_APB1LENR_UART5EN_Pos; break;
		case 6: reg = RCCReg::APB2ENR; bit = RCC_APB2ENR_USART6EN_Pos; break;
		case 7: bit = RCC_APB1LENR_UART7EN_Pos; break;
		case 8: bit = RCC_APB1LENR_UART8EN_Pos; break;
		case 9: reg = RCCReg::APB2ENR; bit = 6; break; // UART9EN, RM0468/RM0455.
		case 10: reg = RCCReg::APB2ENR; bit = 7; break; // USART10EN, RM0468/RM0455.
		default: return false;
		}
		return true;
	}

	static bool xart_enClock(byte xart_id, bool ena) {
		RCCReg::RCCReg reg;
		byte bit;
		if (!xart_getClockGate(xart_id, reg, bit)) return false;
		RCC[reg].setof(bit, ena);
		return RCC[reg].bitof(bit) == ena;
	}

	static bool xart_enClock_USART(byte xart_id, bool ena) {
		return XART.isSync(xart_id) && xart_enClock(xart_id, ena);
	}

	static bool xart_enClock_UART(byte xart_id, bool ena) {
		return !XART.isSync(xart_id) && xart_enClock(xart_id, ena);
	}

	static UART_CLKSRC xart_getClockSource(byte xart_id) {
		switch (xart_id) {
		case 9: case 10:
			if (!xart_hasExtraInstances()) return UART_CLKSRC::UNDEFINED;
			// USART16910SEL occupies the same field as USART16SEL on other H7 models.
			return UART_CLKSRC _IMM(RCC_D2CCIP2R_USART16SEL);
		case 1: case 6:
			return UART_CLKSRC _IMM(RCC_D2CCIP2R_USART16SEL);
		case 2: case 3: case 4: case 5: case 7: case 8:
			return UART_CLKSRC _IMM(RCC_D2CCIP2R_USART28SEL);
		default:
			return UART_CLKSRC::UNDEFINED;
		}
	}
	stduint UART_t::getAddress() const {
		if (XART_ID == 9) return xart_hasExtraInstances() ? D2_APB2PERIPH_BASE + 0x1800 : nil;
		if (XART_ID == 10) return xart_hasExtraInstances() ? D2_APB2PERIPH_BASE + 0x1C00 : nil;
		return Ranglin(XART_ID, 1, XART.Count()) ? xart_addr[XART_ID - 1] : nil;
	}

	Reference UART_t::operator[](XARTReg::USARTReg idx) const { return getAddress() + _IMM(idx); }
	Reference_T<uint16> UART_t::operator[](XARTReg::USARTReg16 idx) const { return getAddress() + _IMM(idx); }
	void UART_t::setInterrupt(Handler_t _func) const {
		if (!getAddress() || getModeOwner()) return;
		FUNC_XART[XART_ID] = _func;
	}
	Request_t UART_t::getRequest() const {
		return xart_getRequest(XART_ID);
	}
	void UART_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (!getAddress() || getModeOwner()) return;
		NVIC.setPriority(xart_getRequest(XART_ID), preempt, sub_priority);
	}
	void UART_t::enInterrupt(bool enable) const {
		if (!getAddress() || getModeOwner()) return;
		NVIC.setAble(xart_getRequest(XART_ID), enable);
	}
	// Disable the UART Parity Error Interrupt, RXNE/RXFT interrupt and UART Error Interrupt.
	void UART_t::abortReceive() {
		if (!getAddress() || getModeOwner()) return;
		USART_CR1_RXNEIE(self) = 0;
		USART_CR1_PEIE(self) = 0;
		USART_CR3_EIE(self) = 0;
		USART_CR3_RXFTIE(self) = 0;
		lock_r = false;
	}

	void UART_t::innHandlerByInterrupt() {
		if (!getAddress() || getModeOwner()) return;
		const bool parity_enable = xart_parityEnable(parity);
		const stduint rx_unit = xart_rxUnit(wordlen, parity_enable);
		bool rx_done = false;
		/* Check that a Rx process is ongoing */
		if (lock_r) {
			if (rx_pointer + rx_unit <= rx_buffer.length) {
				if (rx_unit == 2) {
					*(uint16*)(rx_buffer.address + rx_pointer) = inn();
					rx_pointer += 2;
				}
				else {
					*(uint8*)(rx_buffer.address + rx_pointer) = inn();
					rx_pointer++;
				}
				// now the buffer slot is the data received
				rx_done = rx_pointer >= rx_buffer.length;
			}
			else {
				inn();// drop
				rx_done = true;
			}
			if (rx_done) {
				abortReceive();
			}
		}
	}

	// ----

	static int xart_inn(stduint address, stduint mask, bool wide) {
		if (!address) return -1;
		uint64 tickstart = SysTick::getTick();
		if (!xart_waitFlag(address, 5, true, tickstart, XART_TIMEOUT_VALUE))// RXNE
			return -1;
		stduint uhdata = (uint16)Reference_T<uint16>(address + _IMM(XARTReg::RDR));
		return wide ? uint16(uhdata & mask) : uint8(uhdata & mask);
	}

	static int xart_out(stduint address, const char* str, stduint len, stduint mask, bool wide) {
		if (!address) return 0;
		if (wide && (len & 1)) return 0;
		uint64 tickstart = SysTick::getTick();
		for (stduint i = 0; i < len; i += wide ? 2 : 1) {
			if (!xart_waitFlag(address, 7, true, tickstart, XART_TIMEOUT_VALUE))// TXE
				return i;// timeout, return partial count
			Reference_T<uint16>(address + _IMM(XARTReg::TDR)) =
				wide ? (*(uint16*)(str + i) & mask) : (*(uint8*)(str + i) & mask);
		}
		return len;
	}
	static bool xart_outByInterrupt(stduint address, Slice& tx_buffer, stduint& tx_pointer, bool& lock_t, const char* str, stduint len) {
		if (!address || !str || !len || lock_t) return false;
		tx_buffer.address = (stduint)str;
		tx_buffer.length = len;
		tx_pointer = 0;
		lock_t = true;
		if (Reference(address + _IMM(XARTReg::CR1)).bitof(29))
			Reference(address + _IMM(XARTReg::CR3)) |= USART_CR3_TXFTIE;
		else
			Reference(address + _IMM(XARTReg::CR1)) |= USART_CR1_TXEIE;
		return true;
	}
	static void xart_abortTransmit(stduint address, bool& lock_t) {
		if (!address) return;
		Reference(address + _IMM(XARTReg::CR1)) &= ~(USART_CR1_TXEIE | USART_CR1_TCIE);
		Reference(address + _IMM(XARTReg::CR3)) &= ~USART_CR3_TXFTIE;
		lock_t = false;
	}
	static void xart_outHandlerByInterrupt(stduint address, Slice& tx_buffer, stduint& tx_pointer, bool& lock_t, WordLength_E wordlen, bool parity_enable) {
		if (!address || !lock_t) return;
		const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
		const stduint tx_unit = wide ? 2 : 1;
		if (tx_pointer + tx_unit <= tx_buffer.length) {
			Reference_T<uint16>(address + _IMM(XARTReg::TDR)) =
				wide ? (*(uint16*)(tx_buffer.address + tx_pointer) & 0x1FF) : (*(uint8*)(tx_buffer.address + tx_pointer) & 0xFF);
			tx_pointer += tx_unit;
		}
		if (tx_pointer >= tx_buffer.length) {
			if (Reference(address + _IMM(XARTReg::CR1)).bitof(29))
				Reference(address + _IMM(XARTReg::CR3)) &= ~USART_CR3_TXFTIE;
			else
				Reference(address + _IMM(XARTReg::CR1)) &= ~USART_CR1_TXEIE;
			Reference(address + _IMM(XARTReg::CR1)) |= USART_CR1_TCIE;
		}
	}
	static void xart_outDoneHandlerByInterrupt(stduint address, bool& lock_t) {
		if (!address) return;
		Reference(address + _IMM(XARTReg::CR1)) &= ~USART_CR1_TCIE;
		lock_t = false;
	}

	// ---- DMA helpers ----

	// Find the UART that registered the callback via DMA_t::bind.
	// Limitation: callbacks are stored per DMA controller (DMA_t), not per stream.
	// Simultaneous TX+RX DMA on the same DMA controller is not supported;
	// use separate controllers (e.g. DMA1 for RX, DMA2 for TX) in that case.

	// AKA UART_DMATransmitCplt: DMA has written all data to TDR.
	// Disable DMAT, enable TCIE so the UART TC interrupt fires when
	// the last byte finishes shifting out.
	static void xart_dmaTransmitCplt() {
		UART_t* uart = nullptr;
		if (DMA1.XferCpltCallback == xart_dmaTransmitCplt) uart = (UART_t*)DMA1.bind;
		else if (DMA2.XferCpltCallback == xart_dmaTransmitCplt) uart = (UART_t*)DMA2.bind;
		if (!uart) return;
		stduint addr = uart->getAddress();
		// Guard: only handle if DMAT is set (TX DMA was active)
		if (!Reference(addr + _IMM(XARTReg::CR3)).bitof(USART_CR3_DMAT_Pos)) return;
		Reference(addr + _IMM(XARTReg::CR3)) &= ~USART_CR3_DMAT;
		Reference(addr + _IMM(XARTReg::CR1)) |= USART_CR1_TCIE;
	}

	// AKA UART_DMAReceiveCplt: DMA has filled the receive buffer.
	// Disable DMAR and error interrupts; release lock_r.
	static void xart_dmaReceiveCplt() {
		UART_t* uart = nullptr;
		if (DMA1.XferCpltCallback == xart_dmaReceiveCplt) uart = (UART_t*)DMA1.bind;
		else if (DMA2.XferCpltCallback == xart_dmaReceiveCplt) uart = (UART_t*)DMA2.bind;
		if (!uart) return;
		stduint addr = uart->getAddress();
		// Guard: only handle if DMAR is set (RX DMA was active)
		if (!Reference(addr + _IMM(XARTReg::CR3)).bitof(USART_CR3_DMAR_Pos)) return;
		// Clear DMAR first (abortReceive does not clear it)
		Reference(addr + _IMM(XARTReg::CR3)) &= ~USART_CR3_DMAR;
		uart->abortReceive(); // clears PEIE, EIE, RXNEIE, RXFTIE; sets lock_r=false
	}

	// AKA UART_DMAError: stop both directions on DMA error
	static void xart_dmaError() {
		UART_t* uart = nullptr;
		if (DMA1.XferErrorCallback == xart_dmaError) uart = (UART_t*)DMA1.bind;
		else if (DMA2.XferErrorCallback == xart_dmaError) uart = (UART_t*)DMA2.bind;
		if (!uart) return;
		uart->abortTransmit();
		uart->abortReceive();
		stduint addr = uart->getAddress();
		Reference(addr + _IMM(XARTReg::CR3)) &= ~(USART_CR3_DMAT | USART_CR3_DMAR);
		uart->error = "DMA";
	}

	// AKA USART_DMATransmitCplt / USART_DMAReceiveCplt (USART Transceive DMA)
	// Called when TX DMA completes during Transceive DMA: if RX also done, enable TCIE for final TC
	static void _usart_tcv_dma_tx_cplt() {
		UART_t* uart = nullptr;
		if (DMA1.XferCpltCallback == _usart_tcv_dma_tx_cplt) uart = (UART_t*)DMA1.bind;
		else if (DMA2.XferCpltCallback == _usart_tcv_dma_tx_cplt) uart = (UART_t*)DMA2.bind;
		if (!uart) return;
		uart->lock_t = false;
		stduint addr = uart->getAddress();
		Reference(addr + _IMM(XARTReg::CR3)) &= ~USART_CR3_DMAT;
		// If RX DMA also done (lock_r already false), enable TCIE and cleanup
		if (!uart->lock_r) {
			Reference(addr + _IMM(XARTReg::CR1)) |= USART_CR1_TCIE;
			// Disable RX-related IE: PEIE (CR1.8), RXNEIE (CR1.5), EIE (CR3.0), RXFTIE (CR3.28)
			Reference(addr + _IMM(XARTReg::CR1)) &= ~(0x100U | 0x20U);
			Reference(addr + _IMM(XARTReg::CR3)) &= ~(0x1U | 0x10000000U);
		}
	}
	// Called when RX DMA completes during Transceive DMA: if TX also done, enable TCIE for final TC
	static void _usart_tcv_dma_rx_cplt() {
		UART_t* uart = nullptr;
		if (DMA1.XferCpltCallback == _usart_tcv_dma_rx_cplt) uart = (UART_t*)DMA1.bind;
		else if (DMA2.XferCpltCallback == _usart_tcv_dma_rx_cplt) uart = (UART_t*)DMA2.bind;
		if (!uart) return;
		uart->lock_r = false;
		stduint addr = uart->getAddress();
		Reference(addr + _IMM(XARTReg::CR3)) &= ~USART_CR3_DMAR;
		// If TX DMA also done (lock_t already false), enable TCIE and cleanup
		if (!uart->lock_t) {
			Reference(addr + _IMM(XARTReg::CR1)) |= USART_CR1_TCIE;
			// Disable RX-related IE: PEIE (CR1.8), RXNEIE (CR1.5), EIE (CR3.0), RXFTIE (CR3.28)
			Reference(addr + _IMM(XARTReg::CR1)) &= ~(0x100U | 0x20U);
			Reference(addr + _IMM(XARTReg::CR3)) &= ~(0x1U | 0x10000000U);
			// Clear TC flag in ISR
			Reference(addr + _IMM(XARTReg::ICR)) = USART_ICR_TCCF;
		}
	}

	int UART_t::inn() {
		if (!getAddress() || getModeOwner()) return -1;
		const bool parity_enable = xart_parityEnable(parity);
		return xart_inn(getAddress(), xart_mask(wordlen, parity_enable), xart_rxUnit(wordlen, parity_enable) == 2);
	}
	int UART_t::out(const char* str, stduint len) {
		if (!getAddress() || getModeOwner()) return 0;
		const bool parity_enable = xart_parityEnable(parity);
		return xart_out(getAddress(), str, len, xart_mask(wordlen, parity_enable), xart_rxUnit(wordlen, parity_enable) == 2);
	}
	int UART_t::out(const char* str, stduint len, IOMethod method) {
		if (!getAddress() || getModeOwner()) return 0;
		switch (method) {
		case IOMethod::Loop:
			return out(str, len);
		case IOMethod::Rupt:
			if (xart_rxUnit(wordlen, xart_parityEnable(parity)) == 2 && (len & 1)) return 0;
			return xart_outByInterrupt(getAddress(), tx_buffer, tx_pointer, lock_t, str, len) ? len : 0;
		case IOMethod::DMA: {
			if (!hdmatx || !str || !len) return 0;
			const bool parity_enable = xart_parityEnable(parity);
			const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
			if (wide && (len & 1)) return 0;
			if (lock_t) return 0;
			tx_buffer = { (stduint)str, len };
			tx_pointer = 0;
			lock_t = true;
			DMA_t& dma = hdmatx->getParent();
			dma.bind = (pureptr_t)this;
			dma.XferCpltCallback = xart_dmaTransmitCplt;
			dma.XferErrorCallback = xart_dmaError;
			self[XARTReg::ICR] = USART_ICR_TCCF; // clear TC flag
			stduint ndtr = wide ? len / 2 : len;
			stduint tdr_addr = getAddress() + _IMM(XARTReg::TDR);
			if (!hdmatx->Transfer((pureptr_t)tdr_addr, (pureptr_t)str, ndtr, IOMethod::Rupt)) {
				self[XARTReg::CR3] &= ~USART_CR3_DMAT;
				lock_t = false;
				return 0;
			}
			self[XARTReg::CR3] |= USART_CR3_DMAT;
			return len;
		}
			}
		return 0;
	}
	stduint UART_t::Receive(char* rx_data, stduint size, IOMethod method) {
		if (!getAddress() || getModeOwner()) return 0;
		if (!rx_data || !size) return 0;
		switch (method) {
		case IOMethod::Loop: {
			const bool parity_enable = xart_parityEnable(parity);
			const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
			const stduint unit = wide ? 2 : 1;
			for (stduint i = 0; i < size; i++) {
				int dat = inn();
				if (dat < 0) return 0;// RXNE timeout
				if (wide)
					*(uint16*)(rx_data + i * unit) = (uint16)dat;
				else
					*(uint8*)(rx_data + i) = (uint8)dat;
			}
			return size;
		}
		case IOMethod::Rupt:
			rx_buffer = {(stduint)rx_data, size};
			rx_pointer = 0;
			if (!rx_buffer.address || rx_pointer >= rx_buffer.length) return 0;
			// while (lock_r);
			if (lock_r) return 0;
			lock_r = true;
			self[XARTReg::ICR] = 0xFFFFFFFF; // clear stale error flags (ORE etc.) before arming
			USART_CR3_EIE(self) = true;
			USART_CR1_PEIE(self) = xart_parityEnable(parity);
			if _IMM(USART_CR1_FIFOEN(self))
				USART_CR3_RXFTIE(self) = true;
			else
				USART_CR1_RXNEIE(self) = true;
			return size;
		case IOMethod::DMA: {
			if (!hdmarx) return 0;
			const bool parity_enable = xart_parityEnable(parity);
			const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
			if (wide && (size & 1)) return 0;
			if (lock_r) return 0;
			rx_buffer = { (stduint)rx_data, size };
			rx_pointer = 0;
			lock_r = true;
			DMA_t& dma = hdmarx->getParent();
			dma.bind = (pureptr_t)this;
			dma.XferCpltCallback = xart_dmaReceiveCplt;
			dma.XferErrorCallback = xart_dmaError;
			self[XARTReg::ICR] = USART_ICR_ORECF; // clear ORE
			stduint ndtr = wide ? size / 2 : size;
			stduint rdr_addr = getAddress() + _IMM(XARTReg::RDR);
			if (!hdmarx->Transfer((pureptr_t)rx_data, (pureptr_t)rdr_addr, ndtr, IOMethod::Rupt)) {
				self[XARTReg::CR3] &= ~USART_CR3_DMAR;
				lock_r = false;
				return 0;
			}
			USART_CR1_PEIE(self) = parity_enable;
			USART_CR3_EIE(self) = true;
			self[XARTReg::CR3] |= USART_CR3_DMAR;
			return size;
		}
			}
		return 0;
	}
	bool UART_t::operator<< (stduint dat) {
		if (!getAddress() || getModeOwner()) return false;
		auto len = xart_rxUnit(wordlen, xart_parityEnable(parity));
		const int written = out((const char*)&dat, len);
		return written >= 0 && stduint(written) == len;
	}
	void UART_t::abortTransmit() {
		if (!getAddress() || getModeOwner()) return;
		xart_abortTransmit(getAddress(), lock_t);
	}
	void UART_t::outHandlerByInterrupt() {
		if (!getAddress() || getModeOwner()) return;
		xart_outHandlerByInterrupt(getAddress(), tx_buffer, tx_pointer, lock_t, wordlen, xart_parityEnable(parity));
	}
	void UART_t::outDoneHandlerByInterrupt() {
		if (!getAddress() || getModeOwner()) return;
		xart_outDoneHandlerByInterrupt(getAddress(), lock_t);
	}
	//
	bool UART_t::enAble(bool ena) {
		if (!getAddress() || getModeOwner()) return false;
		self[XARTReg::CR1].setof(0, ena);// USART_CR1_UE, USART Enable
		return self[XARTReg::CR1].bitof(0);
	}
	//
	bool UART_t::isAble() const {
		RCCReg::RCCReg reg;
		byte bit;
		return xart_getClockGate(XART_ID, reg, bit) && RCC[reg].bitof(bit);
	}
	bool UART_t::enClock(bool ena) {
		if (!getAddress() || (!ena && getModeOwner())) return false;
		return xart_enClock_UART(XART_ID, ena);
	}
	//
	bool USART_t::enClock(bool ena) {
		if (!getAddress() || (!ena && getModeOwner())) return false;
		return xart_enClock_USART(XART_ID, ena);
	}
	//

	UART_CLKSRC UART_t::getClockSource() const {
		return xart_getClockSource(XART_ID);
	}
	UART_CLKSRC USART_t::getClockSource() {
		return UART_t::getClockSource();
	}

	// DMA flow control
	// AKA HAL_UART_DMAPause: stop UART-side DMA requests without aborting the DMA stream
	void UART_t::PauseDMA() {
		if (!getAddress() || getModeOwner()) return;
		self[XARTReg::CR3] &= ~USART_CR3_DMAT;  // pause TX DMA request
		USART_CR1_PEIE(self) = false;
		USART_CR3_EIE(self) = false;
		self[XARTReg::CR3] &= ~USART_CR3_DMAR;  // pause RX DMA request
	}
	// AKA HAL_UART_DMAResume: re-enable UART-side DMA requests
	void UART_t::ResumeDMA() {
		if (!getAddress() || getModeOwner()) return;
		self[XARTReg::CR3] |= USART_CR3_DMAT;   // resume TX DMA request
		self[XARTReg::ICR] = USART_ICR_ORECF;   // clear ORE before resuming RX
		USART_CR1_PEIE(self) = xart_parityEnable(parity);
		USART_CR3_EIE(self) = true;
		self[XARTReg::CR3] |= USART_CR3_DMAR;   // resume RX DMA request
	}
	// AKA HAL_UART_DMAStop: abort DMA streams and release UART-side locks
	void UART_t::StopDMA() {
		if (!getAddress() || getModeOwner()) return;
		self[XARTReg::CR3] &= ~USART_CR3_DMAT;
		if (hdmatx) hdmatx->Abort();
		abortTransmit();
		self[XARTReg::CR3] &= ~USART_CR3_DMAR;
		if (hdmarx) hdmarx->Abort();
		abortReceive();
	}

	stduint UART_t::getDMARequestID(bool is_tx) const {
		if (XART_ID == 9 && xart_hasExtraInstances()) return is_tx ? 117 : 116; // DMAMUX1 UART9 TX/RX.
		if (XART_ID == 10 && xart_hasExtraInstances()) return is_tx ? 119 : 118; // DMAMUX1 USART10 TX/RX.
		return xart_dmaRequestID(XART_ID, is_tx);
	}

	// AKA HAL_UART_Abort (blocking): disable all UART interrupts, clear DMA requests, abort DMA channels, release locks
	bool UART_t::Abort() {
		if (!getAddress() || getModeOwner()) return false;
		// Disable RXNE, PE, TXE, TC, RXFT, TXFT and ERR interrupts
		USART_CR1_RXNEIE(self) = false;
		USART_CR1_PEIE(self) = false;
		self[XARTReg::CR1] &= ~(USART_CR1_TXEIE | USART_CR1_TCIE);
		USART_CR3_EIE(self) = false;
		USART_CR3_RXFTIE(self) = false;
		self[XARTReg::CR3] &= ~USART_CR3_TXFTIE;

		// Disable DMA Tx request if enabled
		if (self[XARTReg::CR3] & USART_CR3_DMAT) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAT;
			// Abort DMA Tx channel (blocking, no callback)
			if (hdmatx) {
				const_cast<DMAStream*>(hdmatx)->getParent().XferAbortCallback = NULL;
				hdmatx->Abort();
			}
		}

		// Disable DMA Rx request if enabled
		if (self[XARTReg::CR3] & USART_CR3_DMAR) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAR;
			// Abort DMA Rx channel (blocking, no callback)
			if (hdmarx) {
				const_cast<DMAStream*>(hdmarx)->getParent().XferAbortCallback = NULL;
				hdmarx->Abort();
			}
		}

		// Clear error flags in ICR
		self[XARTReg::ICR] = USART_ICR_ORECF | USART_ICR_NCF | USART_ICR_PECF | USART_ICR_FECF;

		// Release locks
		lock_t = false;
		lock_r = false;
		error = NULL;

		return true;
	}

	// AKA HAL_UART_Abort_IT (non-blocking): disable all UART interrupts, release locks, abort DMA via AbortRupt
	bool UART_t::AbortRupt() {
		if (!getAddress() || getModeOwner()) return false;
		// Disable PE, TC, RXNE, RXFT, TXFT and ERR interrupts
		USART_CR1_PEIE(self) = false;
		USART_CR1_RXNEIE(self) = false;
		self[XARTReg::CR1] &= ~USART_CR1_TCIE;
		USART_CR3_EIE(self) = false;
		USART_CR3_RXFTIE(self) = false;
		self[XARTReg::CR3] &= ~USART_CR3_TXFTIE;

		// Disable DMA Tx request if enabled, abort DMA via AbortRupt
		if (self[XARTReg::CR3] & USART_CR3_DMAT) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAT;
			if (hdmatx) hdmatx->AbortRupt();
		}

		// Disable DMA Rx request if enabled, abort DMA via AbortRupt
		if (self[XARTReg::CR3] & USART_CR3_DMAR) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAR;
			if (hdmarx) hdmarx->AbortRupt();
		}

		// Clear error flags in ICR
		self[XARTReg::ICR] = USART_ICR_ORECF | USART_ICR_NCF | USART_ICR_PECF | USART_ICR_FECF;

		// Release locks
		lock_t = false;
		lock_r = false;
		error = NULL;

		return true;
	}

	// AKA HAL_UART_GetState: derive state from lock_r/lock_t/error
	XARTState UART_t::getState() const {
		if (error) return XARTState::Error;
		if (lock_r && lock_t) return XARTState::BusyTxRx;
		if (lock_r) return XARTState::BusyRX;
		if (lock_t) return XARTState::BusyTX;
		return XARTState::Ready;
	}

	// AKA HAL_USART_Transmit
	stduint USART_t::Transmit(const char* tx_data, stduint size, IOMethod method) {
		if (!getAddress() || getModeOwner()) return 0;
		switch (method) {
		case IOMethod::Loop: break; // fall through to polling
		case IOMethod::Rupt: return UART_t::out(tx_data, size, method);
		case IOMethod::DMA: return UART_t::out(tx_data, size, method);
		}
		stduint sent = out(tx_data, size);
		if (sent < size) return 0;// TXE timeout
		uint64 tickstart = SysTick::getTick();
		if (!xart_waitFlag(getAddress(), 6, true, tickstart, XART_TIMEOUT_VALUE))// TC
			return 0;
		return size;
	}

	// AKA HAL_USART_Receive
	stduint USART_t::Receive(char* rx_data, stduint size, IOMethod method) {
		if (!getAddress() || getModeOwner()) return 0;
		if (!rx_data || !size) return 0;
		const bool is_sync = self[XARTReg::CR2] & USART_CR2_CLKEN;
		switch (method) {
		case IOMethod::Loop: break; // fall through to polling
		// Async mode delegates to UART; Sync mode needs TXEIE for clock generation (TODO)
		case IOMethod::Rupt: if (is_sync) { _TODO; return 0; } return UART_t::Receive(rx_data, size, method);
		case IOMethod::DMA: if (is_sync) { _TODO; return 0; } return UART_t::Receive(rx_data, size, method);
		}
		const bool parity_enable = xart_parityEnable(parity);
		const stduint msk = xart_mask(wordlen, parity_enable);
		const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
		const stduint unit = wide ? 2 : 1;
		const bool is_slave = self[XARTReg::CR2] & USART_CR2_SLVEN;
		uint64 tickstart = SysTick::getTick();
		for (stduint i = 0; i < size; i++) {
			if (!is_slave) {
				// Master: wait TC then write dummy to generate clock for slave
				if (!xart_waitFlag(getAddress(), 6, true, tickstart, XART_TIMEOUT_VALUE))// TC
					return 0;
				Reference_T<uint16>(getAddress() + _IMM(XARTReg::TDR)) = 0xFF;
			}
			if (!xart_waitFlag(getAddress(), 5, true, tickstart, XART_TIMEOUT_VALUE))// RXNE
				return 0;
			if (wide)
				*(uint16*)(rx_data + i * unit) = (uint16)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
			else
				*(uint8*)(rx_data + i) = (uint8)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
		}
		return size;
	}

	// AKA HAL_USART_TransmitReceive
	stduint USART_t::Transceive(const char* tx_data, char* rx_data, stduint size, IOMethod method) {
		if (!getAddress() || getModeOwner()) return 0;
		if (!tx_data || !rx_data || !size) return 0;
		switch (method) {
		case IOMethod::Loop: break; // fall through to polling
		case IOMethod::Rupt: {
			// AKA HAL_USART_TransmitReceive_IT
			// Set up both TX and RX interrupt paths independently;
			// the ISR handles TXE/RXNE concurrently via lock_r/lock_t flags.
			if (!lock_r && !lock_t) {
				const bool parity_enable = xart_parityEnable(parity);
				const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
				if (wide && (size & 1)) return 0;
				tx_buffer = { (stduint)tx_data, size };
				tx_pointer = 0;
				lock_t = true;
				rx_buffer = { (stduint)rx_data, size };
				rx_pointer = 0;
				lock_r = true;
				// Enable error interrupt
				USART_CR3_EIE(self) = true;
				// Enable RXNEIE, TXEIE and PEIE (or FIFO thresholds if enabled)
				USART_CR1_PEIE(self) = true;
				self[XARTReg::CR1] |= USART_CR1_TXEIE;
				if _IMM(USART_CR1_FIFOEN(self))
					USART_CR3_RXFTIE(self) = true;
				else
					USART_CR1_RXNEIE(self) = true;
				return size;
			}
			return 0;
		}
		case IOMethod::DMA: {
			// AKA HAL_USART_TransmitReceive_DMA
			if (!hdmatx || !hdmarx || !tx_data || !rx_data || !size) return 0;
			const bool parity_enable = xart_parityEnable(parity);
			const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
			if (wide && (size & 1)) return 0;
			if (lock_r || lock_t) return 0;
			// Enable error and parity interrupts for DMA error detection
			USART_CR1_PEIE(self) = parity_enable;
			USART_CR3_EIE(self) = true;
			// Clear TC flag and lock both directions
			self[XARTReg::ICR] = USART_ICR_TCCF;
			lock_t = true;
			lock_r = true;
			dma_tcv_active = true;
			tx_buffer = { (stduint)tx_data, size };
			tx_pointer = 0;
			rx_buffer = { (stduint)rx_data, size };
			rx_pointer = 0;
			// Configure TX DMA: Memory-to-Peripheral, completion callback
			{
				DMA_t& dma = hdmatx->getParent();
				dma.bind = (pureptr_t)this;
				dma.XferCpltCallback = _usart_tcv_dma_tx_cplt;
				dma.XferErrorCallback = xart_dmaError;
				stduint ndtr = wide ? size / 2 : size;
				stduint tdr_addr = getAddress() + _IMM(XARTReg::TDR);
				if (!hdmatx->Transfer((pureptr_t)tx_data, (pureptr_t)tdr_addr, ndtr, IOMethod::Rupt)) {
					lock_t = false; lock_r = false; dma_tcv_active = false; return 0;
				}
			}
			// Configure RX DMA: Peripheral-to-Memory, completion callback
			{
				DMA_t& dma = hdmarx->getParent();
				dma.bind = (pureptr_t)this;
				dma.XferCpltCallback = _usart_tcv_dma_rx_cplt;
				dma.XferErrorCallback = xart_dmaError;
				stduint ndtr = wide ? size / 2 : size;
				stduint rdr_addr = getAddress() + _IMM(XARTReg::RDR);
				if (!hdmarx->Transfer((pureptr_t)rx_data, (pureptr_t)rdr_addr, ndtr, IOMethod::Rupt)) {
					Reference(getAddress() + _IMM(XARTReg::CR3)) &= ~(USART_CR3_DMAT | USART_CR3_DMAR);
					lock_t = false; lock_r = false; dma_tcv_active = false; return 0;
				}
			}
			// Enable DMA TX and RX requests
			self[XARTReg::CR3] |= USART_CR3_DMAR | USART_CR3_DMAT;
			return size;
		}
		}
		const bool parity_enable = xart_parityEnable(parity);
		const stduint msk = xart_mask(wordlen, parity_enable);
		const bool wide = xart_rxUnit(wordlen, parity_enable) == 2;
		const stduint unit = wide ? 2 : 1;
		const bool is_slave = self[XARTReg::CR2] & USART_CR2_SLVEN;
		stduint tx_i = 0, rx_i = 0;
		uint64 tickstart = SysTick::getTick();

		if (is_slave) {
			// Slave sends first byte before loop
			if (!xart_waitFlag(getAddress(), 7, true, tickstart, XART_TIMEOUT_VALUE))// TXE
				return 0;
			Reference_T<uint16>(getAddress() + _IMM(XARTReg::TDR)) =
				wide ? (*(uint16*)(tx_data) & msk) : (*(uint8*)(tx_data) & msk);
			tx_i += unit;
		}

		stduint loop_count = is_slave ? size - 1 : size;
		for (stduint n = 0; n < loop_count; n++) {
			if (!xart_waitFlag(getAddress(), 7, true, tickstart, XART_TIMEOUT_VALUE))// TXE
				return 0;
			Reference_T<uint16>(getAddress() + _IMM(XARTReg::TDR)) =
				wide ? (*(uint16*)(tx_data + tx_i) & msk) : (*(uint8*)(tx_data + tx_i) & msk);
			tx_i += unit;
			if (!xart_waitFlag(getAddress(), 5, true, tickstart, XART_TIMEOUT_VALUE))// RXNE
				return 0;
			if (wide)
				*(uint16*)(rx_data + rx_i) = (uint16)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
			else
				*(uint8*)(rx_data + rx_i) = (uint8)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
			rx_i += unit;
		}

		if (is_slave) {
			// Slave receives last byte after loop
			if (!xart_waitFlag(getAddress(), 5, true, tickstart, XART_TIMEOUT_VALUE))// RXNE
				return 0;
			if (wide)
				*(uint16*)(rx_data + rx_i) = (uint16)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
			else
				*(uint8*)(rx_data + rx_i) = (uint8)(Reference_T<uint16>(getAddress() + _IMM(XARTReg::RDR)) & msk);
		}

		return size;
	}

	// AKA HAL_UART_AbortTransmit_IT: abort TX direction only (non-blocking)
	bool UART_t::AbortTransmitRupt() {
		if (!getAddress() || getModeOwner()) return false;
		// Disable TX-related interrupts
		self[XARTReg::CR1] &= ~(USART_CR1_TCIE | USART_CR1_TXEIE);
		self[XARTReg::CR3] &= ~USART_CR3_TXFTIE;
		// If DMA Tx is active, abort DMA channel via AbortRupt
		if (self[XARTReg::CR3] & USART_CR3_DMAT) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAT;
			if (hdmatx) hdmatx->AbortRupt();
		}
		else {
			// No DMA: release lock immediately
			lock_t = false;
		}
		return true;
	}

	// AKA HAL_UART_AbortReceive_IT: abort RX direction only (non-blocking)
	bool UART_t::AbortReceiveRupt() {
		if (!getAddress() || getModeOwner()) return false;
		// Disable RX-related interrupts
		USART_CR1_PEIE(self) = false;
		USART_CR1_RXNEIE(self) = false;
		USART_CR3_EIE(self) = false;
		USART_CR3_RXFTIE(self) = false;
		// Clear error flags
		self[XARTReg::ICR] = USART_ICR_ORECF | USART_ICR_NCF | USART_ICR_PECF | USART_ICR_FECF;
		// If DMA Rx is active, abort DMA channel via AbortRupt
		if (self[XARTReg::CR3] & USART_CR3_DMAR) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAR;
			if (hdmarx) hdmarx->AbortRupt();
		}
		else {
			// No DMA: release lock immediately
			lock_r = false;
		}
		return true;
	}

	// AKA HAL_MultiProcessorEx_AddressLength_Set: set 7-bit address detection via CR2.ADDM7
	// AKA HAL_UARTEx_StopModeWakeUpSourceConfig: configure wake-up event source for Stop mode
	void UART_t::StopModeWakeUpSourceConfig(uint32_t WakeUpEvent, uint16_t Address, uint32_t AddressLength) {
		if (!getAddress() || getModeOwner()) return;
		// Wake-up events requiring CR3.WUS configuration:
		// 0x00 = ON_ADDRESS, 0x01 = ON_STARTBIT, 0x02 = ON_READDATA_NONEMPTY
		if (WakeUpEvent <= 2U) {
			enAble(false);
			self[XARTReg::CR3] &= ~USART_CR3_WUS;
			self[XARTReg::CR3] |= (WakeUpEvent << USART_CR3_WUS_Pos);
			// Address-match wakeup: set address and length
			if (WakeUpEvent == 0U) {
				// Set address length (4-bit or 7-bit via CR2.ADDM7)
				setAddressLength(AddressLength);
				// Write node address to CR2.ADD[7:0]
				self[XARTReg::CR2] &= ~USART_CR2_ADD;
				self[XARTReg::CR2] |= ((uint32)Address << 24U);
			}
			enAble(true);
			// Wait for REACK before returning
			uint64 tickstart = SysTick::getTick();
			while (!_IMM(USART_ISR_REACK(self))) {
				if ((SysTick::getTick() - tickstart) > XART_TEACK_REACK_TIMEOUT) return;
			}
		}
		// FIFO-based wakeup sources: just enable the relevant IE
		else if (WakeUpEvent == 3U)// ON_RXFIFO_THRESHOLD
			USART_CR3_RXFTIE(self) = true;
		else if (WakeUpEvent == 4U)// ON_RXFIFO_FULL
			self[XARTReg::CR1] |= USART_CR1_RXFFIE;
		else if (WakeUpEvent == 5U)// ON_TXFIFO_THRESHOLD
			self[XARTReg::CR3] |= USART_CR3_TXFTIE;
		else if (WakeUpEvent == 6U)// ON_TXFIFO_EMPTY
			self[XARTReg::CR1] |= USART_CR1_TXFEIE;
	}

}

#endif

#if defined(_MPU_STM32MP13)
namespace uni {

	stduint UART_t::getDMARequestID(bool is_tx) const {
		return xart_dmaRequestID(XART_ID, is_tx);
	}

	void UART_t::PauseDMA() {
		if (!isAble()) return;
		dma_paused |= self[XARTReg::CR3] & (USART_CR3_DMAT | USART_CR3_DMAR);
		self[XARTReg::CR3] &= ~dma_paused;
		if (dma_paused & USART_CR3_DMAR) {
			USART_CR1_PEIE(self) = false;
			USART_CR3_EIE(self) = false;
		}
	}

	void UART_t::ResumeDMA() {
		if (!isAble() || !dma_paused) return;
		if (dma_paused & USART_CR3_DMAR) {
			self[XARTReg::ICR] = USART_ICR_ORECF;
			USART_CR1_PEIE(self) = xart_parityEnable(parity);
			USART_CR3_EIE(self) = true;
		}
		self[XARTReg::CR3] |= dma_paused;
		dma_paused = 0;
	}

	void UART_t::StopDMA() {
		if (!isAble()) return;
		const uint32 requests = self[XARTReg::CR3] | dma_paused;
		if (requests & USART_CR3_DMAT) abortTransmit();
		if (requests & USART_CR3_DMAR) abortReceive();
	}

	bool UART_t::Abort() {
		if (!isAble()) return false;
		abortTransmit();
		abortReceive();
		self[XARTReg::ICR] = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_ORECF;
		error = nullptr;
		return true;
	}

	bool UART_t::AbortRupt() {
		if (!isAble() || ((self[XARTReg::CR3] | dma_paused) & (USART_CR3_DMAT | USART_CR3_DMAR))) return false;
		return Abort();
	}

	void UART_t::abortTransmit() {
		if (!isAble()) return;
		if ((self[XARTReg::CR3] | dma_paused) & USART_CR3_DMAT) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAT;
			dma_paused &= ~USART_CR3_DMAT;
			if (hdmatx) {
				if (hdmatx->getState() == _DMA_STATE_BUSY) hdmatx->Abort();
				hdmatx->clearCallbacks();
			}
		}
		self[XARTReg::CR1] &= ~(USART_CR1_TXEIE | USART_CR1_TCIE);
		lock_t = false;
	}

	void UART_t::abortReceive() {
		if (!isAble()) return;
		if ((self[XARTReg::CR3] | dma_paused) & USART_CR3_DMAR) {
			self[XARTReg::CR3] &= ~USART_CR3_DMAR;
			dma_paused &= ~USART_CR3_DMAR;
			if (hdmarx) {
				if (hdmarx->getState() == _DMA_STATE_BUSY) hdmarx->Abort();
				hdmarx->clearCallbacks();
			}
		}
		USART_CR1_RXNEIE(self) = false;
		USART_CR1_PEIE(self) = false;
		USART_CR3_EIE(self) = false;
		lock_r = false;
	}

	bool UART_t::AbortTransmitRupt() {
		if (!isAble() || ((self[XARTReg::CR3] | dma_paused) & USART_CR3_DMAT)) return false;
		abortTransmit();
		return true;
	}

	bool UART_t::AbortReceiveRupt() {
		if (!isAble() || ((self[XARTReg::CR3] | dma_paused) & USART_CR3_DMAR)) return false;
		abortReceive();
		self[XARTReg::ICR] = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_ORECF;
		return true;
	}

	int UART_t::out(const char* str, stduint len, IOMethod method) {
		if (!getAddress() || !isAble() || !self[XARTReg::CR1].bitof(0) ||
			!str || !len || lock_t) return 0;
		const stduint unit = mask > 0xFFU ? 2 : 1;
		if (len % unit) return 0;
		switch (method) {
		case IOMethod::Rupt:
			tx_buffer = { _IMM(str), len };
			tx_pointer = 0;
			error = nullptr;
			lock_t = true;
			self[XARTReg::ICR] = USART_ICR_TCCF;
			self[XARTReg::CR1] |= USART_CR1_TXEIE;
			GIC.enInterrupt(getRequest());
			return len;
		case IOMethod::DMA: {
			if (!hdmatx || hdmatx->getState() != _DMA_STATE_READY ||
				hdmatx->getParent().getID() == 3 || _IMM(str) % unit || len / unit > 0xFFFFU) return 0;
			const auto cr = hdmatx->getParent()[DMAReg::CR[hdmatx->getID()]];
			if (cr.bitof(_DMA_SxCR_POS_CIRC) || cr.bitof(_DMA_SxCR_POS_PINC) ||
				!cr.bitof(_DMA_SxCR_POS_MINC) || cr.masof(_DMA_SxCR_POS_DIR, 2) != 1 ||
				cr.masof(_DMA_SxCR_POS_MSIZE, 2) != unit - 1 ||
				cr.masof(_DMA_SxCR_POS_PSIZE, 2) != unit - 1) return 0;
			DMAStreamCallbacks callbacks;
			callbacks.Context = this;
			callbacks.Complete = [](pureptr_t context) {
				auto& uart = *static_cast<UART_t*>(context);
				uart[XARTReg::CR3] &= ~USART_CR3_DMAT;
				uart.dma_paused &= ~USART_CR3_DMAT;
				const bool failed = uart.hdmatx->getError() != _DMA_ERROR_NONE;
				uart.hdmatx->clearCallbacks();
				if (failed) {
					uart.error = "DMA";
					uart.abortTransmit();
					asserv(FUNC_XART[uart.XART_ID])();
				}
				else uart[XARTReg::CR1] |= USART_CR1_TCIE;
			};
			callbacks.Error = [](pureptr_t context) {
				auto& uart = *static_cast<UART_t*>(context);
				uart[XARTReg::CR3] &= ~USART_CR3_DMAT;
				uart.dma_paused &= ~USART_CR3_DMAT;
				uart.hdmatx->clearCallbacks();
				uart.error = "DMA";
				uart.abortTransmit();
				asserv(FUNC_XART[uart.XART_ID])();
			};
			lock_t = true;
			error = nullptr;
			hdmatx->setRequest(getDMARequestID(true));
			hdmatx->setCallbacks(callbacks);
			self[XARTReg::ICR] = USART_ICR_TCCF;
			if (!hdmatx->Transfer((pureptr_t)(getAddress() + _IMM(XARTReg::TDR)),
				(pureptr_t)str, len / unit, IOMethod::Rupt)) {
				hdmatx->clearCallbacks();
				lock_t = false;
				return 0;
			}
			GIC.enInterrupt(getRequest());
			self[XARTReg::CR3] |= USART_CR3_DMAT;
			return len;
		}
		case IOMethod::Loop:
			break;
		default:
			return 0;
		}
		const auto timer_source = RCC[RCCReg::STGENCKSELR].masof(0, 2);
		const stduint timer_hz = timer_source == 0 ? HSI_VALUE : timer_source == 1 ? HSE_VALUE : 0;
		if (!SysTickHz || SysTickHz > timer_hz) return 0;
		const uint64 start = SysTick::getTick();
		const uint64 timeout =
			(uint64(XART_MP13_IO_TIMEOUT_MS) * SysTickHz + milliseconds_per_second - 1)
			/ milliseconds_per_second;
		lock_t = true;
		error = nullptr;
		stduint sent = 0;
		while (sent < len) {
			if (!self[XARTReg::ISR].bitof(USART_ISR_TXE_Pos)) {
				if (SysTick::getTick() - start >= timeout) break;
				continue;
			}
			uint32 data = uint8(str[sent]);
			if (unit == 2) data |= uint32(uint8(str[sent + 1])) << 8;
			self[XARTReg::TDR] = data & mask;
			sent += unit;
		}
		while (sent == len && !_IMM(USART_ISR_TC(self))) {
			if (SysTick::getTick() - start >= timeout) {
				sent = 0;
				break;
			}
		}
		if (sent != len) error = "Timeout";
		lock_t = false;
		return sent;
	}

	stduint UART_t::Receive(char* rx_data, stduint size, IOMethod method) {
		if (!getAddress() || !isAble() || !self[XARTReg::CR1].bitof(0) ||
			!rx_data || !size || lock_r) return 0;
		const stduint unit = mask > 0xFFU ? 2 : 1;
		if (size % unit) return 0;
		const uint32 clear = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_ORECF;
		switch (method) {
		case IOMethod::Rupt:
			rx_buffer = { _IMM(rx_data), size };
			rx_pointer = 0;
			error = nullptr;
			lock_r = true;
			self[XARTReg::ICR] = clear;
			USART_CR3_EIE(self) = true;
			USART_CR1_PEIE(self) = xart_parityEnable(parity);
			USART_CR1_RXNEIE(self) = true;
			GIC.enInterrupt(getRequest());
			return size;
		case IOMethod::DMA: {
			if (!hdmarx || hdmarx->getState() != _DMA_STATE_READY ||
				hdmarx->getParent().getID() == 3 || _IMM(rx_data) % unit || size / unit > 0xFFFFU) return 0;
			const auto cr = hdmarx->getParent()[DMAReg::CR[hdmarx->getID()]];
			if (cr.bitof(_DMA_SxCR_POS_CIRC) || cr.bitof(_DMA_SxCR_POS_PINC) ||
				!cr.bitof(_DMA_SxCR_POS_MINC) || cr.masof(_DMA_SxCR_POS_DIR, 2) != 0 ||
				cr.masof(_DMA_SxCR_POS_MSIZE, 2) != unit - 1 ||
				cr.masof(_DMA_SxCR_POS_PSIZE, 2) != unit - 1) return 0;
			DMAStreamCallbacks callbacks;
			callbacks.Context = this;
			callbacks.Complete = [](pureptr_t context) {
				auto& uart = *static_cast<UART_t*>(context);
				uart[XARTReg::CR3] &= ~USART_CR3_DMAR;
				uart.dma_paused &= ~USART_CR3_DMAR;
				const bool failed = uart.hdmarx->getError() != _DMA_ERROR_NONE;
				uart.hdmarx->clearCallbacks();
				if (failed) uart.error = "DMA";
				else uart.rx_pointer = uart.rx_buffer.length;
				uart.abortReceive();
				asserv(FUNC_XART[uart.XART_ID])();
			};
			callbacks.Error = [](pureptr_t context) {
				auto& uart = *static_cast<UART_t*>(context);
				uart[XARTReg::CR3] &= ~USART_CR3_DMAR;
				uart.dma_paused &= ~USART_CR3_DMAR;
				uart.hdmarx->clearCallbacks();
				uart.error = "DMA";
				uart.abortReceive();
				asserv(FUNC_XART[uart.XART_ID])();
			};
			rx_buffer = { _IMM(rx_data), size };
			rx_pointer = 0;
			lock_r = true;
			error = nullptr;
			hdmarx->setRequest(getDMARequestID(false));
			hdmarx->setCallbacks(callbacks);
			USART_CR1_RXNEIE(self) = false;
			self[XARTReg::ICR] = clear;
			if (!hdmarx->Transfer(rx_data, (pureptr_t)(getAddress() + _IMM(XARTReg::RDR)),
				size / unit, IOMethod::Rupt)) {
				hdmarx->clearCallbacks();
				lock_r = false;
				return 0;
			}
			USART_CR3_EIE(self) = true;
			USART_CR1_PEIE(self) = xart_parityEnable(parity);
			GIC.enInterrupt(getRequest());
			self[XARTReg::CR3] |= USART_CR3_DMAR;
			return size;
		}
		case IOMethod::Loop:
			break;
		default:
			return 0;
		}
		const auto timer_source = RCC[RCCReg::STGENCKSELR].masof(0, 2);
		const stduint timer_hz = timer_source == 0 ? HSI_VALUE : timer_source == 1 ? HSE_VALUE : 0;
		if (!SysTickHz || SysTickHz > timer_hz) return 0;
		const uint64 start = SysTick::getTick();
		const uint64 timeout =
			(uint64(XART_MP13_IO_TIMEOUT_MS) * SysTickHz + milliseconds_per_second - 1)
			/ milliseconds_per_second;
		lock_r = true;
		const bool rx_interrupt = _IMM(USART_CR1_RXNEIE(self));
		USART_CR1_RXNEIE(self) = false;
		error = nullptr;
		stduint received = 0;
		while (received < size) {
			const uint32 flags = self[XARTReg::ISR];
			if (flags & (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE)) {
				self[XARTReg::ICR] = clear;
				error = "RX";
				break;
			}
			if (!(flags & USART_ISR_RXNE)) {
				if (SysTick::getTick() - start >= timeout) {
					error = "Timeout";
					break;
				}
				continue;
			}
			const uint32 data = self[XARTReg::RDR] & mask;
			rx_data[received] = char(data);
			if (unit == 2) rx_data[received + 1] = char(data >> 8);
			received += unit;
		}
		lock_r = false;
		USART_CR1_RXNEIE(self) = rx_interrupt;
		return received;
	}

	XARTState UART_t::getState() const {
		if (!isAble() || !self[XARTReg::CR1].bitof(0)) return XARTState::Reset;
		if (error) return XARTState::Error;
		if (lock_r && lock_t) return XARTState::BusyTxRx;
		if (lock_r) return XARTState::BusyRX;
		if (lock_t) return XARTState::BusyTX;
		return XARTState::Ready;
	}

	stduint USART_t::Transmit(const char* tx_data, stduint size, IOMethod method) {
		if (!tx_data || !isAble()) return 0;
		if (!(self[XARTReg::CR2] & USART_CR2_CLKEN))
			return UART_t::out(tx_data, size, method);
		return Transceive(tx_data, nullptr, size, method);
	}

	stduint USART_t::Receive(char* rx_data, stduint size, IOMethod method) {
		if (!rx_data || !isAble()) return 0;
		if (!(self[XARTReg::CR2] & USART_CR2_CLKEN))
			return UART_t::Receive(rx_data, size, method);
		return Transceive(nullptr, rx_data, size, method);
	}

	stduint USART_t::Transceive(const char* tx_data, char* rx_data, stduint size, IOMethod method) {
		if (method != IOMethod::Loop || !isAble() || !isReady() ||
			!self[XARTReg::CR1].bitof(0) || !(self[XARTReg::CR2] & USART_CR2_CLKEN) ||
			(!tx_data && !rx_data) || !size) return 0;
		const stduint unit = mask > 0xFFU ? 2 : 1;
		if (size % unit) return 0;
		const auto timer_source = RCC[RCCReg::STGENCKSELR].masof(0, 2);
		const stduint timer_hz = timer_source == 0 ? HSI_VALUE : timer_source == 1 ? HSE_VALUE : 0;
		if (!SysTickHz || SysTickHz > timer_hz) return 0;
		const uint64 start = SysTick::getTick();
		const uint64 timeout =
			(uint64(XART_MP13_IO_TIMEOUT_MS) * SysTickHz + milliseconds_per_second - 1)
			/ milliseconds_per_second;
		const bool slave = (self[XARTReg::CR2] & USART_CR2_SLVEN) != 0;
		lock_t = true;
		lock_r = true;
		error = nullptr;
		self[XARTReg::ICR] = USART_ICR_TCCF;
		stduint done = 0;
		for (; done < size; done += unit) {
			if (tx_data || !slave) {
				while (!self[XARTReg::ISR].bitof(USART_ISR_TXE_Pos)) {
					if (SysTick::getTick() - start >= timeout) break;
				}
				if (!self[XARTReg::ISR].bitof(USART_ISR_TXE_Pos)) break;
				uint32 data = 0xFFU;
				if (tx_data) {
					data = uint8(tx_data[done]);
					if (unit == 2) data |= uint32(uint8(tx_data[done + 1])) << 8;
				}
				self[XARTReg::TDR] = data & mask;
			}
			if (rx_data) {
				while (!self[XARTReg::ISR].bitof(USART_ISR_RXNE_Pos)) {
					if (SysTick::getTick() - start >= timeout) break;
				}
				if (!self[XARTReg::ISR].bitof(USART_ISR_RXNE_Pos)) break;
				const uint32 data = self[XARTReg::RDR] & mask;
				rx_data[done] = char(data);
				if (unit == 2) rx_data[done + 1] = char(data >> 8);
			}
		}
		if (done == size && (tx_data || !slave)) {
			while (!_IMM(USART_ISR_TC(self))) {
				if (SysTick::getTick() - start >= timeout) {
					done = 0;
					break;
				}
			}
		}
		if (!rx_data) {
			self[XARTReg::ICR] = USART_ICR_ORECF;
			self[XARTReg::RQR] = USART_RQR_RXFRQ | USART_RQR_TXFRQ;
		}
		if (slave && !tx_data) {
			self[XARTReg::ICR] = USART_ICR_UDRCF;
			self[XARTReg::RQR] = USART_RQR_TXFRQ;
		}
		lock_t = false;
		lock_r = false;
		if (done != size) error = "Timeout";
		return done;
	}

	void UART_t::StopModeWakeUpSourceConfig(uint32_t WakeUpEvent, uint16_t Address, uint32_t AddressLength) {
		if (!getAddress() || !isAble() || !isReady() || WakeUpEvent > 2U) return;
		if (!enAble(false)) return;
		self[XARTReg::CR3].maset(USART_CR3_WUS_Pos, 2, WakeUpEvent ? WakeUpEvent + 1 : 0);
		if (WakeUpEvent == 0U) {
			self[XARTReg::CR2].setof(USART_CR2_ADDM7_Pos, AddressLength >= 7);
			self[XARTReg::CR2].maset(USART_CR2_ADD_Pos, 8, AddressLength >= 7 ? Address & 0x7FU : Address & 0x0FU);
		}
		enAble(true);
	}

}
#endif

#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
namespace uni {

	// AKA HAL_HalfDuplex_EnableTransmitter: clear TE+RE, set TE (switch to TX direction in half-duplex)
	void UART_t::enableTransmitter() {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		USART_CR1_TE(self) = false;
		USART_CR1_RE(self) = false;
		USART_CR1_TE(self) = true;
	}

	// AKA HAL_HalfDuplex_EnableReceiver: clear TE+RE, set RE (switch to RX direction in half-duplex)
	void UART_t::enableReceiver() {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		USART_CR1_TE(self) = false;
		USART_CR1_RE(self) = false;
		USART_CR1_RE(self) = true;
	}

	// AKA HAL_LIN_SendBreak: trigger LIN break character via USART_RQR.SBKRQ
	bool UART_t::LIN_SendBreak() {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return false;
		#else
		if (!getAddress() || !isAble()) return false;
		#endif
		// Write to RQR register to request break transmission
		self[XARTReg::RQR] = USART_RQR_SBKRQ;
		return true;
	}

	// AKA HAL_MultiProcessor_EnableMuteMode / DisableMuteMode: set/clear CR1.MME
	void UART_t::MultiProcessor_EnableMuteMode(bool ena) {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		if (ena)
			self[XARTReg::CR1] |= USART_CR1_MME;
		else
			self[XARTReg::CR1] &= ~USART_CR1_MME;
	}

	// AKA HAL_MultiProcessor_EnterMuteMode: request entering mute mode via RQR.MMRQ
	// Once MME is set, a mute-mode request is sent to the receiver to enter mute mode.
	void UART_t::MultiProcessor_EnterMuteMode() {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		// Write to RQR register to request mute mode entry
		self[XARTReg::RQR] = USART_RQR_MMRQ;
	}

	void UART_t::setAddressLength(stduint AddressLength) {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		enAble(false);
		if (AddressLength >= 7)
			self[XARTReg::CR2] |= USART_CR2_ADDM7;
		else
			self[XARTReg::CR2] &= ~USART_CR2_ADDM7;
		enAble(true);
	}

	// AKA HAL_UARTEx_EnableStopMode / DisableStopMode: set/clear CR1.UESM
	void UART_t::EnableStopMode(bool ena) {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return;
		#else
		if (!getAddress() || !isAble()) return;
		#endif
		if (ena)
			self[XARTReg::CR1] |= USART_CR1_UESM;
		else
			self[XARTReg::CR1] &= ~USART_CR1_UESM;
	}

}
#endif
