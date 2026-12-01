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

	bool UART_t::setMode(stduint _baudrate) {
		baudrate = _baudrate;
		DCB dcb = { 0 };
		pHandle = CreateFileA(portname.reference(),
			GENERIC_READ | GENERIC_WRITE,
			nil,// not-shared
			NULL,// default security attributes
			OPEN_EXISTING,// open existing file
			sync ? 0 : FILE_FLAG_OVERLAPPED,
			NULL);// default template file
		state = pHandle != (HANDLE)None;
		asserv(state) = SetupComm(pHandle, 1024, 1024);
		dcb.DCBlength = sizeof(dcb);
		dcb.BaudRate = baudrate;
		dcb.ByteSize = databits;
		dcb.Parity = stduint(parity);
		dcb.StopBits = stduint(stopbits);
		asserv(state) = SetCommState(pHandle, &dcb);
		if (!state) return state;
		// AllTotal = XTTMultiplier * numsof_rw + XTTConstant (ms)
		COMMTIMEOUTS TimeOuts;
		TimeOuts.ReadIntervalTimeout = 1000;
		TimeOuts.ReadTotalTimeoutMultiplier = 500;
		TimeOuts.ReadTotalTimeoutConstant = 5000;
		TimeOuts.WriteTotalTimeoutMultiplier = 500;
		TimeOuts.WriteTotalTimeoutConstant = 2000;
		SetCommTimeouts(pHandle, &TimeOuts);
		PurgeComm(pHandle, PURGE_TXCLEAR | PURGE_RXCLEAR);// Clear Buffer
		return state;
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

	_WEAK bool UART_t::setMode(stduint _baudrate) {
		baudrate = _baudrate;
		int fd = open(portname.reference(), O_RDWR | O_NOCTTY);
		state = fd != -1;
		struct termios tty = { 0 };
		if (!state) return state;
		else tcgetattr(fd, &tty) == 0;
		if (!state) {
			close(fd);
			return state;
		}
		cfsetispeed(&tty, baudrate);
		cfsetospeed(&tty, baudrate);
		tty.c_cflag &= ~PARENB; // _TEMP no-parity
		tty.c_cflag &= ~CSTOPB; // _TEMP 1 stop bit
		tty.c_cflag &= ~CSIZE; // _TEMP clear data size
		tty.c_cflag |= CS8; // _TEMP 8 data bits
		tty.c_cflag &= ~CRTSCTS; // _TEMP no flow control
		tty.c_cflag |= CREAD | CLOCAL; // enable receiver and set local mode
		tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG); // raw input
		tty.c_iflag &= ~(IXON | IXOFF | IXANY); // disable software flow control
		tty.c_oflag &= ~OPOST; // raw output
		tty.c_cc[VMIN] = 1; // read a char
		tty.c_cc[VTIME] = 0; // no timeout
		state = tcsetattr(fd, TCSANOW, &tty) == 0;
		if (!state) {
			close(fd);
		}
		else tcflush(fd, TCIFLUSH);
		pHandle = fd;
		return state;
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

	bool UART_t::setMode(stduint _baudrate) {
		baudrate = _baudrate;
		self[XARTReg::IER] = 0x00;// disable interrupts
		// Setting baud rate
		// Some registers have same address. To change what the base address points to,  open the "divisor latch" by writing 1 into the Divisor Latch Access Bit (DLAB), which is bit index 7 of the Line Control Register (LCR).
		//{TEMP} use 38.4K when 1.8432 MHZ crystal (0x0003)
		self[XARTReg::LCR] |= _IMM1S(7);
		self[XARTReg::DLL] = 0x03;// Low
		self[XARTReg::DLM] = 0x00;// Hig
		// Setting the asynchronous data communication format
		//{TEMP} 8 bits word-length, stop bits：1 bit when word length is 8 bits, no parity, no break control, disabled baud latch
		self[XARTReg::LCR] = 3;
		return true;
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
// bi: 8 or 16
//:not check detailedly for F1
inline static stduint UART_DIV_SAMPLING(stduint _PCLK_, stduint _BAUD_, byte bi) {
	bi >>= 2;// div-by 4
	return (_PCLK_ * 25U) / (bi * _BAUD_);
}
inline static stduint UART_DIVMANT_SAMPLING(stduint _PCLK_, stduint _BAUD_, byte bi) {
	return (UART_DIV_SAMPLING(_PCLK_, _BAUD_, bi) / 100U);
}
inline static stduint UART_DIVFRAQ_SAMPLING(stduint _PCLK_, stduint _BAUD_, byte bi) {
	return (((UART_DIV_SAMPLING(_PCLK_, _BAUD_, bi) - (UART_DIVMANT_SAMPLING(_PCLK_, _BAUD_, bi) * 100U)) * bi + 50U) / 100U);
}
// 16: UART BRR = mantissa + overflow + fraction = (UART DIVMANT << 4) + (UART DIVFRAQ & 0xF0) + (UART DIVFRAQ & 0x0FU)
//  8: UART BRR = mantissa + overflow + fraction = (UART DIVMANT << 4) + ((UART DIVFRAQ & 0xF8) << 1) + (UART DIVFRAQ & 0x07U)
inline static stduint UART_BRR_SAMPLING(stduint _PCLK_, stduint _BAUD_, byte bi) {
	if (bi == 16)
		return (((UART_DIVMANT_SAMPLING(_PCLK_, _BAUD_, 16) << 4U) + (UART_DIVFRAQ_SAMPLING(_PCLK_, _BAUD_, 16) & 0xF0U)) + (UART_DIVFRAQ_SAMPLING(_PCLK_, _BAUD_, 16) & 0x0FU));
	else if (bi == 8)
		return (((UART_DIVMANT_SAMPLING(_PCLK_, _BAUD_, 8) << 4U) + ((UART_DIVFRAQ_SAMPLING(_PCLK_, _BAUD_, 8) & 0xF8U) << 1U)) + (UART_DIVFRAQ_SAMPLING(_PCLK_, _BAUD_, 8) & 0x07U));
	return 0;
}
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

	static void setMode_initGPIO(byte XART_ID);
	//aka HAL_UART_Init
	bool UART_t::setMode(stduint band_rate) {
		using namespace XARTReg;
		{
			//{TODO} busy flag
			if (!enClock()) return false;
			if (auto_setmode_apio && _TEMP XART_ID == 1) setMode_initGPIO(XART_ID);// HAL_UART_MspInit
			enAble(false);
			//aka UART_SetConfig(UART_HandleTypeDef *huart)
			{
				self[CR2] &= ~_IMM(0x3 << 12);// set zero, aka UartHandle.Init.StopBits = UART_STOPBITS_1;
				if (stopbit == UARTStopBit::Two)
					self[CR2] |= _IMM(0x2 << 12);
				else if (stopbit == UARTStopBit::OneHalf)
					self[CR2] |= _IMM(0x3 << 12);
				self[CR1] &= ~_IMM(0x3 << 9);// aka UartHandle.Init.Parity = UART_PARITY_NONE; (USART_CR1_PCE and USART_CR1_PS)
				if (check != UARTCheck::None) {
					self[CR1].setof(10);
					self[CR1].setof(9, check == UARTCheck::Odd);
				}
				self[CR1].setof(12, databits == 9);// aka UartHandle.Init.WordLength = UART_WORDLENGTH_8B/9B; (USART_CR1_M)
				self[CR1] |= 0xC;//aka UartHandle.Init.Mode = UART_MODE_TX_RX; (USART_CR1_TE | USART_CR1_RE)
				self[CR1].rstof(15);// (USART_CR1_OVER8)
				self[CR3] &= ~_IMM(0x3 << 8);//aka UartHandle.Init.HwFlowCtl = UART_HWCONTROL_NONE; (USART_CR3_RTSE | USART_CR3_CTSE)
				// : byte over_sampling = _TEMP 16;// or 8
				stduint freq = XART_ID == 1 || XART_ID == 6 ? RCC.getFrequencyPCLK2() : RCC.getFrequencyPCLK1();
				self.baudrate = band_rate;
				self[BRR] = UART_BRR_SAMPLING(freq, band_rate, 16);
			}
			// In asynchronous mode, the following bits must be kept cleared:
			// - LINEN and CLKEN bits in the USART_CR2 register,
			// - SCEN, HDSEL and IREN  bits in the USART_CR3 register.
			self[CR2].rstof(_USART_CR2_POSI_CLKEN);
			self[CR2].rstof(_USART_CR2_POSI_LINEN);
			self[CR3].rstof(_USART_CR3_POSI_IREN);
			self[CR3].rstof(_USART_CR3_POSI_HDSEL);
			self[CR3].rstof(_USART_CR3_POSI_SCEN);
			enAble(true);
		}
		return true;
	}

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

#if 0

#elif defined(_MCU_STM32F1x)

namespace uni {
	static void setMode_initGPIO(byte XART_ID) {
		GPIOA[9].setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Atmost_50MHz);// Tx
		GPIOA[9].setPull(true);
		GPIOA[10].setMode(GPIOMode::IN_Floating);// Rx
	}
}

#elif defined(_MCU_STM32F4x)

namespace uni {

	//{ONLY}  F407 & F417
	static byte GPINs_AFs_XARTx[1 + 6] = { nil,
		7,7,7, 8,8,8
	};

	static void setMode_initGPIO(byte XART_ID) {
		GPIOA[9].setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Veryhigh);// Tx
		GPIOA[9].setPull(true);
		GPIOA[10].setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Veryhigh);// Rx
		GPIOA[10].setPull(true);
		(void)"GPIO Config for AUF regs"; {
			byte GPIO_AF7_USART1 = 0x07;
			GPIOA[ 9]._set_alternate(GPINs_AFs_XARTx[XART_ID]);
			GPIOA[10]._set_alternate(GPINs_AFs_XARTx[XART_ID]);
		}
	}





}

