// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Infrared Data Association Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../inc/cpp/Device/Bus/Serial/UART-IrDA.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../../inc/cpp/Device/SysTick"
#include "../../../../../inc/cpp/Device/NVIC"
extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;
namespace uni {
	namespace {
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		class Milliseconds {
			uint32 start, step, frequency, timeout;
		public:
			explicit Milliseconds(uint32 ms) : start(uint32(SysTick::getTick())), step(uwTickStep), frequency(SysTick::getFreq()), timeout(ms) {}
			bool CanWait() const {
				stduint exception, mask, priority, fault;
				_ASM volatile("mrs %0, ipsr" : "=r"(exception));
				_ASM volatile("mrs %0, primask" : "=r"(mask));
				_ASM volatile("mrs %0, basepri" : "=r"(priority));
				_ASM volatile("mrs %0, faultmask" : "=r"(fault));
				return !exception && !mask && !priority && !fault && step && frequency && (SysTick::ref().CTRL & 3U) == 3U;
			}
			bool Expired() const {
				if (timeout == _IRDA_TIMEOUT_FOREVER) return false;
				if (!timeout) return true;
				const uint64 elapsed = uint32(uint32(SysTick::getTick()) - start) / step;
				const uint64 required = (uint64(timeout) * frequency + _IRDA_MILLISECONDS_PER_SECOND - 1U) / _IRDA_MILLISECONDS_PER_SECOND + 1U;
				return elapsed >= required;
			}
		};
		bool Wait(Reference status, byte bit, const Milliseconds& timeout, const volatile bool* active = nullptr) {
			for (;;) {
				if (active && !*active) return false;
				if (status.bitof(bit)) return true;
				if (!timeout.CanWait() || timeout.Expired()) return false;
			}
		}
		bool ValidStream(const DMAStream* stream) {
			if (!stream) return true;
			const stduint raw = _IMM(stream), controller = raw >> 8;
			return !(raw & ~stduint(_DEV_MASK_DMA & ~7U)) && (controller == 1 || controller == 2);
		}
	}
	bool IRDA_t::Available() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		const bool supported = (a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		return supported && uart.getAddress();
	}
	uint32 IRDA_t::ClockFrequency() const {
		switch (uart.getClockSource()) {
		case UART_CLKSRC::DxPCLKx: return (getID() == 1 || getID() == 6 || getID() == 9 || getID() == 10) ? RCC.getFrequencyPCLK2() : RCC.getFrequencyPCLK1();
		case UART_CLKSRC::PLL2: return RCC.PLL2.getFrequencyQ();
		case UART_CLKSRC::PLL3: return RCC.PLL3.getFrequencyQ();
		case UART_CLKSRC::HSI: return HSI_VALUE; // USART hsi_ker uses the undivided HSI source.
		case UART_CLKSRC::CSI: return RCC.CSI.getFrequency();
		case UART_CLKSRC::LSE: return RCC.LSE.getFrequency();
		default: return 0;
		}
	}
	IRDA_t::IRDA_t(UART_t& peripheral) : uart(peripheral) {
		for (byte path = 0; path < 2; ++path) { dma[path].owner = this; dma[path].path = path; }
	}
	Reference IRDA_t::Reg(uint32 offset) const { return uart.getAddress() + offset; }
	void IRDA_t::UpdateState() {
		if (state == IRDAState::Error && (dma[0].owned || dma[1].owned)) return;
		state = !owned ? IRDAState::Reset : active[0] ? (active[1] ? IRDAState::BusyTransmitReceive : IRDAState::BusyTransmit) :
			active[1] ? IRDAState::BusyReceive : IRDAState::Ready;
	}
	bool IRDA_t::setMode(const IRDAConfig_t& value) {
		if (!Available() || !value.baudrate || value.baudrate > _IRDA_BAUDRATE_MAX || !value.pulse_prescaler ||
			(value.word_length != WordLength_E::Bits7 && value.word_length != WordLength_E::Bits8 && value.word_length != WordLength_E::Bits9) ||
			(value.parity != UARTCheck::None && value.parity != UARTCheck::Even && value.parity != UARTCheck::Odd) ||
			(!value.transmit_enable && !value.receive_enable) || byte(value.power_mode) > 1) { error_code |= _IRDA_ERROR_PARAM; return false; }
		{
			RegisterGuard guard;
			if (locked || active[0] || active[1] || abort_pending || dma[0].owned || dma[1].owned) { error_code |= _IRDA_ERROR_BUSY; return false; }
			if (!owned && !uart.AcquireMode(this, Dispatch)) { error_code |= _IRDA_ERROR_BUSY; return false; }
			owned = true; locked = true; ++generation[0]; ++generation[1];
		}
		const bool clock_ready = XART.isSync(getID()) ? ((USART_t*)XART[getID()])->enClock() : uart.enClock();
		if (!clock_ready) { error_code |= _IRDA_ERROR_CLOCK; uart.ReleaseMode(this); owned = false; locked = false; UpdateState(); return false; }
		const uint32 frequency = ClockFrequency();
		const uint64 divider = (uint64(frequency) + value.baudrate / 2U) / value.baudrate;
		if (!frequency || divider < 16 || divider > 0xFFFFU) { error_code = _IRDA_ERROR_CLOCK; state = IRDAState::Error; locked = false; return false; }
		config = value;
		element_bytes = value.word_length == WordLength_E::Bits9 && value.parity == UARTCheck::None ? 2 : 1;
		byte bits = value.word_length == WordLength_E::Bits7 ? 7 : value.word_length == WordLength_E::Bits8 ? 8 : 9;
		if (value.parity != UARTCheck::None) --bits;
		data_mask = uint16((1U << bits) - 1U);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_UE_POS, false);
		// IrDA uses 16x oversampling, one stop bit and no FIFO, LIN, synchronous or Smartcard mode.
		Reg(_IRDA_CR1) = uint32(value.word_length);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_PCE_POS, value.parity != UARTCheck::None);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_PS_POS, value.parity == UARTCheck::Odd);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_TE_POS, value.transmit_enable);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_RE_POS, value.receive_enable);
		Reg(_IRDA_CR2) = 0;
		Reg(_IRDA_CR3) = _IRDA_CR3_IREN;
		Reg(_IRDA_CR3).setof(_IRDA_CR3_IRLP_POS, value.power_mode == IRDAPowerMode::LowPower);
		Reg(_IRDA_GTPR).maset(0, 8, value.pulse_prescaler);
		Reg(_IRDA_PRESC) = 0; Reg(_IRDA_BRR) = uint32(divider);
		ClearFlags(_IRDA_STATUS_ERRORS | _IRDA_ISR_TC | _IRDA_ISR_IDLE);
		Reg(_IRDA_CR1).setof(_IRDA_CR1_UE_POS);
		Milliseconds timeout(_IRDA_ENABLE_TIMEOUT_MS);
		bool ready = !value.transmit_enable || Wait(Reg(_IRDA_ISR), _IRDA_ISR_TEACK_POS, timeout);
		ready = ready && (!value.receive_enable || Wait(Reg(_IRDA_ISR), _IRDA_ISR_REACK_POS, timeout));
		length[0] = length[1] = remaining[0] = remaining[1] = 0;
		reporting[0] = reporting[1] = false;
		error_code = ready ? 0 : _IRDA_ERROR_TIMEOUT;
		if (ready) UpdateState();
		else { Reg(_IRDA_CR1).setof(_IRDA_CR1_UE_POS, false); state = IRDAState::Timeout; }
		locked = false; return ready;
	}
	void IRDA_t::ReadElement() {
		const uint16 data = uint16(uint32(Reg(_IRDA_RDR))) & data_mask;
		if (element_bytes == 2) *(uint16*)receive_buffer = data;
		else *receive_buffer = byte(data);
		receive_buffer += element_bytes; --remaining[1];
	}
	void IRDA_t::WriteElement() {
		const uint16 data = element_bytes == 2 ? *(const uint16*)transmit_buffer : *transmit_buffer;
		Reg(_IRDA_TDR) = uint32(data & data_mask);
		transmit_buffer += element_bytes; --remaining[0];
	}
	void IRDA_t::DisablePath(byte path) {
		if (path) {
			Reg(_IRDA_CR1) &= ~uint32(_IRDA_CR1_RXNEIE | _IRDA_CR1_PEIE);
			Reg(_IRDA_CR3).setof(_IRDA_CR3_DMAR_POS, false);
			Reg(_IRDA_CR3).setof(_IRDA_CR3_EIE_POS, false);
		} else {
			Reg(_IRDA_CR1) &= ~uint32(_IRDA_CR1_TXEIE | _IRDA_CR1_TCIE);
			Reg(_IRDA_CR3).setof(_IRDA_CR3_DMAT_POS, false);
		}
	}
	bool IRDA_t::setDMA(const DMAStream* transmit, const DMAStream* receive) {
		RegisterGuard guard;
		if (!ValidStream(transmit) || !ValidStream(receive) || (transmit && transmit == receive)) { error_code |= _IRDA_ERROR_PARAM; return false; }
		if (locked || active[0] || active[1] || abort_pending || dma[0].owned || dma[1].owned ||
			(transmit && (transmit->getState() == _DMA_STATE_BUSY || transmit->getState() == _DMA_STATE_ABORT)) ||
			(receive && (receive->getState() == _DMA_STATE_BUSY || receive->getState() == _DMA_STATE_ABORT))) { error_code |= _IRDA_ERROR_BUSY; return false; }
		dma[0].stream = transmit; dma[1].stream = receive; return true;
	}
	bool IRDA_t::StartDMA(byte path, pureptr_t memory, stduint count) {
		Binding& binding = dma[path];
		if (!binding.stream || !ValidStream(binding.stream)) { error_code |= _IRDA_ERROR_PARAM; return false; }
		// A stopped half-callback must return to the DMA dispatcher before reusing a stream.
		if (in_half_callback) { error_code |= _IRDA_ERROR_BUSY; return false; }
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		if (!parent.enClock()) { error_code |= _IRDA_ERROR_DMA; return false; }
		const byte id = stream.getID();
		Reference control = parent[DMAReg::CR[id]];
		if (binding.owned || control.bitof(_DMA_SxCR_POS_EN) || stream.getState() == _DMA_STATE_BUSY ||
			stream.getState() == _DMA_STATE_ABORT || parent.streamCallbacks[id].HasHandler()) { error_code |= _IRDA_ERROR_BUSY; return false; }
		binding.circular = control.bitof(_DMA_SxCR_POS_CIRC);
		binding.saved = parent.streamCallbacks[id];
		const DMADataWidth width = element_bytes == 2 ? DMADataWidth::HalfWord : DMADataWidth::Byte;
		if (!stream[0].setMode(path != 0, path == 0, false, true, binding.circular, width, width)) { error_code |= _IRDA_ERROR_DMA; return false; }
		control.setof(_DMA_SxCR_POS_PFCTRL, false);
		stream.setRequest(uart.getDMARequestID(path == 0));
		DMAStreamCallbacks callbacks;
		callbacks.Complete = DMAComplete; callbacks.HalfComplete = DMAHalfComplete; callbacks.Error = DMAError; callbacks.Context = &binding;
		binding.paused = binding.waiting_complete = false;
		stream.setCallbacks(callbacks); binding.owned = true;
		_ASM volatile("dmb sy" : : : "memory");
		const pureptr_t data_register = (pureptr_t)(uart.getAddress() + (path ? _IRDA_RDR : _IRDA_TDR));
		if (!stream.Transfer(path ? memory : data_register, path ? data_register : memory, count, IOMethod::Rupt)) {
			error_code |= _IRDA_ERROR_DMA; ReleaseDMA(path); return false;
		}
		return true;
	}
	bool IRDA_t::ReleaseDMA(byte path) {
		Binding& binding = dma[path];
		if (!binding.owned) return true;
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		const byte id = stream.getID();
		stream.setInterruptSub(false);
		Reference control = parent[DMAReg::CR[id]];
		control.setof(_DMA_SxCR_POS_EN, false);
		uint32 polls = _IRDA_DMA_STOP_POLL_LIMIT;
		while (control.bitof(_DMA_SxCR_POS_EN) && polls) --polls;
		if (control.bitof(_DMA_SxCR_POS_EN)) {
			error_code |= _IRDA_ERROR_DMA | _IRDA_ERROR_TIMEOUT;
			parent.streamStates[id] = _DMA_STATE_ERROR; state = IRDAState::Error; return false;
		}
		const stduint left = parent[DMAReg::NDTR[id]];
		if (left <= length[path]) remaining[path] = left;
		const byte shift = (id & 2U ? 16 : 0) + (id & 1U ? 6 : 0);
		parent[id < 4 ? DMAReg::LIFCR : DMAReg::HIFCR] = 0x3FU << shift;
		parent.streamStates[id] = _DMA_STATE_READY;
		_ASM volatile("dmb sy" : : : "memory");
		stream.setCallbacks(binding.saved);
		binding.owned = binding.paused = binding.waiting_complete = false; return true;
	}
	bool IRDA_t::Transfer(byte path, const byte* source, byte* destination, stduint count, byte width, IOMethod method, uint32 timeout_ms) {
		if (!owned || !count || count > _IRDA_TRANSFER_MAX || width != element_bytes ||
			(path ? !destination || !config.receive_enable : !source || !config.transmit_enable) ||
			(method != IOMethod::Loop && method != IOMethod::Rupt && method != IOMethod::DMA)) { error_code |= _IRDA_ERROR_PARAM; return false; }
		const stduint address = path ? _IMM(destination) : _IMM(source);
		if ((width == 2 && (address & 1U)) || address + count * width - 1U < address) { error_code |= _IRDA_ERROR_PARAM; return false; }
		{
			RegisterGuard guard;
			if (!owned || locked || state == IRDAState::Reset || state == IRDAState::Error || state == IRDAState::Timeout ||
				active[path] || abort_pending || dma[path].owned) { error_code |= _IRDA_ERROR_BUSY; return false; }
			locked = true; error_code = 0; ++generation[path]; reporting[path] = false;
			length[path] = remaining[path] = count; methods[path] = method; active[path] = true;
			if (path) { receive_buffer = destination; ClearFlags(_IRDA_STATUS_ERRORS); }
			else { transmit_buffer = source; ClearFlags(_IRDA_ISR_TC); }
			UpdateState();
			if (method != IOMethod::Loop) {
				if (method == IOMethod::DMA && !StartDMA(path, (pureptr_t)(path ? destination : source), count)) {
					active[path] = dma[path].owned; locked = false;
					if (!dma[path].owned) UpdateState(); return false;
				}
				if (path) {
					Reg(_IRDA_CR1).setof(_IRDA_CR1_PEIE_POS);
					Reg(_IRDA_CR3).setof(_IRDA_CR3_EIE_POS);
					Reg(method == IOMethod::DMA ? _IRDA_CR3 : _IRDA_CR1).setof(method == IOMethod::DMA ? _IRDA_CR3_DMAR_POS : _IRDA_CR1_RXNEIE_POS);
				} else Reg(method == IOMethod::DMA ? _IRDA_CR3 : _IRDA_CR1).setof(method == IOMethod::DMA ? _IRDA_CR3_DMAT_POS : _IRDA_CR1_TXEIE_POS);
				NVIC.setAble(getRequest()); locked = false; return true;
			}
		}
		Milliseconds timeout(timeout_ms);
		bool success = true;
		while (remaining[path]) {
			if (!Wait(Reg(_IRDA_ISR), path ? _IRDA_ISR_RXNE_RXFNE_POS : _IRDA_ISR_TXE_TXFNF_POS, timeout, &active[path])) { success = false; break; }
			RegisterGuard guard;
			if (!owned || !active[path]) { success = false; break; }
			if (path) ReadElement(); else WriteElement();
		}
		if (success && !path) success = Wait(Reg(_IRDA_ISR), _IRDA_ISR_TC_POS, timeout, &active[path]);
		{
			RegisterGuard guard;
			if (!owned || !active[path]) success = false;
			else { if (!success) error_code |= _IRDA_ERROR_TIMEOUT; Complete(path, false); }
			locked = false;
		}
		return success;
	}
	bool IRDA_t::Transmit(const byte* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(0, data, nullptr, count, 1, method, timeout_ms); }
	bool IRDA_t::Receive(byte* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(1, nullptr, data, count, 1, method, timeout_ms); }
	bool IRDA_t::Transmit(const uint16* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(0, (const byte*)data, nullptr, count, 2, method, timeout_ms); }
	bool IRDA_t::Receive(uint16* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(1, nullptr, (byte*)data, count, 2, method, timeout_ms); }
	void IRDA_t::Complete(byte path, bool notify) {
		DisablePath(path);
		if (!ReleaseDMA(path)) { if (notify && handler_error) handler_error(*this, handler_context); return; }
		active[path] = false; UpdateState();
		if (notify) {
			if (path && handler_receive_complete) handler_receive_complete(*this, handler_context);
			if (!path && handler_transmit_complete) handler_transmit_complete(*this, handler_context);
		}
	}
	void IRDA_t::DMAComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		IRDA_t& irda = *binding.owner;
		RegisterGuard guard;
		const byte path = binding.path;
		if (!binding.owned || !irda.active[path] || (irda.abort_pending & (1U << path))) return;
		if (binding.stream->getError()) { DMAError(context); return; }
		if (binding.circular) {
			const uint32 version = irda.generation[path];
			irda.reporting[path] = true; irda.callback_count[path] = irda.length[path];
			if (path && irda.handler_receive_complete) irda.handler_receive_complete(irda, irda.handler_context);
			if (!path && irda.handler_transmit_complete) irda.handler_transmit_complete(irda, irda.handler_context);
			if (version == irda.generation[path]) irda.reporting[path] = false;
		} else {
			irda.remaining[path] = 0;
			if (path) irda.Complete(path, true);
			else {
				binding.waiting_complete = true; binding.paused = false;
				irda.Reg(_IRDA_CR3).setof(_IRDA_CR3_DMAT_POS, false);
				irda.Reg(_IRDA_CR1).setof(_IRDA_CR1_TCIE_POS);
			}
		}
	}
	void IRDA_t::DMAHalfComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		IRDA_t& irda = *binding.owner;
		RegisterGuard guard;
		const byte path = binding.path;
		if (!binding.owned || !irda.active[path] || (irda.abort_pending & (1U << path)) || binding.stream->getError()) return;
		const uint32 version = irda.generation[path];
		const stduint left = binding.stream->getParent()[DMAReg::NDTR[binding.stream->getID()]];
		irda.callback_count[path] = left <= irda.length[path] ? irda.length[path] - left : 0;
		irda.reporting[path] = irda.in_half_callback = true;
		if (path && irda.handler_receive_half_complete) irda.handler_receive_half_complete(irda, irda.handler_context);
		if (!path && irda.handler_transmit_half_complete) irda.handler_transmit_half_complete(irda, irda.handler_context);
		irda.in_half_callback = false;
		if (version == irda.generation[path]) irda.reporting[path] = false;
	}
	void IRDA_t::DMAError(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		IRDA_t& irda = *binding.owner;
		RegisterGuard guard;
		if (!binding.owned) return;
		irda.error_code |= _IRDA_ERROR_DMA;
		for (byte path = 0; path < 2; ++path) if (irda.dma[path].owned) {
			++irda.generation[path]; irda.reporting[path] = false; irda.DisablePath(path);
			if (irda.ReleaseDMA(path)) irda.active[path] = false;
		}
		if (irda.state != IRDAState::Error) irda.UpdateState();
		if (irda.handler_error) irda.handler_error(irda, irda.handler_context);
	}
	bool IRDA_t::PauseDMA() {
		RegisterGuard guard;
		if (!owned || locked || abort_pending || state == IRDAState::Error || state == IRDAState::Timeout) { error_code |= _IRDA_ERROR_BUSY; return false; }
		for (byte path = 0; path < 2; ++path) {
			Binding& binding = dma[path];
			if (!active[path] || methods[path] != IOMethod::DMA || !binding.owned || binding.paused || binding.waiting_complete) continue;
			Reg(_IRDA_CR3).setof(path ? _IRDA_CR3_DMAR_POS : _IRDA_CR3_DMAT_POS, false);
			if (path) { Reg(_IRDA_CR1).setof(_IRDA_CR1_PEIE_POS, false); Reg(_IRDA_CR3).setof(_IRDA_CR3_EIE_POS, false); }
			binding.paused = true;
		}
		return true;
	}
	bool IRDA_t::ResumeDMA() {
		RegisterGuard guard;
		if (!owned || locked || abort_pending || state == IRDAState::Error || state == IRDAState::Timeout) { error_code |= _IRDA_ERROR_BUSY; return false; }
		for (byte path = 0; path < 2; ++path) {
			Binding& binding = dma[path];
			if (!active[path] || methods[path] != IOMethod::DMA || !binding.owned || !binding.paused || binding.waiting_complete) continue;
			if (path) {
				ClearFlags(_IRDA_STATUS_ERRORS);
				Reg(_IRDA_CR1).setof(_IRDA_CR1_PEIE_POS); Reg(_IRDA_CR3).setof(_IRDA_CR3_EIE_POS);
			}
			binding.paused = false;
			Reg(_IRDA_CR3).setof(path ? _IRDA_CR3_DMAR_POS : _IRDA_CR3_DMAT_POS);
		}
		return true;
	}
	bool IRDA_t::StopDMA() {
		RegisterGuard guard;
		if (!owned) return false;
		byte paths = 0;
		for (byte path = 0; path < 2; ++path) if ((active[path] && methods[path] == IOMethod::DMA) || dma[path].owned) paths |= byte(1U << path);
		return !paths || Stop(paths, IOMethod::Loop);
	}
	bool IRDA_t::Stop(byte paths, IOMethod method) {
		RegisterGuard guard;
		if (!owned || (method != IOMethod::Loop && method != IOMethod::Rupt)) { error_code |= _IRDA_ERROR_PARAM; return false; }
		if (abort_pending || (locked && !active[0] && !active[1])) { error_code |= _IRDA_ERROR_BUSY; return false; }
		const bool previous_lock = locked;
		for (byte path = 0; path < 2; ++path) if (paths & (1U << path)) { ++generation[path]; reporting[path] = false; }
		if (method == IOMethod::Rupt) {
			for (byte path = 0; path < 2; ++path) if (paths & (1U << path)) DisablePath(path);
			abort_pending = paths;
			const stduint irq = _IMM(getRequest());
			NVIC.setAble(getRequest());
			Reference(_IRDA_NVIC_ISPR_BASE + (irq / 32) * 4) = 1UL << (irq % 32);
			return true;
		}
		locked = true;
		bool success = true;
		for (byte path = 0; path < 2; ++path) if (paths & (1U << path)) {
			DisablePath(path);
			if (ReleaseDMA(path)) active[path] = false;
			else success = false;
		}
		if (paths & 1U) ClearFlags(_IRDA_ISR_TC);
		if (paths & 2U) ClearFlags(_IRDA_STATUS_ERRORS);
		locked = previous_lock;
		if (success) {
			if (state != IRDAState::Error || (!dma[0].owned && !dma[1].owned)) error_code = 0;
			UpdateState();
		}
		else state = IRDAState::Error;
		return success;
	}
	bool IRDA_t::Abort(IOMethod method) { return Stop(3, method); }
	bool IRDA_t::AbortTransmit(IOMethod method) { return Stop(1, method); }
	bool IRDA_t::AbortReceive(IOMethod method) { return Stop(2, method); }
	bool IRDA_t::canMode() {
		RegisterGuard guard;
		if (!owned) return state == IRDAState::Reset;
		if (!Stop(3, IOMethod::Loop)) return false;
		Reg(_IRDA_CR1) = 0; Reg(_IRDA_CR2) = 0; Reg(_IRDA_CR3) = 0; Reg(_IRDA_GTPR) = 0;
		if (!uart.ReleaseMode(this)) { state = IRDAState::Error; return false; }
		owned = false; error_code = 0; state = IRDAState::Reset;
		transmit_buffer = nullptr; receive_buffer = nullptr; return true;
	}
	void IRDA_t::Dispatch(pureptr_t context) { ((IRDA_t*)context)->HandleRupt(); }
	void IRDA_t::HandleRupt() {
		RegisterGuard guard;
		if (!owned || (locked && !active[0] && !active[1])) return;
		if (abort_pending) {
			const byte paths = abort_pending; abort_pending = 0;
			if (!Stop(paths, IOMethod::Loop)) { if (handler_error) handler_error(*this, handler_context); return; }
			if (paths == 3 && handler_abort_complete) handler_abort_complete(*this, handler_context);
			if (paths == 1 && handler_abort_transmit_complete) handler_abort_transmit_complete(*this, handler_context);
			if (paths == 2 && handler_abort_receive_complete) handler_abort_receive_complete(*this, handler_context);
			return;
		}
		const uint32 transmit_version = generation[0], receive_version = generation[1];
		const uint32 flags = Reg(_IRDA_ISR), cr1 = Reg(_IRDA_CR1), cr3 = Reg(_IRDA_CR3);
		uint32 errors = 0, clear = 0;
		if ((flags & _IRDA_ISR_PE) && (cr1 & _IRDA_CR1_PEIE)) { errors |= _IRDA_ERROR_PARITY; clear |= _IRDA_ISR_PE; }
		if ((flags & _IRDA_ISR_FE) && (cr3 & _IRDA_CR3_EIE)) { errors |= _IRDA_ERROR_FRAME; clear |= _IRDA_ISR_FE; }
		if ((flags & _IRDA_ISR_NE) && (cr3 & _IRDA_CR3_EIE)) { errors |= _IRDA_ERROR_NOISE; clear |= _IRDA_ISR_NE; }
		if ((flags & _IRDA_ISR_ORE) && ((cr1 & _IRDA_CR1_RXNEIE) || (cr3 & _IRDA_CR3_EIE))) { errors |= _IRDA_ERROR_OVERRUN; clear |= _IRDA_ISR_ORE; }
		if (errors) {
			ClearFlags(clear); error_code |= errors;
			if ((flags & _IRDA_ISR_RXNE_RXFNE) && (cr1 & _IRDA_CR1_RXNEIE) && active[1] && remaining[1]) {
				ReadElement(); if (!remaining[1]) Complete(1, true);
				if (!owned || receive_version != generation[1] || transmit_version != generation[0]) return;
			}
			const bool fatal = (errors & _IRDA_ERROR_OVERRUN) || (cr3 & _IRDA_CR3_DMAR);
			if (fatal) {
				++generation[1]; reporting[1] = false; DisablePath(1);
				if (ReleaseDMA(1)) { active[1] = false; UpdateState(); }
			}
			if (handler_error) handler_error(*this, handler_context);
			if (!fatal && owned && receive_version == generation[1] && transmit_version == generation[0]) error_code = 0;
			return;
		}
		if ((flags & _IRDA_ISR_RXNE_RXFNE) && (cr1 & _IRDA_CR1_RXNEIE)) {
			if (active[1] && remaining[1]) { ReadElement(); if (!remaining[1]) Complete(1, true); }
			else Reg(_IRDA_RQR) = _IRDA_RQR_RXFRQ;
			return;
		}
		if ((flags & _IRDA_ISR_TXE_TXFNF) && (cr1 & _IRDA_CR1_TXEIE)) {
			if (active[0] && remaining[0]) WriteElement();
			else { Reg(_IRDA_CR1).setof(_IRDA_CR1_TXEIE_POS, false); if (active[0]) Reg(_IRDA_CR1).setof(_IRDA_CR1_TCIE_POS); }
			return;
		}
		if ((flags & _IRDA_ISR_TC) && (cr1 & _IRDA_CR1_TCIE) && active[0]) Complete(0, true);
	}
	stduint IRDA_t::getTransmitCount() const {
		RegisterGuard guard;
		if (reporting[0]) return callback_count[0];
		stduint left = remaining[0];
		if (dma[0].owned) left = dma[0].stream->getParent()[DMAReg::NDTR[dma[0].stream->getID()]];
		return left <= length[0] ? length[0] - left : 0;
	}
	stduint IRDA_t::getReceiveCount() const {
		RegisterGuard guard;
		if (reporting[1]) return callback_count[1];
		stduint left = remaining[1];
		if (dma[1].owned) left = dma[1].stream->getParent()[DMAReg::NDTR[dma[1].stream->getID()]];
		return left <= length[1] ? length[1] - left : 0;
	}
	uint32 IRDA_t::getFlags() const { return owned && uart.isAble() ? uint32(Reg(_IRDA_ISR)) : 0; }
	bool IRDA_t::ClearFlags(uint32 flags) {
		if (!owned || (flags & ~uint32(_IRDA_STATUS_ERRORS | _IRDA_ISR_TC | _IRDA_ISR_IDLE))) return false;
		Reg(_IRDA_ICR) = flags; return true;
	}
	bool IRDA_t::SendRequest(uint32 requests) {
		if (!owned || !requests || (requests & ~uint32(_IRDA_RQR_RXFRQ | _IRDA_RQR_TXFRQ))) return false;
		Reg(_IRDA_RQR) = requests; return true;
	}
	void IRDA_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (Available()) NVIC.setPriority(getRequest(), preempt, sub_priority);
	}
	bool IRDA_t::enInterrupt(bool enable) const {
		RegisterGuard guard;
		if (!owned || (!enable && (abort_pending || (active[0] && methods[0] != IOMethod::Loop) || (active[1] && methods[1] != IOMethod::Loop)))) return false;
		NVIC.setAble(getRequest(), enable); return true;
	}
}
#endif
