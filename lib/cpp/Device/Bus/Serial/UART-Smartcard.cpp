// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Smart Card Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../inc/cpp/Device/Bus/Serial/UART-Smartcard.hpp"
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
				if (timeout == _SMARTCARD_TIMEOUT_FOREVER) return false;
				if (!timeout) return true;
				const uint64 elapsed = uint32(uint32(SysTick::getTick()) - start) / step;
				const uint64 required = (uint64(timeout) * frequency + _SMARTCARD_MILLISECONDS_PER_SECOND - 1U) / _SMARTCARD_MILLISECONDS_PER_SECOND + 1U;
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
	SMARTCARD_t::SMARTCARD_t(USART_t& peripheral) : uart(peripheral) {
		for (byte path = 0; path < 2; ++path) { dma[path].owner = this; dma[path].path = path; }
	}
	Reference SMARTCARD_t::Reg(uint32 offset) const { return uart.getAddress() + offset; }
	bool SMARTCARD_t::Available() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		const bool supported = (a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		return supported && uart.getAddress() && XART.isSync(uart.getID());
	}
	uint32 SMARTCARD_t::ClockFrequency() const {
		switch (uart.getClockSource()) {
		case UART_CLKSRC::DxPCLKx: return getID() == 2 || getID() == 3 ? RCC.getFrequencyPCLK1() : RCC.getFrequencyPCLK2();
		case UART_CLKSRC::PLL2: return RCC.PLL2.getFrequencyQ();
		case UART_CLKSRC::PLL3: return RCC.PLL3.getFrequencyQ();
		case UART_CLKSRC::HSI: return RCC.HSI.getFrequency_ToCore();
		case UART_CLKSRC::CSI: return RCC.CSI.getFrequency();
		case UART_CLKSRC::LSE: return RCC.LSE.getFrequency();
		default: return 0;
		}
	}
	void SMARTCARD_t::UpdateState() {
		if (state == SMARTCARDState::Error && (dma[0].owned || dma[1].owned)) return;
		state = !owned ? SMARTCARDState::Reset : active[0] ?
			(active[1] ? SMARTCARDState::BusyTransmitReceive : SMARTCARDState::BusyTransmit) :
			active[1] ? SMARTCARDState::BusyReceive : SMARTCARDState::Ready;
	}
	bool SMARTCARD_t::setMode(const SMARTCARDConfig_t& value) {
		if (!Available() || !value.baudrate || value.baudrate > _SMARTCARD_BAUDRATE_MAX ||
			(value.parity != UARTCheck::Even && value.parity != UARTCheck::Odd) ||
			(value.stop_bits != UARTStopBit::Half && value.stop_bits != UARTStopBit::OneHalf) ||
			(!value.transmit_enable && !value.receive_enable) || !value.clock_prescaler || value.auto_retry_count > 7 ||
			value.receiver_timeout_bits > _SMARTCARD_TIMEOUT_BITS_MAX || _IMM(value.transmit_fifo_threshold) > 5 ||
			_IMM(value.receive_fifo_threshold) > 5 || byte(value.transmit_completion) > 1) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		{
			RegisterGuard guard;
			if (locked || active[0] || active[1] || abort_pending || dma[0].owned || dma[1].owned) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
			if (!owned && !uart.AcquireMode(this, Dispatch)) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
			owned = true; locked = true; ++generation;
		}
		if (!uart.enClock()) { error_code |= _SMARTCARD_ERROR_CLOCK; locked = false; uart.ReleaseMode(this); owned = false; UpdateState(); return false; }
		const uint32 frequency = ClockFrequency();
		const uint64 divider = (uint64(frequency) + value.baudrate / 2) / value.baudrate;
		if (!frequency || divider < 16 || divider > 0xFFFFU) { error_code = _SMARTCARD_ERROR_CLOCK; locked = false; state = SMARTCARDState::Error; return false; }
		config = value;
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS, false);
		Reg(_SMARTCARD_CR1) = 0; Reg(_SMARTCARD_CR2) = 0; Reg(_SMARTCARD_CR3) = 0;
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_M0_POS);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_PCE_POS);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_PS_POS, config.parity == UARTCheck::Odd);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_TE_POS, config.transmit_enable);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_RE_POS, config.receive_enable);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_FIFOEN_POS, config.fifo_enable);
		Reg(_SMARTCARD_CR2).maset(_SMARTCARD_CR2_STOP_POS, 2, config.stop_bits == UARTStopBit::Half ? 1 : 3);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_CLKEN_POS);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_CPOL_POS, config.clock_polarity);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_CPHA_POS, config.clock_phase);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_LBCL_POS, config.clock_last_bit);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_RTOEN_POS, config.receiver_timeout_enable);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_TXINV_POS, config.transmit_inverted);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_RXINV_POS, config.receive_inverted);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_DATAINV_POS, config.data_inverted);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_SWAP_POS, config.pins_swapped);
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_MSBFIRST_POS, config.msb_first);
		Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_SCEN_POS);
		Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_NACK_POS, config.nack_enable);
		Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_ONEBIT_POS, config.one_bit_sampling);
		Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_OVRDIS_POS, config.overrun_disabled);
		Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_DDRE_POS, config.dma_disable_on_receive_error);
		Reg(_SMARTCARD_CR3).maset(_SMARTCARD_CR3_SCARCNT_POS, 3, config.auto_retry_count);
		Reg(_SMARTCARD_CR3).maset(_SMARTCARD_CR3_TXFTCFG_POS, 3, _IMM(config.transmit_fifo_threshold));
		Reg(_SMARTCARD_CR3).maset(_SMARTCARD_CR3_RXFTCFG_POS, 3, _IMM(config.receive_fifo_threshold));
		Reg(_SMARTCARD_GTPR) = config.clock_prescaler | uint32(config.guard_time) << 8;
		Reg(_SMARTCARD_RTOR) = uint32(config.block_length) << 24 | (config.receiver_timeout_enable ? config.receiver_timeout_bits : 0U);
		// GTPR.PSC divides the card clock independently of the USART kernel prescaler.
		Reg(_SMARTCARD_PRESC) = 0; Reg(_SMARTCARD_BRR) = uint32(divider);
		ClearFlags(_SMARTCARD_STATUS_ERRORS | _SMARTCARD_ISR_EOBF | _SMARTCARD_ISR_TC | _SMARTCARD_ISR_TCBGT);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS);
		Milliseconds timeout(_SMARTCARD_ENABLE_TIMEOUT_MS);
		bool ready = !config.transmit_enable || Wait(Reg(_SMARTCARD_ISR), _SMARTCARD_ISR_TEACK_POS, timeout);
		ready = ready && (!config.receive_enable || Wait(Reg(_SMARTCARD_ISR), _SMARTCARD_ISR_REACK_POS, timeout));
		error_code = ready ? 0 : _SMARTCARD_ERROR_TIMEOUT;
		length[0] = length[1] = remaining[0] = remaining[1] = 0; locked = false;
		if (ready) UpdateState();
		else { Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS, false); state = SMARTCARDState::Timeout; }
		return ready;
	}
	void SMARTCARD_t::SelectTransmit() {
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS, false);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_RE_POS, false);
		Reg(_SMARTCARD_RQR) = _SMARTCARD_RQR_RXFRQ;
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_TE_POS);
		Reg(_SMARTCARD_ICR) = _SMARTCARD_ICR_TCCF | _SMARTCARD_ICR_TCBGTCF;
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS);
	}
	void SMARTCARD_t::RestoreReceive() {
		if (!config.transmit_enable || !config.receive_enable) return;
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS, false);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_RE_POS);
		Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_UE_POS);
	}
	void SMARTCARD_t::DisablePath(byte path) {
		if (!path) {
			Reg(_SMARTCARD_CR1) &= ~uint32(_SMARTCARD_TRANSMIT_INTERRUPTS);
			Reg(_SMARTCARD_CR3) &= ~uint32(_SMARTCARD_CR3_TCBGTIE | _SMARTCARD_CR3_TXFTIE | _SMARTCARD_CR3_DMAT);
		} else {
			Reg(_SMARTCARD_CR1) &= ~uint32(_SMARTCARD_RECEIVE_INTERRUPTS);
			Reg(_SMARTCARD_CR3) &= ~uint32(_SMARTCARD_CR3_RXFTIE | _SMARTCARD_CR3_DMAR);
		}
	}
	bool SMARTCARD_t::setDMA(const DMAStream* transmit, const DMAStream* receive) {
		RegisterGuard guard;
		if (!ValidStream(transmit) || !ValidStream(receive) || (transmit && transmit == receive)) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		if (locked || active[0] || active[1] || abort_pending || dma[0].owned || dma[1].owned ||
			(transmit && transmit->getState() == _DMA_STATE_BUSY) || (receive && receive->getState() == _DMA_STATE_BUSY)) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
		dma[0].stream = transmit; dma[1].stream = receive; return true;
	}
	bool SMARTCARD_t::StartDMA(byte path, pureptr_t memory, stduint count) {
		Binding& binding = dma[path];
		if (!binding.stream || !ValidStream(binding.stream)) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		if (!parent.enClock()) { error_code |= _SMARTCARD_ERROR_DMA; return false; }
		const byte id = stream.getID();
		Reference control = parent[DMAReg::CR[id]];
		if (binding.owned || stream.getState() == _DMA_STATE_BUSY || stream.getState() == _DMA_STATE_ABORT ||
			control.bitof(_DMA_SxCR_POS_EN) || parent.streamCallbacks[id].HasHandler()) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
		binding.saved = parent.streamCallbacks[id];
		if (!stream[0].setMode(path != 0, path == 0, false, true, false, DMADataWidth::Byte, DMADataWidth::Byte)) { error_code |= _SMARTCARD_ERROR_DMA; return false; }
		parent[DMAReg::CR[id]].setof(_DMA_SxCR_POS_PFCTRL, false);
		stream.setRequest(uart.getDMARequestID(path == 0));
		DMAStreamCallbacks callbacks;
		callbacks.Complete = DMAComplete; callbacks.Error = DMAError; callbacks.Context = &binding;
		stream.setCallbacks(callbacks); binding.owned = true;
		_ASM volatile("dmb sy" : : : "memory");
		pureptr_t peripheral = (pureptr_t)(uart.getAddress() + (path ? _SMARTCARD_RDR : _SMARTCARD_TDR));
		if (!stream.Transfer(path ? memory : peripheral, path ? peripheral : memory, count, IOMethod::Rupt)) {
			error_code |= _SMARTCARD_ERROR_DMA; ReleaseDMA(path); return false;
		}
		return true;
	}
	bool SMARTCARD_t::ReleaseDMA(byte path) {
		Binding& binding = dma[path];
		if (!binding.owned) return true;
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		const byte id = stream.getID();
		stream.setInterruptSub(false);
		Reference control = parent[DMAReg::CR[id]];
		control.setof(_DMA_SxCR_POS_EN, false);
		uint32 polls = _SMARTCARD_DMA_STOP_POLL_LIMIT;
		while (control.bitof(_DMA_SxCR_POS_EN) && polls) --polls;
		if (control.bitof(_DMA_SxCR_POS_EN)) {
			error_code |= _SMARTCARD_ERROR_DMA | _SMARTCARD_ERROR_TIMEOUT;
			parent.streamStates[id] = _DMA_STATE_ERROR; state = SMARTCARDState::Error; return false;
		}
		const stduint left = parent[DMAReg::NDTR[id]];
		if (left <= length[path]) remaining[path] = left;
		const byte shift = (id & 2U ? 16 : 0) + (id & 1U ? 6 : 0);
		parent[id < 4 ? DMAReg::LIFCR : DMAReg::HIFCR] = 0x3FU << shift;
		parent.streamStates[id] = _DMA_STATE_READY;
		_ASM volatile("dmb sy" : : : "memory");
		stream.setCallbacks(binding.saved); binding.owned = false;
		return true;
	}
	bool SMARTCARD_t::Transfer(byte path, const byte* source, byte* destination, stduint count, IOMethod method, uint32 timeout_ms) {
		if (!owned || !count || count > _SMARTCARD_TRANSFER_MAX || (path ? !destination || !config.receive_enable : !source || !config.transmit_enable) ||
			(method != IOMethod::Loop && method != IOMethod::Rupt && method != IOMethod::DMA)) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		const stduint address = path ? _IMM(destination) : _IMM(source);
		if (address + count - 1U < address) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		{
			RegisterGuard guard;
			if (!owned || locked || state == SMARTCARDState::Reset || active[path] || abort_pending || dma[path].owned || state == SMARTCARDState::Error || state == SMARTCARDState::Timeout) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
			locked = true; ++generation; error_code = 0;
			length[path] = remaining[path] = count; methods[path] = method; active[path] = true;
			if (path) receive_buffer = destination;
			else { transmit_buffer = source; SelectTransmit(); }
			UpdateState();
			if (method != IOMethod::Loop) {
				if (method == IOMethod::DMA && !StartDMA(path, (pureptr_t)(path ? destination : source), count)) {
					active[path] = false; if (!path) RestoreReceive(); locked = false;
					if (!dma[path].owned) UpdateState(); return false;
				}
				Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS);
				if (path) {
					Reg(_SMARTCARD_ICR) = _SMARTCARD_ICR_PECF | _SMARTCARD_ICR_FECF | _SMARTCARD_ICR_NECF | _SMARTCARD_ICR_ORECF | _SMARTCARD_ICR_RTOCF | _SMARTCARD_ICR_EOBCF;
					Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_PEIE_POS);
					Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_RTOIE_POS, config.receiver_timeout_enable);
					Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_EOBIE_POS, config.block_length != 0);
					Reg(method == IOMethod::DMA ? _SMARTCARD_CR3 : _SMARTCARD_CR1).setof(method == IOMethod::DMA ? _SMARTCARD_CR3_DMAR_POS : _SMARTCARD_CR1_RXNEIE_POS);
				} else Reg(method == IOMethod::DMA ? _SMARTCARD_CR3 : _SMARTCARD_CR1).setof(method == IOMethod::DMA ? _SMARTCARD_CR3_DMAT_POS : _SMARTCARD_CR1_TXEIE_POS);
				NVIC.setAble(getRequest()); locked = false; return true;
			}
		}
		Milliseconds timeout(timeout_ms);
		bool success = true;
		while (remaining[path]) {
			if (!Wait(Reg(_SMARTCARD_ISR), path ? _SMARTCARD_ISR_RXNE_RXFNE_POS : _SMARTCARD_ISR_TXE_TXFNF_POS, timeout, &active[path])) { success = false; break; }
			RegisterGuard guard;
			if (!owned || !active[path]) { success = false; break; }
			if (path) *receive_buffer++ = byte(uint32(Reg(_SMARTCARD_RDR)));
			else Reg(_SMARTCARD_TDR) = *transmit_buffer++;
			--remaining[path];
		}
		if (success && !path) success = Wait(Reg(_SMARTCARD_ISR), config.transmit_completion == SMARTCARDTransmitCompletion::AfterGuardTime ? _SMARTCARD_ISR_TC_POS : _SMARTCARD_ISR_TCBGT_POS, timeout, &active[path]);
		{
			RegisterGuard guard;
			if (!owned || !active[path]) success = false;
			else {
				if (!success) error_code |= _SMARTCARD_ERROR_TIMEOUT;
				Complete(path, false);
			}
			locked = false;
		}
		return success;
	}
	bool SMARTCARD_t::Transmit(const byte* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(0, data, nullptr, count, method, timeout_ms); }
	bool SMARTCARD_t::Receive(byte* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(1, nullptr, data, count, method, timeout_ms); }
	void SMARTCARD_t::Complete(byte path, bool notify) {
		bool drained = true;
		// At end of block let DMA drain the final FIFO bytes; do not mix CPU stores with cacheable DMA data.
		if (path && dma[path].owned && (uint32(Reg(_SMARTCARD_ISR)) & _SMARTCARD_ISR_EOBF)) {
			const DMAStream& stream = *dma[path].stream;
			uint32 polls = _SMARTCARD_DMA_DRAIN_POLL_LIMIT;
			while (Reg(_SMARTCARD_ISR).bitof(_SMARTCARD_ISR_RXNE_RXFNE_POS) &&
				uint32(stream.getParent()[DMAReg::NDTR[stream.getID()]]) && polls) --polls;
			drained = !Reg(_SMARTCARD_ISR).bitof(_SMARTCARD_ISR_RXNE_RXFNE_POS) ||
				!uint32(stream.getParent()[DMAReg::NDTR[stream.getID()]]);
			if (!drained) error_code |= _SMARTCARD_ERROR_DMA | _SMARTCARD_ERROR_TIMEOUT;
		}
		DisablePath(path);
		if (!ReleaseDMA(path)) { if (notify && handler_error) handler_error(*this, handler_context); return; }
		active[path] = false;
		if (!active[path ^ 1U]) Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS, false);
		if (!path) RestoreReceive();
		UpdateState();
		if (notify) {
			if (!drained) { if (handler_error) handler_error(*this, handler_context); return; }
			if (path && handler_receive_complete) handler_receive_complete(*this, handler_context);
			if (!path && handler_transmit_complete) handler_transmit_complete(*this, handler_context);
		}
	}
	void SMARTCARD_t::DMAComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		SMARTCARD_t& card = *binding.owner;
		RegisterGuard guard;
		if (!binding.owned || !card.active[binding.path] || card.abort_pending) return;
		if (binding.stream->getError()) { DMAError(context); return; }
		card.remaining[binding.path] = 0;
		if (binding.path) card.Complete(1, true);
		else {
			card.Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_DMAT_POS, false);
			const bool before = card.config.transmit_completion == SMARTCARDTransmitCompletion::BeforeGuardTime;
			card.Reg(before ? _SMARTCARD_CR3 : _SMARTCARD_CR1).setof(before ? _SMARTCARD_CR3_TCBGTIE_POS : _SMARTCARD_CR1_TCIE_POS);
		}
	}
	void SMARTCARD_t::DMAError(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		SMARTCARD_t& card = *binding.owner;
		RegisterGuard guard;
		if (!binding.owned) return;
		card.error_code |= _SMARTCARD_ERROR_DMA;
		// A DMA failure terminates every active DMA direction, matching the shared error path.
		for (byte path = 0; path < 2; ++path) if (card.dma[path].owned) {
			card.DisablePath(path);
			if (card.ReleaseDMA(path)) card.active[path] = false;
		}
		if (card.state != SMARTCARDState::Error) card.UpdateState();
		if (!card.active[0]) card.RestoreReceive();
		if (!card.active[0] && !card.active[1]) card.Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS, false);
		if (card.handler_error) card.handler_error(card, card.handler_context);
	}
	bool SMARTCARD_t::Stop(byte paths, IOMethod method) {
		RegisterGuard guard;
		if (!owned || (method != IOMethod::Loop && method != IOMethod::Rupt)) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		if (abort_pending || (locked && !active[0] && !active[1])) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
		const bool previous_lock = locked;
		++generation;
		if (method == IOMethod::Rupt) {
			for (byte path = 0; path < 2; ++path) if (paths & (1U << path)) DisablePath(path);
			abort_pending = paths;
			const stduint irq = _IMM(getRequest());
			NVIC.setAble(getRequest());
			Reference(_SMARTCARD_NVIC_ISPR_BASE + (irq / 32) * 4) = 1UL << (irq % 32);
			return true;
		}
		locked = true;
		bool success = true;
		for (byte path = 0; path < 2; ++path) if (paths & (1U << path)) {
			DisablePath(path);
			if (ReleaseDMA(path)) active[path] = false;
			else success = false;
		}
		if (!active[0] && !active[1]) Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS, false);
		if (paths & 1U) { ClearFlags(_SMARTCARD_ISR_TC | _SMARTCARD_ISR_TCBGT); RestoreReceive(); }
		if (paths & 2U) { ClearFlags(_SMARTCARD_STATUS_ERRORS | _SMARTCARD_ISR_EOBF); Reg(_SMARTCARD_RQR) = _SMARTCARD_RQR_RXFRQ; }
		locked = previous_lock;
		if (success) { error_code = 0; UpdateState(); }
		else { Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS, false); state = SMARTCARDState::Error; }
		return success;
	}
	bool SMARTCARD_t::Abort(IOMethod method) { return Stop(3, method); }
	bool SMARTCARD_t::AbortTransmit(IOMethod method) { return Stop(1, method); }
	bool SMARTCARD_t::AbortReceive(IOMethod method) { return Stop(2, method); }
	bool SMARTCARD_t::canMode() {
		RegisterGuard guard;
		if (!owned) return state == SMARTCARDState::Reset;
		if (!Stop(3, IOMethod::Loop)) return false;
		Reg(_SMARTCARD_CR1) = 0; Reg(_SMARTCARD_CR2) = 0; Reg(_SMARTCARD_CR3) = 0;
		Reg(_SMARTCARD_RTOR) = 0; Reg(_SMARTCARD_GTPR) = 0;
		if (!uart.ReleaseMode(this)) { state = SMARTCARDState::Error; return false; }
		owned = false; error_code = 0; state = SMARTCARDState::Reset;
		transmit_buffer = nullptr; receive_buffer = nullptr; return true;
	}
	void SMARTCARD_t::Dispatch(pureptr_t context) { ((SMARTCARD_t*)context)->HandleRupt(); }
	void SMARTCARD_t::HandleRupt() {
		RegisterGuard guard;
		if (!owned || (locked && !active[0] && !active[1])) return;
		if (abort_pending) {
			const byte paths = abort_pending;
			abort_pending = 0;
			if (!Stop(paths, IOMethod::Loop)) { if (handler_error) handler_error(*this, handler_context); return; }
			if (paths == 3 && handler_abort_complete) handler_abort_complete(*this, handler_context);
			if (paths == 1 && handler_abort_transmit_complete) handler_abort_transmit_complete(*this, handler_context);
			if (paths == 2 && handler_abort_receive_complete) handler_abort_receive_complete(*this, handler_context);
			return;
		}
		const uint32 version = generation;
		const uint32 flags = Reg(_SMARTCARD_ISR), cr1 = Reg(_SMARTCARD_CR1), cr3 = Reg(_SMARTCARD_CR3);
		uint32 errors = 0, clear = 0;
		if ((flags & _SMARTCARD_ISR_PE) && (cr1 & _SMARTCARD_CR1_PEIE)) { errors |= _SMARTCARD_ERROR_PARITY; clear |= _SMARTCARD_ISR_PE; }
		if ((flags & _SMARTCARD_ISR_FE) && (cr3 & _SMARTCARD_CR3_EIE)) { errors |= _SMARTCARD_ERROR_FRAME; clear |= _SMARTCARD_ISR_FE; }
		if ((flags & _SMARTCARD_ISR_NE) && (cr3 & _SMARTCARD_CR3_EIE)) { errors |= _SMARTCARD_ERROR_NOISE; clear |= _SMARTCARD_ISR_NE; }
		if ((flags & _SMARTCARD_ISR_ORE) && ((cr1 & _SMARTCARD_CR1_RXNEIE) || (cr3 & _SMARTCARD_CR3_EIE))) { errors |= _SMARTCARD_ERROR_OVERRUN; clear |= _SMARTCARD_ISR_ORE; }
		if ((flags & _SMARTCARD_ISR_RTOF) && (cr1 & _SMARTCARD_CR1_RTOIE)) { errors |= _SMARTCARD_ERROR_RECEIVER_TIMEOUT; clear |= _SMARTCARD_ISR_RTOF; }
		if (errors) {
			ClearFlags(clear); error_code |= errors;
			if ((flags & _SMARTCARD_ISR_RXNE_RXFNE) && (cr1 & _SMARTCARD_CR1_RXNEIE) && active[1] && remaining[1]) {
				*receive_buffer++ = byte(uint32(Reg(_SMARTCARD_RDR)));
				if (!--remaining[1]) Complete(1, true);
				if (version != generation || !owned) return;
			}
			const bool fatal_receive = (errors & (_SMARTCARD_ERROR_OVERRUN | _SMARTCARD_ERROR_RECEIVER_TIMEOUT)) ||
				(cr3 & _SMARTCARD_CR3_DMAR);
			const bool fatal_transmit = !fatal_receive && active[0] && (errors & _SMARTCARD_ERROR_FRAME);
			if (fatal_receive || fatal_transmit) {
				const byte path = fatal_receive ? 1 : 0;
				DisablePath(path);
				if (ReleaseDMA(path)) {
					active[path] = false; if (!path) RestoreReceive();
					if (!active[0] && !active[1]) Reg(_SMARTCARD_CR3).setof(_SMARTCARD_CR3_EIE_POS, false);
					UpdateState();
				}
			}
			if (handler_error) handler_error(*this, handler_context);
			if (!fatal_receive && !fatal_transmit && version == generation) error_code = 0;
			return;
		}
		// RXFNE stays useful in FIFO mode even below the configured threshold, so tails cannot stall.
		if ((flags & _SMARTCARD_ISR_RXNE_RXFNE) && (cr1 & _SMARTCARD_CR1_RXNEIE)) {
			if (active[1] && remaining[1]) {
				*receive_buffer++ = byte(uint32(Reg(_SMARTCARD_RDR)));
				if (!--remaining[1]) Complete(1, true);
			} else Reg(_SMARTCARD_RQR) = _SMARTCARD_RQR_RXFRQ;
			return;
		}
		if ((flags & _SMARTCARD_ISR_EOBF) && (cr1 & _SMARTCARD_CR1_EOBIE)) {
			if (active[1]) Complete(1, true);
			if (version == generation && owned) ClearFlags(_SMARTCARD_ISR_EOBF);
			return;
		}
		if ((flags & _SMARTCARD_ISR_TXE_TXFNF) && (cr1 & _SMARTCARD_CR1_TXEIE) && active[0]) {
			if (remaining[0]) { Reg(_SMARTCARD_TDR) = *transmit_buffer++; --remaining[0]; }
			else {
				Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_TXEIE_POS, false);
				const bool before = config.transmit_completion == SMARTCARDTransmitCompletion::BeforeGuardTime;
				Reg(before ? _SMARTCARD_CR3 : _SMARTCARD_CR1).setof(before ? _SMARTCARD_CR3_TCBGTIE_POS : _SMARTCARD_CR1_TCIE_POS);
			}
			return;
		}
		const bool before = config.transmit_completion == SMARTCARDTransmitCompletion::BeforeGuardTime;
		if (active[0] && (before ? ((flags & _SMARTCARD_ISR_TCBGT) && (cr3 & _SMARTCARD_CR3_TCBGTIE)) :
			((flags & _SMARTCARD_ISR_TC) && (cr1 & _SMARTCARD_CR1_TCIE)))) Complete(0, true);
	}
	bool SMARTCARD_t::setReceiverTimeout(uint32 baud_periods) {
		RegisterGuard guard;
		if (!owned || locked || abort_pending || baud_periods > _SMARTCARD_TIMEOUT_BITS_MAX) { error_code |= _SMARTCARD_ERROR_PARAM; return false; }
		Reg(_SMARTCARD_RTOR).maset(0, 24, baud_periods); config.receiver_timeout_bits = baud_periods; return true;
	}
	bool SMARTCARD_t::enReceiverTimeout(bool enable) {
		RegisterGuard guard;
		if (!owned || locked || abort_pending || active[0]) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
		Reg(_SMARTCARD_CR2).setof(_SMARTCARD_CR2_RTOEN_POS, enable);
		Reg(_SMARTCARD_RTOR).maset(0, 24, config.receiver_timeout_bits);
		if (active[1] && methods[1] != IOMethod::Loop) Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_RTOIE_POS, enable);
		config.receiver_timeout_enable = enable; return true;
	}
	bool SMARTCARD_t::setBlockLength(byte count) {
		RegisterGuard guard;
		if (!owned || locked || abort_pending) { error_code |= _SMARTCARD_ERROR_BUSY; return false; }
		Reg(_SMARTCARD_RTOR).maset(24, 8, count); config.block_length = count;
		if (active[1] && methods[1] != IOMethod::Loop) Reg(_SMARTCARD_CR1).setof(_SMARTCARD_CR1_EOBIE_POS, count != 0);
		return true;
	}
	stduint SMARTCARD_t::getTransmitCount() const {
		RegisterGuard guard;
		stduint left = remaining[0];
		if (dma[0].owned) left = dma[0].stream->getParent()[DMAReg::NDTR[dma[0].stream->getID()]];
		return left <= length[0] ? length[0] - left : 0;
	}
	stduint SMARTCARD_t::getReceiveCount() const {
		RegisterGuard guard;
		stduint left = remaining[1];
		if (dma[1].owned) left = dma[1].stream->getParent()[DMAReg::NDTR[dma[1].stream->getID()]];
		return left <= length[1] ? length[1] - left : 0;
	}
	uint32 SMARTCARD_t::getFlags() const { return owned && uart.isAble() ? uint32(Reg(_SMARTCARD_ISR)) : 0; }
	bool SMARTCARD_t::ClearFlags(uint32 flags) {
		if (!owned) return false;
		const uint32 allowed = _SMARTCARD_STATUS_ERRORS | _SMARTCARD_ISR_IDLE | _SMARTCARD_ISR_TC | _SMARTCARD_ISR_EOBF | _SMARTCARD_ISR_TCBGT;
		if (flags & ~allowed) return false;
		// TCBGT is ISR bit 25 but its write-one-to-clear flag is ICR bit 7.
		Reg(_SMARTCARD_ICR) = (flags & ~uint32(_SMARTCARD_ISR_TCBGT)) | (flags & _SMARTCARD_ISR_TCBGT ? _SMARTCARD_ICR_TCBGTCF : 0U);
		return true;
	}
	bool SMARTCARD_t::SendRequest(uint32 requests) {
		if (!owned || !requests || (requests & ~uint32(_SMARTCARD_RQR_ABRRQ | _SMARTCARD_RQR_SBKRQ | _SMARTCARD_RQR_MMRQ | _SMARTCARD_RQR_RXFRQ | _SMARTCARD_RQR_TXFRQ))) return false;
		Reg(_SMARTCARD_RQR) = requests; return true;
	}
	void SMARTCARD_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (Available()) NVIC.setPriority(getRequest(), preempt, sub_priority);
	}
	bool SMARTCARD_t::enInterrupt(bool enable) const {
		RegisterGuard guard;
		if (!owned || (!enable && (abort_pending || (active[0] && methods[0] != IOMethod::Loop) || (active[1] && methods[1] != IOMethod::Loop)))) return false;
		NVIC.setAble(getRequest(), enable); return true;
	}
}
#endif