#endif

#if defined(_MPU_STM32MP13)

#include "../../../inc/c/driver/interrupt/GIC.h"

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

	static stduint xart_mask(stduint databits, UARTCheck parity) {
		const bool parity_enable = parity != UARTCheck::None;
		if (databits == 9) return parity_enable ? 0xFF : 0x1FF;
		if (databits == 7) return parity_enable ? 0x3F : 0x7F;
		return parity_enable ? 0x7F : 0xFF;
	}
	static stduint xart_mp13_apbDiv(RCCReg::RCCReg reg) {
		stduint div = RCC[reg].masof(0, 3);
		return div <= 4 ? (_IMM1 << div) : 0;
	}
	static stduint xart_mp13_getPCLK(byte xart_id) {
		using namespace RCCReg;
		RCCReg::RCCReg reg;
		switch (xart_id) {
		case 1:
		case 2:
			reg = APB6DIVR;
			break;
		case 6:
			reg = APB2DIVR;
			break;
		case 3:
		case 4:
		case 5:
		case 7:
		case 8:
			reg = APB1DIVR;
			break;
		default:
			return 0;
		}
		stduint div = xart_mp13_apbDiv(reg);
		return div ? RCC.Sysclock.getCoreFrequency() / div : 0;
	}
	static stduint xart_divSampling16(stduint pclk, stduint baud, stduint prescaler = 1) {
		return baud ? (((pclk / prescaler) + (baud / 2)) / baud) : 0;
	}
	static bool xart_mp13_setClock(byte xart_id, bool ena) {
		using namespace RCCReg;
		RCCReg::RCCReg reg = ena ? MP_APB1ENSETR : MP_APB1ENCLRR;
		byte bit = 0;
		switch (xart_id) {
		case 1: reg = ena ? MP_APB6ENSETR : MP_APB6ENCLRR; bit = 0; break;
		case 2: reg = ena ? MP_APB6ENSETR : MP_APB6ENCLRR; bit = 1; break;
		case 3: bit = 15; break;
		case 4: bit = 16; break;
		case 5: bit = 17; break;
		case 6: reg = ena ? MP_APB2ENSETR : MP_APB2ENCLRR; bit = 13; break;
		case 7: bit = 18; break;
		case 8: bit = 19; break;
		default: return false;
		}
		RCC[reg] = _IMM1S(bit);
		return true;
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
		return int(self[XARTReg::RDR] & xart_mask(databits, check));
	}
	int UART_t::out(const char* str, stduint len) {
		for0(i, len) {
			while (!self[XARTReg::ISR].bitof(7));// TXE_TXFNF
			self[XARTReg::TDR] = uint8(str[i]);
		}
		return len;
	}
	bool UART_t::operator<< (stduint dat) {
		while (!self[XARTReg::ISR].bitof(7));// TXE_TXFNF
		self[XARTReg::TDR] = dat & xart_mask(databits, check);
		return true;
	}
	bool UART_t::setMode(stduint band_rate) {
		if (!band_rate || !enClock()) return false;
		stduint pclk = xart_mp13_getPCLK(XART_ID);
		if (!pclk) return false;
		enAble(false);
		self[XARTReg::CR1] = 0;
		self[XARTReg::CR2] = 0;
		self[XARTReg::CR3] = 0;
		stduint usartdiv = xart_divSampling16(pclk, band_rate);
		if (usartdiv < 0x10 || usartdiv > 0xFFFF) return false;
		self[XARTReg::BRR] = uint16(usartdiv);
		self[XARTReg::CR1].setof(3);// TE
		self[XARTReg::CR1].setof(2);// RE
		self[XARTReg::CR1].setof(12, databits == 9);// M0
		self[XARTReg::CR1].setof(28, databits == 7);// M1
		if (check != UARTCheck::None) {
			self[XARTReg::CR1].setof(10);// PCE
			self[XARTReg::CR1].setof(9, check == UARTCheck::Odd);
		}
		if (stopbit == UARTStopBit::Two)
			self[XARTReg::CR2] |= _IMM(0x2 << 12);
		else if (stopbit == UARTStopBit::OneHalf)
			self[XARTReg::CR2] |= _IMM(0x3 << 12);
		if (!enAble(true)) return false;
		self.baudrate = band_rate;
		return true;
	}
	bool UART_t::enAble(bool ena) {
		self[XARTReg::CR1].setof(0, ena);
		return self[XARTReg::CR1].bitof(0) == ena;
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
	// AKA USART_TEACK_REACK_TIMEOUT
	static constexpr uint32 XART_TEACK_REACK_TIMEOUT = 1000U;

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
	static bool xart_parityEnable(XARTParity_E parity) {
		return parity != XARTParity_E::None;
	}
	static stduint xart_mask(WordLength_E wordlen, bool parity_enable) {
		switch (wordlen) {
		case WordLength_E::Bits7:
			return parity_enable ? 0x3F : 0x7F;
		case WordLength_E::Bits8:
			return parity_enable ? 0x7F : 0xFF;
		case WordLength_E::Bits9:
			return parity_enable ? 0xFF : 0x1FF;
		default:
			return 0;
		}
	}
	static stduint xart_rxUnit(WordLength_E wordlen, bool parity_enable) {
		return (wordlen == WordLength_E::Bits9 && !parity_enable) ? 2 : 1;
	}
	static WordLength_E xart_wordLengthFromDataBits(stduint bits) {
		switch (bits) {
		case 7:
			return WordLength_E::Bits7;
		case 9:
			return WordLength_E::Bits9;
		default:
			return WordLength_E::Bits8;
		}
	}
	static XARTParity_E xart_parityFromCheck(UARTCheck val) {
		switch (val) {
		case UARTCheck::Odd:
			return XARTParity_E::Odd;
		case UARTCheck::Even:
			return XARTParity_E::Even;
		default:
			return XARTParity_E::None;
		}
	}
	static XARTStopBits_E xart_stopBitsFromStopBit(UARTStopBit val) {
		switch (val) {
		case UARTStopBit::Half:
			return XARTStopBits_E::Half;
		case UARTStopBit::Two:
			return XARTStopBits_E::Two;
		case UARTStopBit::OneHalf:
			return XARTStopBits_E::OneHalf;
		default:
			return XARTStopBits_E::One;
		}
	}
	static void xart_setHwFlow(Reference& cr3, XARTHwFlowCtl_E hwflow) {
		USART_CR3_RTSE_REF(cr3) = _IMM(hwflow) & 1;
		USART_CR3_CTSE_REF(cr3) = (_IMM(hwflow) >> 1) & 1;
	}
	static void xart_setFIFOThresholds(Reference& cr3, XARTFIFOThreshold_E tx, XARTFIFOThreshold_E rx) {
		USART_CR3_RXFTCFG_REF(cr3) = _IMM(rx);
		USART_CR3_TXFTCFG_REF(cr3) = _IMM(tx);
	}

	static byte GPINs_AFs_XARTx[8] = {
		7,7,7, 8,8, 7,7,8
	};

	stduint UART_t::getAddress() const {
		if (XART_ID == 9) return xart_hasExtraInstances() ? D2_APB2PERIPH_BASE + 0x1800 : nil;
		if (XART_ID == 10) return xart_hasExtraInstances() ? D2_APB2PERIPH_BASE + 0x1C00 : nil;
		return Ranglin(XART_ID, 1, XART.Count()) ? xart_addr[XART_ID - 1] : nil;
	}

	Reference UART_t::operator[](XARTReg::USARTReg idx) const { return getAddress() + _IMM(idx); }
	Reference_T<uint16> UART_t::operator[](XARTReg::USARTReg16 idx) const { return getAddress() + _IMM(idx); }
	static bool setMode_initGPIO(byte xart_id) {
		if (!Ranglin(xart_id, 1, 8)) return false;
		xart_id--;
		static GPIN* RPins[8] _TODO{
			&GPIOA[10], &GPIOD[6], &GPIOB[11], &GPIOC[11],
			&GPIOD[2], &GPIOC[7], &GPIOE[7], &GPIOE[0],
		};
		static GPIN* TPins[8] _TODO {
			&GPIOA[9], &GPIOD[5], &GPIOB[10], &GPIOC[10],
			&GPIOC[12], &GPIOC[6], &GPIOE[8], &GPIOE[1],
		};
		if (!RPins[xart_id] || !TPins[xart_id]) return false;
		RPins[xart_id]->setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Veryhigh).setPull(true);// Rx
		RPins[xart_id]->_set_alternate(GPINs_AFs_XARTx[xart_id]);
		TPins[xart_id]->setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Veryhigh).setPull(true);// Tx
		TPins[xart_id]->_set_alternate(GPINs_AFs_XARTx[xart_id]);
		return true;
	}
	static bool setMode_initSyncGPIO(byte xart_id) {
		if (!Ranglin(xart_id, 1, 8) || !XART.isSync(xart_id)) return false;
		xart_id--;
		static GPIN* CKPins[8] _TODO{
			&GPIOA[8], &GPIOD[7], &GPIOB[12], nullptr,
			nullptr, &GPIOC[8], nullptr, nullptr,
		};
		static byte CKAFs[8] _TODO{
			7, 7, 8, 0, 0, 7, 0, 0
		};
		if (!CKPins[xart_id]) return false;
		CKPins[xart_id]->setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Veryhigh).setPull(true);
		CKPins[xart_id]->_set_alternate(CKAFs[xart_id]);
		return true;
	}

	// ----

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

	// H7 DMAMUX1 request line IDs for UART/USART (see stm32h7xx_hal_dma.h DMA_REQUEST_*)
	static stduint xart_dmaRequestID(byte xart_id, bool is_tx) {
		static const stduint req_tbl[2][8] = {
			{ 41, 43, 45, 63, 65, 71, 79, 81 }, // RX
			{ 42, 44, 46, 64, 66, 72, 80, 82 }  // TX
		};
		if (xart_id == 9 && xart_hasExtraInstances()) return is_tx ? 117 : 116; // DMAMUX1 UART9 TX/RX.
		if (xart_id == 10 && xart_hasExtraInstances()) return is_tx ? 119 : 118; // DMAMUX1 USART10 TX/RX.
		if (!Ranglin(xart_id, 1, 8)) return 0;
		return req_tbl[is_tx ? 1 : 0][xart_id - 1];
	}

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
	UART_t& UART_t::setDataBits(stduint bits) {
		wordlen = xart_wordLengthFromDataBits(bits);
		return self;
	}
	UARTCheck UART_t::getCheck() const {
		switch (parity) {
		case XARTParity_E::Odd: return UARTCheck::Odd;
		case XARTParity_E::Even: return UARTCheck::Even;
		default: return UARTCheck::None;
		}
	}
	UART_t& UART_t::setCheck(UARTCheck val) {
		parity = xart_parityFromCheck(val);
		return self;
	}
	stduint UART_t::getStopHalfBits() const {
		switch (stopbits) {
		case UARTStopBit::Half: return 1;
		case UARTStopBit::One: return 2;
		case UARTStopBit::OneHalf: return 3;
		case UARTStopBit::Two: return 4;
		default: return 0;
		}
	}
	UART_t& UART_t::setStopBit(UARTStopBit val) {
		stopbits = val;
		return self;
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

	// ----

	#undef D3PCLK1
	#define UART_DIV_SAMPLING8(__PCLK__, __BAUD__, __PRESCALER__)   (((((__PCLK__)/uart_prescalers[(__PRESCALER__)])*2) + ((__BAUD__)/2)) / (__BAUD__))
	#define UART_DIV_SAMPLING16(__PCLK__, __BAUD__, __PRESCALER__)  ((((__PCLK__)/uart_prescalers[(__PRESCALER__)]) + ((__BAUD__)/2)) / (__BAUD__))
	static const uint16 uart_prescalers[] {
		1, 2, 4, 6, 8, 10, 12, 16, 32, 64, 128, 256
	};

	// HAL_UART_Init / UART_SetConfig reference:
	// - UART_InitTypeDef: WordLength, StopBits, Parity, Mode, HwFlowCtl, OverSampling, OneBitSampling, FIFOMode.
	// - USART_InitTypeDef sync-only fields: CLKPolarity, CLKPhase, CLKLastBit.
	// - UART clock prescaler is encoded by PRESC according to uart_prescalers[presval].
	// - UART BRR must be computed from the selected kernel clock source and the prescaler.
	// - LPUART is intentionally not handled here.
	// - AdvancedInit / UART_AdvFeatureConfig is still TODO.
	bool UART_t::setMode(stduint band_rate) {
		if (!getAddress() || getModeOwner()) return false;
		bool mode_tx = true;
		bool mode_rx = true;
		stduint presval = 0;
		uint16 usartdiv = 0;

		if (!enClock()) return false;
		if (auto_setmode_apio && !setMode_initGPIO(XART_ID)) {
			enClock(false);
			return false;
		}
		enAble(false);
		{
			Reflocal(cr1) = self[XARTReg::CR1];
			cr1 = (cr1 & ~_IMM(USART_CR1_M)) | _IMM(wordlen);
			cr1 &= ~_IMM(USART_CR1_PCE | USART_CR1_PS);
			cr1 |= _IMM(parity);
			USART_CR1_TE_REF(cr1) = mode_tx;
			USART_CR1_RE_REF(cr1) = mode_rx;
			USART_CR1_OVER8_REF(cr1) = oversampling8;
			USART_CR1_FIFOEN_REF(cr1) = fifo_mode;
			self[XARTReg::CR1] = cr1;

			USART_CR2_STOP(self) = _IMM(xart_stopBitsFromStopBit(stopbits)) >> 12;
			self[XARTReg::CR2] &= ~(USART_CR2_LINEN | USART_CR2_CLKEN);

			Reflocal(cr3) = 0;
			xart_setHwFlow(cr3, hwflow);
			USART_CR3_ONEBIT_REF(cr3) = onebit_sampling;
			if (fifo_mode) {
				xart_setFIFOThresholds(cr3, tx_fifo_threshold, rx_fifo_threshold);
			}
			self[XARTReg::CR3] = cr3;

			USART_PRESC_PRESCALER(self) = presval;
			switch (xart_getClockSource(XART_ID)) {
			case UART_CLKSRC::DxPCLKx:
				if (Ranglin(XART_ID, 2, 4) || Ranglin(XART_ID, 7, 2)) {
					if (oversampling8)
						usartdiv = UART_DIV_SAMPLING8(RCC.getFrequencyPCLK1(), band_rate, presval);
					else
						self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.getFrequencyPCLK1(), band_rate, presval);
				}
				else if (XART_ID == 1 || XART_ID == 6 || XART_ID == 9 || XART_ID == 10) {
					if (oversampling8)
						usartdiv = UART_DIV_SAMPLING8(RCC.getFrequencyPCLK2(), band_rate, presval);
					else
						self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.getFrequencyPCLK2(), band_rate, presval);
				}
				break;
			case UART_CLKSRC::PLL2:
				if (oversampling8)
					usartdiv = UART_DIV_SAMPLING8(RCC.PLL2.getFrequencyQ(), band_rate, presval);
				else
					self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.PLL2.getFrequencyQ(), band_rate, presval);
				break;
			case UART_CLKSRC::PLL3:
				if (oversampling8)
					usartdiv = UART_DIV_SAMPLING8(RCC.PLL3.getFrequencyQ(), band_rate, presval);
				else
					self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.PLL3.getFrequencyQ(), band_rate, presval);
				break;
			case UART_CLKSRC::HSI:
				if (oversampling8)
					usartdiv = UART_DIV_SAMPLING8(RCC.HSI.getFrequency_ToCore(), band_rate, presval);
				else
					self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.HSI.getFrequency_ToCore(), band_rate, presval);
				break;
			case UART_CLKSRC::CSI:
				if (oversampling8)
					usartdiv = UART_DIV_SAMPLING8(RCC.CSI.getFrequency(), band_rate, presval);
				else
					self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.CSI.getFrequency(), band_rate, presval);
				break;
			case UART_CLKSRC::LSE:
				if (oversampling8)
					usartdiv = UART_DIV_SAMPLING8(RCC.LSE.getFrequency(), band_rate, presval);
				else
					self[XARTReg::BRR] = (uint16)UART_DIV_SAMPLING16(RCC.LSE.getFrequency(), band_rate, presval);
				break;
			default:
				enClock(false);
				return false;
			}
			if (oversampling8) {
				uint16 brrtemp = usartdiv & 0xFFF0U;
				brrtemp |= (uint16)((usartdiv & 0x000FU) >> 1U);
				self[XARTReg::BRR] = brrtemp;
			}
		}
		/* In asynchronous mode, the following bits must be kept cleared:
		- LINEN and CLKEN bits in the USART_CR2 register,
		- SCEN, HDSEL and IREN  bits in the USART_CR3 register. */
		enAble(true);
		/* TEACK and/or REACK to check before moving huart->gState and huart->RxState to Ready */
		if _IMM(USART_CR1_TE(self)) {
			uint64 tickstart = SysTick::getTick();
			while (!_IMM(USART_ISR_TEACK(self))) {
				if ((SysTick::getTick() - tickstart) > XART_TEACK_REACK_TIMEOUT) return false;
			}
		}
		if _IMM(USART_CR1_RE(self)) {
			uint64 tickstart = SysTick::getTick();
			while (!_IMM(USART_ISR_REACK(self))) {
				if ((SysTick::getTick() - tickstart) > XART_TEACK_REACK_TIMEOUT) return false;
			}
		}
		// AKA UART_MASK_COMPUTATION
		mask = xart_mask(wordlen, xart_parityEnable(parity));
		self.baudrate = band_rate;
		return mask != 0;
	}

	// HAL USART synchronous mode reference:
	// - enables CLKEN and configures CPOL/CPHA/LBCL on CR2.
	// - clears LINEN and the smartcard/half-duplex/IrDA async-incompatible CR3 bits.
	// - BRR computation still follows UART_SetConfig clock-source handling.
	bool USART_t::setModeSync(stduint band_rate, bool clock_polarity, bool clock_phase, bool lastbit_ena, bool slave_ena) {
		if (!getAddress() || getModeOwner()) return false;
		if (!enClock()) return false;
		if (auto_setmode_apio && (!setMode_initGPIO(XART_ID) || !setMode_initSyncGPIO(XART_ID))) {
			enClock(false);
			return false;
		}
		enAble(false);

		bool mode_tx = true;
		bool mode_rx = true;
		stduint presval = 0;
		uint16 usartdiv = 0;
		uint16 brrtemp = 0;
		const bool parity_enable = xart_parityEnable(parity);

		Reflocal(cr1) = self[XARTReg::CR1];
		cr1 &= ~_IMM(USART_CR1_M | USART_CR1_PCE | USART_CR1_PS);
		cr1 |= _IMM(wordlen) | _IMM(parity);
		USART_CR1_TE_REF(cr1) = mode_tx;
		USART_CR1_RE_REF(cr1) = mode_rx;
		USART_CR1_OVER8_REF(cr1) = true;
		USART_CR1_FIFOEN_REF(cr1) = fifo_mode;
		self[XARTReg::CR1] = cr1;

		Reflocal(cr2) = self[XARTReg::CR2];
		cr2 &= ~_IMM(USART_CR2_CPHA | USART_CR2_CPOL | USART_CR2_DIS_NSS |
			USART_CR2_CLKEN | USART_CR2_LBCL | (0x3U << 12) | USART_CR2_SLVEN | USART_CR2_LINEN);
		cr2 |= USART_CR2_CLKEN | _IMM(xart_stopBitsFromStopBit(stopbits));
		if (clock_polarity) cr2 |= USART_CR2_CPOL;
		if (clock_phase) cr2 |= USART_CR2_CPHA;
		if (lastbit_ena) cr2 |= USART_CR2_LBCL;
		if (slave_ena) cr2 |= USART_CR2_SLVEN;
		self[XARTReg::CR2] = cr2;

		self[XARTReg::CR3] &= ~_IMM((0x7U << 25) | (0x7U << 29) |
			USART_CR3_SCEN | USART_CR3_HDSEL | USART_CR3_IREN);
		if (fifo_mode) {
			Reflocal(cr3) = self[XARTReg::CR3];
			xart_setFIFOThresholds(cr3, tx_fifo_threshold, rx_fifo_threshold);
			self[XARTReg::CR3] = cr3;
		}
		USART_PRESC_PRESCALER(self) = presval;

		switch (getClockSource()) {
		case UART_CLKSRC::DxPCLKx:
			if (Ranglin(XART_ID, 2, 4) || Ranglin(XART_ID, 7, 2))
				usartdiv = UART_DIV_SAMPLING8(RCC.getFrequencyPCLK1(), band_rate, presval);
			else if (XART_ID == 1 || XART_ID == 6 || XART_ID == 9 || XART_ID == 10)
				usartdiv = UART_DIV_SAMPLING8(RCC.getFrequencyPCLK2(), band_rate, presval);
			else
				return false;
			break;
		case UART_CLKSRC::PLL2:
			usartdiv = UART_DIV_SAMPLING8(RCC.PLL2.getFrequencyQ(), band_rate, presval);
			break;
		case UART_CLKSRC::PLL3:
			usartdiv = UART_DIV_SAMPLING8(RCC.PLL3.getFrequencyQ(), band_rate, presval);
			break;
		case UART_CLKSRC::HSI:
			usartdiv = UART_DIV_SAMPLING8(RCC.HSI.getFrequency_ToCore(), band_rate, presval);
			break;
		case UART_CLKSRC::CSI:
			usartdiv = UART_DIV_SAMPLING8(RCC.CSI.getFrequency(), band_rate, presval);
			break;
		case UART_CLKSRC::LSE:
			usartdiv = UART_DIV_SAMPLING8(RCC.LSE.getFrequency(), band_rate, presval);
			break;
		default:
			return false;
		}
		brrtemp = usartdiv & 0xFFF0U;
		brrtemp |= (uint16)((usartdiv & 0x000FU) >> 1U);
		self[XARTReg::BRR] = brrtemp;

		enAble(true);
		/* TEACK and/or REACK to check before moving huart->gState and huart->RxState to Ready */
		if _IMM(USART_CR1_TE(self)) {
			uint64 tickstart = SysTick::getTick();
			while (!_IMM(USART_ISR_TEACK(self))) {
				if ((SysTick::getTick() - tickstart) > XART_TEACK_REACK_TIMEOUT) return false;
			}
		}
		if _IMM(USART_CR1_RE(self)) {
			uint64 tickstart = SysTick::getTick();
			while (!_IMM(USART_ISR_REACK(self))) {
				if ((SysTick::getTick() - tickstart) > XART_TEACK_REACK_TIMEOUT) return false;
			}
		}
		// AKA UART_MASK_COMPUTATION
		mask = xart_mask(wordlen, parity_enable);
		self.baudrate = band_rate;
		return mask != 0;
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

	// AKA HAL_UART_DeInit / HAL_USART_DeInit
	bool UART_t::canMode() {
		if (!getAddress() || getModeOwner()) return false;
		enAble(false);
		self[XARTReg::CR1] = 0x0U;
		self[XARTReg::CR2] = 0x0U;
		self[XARTReg::CR3] = 0x0U;
		rx_buffer = { 0, 0 };
		tx_buffer = { 0, 0 };
		error = NULL;
		rx_pointer = 0;
		tx_pointer = 0;
		hdmatx = nullptr;
		hdmarx = nullptr;
		lock_r = false;
		lock_t = false;
		wordlen = WordLength_E::Bits8;
		parity = XARTParity_E::None;
		stopbits = UARTStopBit::One;
		hwflow = XARTHwFlowCtl_E::None;
		tx_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		rx_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		oversampling8 = false;
		onebit_sampling = false;
		fifo_mode = false;
		mask = 0xFF;
		return true;
	}

	bool USART_t::canMode() {
		if (!getAddress() || getModeOwner()) return false;
		if (!UART_t::canMode()) return false;
		status = ERR_UART_NONE;
		return true;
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

	// AKA HAL_HalfDuplex_Init: configure HDSEL mode
	bool UART_t::setModeHalfDuplex() {
		if (!getAddress() || getModeOwner()) return false;
		if (!enClock()) return false;
		// Asynchronous half-duplex: clear LINEN, CLKEN, SCEN, IREN; set HDSEL
		self[XARTReg::CR2] &= ~(USART_CR2_LINEN | USART_CR2_CLKEN);
		self[XARTReg::CR3] &= ~(USART_CR3_IREN | USART_CR3_SCEN);
		self[XARTReg::CR3] |= USART_CR3_HDSEL;
		// TEACK and REACK must be waited before moving to Ready
		return enAble(true);
	}

	// AKA HAL_HalfDuplex_EnableTransmitter: clear TE+RE, set TE (switch to TX direction in half-duplex)
	void UART_t::enableTransmitter() {
		if (!getAddress() || getModeOwner()) return;
		USART_CR1_TE(self) = false;
		USART_CR1_RE(self) = false;
		USART_CR1_TE(self) = true;
	}

	// AKA HAL_HalfDuplex_EnableReceiver: clear TE+RE, set RE (switch to RX direction in half-duplex)
	void UART_t::enableReceiver() {
		if (!getAddress() || getModeOwner()) return;
		USART_CR1_TE(self) = false;
		USART_CR1_RE(self) = false;
		USART_CR1_RE(self) = true;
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

	// AKA HAL_LIN_Init / HAL_MultiProcessor_Init
	// Extended-mode init: calls base setMode(band_rate) then applies LIN or MultiProcessor register configuration
	bool UART_t::setMode(stduint band_rate, XartModeEx mode) {
		if (!getAddress() || getModeOwner()) return false;
		// LIN mode only supports 8-bit word length and 16x oversampling
		if (mode == XartModeEx::LIN) {
			if (oversampling8 || wordlen != WordLength_E::Bits8) return false;
		}
		// Run base async init first (baud rate, word length, parity, stop bits, etc.)
		if (!setMode(band_rate)) return false;
		enAble(false);

		switch (mode) {
		case XartModeEx::LIN:
			// LIN mode: clear CLKEN, HDSEL, IREN, SCEN; set LINEN
			self[XARTReg::CR2] &= ~USART_CR2_CLKEN;
			self[XARTReg::CR3] &= ~(USART_CR3_HDSEL | USART_CR3_IREN | USART_CR3_SCEN);
			self[XARTReg::CR2] |= USART_CR2_LINEN;
			break;
		case XartModeEx::MultiProcessor:
			// MultiProcessor mode: clear LINEN, CLKEN, SCEN, HDSEL, IREN
			self[XARTReg::CR2] &= ~(USART_CR2_LINEN | USART_CR2_CLKEN);
			self[XARTReg::CR3] &= ~(USART_CR3_SCEN | USART_CR3_HDSEL | USART_CR3_IREN);
			// Set node address and wakeup method (idle-line or address-mark)
			if (mppWakeUp & USART_CR1_WAKE) {
				// Address-mark wakeup: write 4-bit address to CR2.ADD[3:0]
				self[XARTReg::CR2] &= ~USART_CR2_ADD;
				self[XARTReg::CR2] |= (mppAddr & 0x0FU) << 24U;
			}
			self[XARTReg::CR1] &= ~USART_CR1_WAKE;
			self[XARTReg::CR1] |= mppWakeUp;
			break;
		case XartModeEx::RS485:
			// AKA HAL_RS485Ex_Init: enter RS485 driver enable mode
			// DE polarity / assertion / deassertion times are configured through the
			// rs485Polarity / rs485AssertionTime / rs485DeassertionTime fields before calling setMode
			// Enable DEM and set polarity DEP (CR3)
			self[XARTReg::CR3] |= USART_CR3_DEM;
			if (rs485Polarity)
				self[XARTReg::CR3] |= USART_CR3_DEP;
			else
				self[XARTReg::CR3] &= ~USART_CR3_DEP;
			// Set deassertion time DEDT[4:0] and assertion time DEAT[4:0] (CR1)
			self[XARTReg::CR1] &= ~(USART_CR1_DEDT | USART_CR1_DEAT);
			self[XARTReg::CR1] |= ((rs485DeassertionTime << 16U) & USART_CR1_DEDT)
				| ((rs485AssertionTime << 21U) & USART_CR1_DEAT);
			break;
		default:
			break;
		}
		// TEACK and REACK check before moving to Ready
		return enAble(true);
	}

	// AKA HAL_LIN_SendBreak: trigger LIN break character via USART_RQR.SBKRQ
	bool UART_t::LIN_SendBreak() {
		if (!getAddress() || getModeOwner()) return false;
		// Write to RQR register to request break transmission
		self[XARTReg::USARTReg16::RQR] = USART_RQR_SBKRQ;
		return true;
	}

	// AKA HAL_MultiProcessor_EnableMuteMode / DisableMuteMode: set/clear CR1.MME
	void UART_t::MultiProcessor_EnableMuteMode(bool ena) {
		if (!getAddress() || getModeOwner()) return;
		if (ena)
			self[XARTReg::CR1] |= USART_CR1_MME;
		else
			self[XARTReg::CR1] &= ~USART_CR1_MME;
	}

	// AKA HAL_MultiProcessor_EnterMuteMode: request entering mute mode via RQR.MMRQ
	// Once MME is set, a mute-mode request is sent to the receiver to enter mute mode.
	void UART_t::MultiProcessor_EnterMuteMode() {
		if (!getAddress() || getModeOwner()) return;
		// Write to RQR register to request mute mode entry
		self[XARTReg::USARTReg16::RQR] = USART_RQR_MMRQ;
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
	void UART_t::setAddressLength(stduint AddressLength) {
		if (!getAddress() || getModeOwner()) return;
		enAble(false);
		if (AddressLength >= 7)
			self[XARTReg::CR2] |= USART_CR2_ADDM7;
		else
			self[XARTReg::CR2] &= ~USART_CR2_ADDM7;
		enAble(true);
	}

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

	// AKA HAL_UARTEx_EnableStopMode / DisableStopMode: set/clear CR1.UESM
	void UART_t::EnableStopMode(bool ena) {
		if (!getAddress() || getModeOwner()) return;
		if (ena)
			self[XARTReg::CR1] |= USART_CR1_UESM;
		else
			self[XARTReg::CR1] &= ~USART_CR1_UESM;
	}

}

#endif
