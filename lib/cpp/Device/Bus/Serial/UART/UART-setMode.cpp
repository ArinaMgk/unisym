#define _MCU_XART_TEMP
#define _MCU_RCC_TEMP
#include "../../../../../../inc/c/driver/UART.h"
#include "../../../../../../inc/cpp/Device/RCC/RCC"

#ifdef _WinNT
namespace uni {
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
}
#elif defined(_Linux)
namespace uni {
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
}
#elif defined(_MCCA) && ((_MCCA & 0xFF00) == 0x1000) // for QEMUVIRT-RV UART0
namespace uni {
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

#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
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
	static void setMode_initGPIO(byte XART_ID) {
		GPIOA[9].setMode(GPIOMode::OUT_AF_PushPull, GPIOSpeed::Atmost_50MHz);// Tx
		GPIOA[9].setPull(true);
		GPIOA[10].setMode(GPIOMode::IN_Floating);// Rx
	}
	#elif defined(_MCU_STM32F4x)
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
	#endif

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
}
#endif

#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
namespace uni {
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

	UART_t& UART_t::setDataBits(stduint bits) {
		#if defined(_MPU_STM32MP13)
		// Keep an invalid request pending so setMode() can reject it.
		if (!Ranglin(bits, 7, 3)) {
			wordlen = static_cast<WordLength_E>(USART_CR1_M);
			return self;
		}
		#endif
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
		#if defined(_MPU_STM32MP13)
		if (val != UARTCheck::None && val != UARTCheck::Odd && val != UARTCheck::Even) {
			parity = static_cast<XARTParity_E>(USART_CR1_PS);
			return self;
		}
		#endif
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
}
#endif

#if defined(_MPU_STM32MP13)
namespace uni {
	static stduint xart_mp13_apbDiv(RCCReg::RCCReg reg) {
		stduint div = RCC[reg].masof(0, 3);
		return div <= 4 ? (_IMM1 << div) : 0;
	}

	static stduint xart_mp13_getPCLK(byte xart_id) {
		using namespace RCCReg;
		if (xart_id <= 2) {
			const stduint axi_div = RCC[AXIDIVR].masof(0, 3) + 1;
			const stduint apb_div = xart_mp13_apbDiv(APB6DIVR);
			return apb_div ? RCC.AXIS.getFrequency() / axi_div / apb_div : 0;
		}
		const stduint apb_div = xart_mp13_apbDiv(xart_id == 6 ? APB2DIVR : APB1DIVR);
		return apb_div ? RCC.MLAHB.getFrequency() / apb_div : 0;
	}
	static stduint xart_divSampling16(stduint clock_hz, stduint baud) {
		return (uint64(clock_hz) + baud / 2) / baud;
	}

	bool UART_t::setMode(stduint band_rate) {
		if (!band_rate || !getAddress() || !Ranglin(XART_ID, 1, numsof(xart_clocks)) || !isReady()) return false;
		if (!Ranglin(getWordLengthBits(), 7, 3) || !getStopHalfBits()) return false;
		if (parity != XARTParity_E::None && parity != XARTParity_E::Odd && parity != XARTParity_E::Even)
			return false;
		if (_IMM(hwflow) > _IMM(XARTHwFlowCtl_E::RTS_CTS)) return false;
		if (fifo_mode && (_IMM(tx_fifo_threshold) > _IMM(XARTFIFOThreshold_E::_8_8)
			|| _IMM(rx_fifo_threshold) > _IMM(XARTFIFOThreshold_E::_8_8))) return false;

		// USART1/2 have an extra PLL selection and use a different HSE encoding.
		const auto& clock = xart_clocks[XART_ID - 1];
		const auto source = RCC[clock.selector].masof(clock.selector_pos, XART_MP13_CLOCK_SOURCE_WIDTH);
		const bool on_apb6 = XART_ID <= 2;
		stduint clock_hz;
		switch (source) {
		case 0: clock_hz = xart_mp13_getPCLK(XART_ID); break;
		case 1:
			clock_hz = on_apb6
				? (RCC.PLL3.isReady() ? RCC.PLL3.getFrequencyQ() : 0)
				: (RCC.PLL4.isReady() ? RCC.PLL4.getFrequencyQ() : 0);
			break;
		case 2: clock_hz = RCC.HSI.isReady() ? RCC.HSI.getFrequency() : 0; break;
		case 3: clock_hz = RCC.CSI.isReady() ? CSI_VALUE : 0; break;
		case 4:
			clock_hz = on_apb6
				? (RCC.PLL4.isReady() ? RCC.PLL4.getFrequencyQ() : 0)
				: (RCC.HSE.isReady() ? RCC.HSE.getFrequency() : 0);
			break;
		case 5:
			clock_hz = on_apb6 && RCC.HSE.isReady() ? RCC.HSE.getFrequency() : 0;
			break;
		default: return false;
		}

		stduint usartdiv = oversampling8
			? (uint64(clock_hz) * 2 + band_rate / 2) / band_rate
			: xart_divSampling16(clock_hz, band_rate);
		if (usartdiv < XART_MP13_BRR_MIN || usartdiv > XART_MP13_BRR_MAX) return false;
		if (oversampling8)
			usartdiv = (usartdiv & 0xFFF0U) | ((usartdiv & 0x0FU) >> 1);
		if (!enClock() || !enAble(false)) return false;

		Reflocal(cr1) = _IMM(wordlen) | _IMM(parity);
		USART_CR1_TE_REF(cr1) = true;
		USART_CR1_RE_REF(cr1) = true;
		USART_CR1_OVER8_REF(cr1) = oversampling8;
		USART_CR1_FIFOEN_REF(cr1) = fifo_mode;
		self[XARTReg::CR1] = cr1;
		self[XARTReg::CR2] = _IMM(xart_stopBitsFromStopBit(stopbits));

		Reflocal(cr3) = 0;
		xart_setHwFlow(cr3, hwflow);
		USART_CR3_ONEBIT_REF(cr3) = onebit_sampling;
		if (fifo_mode)
			xart_setFIFOThresholds(cr3, tx_fifo_threshold, rx_fifo_threshold);
		self[XARTReg::CR3] = cr3;
		self[XARTReg::PRESC] = 0;// Divide by one.
		self[XARTReg::BRR] = uint16(usartdiv);
		if (!enAble(true)) {
			canMode();
			return false;
		}
		mask = xart_mask(wordlen, xart_parityEnable(parity));
		error = nullptr;
		self.baudrate = band_rate;
		return true;
	}

