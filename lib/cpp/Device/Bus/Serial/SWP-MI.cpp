// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: [Device] Single Wire Protocol Master Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
// Single Wire Protocol Master Interface, for Smartcard
#include "../../../../../inc/cpp/Device/Bus/Serial/SWP-MI.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../../inc/cpp/Device/SysTick"
#include "../../../../../inc/cpp/Device/NVIC"
#include "../../../../../inc/cpp/Device/RCC/RCC"
extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;
namespace uni {
	namespace {
		SWPMI_t* instance_owner = nullptr;
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		bool CanWait() {
			stduint exception, mask, priority, fault;
			_ASM volatile("mrs %0, ipsr" : "=r"(exception));
			_ASM volatile("mrs %0, primask" : "=r"(mask));
			_ASM volatile("mrs %0, basepri" : "=r"(priority));
			_ASM volatile("mrs %0, faultmask" : "=r"(fault));
			return !exception && !mask && !priority && !fault && uwTickStep && SysTick::getFreq() && (SysTick::ref().CTRL & 3U) == 3U;
		}
		bool Expired(uint32 start, uint32 timeout_ms) {
			return timeout_ms != _SWPMI_TIMEOUT_FOREVER &&
				(!timeout_ms || uint32(SysTick::getTick() - start) >= timeout_ms);
		}
		bool Wait(Reference status, uint32 flags, uint32 start, uint32 timeout_ms, const volatile bool* active = nullptr) {
			for (;;) {
				if (active && !*active) return false;
				if ((uint32(status) & flags) == flags) return true;
				if (!CanWait() || Expired(start, timeout_ms)) return false;
			}
		}
		bool ValidStream(const DMAStream* stream) {
			if (!stream) return true;
			const stduint raw = _IMM(stream), parent = raw >> 8;
			return !(raw & ~stduint(_DEV_MASK_DMA & ~7U)) && (parent == 1 || parent == 2);
		}
	}
	SWPMI_t SWPMI1;
	SWPMI_t::SWPMI_t() {
		for (byte path = 0; path < 2; ++path) { dma[path].owner = this; dma[path].path = path; }
	}
	Reference SWPMI_t::Reg(uint32 offset) const { return Reference(_SWPMI_BASE + offset); }
	bool SWPMI_t::Available() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
	}
	void SWPMI_t::UpdateState() {
		if (!owned) state = SWPMIState::Reset;
		else if ((dma[0].owned && (!active[0] || dma[0].stream->getState() == _DMA_STATE_ERROR)) ||
			(dma[1].owned && (!active[1] || dma[1].stream->getState() == _DMA_STATE_ERROR))) state = SWPMIState::Error;
		else if (active[0] && active[1]) state = SWPMIState::BusyTransmitReceive;
		else if (active[0]) state = SWPMIState::BusyTransmit;
		else if (active[1]) state = SWPMIState::BusyReceive;
		else state = SWPMIState::Ready;
	}
	bool SWPMI_t::setMode(const SWPMIConfig_t& value) {
		if (!Available() || (value.voltage_class != SWPMIVoltageClass::B && value.voltage_class != SWPMIVoltageClass::C) ||
			value.bitrate_divider > 63 ||
			(value.transmit_buffering != SWPMIBufferingMode::Direct && value.transmit_buffering != SWPMIBufferingMode::MultipleBuffers) ||
			(value.receive_buffering != SWPMIBufferingMode::Direct && value.receive_buffering != SWPMIBufferingMode::MultipleBuffers)) return false;
		{
			RegisterGuard guard;
			if (locked || callback_depth || active[0] || active[1] || dma[0].owned || dma[1].owned ||
				(instance_owner && instance_owner != this)) return false;
			RCC[RCCReg::APB1HENR].setof(_SWPMI_RCC_POSITION);
			if (!RCC[RCCReg::APB1HENR].bitof(_SWPMI_RCC_POSITION)) return false;
			if (!owned && (uint32(Reg(_SWPMI_CR)) & (_SWPMI_CR_SWPACT | _SWPMI_CR_SWPEN))) return false;
			instance_owner = this; owned = locked = true; state = SWPMIState::Busy;
			Reg(_SWPMI_IER) = 0;
			Reg(_SWPMI_CR) &= ~uint32(_SWPMI_CR_SWPACT | _SWPMI_CR_SWPEN | _SWPMI_CR_RXDMA | _SWPMI_CR_TXDMA | _SWPMI_CR_RXMODE | _SWPMI_CR_TXMODE);
			Reg(_SWPMI_ICR) = _SWPMI_CLEARABLE_FLAGS;
			Reg(_SWPMI_OR).setof(_SWPMI_OR_CLASS_Pos, value.voltage_class == SWPMIVoltageClass::B);
			Reg(_SWPMI_BRR) = value.bitrate_divider;
			Reg(_SWPMI_CR).setof(_SWPMI_CR_TXMODE_Pos, value.transmit_buffering == SWPMIBufferingMode::MultipleBuffers);
			Reg(_SWPMI_CR).setof(_SWPMI_CR_RXMODE_Pos, value.receive_buffering == SWPMIBufferingMode::MultipleBuffers);
			error_code = 0; waiting_transmit = false;
			Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPEN_Pos);
		}
		const uint32 start = uint32(SysTick::getTick());
		const bool ready = Wait(Reg(_SWPMI_ISR), _SWPMI_ISR_RDYF, start, value.ready_timeout_ms);
		RegisterGuard guard;
		locked = false;
		if (!ready) {
			error_code |= _SWPMI_ERROR_TIMEOUT;
			Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPEN_Pos, false);
			owned = false; instance_owner = nullptr; state = SWPMIState::Timeout; return false;
		}
		config = value;
		Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPACT_Pos);
		state = SWPMIState::Ready; return true;
	}
	void SWPMI_t::DisablePath(byte path) {
		Reg(_SWPMI_IER) &= ~uint32(path ? _SWPMI_RECEIVE_INTERRUPTS : _SWPMI_TRANSMIT_INTERRUPTS);
		Reg(_SWPMI_CR).setof(path ? _SWPMI_CR_RXDMA_Pos : _SWPMI_CR_TXDMA_Pos, false);
		// TCF is shared; normal-DMA transmit completion must be handled only after TXBEF.
		Reg(_SWPMI_IER).setof(_SWPMI_IER_TCIE_Pos, false);
		if (!path) waiting_transmit = false;
	}
	bool SWPMI_t::ReleaseDMA(byte path) {
		Binding& binding = dma[path];
		if (!binding.owned) return true;
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		const byte id = stream.getID();
		stream.setInterruptSub(false);
		Reference control = parent[DMAReg::CR[id]];
		control.setof(_DMA_SxCR_POS_EN, false);
		uint32 polls = _SWPMI_DMA_STOP_POLL_LIMIT;
		while (control.bitof(_DMA_SxCR_POS_EN) && polls) --polls;
		if (control.bitof(_DMA_SxCR_POS_EN)) {
			error_code |= _SWPMI_ERROR_DMA | _SWPMI_ERROR_TIMEOUT;
			parent.streamStates[id] = _DMA_STATE_ERROR; state = SWPMIState::Error; return false;
		}
		const stduint left = parent[DMAReg::NDTR[id]];
		if (left <= length[path]) remaining[path] = left;
		const byte shift = (id & 2U ? 16 : 0) + (id & 1U ? 6 : 0);
		parent[id < 4 ? DMAReg::LIFCR : DMAReg::HIFCR] = 0x3FU << shift;
		parent.streamStates[id] = _DMA_STATE_READY;
		_ASM volatile("dmb sy" : : : "memory");
		stream.setCallbacks(binding.saved); binding.owned = false; return true;
	}
	bool SWPMI_t::canMode() {
		RegisterGuard guard;
		if (!owned || locked || callback_depth) return false;
		Reg(_SWPMI_IER) = 0;
		Reg(_SWPMI_CR) &= ~uint32(_SWPMI_CR_RXDMA | _SWPMI_CR_TXDMA);
		const bool tx = ReleaseDMA(0), rx = ReleaseDMA(1);
		if (!tx || !rx) return false;
		Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPACT_Pos, false);
		Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPEN_Pos, false);
		Reg(_SWPMI_ICR) = _SWPMI_CLEARABLE_FLAGS;
		active[0] = active[1] = waiting_transmit = false;
		transmit_buffer = nullptr; receive_buffer = nullptr;
		owned = false; instance_owner = nullptr; error_code = 0; state = SWPMIState::Reset; return true;
	}
	bool SWPMI_t::setDMA(const DMAStream* transmit, const DMAStream* receive) {
		RegisterGuard guard;
		if (!ValidStream(transmit) || !ValidStream(receive) || (transmit && transmit == receive) || locked || callback_depth ||
			active[0] || active[1] || dma[0].owned || dma[1].owned) return false;
		if ((transmit && (transmit->getState() == _DMA_STATE_BUSY || transmit->getState() == _DMA_STATE_ABORT)) ||
			(receive && (receive->getState() == _DMA_STATE_BUSY || receive->getState() == _DMA_STATE_ABORT))) return false;
		dma[0].stream = transmit; dma[1].stream = receive; return true;
	}
	bool SWPMI_t::StartDMA(byte path, pureptr_t memory, stduint count) {
		Binding& binding = dma[path];
		if (!binding.stream || !ValidStream(binding.stream) || callback_depth) return false;
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		if (!parent.enClock()) return false;
		const byte id = stream.getID();
		Reference control = parent[DMAReg::CR[id]];
		if (binding.owned || control.bitof(_DMA_SxCR_POS_EN) || stream.getState() == _DMA_STATE_BUSY ||
			stream.getState() == _DMA_STATE_ABORT || parent.streamCallbacks[id].HasHandler()) return false;
		binding.circular = control.bitof(_DMA_SxCR_POS_CIRC);
		binding.saved = parent.streamCallbacks[id];
		if (!stream[0].setMode(path != 0, path == 0, false, true, binding.circular, DMADataWidth::Word, DMADataWidth::Word)) return false;
		control.setof(_DMA_SxCR_POS_PFCTRL, false);
		stream.setRequest(path ? _SWPMI_DMA_RECEIVE_REQUEST : _SWPMI_DMA_TRANSMIT_REQUEST);
		DMAStreamCallbacks callbacks;
		callbacks.Complete = DMAComplete; callbacks.HalfComplete = DMAHalfComplete; callbacks.Error = DMAError; callbacks.Context = &binding;
		stream.setCallbacks(callbacks); binding.owned = true;
		_ASM volatile("dmb sy" : : : "memory");
		const pureptr_t data_register = (pureptr_t)(_SWPMI_BASE + (path ? _SWPMI_RDR : _SWPMI_TDR));
		if (!stream.Transfer(path ? memory : data_register, path ? data_register : memory, count, IOMethod::Rupt)) {
			ReleaseDMA(path); return false;
		}
		return true;
	}
	bool SWPMI_t::Transfer(byte path, const uint32* source, uint32* destination, stduint count, IOMethod method, uint32 timeout_ms) {
		const stduint address = path ? _IMM(destination) : _IMM(source);
		if (!owned || !address || (address & 3U) || !count || count > _SWPMI_TRANSFER_MAX ||
			address + count * sizeof(uint32) - 1 < address ||
			(method != IOMethod::Loop && method != IOMethod::Rupt && method != IOMethod::DMA)) return false;
		const uint32 start = uint32(SysTick::getTick());
		{
			RegisterGuard guard;
			if (!owned || locked || callback_depth || active[path] || dma[path].owned || state == SWPMIState::Error ||
				!Reg(_SWPMI_CR).bitof(_SWPMI_CR_SWPEN_Pos)) return false;
			locked = true; error_code = 0; methods[path] = method;
			length[path] = remaining[path] = count; active[path] = true;
			if (path) receive_buffer = destination; else transmit_buffer = source;
			DisablePath(path);
			Reg(_SWPMI_ICR) = path ? (_SWPMI_ISR_RXBFF | _SWPMI_ISR_RXBERF | _SWPMI_ISR_RXOVRF) :
				(_SWPMI_ISR_TXBEF | _SWPMI_ISR_TXUNRF | _SWPMI_ISR_TCF);
			UpdateState();
			if (method == IOMethod::DMA && !StartDMA(path, (pureptr_t)(path ? destination : source), count)) {
				error_code |= _SWPMI_ERROR_DMA; active[path] = dma[path].owned; locked = false; UpdateState();
				if (dma[path].owned) state = SWPMIState::Error;
				return false;
			}
			Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPACT_Pos);
			if (method != IOMethod::Loop) {
				Reg(_SWPMI_IER) |= path ? (_SWPMI_IER_RXBERIE | _SWPMI_IER_RXOVRIE) : _SWPMI_IER_TXUNRIE;
				if (method == IOMethod::DMA) Reg(_SWPMI_CR).setof(path ? _SWPMI_CR_RXDMA_Pos : _SWPMI_CR_TXDMA_Pos);
				else Reg(_SWPMI_IER) |= path ? (_SWPMI_IER_RIE | _SWPMI_IER_RXBFIE) : (_SWPMI_IER_TIE | _SWPMI_IER_TXBEIE);
				NVIC.setAble(getRequest()); locked = false; return true;
			}
			locked = false;
		}
		bool success = true;
		while (remaining[path]) {
			if (!Wait(Reg(_SWPMI_ISR), path ? _SWPMI_ISR_RXNE : _SWPMI_ISR_TXE, start, timeout_ms, &active[path])) { success = false; break; }
			RegisterGuard guard;
			if (!owned || !active[path]) { success = false; break; }
			if (path) *receive_buffer++ = uint32(Reg(_SWPMI_RDR));
			else Reg(_SWPMI_TDR) = *transmit_buffer++;
			--remaining[path];
		}
		if (success && !path) success = Wait(Reg(_SWPMI_ISR), _SWPMI_ISR_TXBEF, start, timeout_ms, &active[path]);
		RegisterGuard guard;
		if (!active[path]) return false;
		if (!success) { Fail(byte(1U << path), _SWPMI_ERROR_TIMEOUT, false); return false; }
		if (path && Reg(_SWPMI_ISR).bitof(_SWPMI_ISR_RXBFF_Pos)) Reg(_SWPMI_ICR) = _SWPMI_ISR_RXBFF;
		return Complete(path, false);
	}
	bool SWPMI_t::Transmit(const uint32* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(0, data, nullptr, count, method, timeout_ms); }
	bool SWPMI_t::Receive(uint32* data, stduint count, IOMethod method, uint32 timeout_ms) { return Transfer(1, nullptr, data, count, method, timeout_ms); }
	void SWPMI_t::Notify(byte path, bool half) {
		const stduint progress = Count(path);
		++callback_depth; reporting[path] = true;
		callback_count[path] = half ? progress : length[path] - remaining[path];
		if (methods[path] == IOMethod::DMA && dma[path].circular && !half) callback_count[path] = length[path];
		if (!path && half && handler_transmit_half_complete) handler_transmit_half_complete(*this, handler_context);
		if (path && half && handler_receive_half_complete) handler_receive_half_complete(*this, handler_context);
		if (!path && !half && handler_transmit_complete) handler_transmit_complete(*this, handler_context);
		if (path && !half && handler_receive_complete) handler_receive_complete(*this, handler_context);
		reporting[path] = false; --callback_depth;
	}
	void SWPMI_t::NotifyError() {
		++callback_depth;
		if (handler_error) handler_error(*this, handler_context);
		--callback_depth;
	}
	bool SWPMI_t::Complete(byte path, bool notify) {
		DisablePath(path);
		if (!ReleaseDMA(path)) { if (notify) NotifyError(); return false; }
		active[path] = false; UpdateState();
		if (notify) Notify(path, false);
		return true;
	}
	void SWPMI_t::Fail(byte paths, uint32 errors, bool notify) {
		error_code |= errors;
		bool failed_cleanup = false;
		for (byte path = 0; path < 2; ++path) {
			if (!(paths & (1U << path))) continue;
			DisablePath(path);
			if (ReleaseDMA(path)) active[path] = false;
			else failed_cleanup = true;
		}
		UpdateState();
		if (failed_cleanup) state = SWPMIState::Error;
		if (notify) NotifyError();
	}
	void SWPMI_t::DMAComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		SWPMI_t& device = *binding.owner;
		RegisterGuard guard;
		const byte path = binding.path;
		if (!binding.owned || !device.active[path]) return;
		if (binding.circular) { device.Notify(path, false); return; }
		device.remaining[path] = 0;
		device.Reg(_SWPMI_CR).setof(path ? _SWPMI_CR_RXDMA_Pos : _SWPMI_CR_TXDMA_Pos, false);
		if (path) { device.Complete(path, true); return; }
		// Normal DMA completion is not protocol completion: arm TXBEF without waiting in this IRQ.
		device.waiting_transmit = true;
		device.completion_started_ms = uint32(SysTick::getTick());
		device.Reg(_SWPMI_IER).setof(_SWPMI_IER_TXBEIE_Pos);
		NVIC.setAble(device.getRequest());
	}
	void SWPMI_t::DMAHalfComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		SWPMI_t& device = *binding.owner;
		RegisterGuard guard;
		if (binding.owned && device.active[binding.path]) device.Notify(binding.path, true);
	}
	void SWPMI_t::DMAError(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		SWPMI_t& device = *binding.owner;
		RegisterGuard guard;
		if (binding.owned) device.Fail(byte(1U << binding.path), _SWPMI_ERROR_DMA, true);
	}
	bool SWPMI_t::StopDMA() {
		RegisterGuard guard;
		if (!owned || locked) return false;
		bool success = true;
		for (byte path = 0; path < 2; ++path) {
			if (!dma[path].owned && !(active[path] && methods[path] == IOMethod::DMA)) continue;
			DisablePath(path);
			if (!ReleaseDMA(path)) success = false;
			else active[path] = false;
		}
		if (success && !active[0] && !active[1]) Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPACT_Pos, false);
		UpdateState();
		if (!success) state = SWPMIState::Error;
		return success;
	}
	void SWPMI_t::Poll() {
		RegisterGuard guard;
		if (!owned || locked || callback_depth || !waiting_transmit || !active[0]) return;
		if (Reg(_SWPMI_ISR).bitof(_SWPMI_ISR_TXBEF_Pos)) return;
		if (Expired(completion_started_ms, config.transmit_completion_timeout_ms)) Fail(1, _SWPMI_ERROR_TIMEOUT, true);
	}
	void SWPMI_t::Rupt() {
		RegisterGuard guard;
		if (!owned || locked) return;
		const uint32 status = Reg(_SWPMI_ISR), enables = Reg(_SWPMI_IER), pending = status & enables;
		uint32 errors = 0;
		byte paths = 0;
		if (pending & _SWPMI_ISR_RXBERF) { errors |= _SWPMI_ERROR_CRC; paths |= 2; }
		if (pending & _SWPMI_ISR_RXOVRF) { errors |= _SWPMI_ERROR_RECEIVE_OVERRUN; paths |= 2; }
		if (pending & _SWPMI_ISR_TXUNRF) { errors |= _SWPMI_ERROR_TRANSMIT_UNDERRUN; paths |= 1; }
		if (errors) {
			Reg(_SWPMI_ICR) = pending & (_SWPMI_ISR_RXBERF | _SWPMI_ISR_RXOVRF | _SWPMI_ISR_TXUNRF);
			Fail(paths, errors, true); return;
		}
		if (active[1] && methods[1] == IOMethod::Rupt && (pending & _SWPMI_ISR_RXNE) && remaining[1]) {
			*receive_buffer++ = uint32(Reg(_SWPMI_RDR)); --remaining[1];
			if (!remaining[1]) {
				Reg(_SWPMI_IER).setof(_SWPMI_IER_RIE_Pos, false);
				Notify(1, false);
			}
		}
		if (active[0] && methods[0] == IOMethod::Rupt && (pending & _SWPMI_ISR_TXE)) {
			if (remaining[0]) { Reg(_SWPMI_TDR) = *transmit_buffer++; --remaining[0]; }
			if (!remaining[0]) Reg(_SWPMI_IER) &= ~uint32(_SWPMI_IER_TIE | _SWPMI_IER_TXUNRIE);
		}
		if ((pending & _SWPMI_ISR_TXBEF) && active[0] &&
			(methods[0] == IOMethod::Rupt || waiting_transmit)) {
			Reg(_SWPMI_ICR) = _SWPMI_ISR_TXBEF;
			Complete(0, true);
		}
		if ((pending & _SWPMI_ISR_RXBFF) && active[1] && methods[1] == IOMethod::Rupt) {
			Reg(_SWPMI_ICR) = _SWPMI_ISR_RXBFF;
			Complete(1, false);
		}
		// Quiesce manually enabled data sources when no operation owns that direction.
		if (!active[0]) {
			Reg(_SWPMI_IER).setof(_SWPMI_IER_TIE_Pos, false);
			if (pending & _SWPMI_ISR_TXBEF) Reg(_SWPMI_ICR) = _SWPMI_ISR_TXBEF;
		}
		if (!active[1]) {
			Reg(_SWPMI_IER).setof(_SWPMI_IER_RIE_Pos, false);
			if (pending & _SWPMI_ISR_RXBFF) Reg(_SWPMI_ICR) = _SWPMI_ISR_RXBFF;
		}
		if (pending & _SWPMI_ISR_TCF) {
			Reg(_SWPMI_ICR) = _SWPMI_ISR_TCF;
			Reg(_SWPMI_IER).setof(_SWPMI_IER_TCIE_Pos, false);
		}
		if (pending & _SWPMI_ISR_SRF) Reg(_SWPMI_ICR) = _SWPMI_ISR_SRF;
		if (pending & _SWPMI_ISR_RDYF) Reg(_SWPMI_ICR) = _SWPMI_ISR_RDYF;
	}
	stduint SWPMI_t::Count(byte path) const {
		RegisterGuard guard;
		if (reporting[path]) return callback_count[path];
		if (dma[path].owned && !(!path && waiting_transmit)) {
			const stduint left = dma[path].stream->getParent()[DMAReg::NDTR[dma[path].stream->getID()]];
			return left <= length[path] ? length[path] - left : 0;
		}
		return length[path] - remaining[path];
	}
	stduint SWPMI_t::getTransmitCount() const { return Count(0); }
	stduint SWPMI_t::getReceiveCount() const { return Count(1); }
	uint32 SWPMI_t::getFlags() const { return owned ? uint32(Reg(_SWPMI_ISR)) : 0; }
	bool SWPMI_t::ClearFlags(uint32 flags) {
		RegisterGuard guard;
		if (!owned || locked || active[0] || active[1] || (flags & ~uint32(_SWPMI_CLEARABLE_FLAGS))) return false;
		Reg(_SWPMI_ICR) = flags; return true;
	}
	uint32 SWPMI_t::getInterrupts() const { return owned ? uint32(Reg(_SWPMI_IER)) : 0; }
	bool SWPMI_t::enInterrupts(uint32 mask, bool enable) {
		RegisterGuard guard;
		if (!owned || locked || active[0] || active[1] || (mask & ~uint32(_SWPMI_INTERRUPT_MASK))) return false;
		if (enable) Reg(_SWPMI_IER) |= mask; else Reg(_SWPMI_IER) &= ~mask;
		return true;
	}
	void SWPMI_t::setInterruptPriority(byte preempt, byte sub_priority) const { if (Available()) NVIC.setPriority(getRequest(), preempt, sub_priority); }
	bool SWPMI_t::enInterrupt(bool enable) const {
		RegisterGuard guard;
		if (!owned || (!enable && ((active[0] && methods[0] != IOMethod::Loop) || (active[1] && methods[1] != IOMethod::Loop)))) return false;
		NVIC.setAble(getRequest(), enable); return true;
	}
	bool SWPMI_t::enLoopback(bool enable) {
		RegisterGuard guard;
		if (!owned || locked || callback_depth || active[0] || active[1] || Reg(_SWPMI_CR).bitof(_SWPMI_CR_SWPACT_Pos)) return false;
		Reg(_SWPMI_CR).setof(_SWPMI_CR_LPBK_Pos, enable); return true;
	}
	bool SWPMI_t::enAble(bool enable) {
		RegisterGuard guard;
		if (!owned || locked || callback_depth || active[0] || active[1] || dma[0].owned || dma[1].owned ||
			(enable && !Reg(_SWPMI_CR).bitof(_SWPMI_CR_SWPEN_Pos))) return false;
		Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPACT_Pos, enable); return true;
	}
	bool SWPMI_t::enTransceiver(bool enable) {
		{
			RegisterGuard guard;
			if (!owned || locked || callback_depth || active[0] || active[1] || dma[0].owned || dma[1].owned || Reg(_SWPMI_CR).bitof(_SWPMI_CR_SWPACT_Pos)) return false;
			if (Reg(_SWPMI_CR).bitof(_SWPMI_CR_SWPEN_Pos) == enable) return true;
			locked = true;
			if (!enable) Reg(_SWPMI_ICR) = _SWPMI_ISR_RDYF;
			Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPEN_Pos, enable);
		}
		const bool ready = !enable || Wait(Reg(_SWPMI_ISR), _SWPMI_ISR_RDYF, uint32(SysTick::getTick()), config.ready_timeout_ms);
		RegisterGuard guard;
		locked = false;
		if (!ready) { Reg(_SWPMI_CR).setof(_SWPMI_CR_SWPEN_Pos, false); error_code |= _SWPMI_ERROR_TIMEOUT; }
		return ready;
	}
	void DispatchSWPMIRupt() { if (instance_owner) instance_owner->Rupt(); }
}
#endif