	bool USART_t::setModeSync(stduint band_rate, bool clock_polarity, bool clock_phase, bool lastbit_ena, bool slave_ena) {
		if (!XART.isSync(XART_ID) || oversampling8 || !setMode(band_rate)) return false;
		if (!enAble(false)) return false;
		self[XARTReg::CR2].setof(USART_CR2_SLVEN_Pos, slave_ena);
		self[XARTReg::CR2].setof(USART_CR2_CPOL_Pos, clock_polarity);
		self[XARTReg::CR2].setof(USART_CR2_CPHA_Pos, clock_phase);
		self[XARTReg::CR2].setof(USART_CR2_LBCL_Pos, lastbit_ena);
		self[XARTReg::CR2].setof(USART_CR2_CLKEN_Pos, true);
		if (enAble(true)) return true;
		canMode();
		return false;
	}
}
#endif

#if defined(_MCU_STM32H7x)

#include "../../../../../../inc/cpp/Device/SysTick"

namespace uni {
	static byte GPINs_AFs_XARTx[8] = {
		7,7,7, 8,8, 7,7,8
	};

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
			switch (getClockSource()) {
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
}
#endif

#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
namespace uni {
	// AKA HAL_HalfDuplex_Init: configure HDSEL mode
	bool UART_t::setModeHalfDuplex() {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return false;
		#else
		if (!getAddress() || !isAble()) return false;
		#endif
		#if defined(_MPU_STM32MP13)
		if (!isReady() || !self[XARTReg::CR1].bitof(0) || !enAble(false)) return false;
		#else
		if (!enClock()) return false;
		#endif
		// Asynchronous half-duplex: clear LINEN, CLKEN, SCEN, IREN; set HDSEL
		self[XARTReg::CR2] &= ~(USART_CR2_LINEN | USART_CR2_CLKEN);
		self[XARTReg::CR3] &= ~(USART_CR3_IREN | USART_CR3_SCEN);
		self[XARTReg::CR3] |= USART_CR3_HDSEL;
		// TEACK and REACK must be waited before moving to Ready
		return enAble(true);
	}

	// AKA HAL_LIN_Init / HAL_MultiProcessor_Init
	// Extended-mode init: calls base setMode(band_rate) then applies LIN or MultiProcessor register configuration
	bool UART_t::setMode(stduint band_rate, XartModeEx mode) {
		#if defined(_MCU_STM32H7x)
		if (!getAddress() || getModeOwner()) return false;
		#else
		if (!getAddress()) return false;
		if (mode != XartModeEx::Normal && mode != XartModeEx::LIN &&
			mode != XartModeEx::MultiProcessor && mode != XartModeEx::RS485) return false;
		if (mode == XartModeEx::RS485 &&
			(rs485Polarity > 1 || rs485AssertionTime > 31 || rs485DeassertionTime > 31)) return false;
		#endif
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
				#if defined(_MPU_STM32MP13)
				self[XARTReg::CR2].maset(USART_CR2_ADD_Pos, 8, mppAddr);
				#else
				self[XARTReg::CR2] |= (mppAddr & 0x0FU) << 24U;
				#endif
			}
			self[XARTReg::CR1] &= ~USART_CR1_WAKE;
			self[XARTReg::CR1] |= mppWakeUp & USART_CR1_WAKE;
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
		#if defined(_MPU_STM32MP13)
		if (enAble(true)) return true;
		canMode();
		return false;
		#else
		return enAble(true);
		#endif
	}
}
#endif

// ---- canMode ---- //

#if defined(_MCU_STM32H7x)
namespace uni {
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
}
#elif defined(_MPU_STM32MP13)

#include "../../../../../../inc/c/driver/interrupt/GIC.h"

namespace uni {
	bool UART_t::canMode() {
		if (!Ranglin(XART_ID, 1, numsof(xart_clocks))) return false;
		const Request_t request = getRequest();
		GIC.enInterrupt(request, false);
		if (isAble()) {
			StopDMA();
			if (dma_active || dma_pending) return false;
			if (!enAble(false)) return false;
			self[XARTReg::CR1] = 0;
			self[XARTReg::CR2] = 0;
			self[XARTReg::CR3] = 0;
			if (!enClock(false)) return false;
		}
		IRQ_ClearPending(request);
		lock_t = false;
		lock_r = false;
		tx_pointer = 0;
		rx_pointer = 0;
		tx_buffer = { 0, 0 };
		rx_buffer = { 0, 0 };
		dma_paused = 0;
		dma_done = dma_circular = dma_stop_paths = 0;
		dma_idle = dma_sync = dma_wire_done = dma_transmit_only = false;
		dma_rx_cycle = dma_rx_reported = 0;
		++dma_generation;
		error = nullptr;
		self.baudrate = 0;
		return true;
	}
	bool USART_t::canMode() {
		return UART_t::canMode();
	}
}
#endif
