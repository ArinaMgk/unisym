// UTF-8 CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) Basic Direct Memory Access
// Codifiers: @dosconio: 20260816~;
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
// Dependens: RCC, NVIC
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

#include "../../../inc/cpp/Device/BDMA"
#if defined(_MCU_STM32H7x)
#include "../../../inc/cpp/Device/NVIC"
#include "../../../inc/cpp/Device/SysTick"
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
		bool Contains(stduint base, stduint size, stduint address, stduint bytes) {
			return bytes && address >= base && address - base < size && bytes <= size - (address - base);
		}
		bool PollClockReady() {
			stduint exception, mask, priority_mask, fault_mask;
			_ASM volatile("mrs %0, ipsr" : "=r"(exception));
			_ASM volatile("mrs %0, primask" : "=r"(mask));
			_ASM volatile("mrs %0, basepri" : "=r"(priority_mask));
			_ASM volatile("mrs %0, faultmask" : "=r"(fault_mask));
			const uint32 required = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
			return !exception && !mask && !priority_mask && !fault_mask && SysTick::getFreq() &&
				uwTickStep && (SysTick::ref().CTRL & required) == required;
		}
	}
	BDMA_t BDMA, BDMA1(1);
	BDMA_t& BDMA2 = BDMA;
	bool BDMA_t::IsDualInstance() const {
		return _IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B';
	}
	bool BDMA_t::Available() const {
		if (instance > 1 || _IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		const bool supported = (a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		return supported && instance <= 1 && (!instance || IsDualInstance());
	}
	bool BDMA_t::ValidChannel(byte channel) const { return channel < _BDMA_CHANNEL_COUNT && Available(); }
	stduint BDMA_t::Address() const { return instance ? _BDMA_DFSDM_BASE : _BDMA_GENERAL_BASE; }
	Reference BDMA_t::operator[](BDMAReg::BDMARegType idx) {
		return Reference(Address() + stduint(idx) * _BDMA_REGISTER_STRIDE);
	}
	Reference BDMA_t::ChannelRegister(byte channel, byte word) const {
		return Reference(Address() + _BDMA_CHANNEL_OFFSET + channel * _BDMA_CHANNEL_STRIDE + word * _BDMA_REGISTER_STRIDE);
	}
	bool BDMA_t::enClock(bool ena) {
		if (!Available()) return false;
		RegisterGuard guard;
		Reference gate(instance ? _BDMA_RCC_AHB2_ENABLE_ADDR : _BDMA_RCC_AHB4_ENABLE_ADDR);
		const byte position = instance ? _BDMA_RCC_AHB2_POSITION : _BDMA_RCC_AHB4_POSITION;
		if (!ena && gate.bitof(position)) {
			for (byte channel = 0; channel < _BDMA_CHANNEL_COUNT; ++channel)
				if (channelStates[channel] == _BDMA_STATE_BUSY || ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_EN)) return false;
		}
		gate.setof(position, ena);
		return gate.bitof(position) == ena;
	}
	bool BDMA_t::StopChannel(byte channel) {
		Reference control = ChannelRegister(channel, 0);
		control.setof(_BDMA_CCR_POS_TCIE, false);
		control.setof(_BDMA_CCR_POS_HTIE, false);
		control.setof(_BDMA_CCR_POS_TEIE, false);
		control.setof(_BDMA_CCR_POS_EN, false);
		for (uint32 count = 0; count < _BDMA_STOP_POLL_LIMIT; ++count)
			if (!control.bitof(_BDMA_CCR_POS_EN)) return true;
		channel_errors[channel] |= _DMA_ERROR_TIMEOUT;
		channelStates[channel] = _BDMA_STATE_TIMEOUT;
		return false;
	}
	bool BDMA_t::enAble(byte channel, bool ena) {
		if (!ValidChannel(channel)) return false;
		RegisterGuard guard;
		if (!ena) return Abort(channel);
		if (channelStates[channel] != _BDMA_STATE_READY || !transfer_prepared[channel]) return false;
		if (!ChannelRegister(channel, 1).masof(0, _BDMA_COUNT_WIDTH)) return false;
		++channel_generation[channel];
		_ASM volatile("dmb" : : : "memory");
		ChannelRegister(channel, 0).setof(_BDMA_CCR_POS_EN);
		channelStates[channel] = _BDMA_STATE_BUSY;
		return true;
	}
	bool BDMA_t::setMode(byte channel, bool from_periph, bool to_periph,
		bool periph_inc, bool memory_inc, stduint periph_align, stduint memory_align,
		bool circular_mode, byte priority) {
		if (!ValidChannel(channel)) return false;
		RegisterGuard guard;
		if ((from_periph && to_periph) || (instance && (!from_periph || to_periph || periph_inc)) ||
			(!from_periph && !to_periph && circular_mode) || priority > 3 ||
			(periph_align != 1 && periph_align != 2 && periph_align != 4) ||
			(memory_align != 1 && memory_align != 2 && memory_align != 4)) {
			channel_errors[channel] |= _DMA_ERROR_PARAM;
			return false;
		}
		if (!enClock()) return false;
		if (channelStates[channel] == _BDMA_STATE_BUSY || ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_EN)) {
			channel_errors[channel] |= _DMA_ERROR_BUSY;
			return false;
		}
		Reference control = ChannelRegister(channel, 0);
		control = 0U;
		control.setof(_BDMA_CCR_POS_DIR, to_periph);
		control.setof(_BDMA_CCR_POS_MEM2MEM, !from_periph && !to_periph);
		control.setof(_BDMA_CCR_POS_PINC, periph_inc);
		control.setof(_BDMA_CCR_POS_MINC, memory_inc);
		control.maset(_BDMA_CCR_POS_PSIZE, 2, periph_align >> 1);
		control.maset(_BDMA_CCR_POS_MSIZE, 2, memory_align >> 1);
		control.maset(_BDMA_CCR_POS_PL, 2, priority);
		control.setof(_BDMA_CCR_POS_CIRC, circular_mode);
		self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
		ChannelRegister(channel, 1) = 0U;
		ChannelRegister(channel, 4) = 0U;
		if (!instance) {
			// Preserve an existing request and synchronization setup; flags are cleared by writing their mask.
			Reference(_BDMA_MUX_BASE + _BDMA_MUX_CLEAR_OFFSET) = uint32(1U << channel);
		}
		request_valid[channel] = true;
		transfer_prepared[channel] = false;
		channel_errors[channel] = _DMA_ERROR_NONE;
		++channel_generation[channel];
		channelStates[channel] = _BDMA_STATE_READY;
		return true;
	}
	bool BDMA_t::ValidateTransfer(byte channel, pureptr_t dst_addr, pureptr_t src_addr, stduint length) {
		if (!length || length > _BDMA_COUNT_MAX || !dst_addr || !src_addr || !request_valid[channel]) return false;
		Reference control = ChannelRegister(channel, 0);
		const stduint peripheral_size = 1U << control.masof(_BDMA_CCR_POS_PSIZE, 2);
		const stduint memory_size = 1U << control.masof(_BDMA_CCR_POS_MSIZE, 2);
		if (peripheral_size > 4 || memory_size > 4 || control.bitof(_BDMA_CCR_POS_DBM)) return false;
		const bool transmit = control.bitof(_BDMA_CCR_POS_DIR), memory_copy = control.bitof(_BDMA_CCR_POS_MEM2MEM);
		const stduint peripheral = _IMM(transmit ? dst_addr : src_addr), memory = _IMM(transmit ? src_addr : dst_addr);
		if ((peripheral & (peripheral_size - 1U)) || (memory & (memory_size - 1U))) return false;
		const stduint peripheral_bytes = control.bitof(_BDMA_CCR_POS_PINC) ? length * peripheral_size : peripheral_size;
		const stduint memory_bytes = control.bitof(_BDMA_CCR_POS_MINC) ? length * memory_size : memory_size;
		if (memory_copy && (control.bitof(_BDMA_CCR_POS_CIRC) || (!instance &&
			Reference(_BDMA_MUX_BASE + channel * _BDMA_REGISTER_STRIDE).masof(_BDMA_MUX_REQUEST_POSITION, _BDMA_MUX_REQUEST_WIDTH)))) return false;
		if (instance) {
			const stduint filter = _BDMA_DFSDM1_BASE + _BDMA_DFSDM_FILTER_OFFSET + channel * _BDMA_DFSDM_FILTER_STRIDE;
			const bool data_register = Contains(filter + _BDMA_DFSDM_INJECTED_OFFSET, 4, peripheral, peripheral_bytes) ||
				Contains(filter + _BDMA_DFSDM_REGULAR_OFFSET, 4, peripheral, peripheral_bytes);
			return !transmit && !memory_copy && data_register && Contains(_BDMA_AHB_SRAM_BASE, _BDMA_AHB_SRAM_SIZE, memory, memory_bytes);
		}
		const char family = _IDN_BOARD[7];
		const stduint sram_size = IsDualInstance() ? _BDMA_SRAM_SIZE_H7AB :
			(family == '2' || family == '3' ? _BDMA_SRAM_SIZE_H72_H73 : _BDMA_SRAM_SIZE_CLASSIC);
		const bool memory_ok = Contains(_BDMA_SRD_SRAM_BASE, sram_size, memory, memory_bytes) ||
			Contains(_BDMA_BACKUP_SRAM_BASE, _BDMA_BACKUP_SRAM_SIZE, memory, memory_bytes);
		const bool peripheral_memory = Contains(_BDMA_SRD_SRAM_BASE, sram_size, peripheral, peripheral_bytes) ||
			Contains(_BDMA_BACKUP_SRAM_BASE, _BDMA_BACKUP_SRAM_SIZE, peripheral, peripheral_bytes);
		const bool peripheral_ok = peripheral_memory || (!memory_copy &&
			(Contains(_BDMA_APB4_BASE, _BDMA_APB4_SIZE, peripheral, peripheral_bytes) ||
			 Contains(_BDMA_AHB4_BASE, _BDMA_AHB4_SIZE, peripheral, peripheral_bytes)));
		return memory_ok && peripheral_ok;
	}
	void BDMA_t::setTransfer(byte channel, pureptr_t dst_addr, pureptr_t src_addr, stduint leng) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		if (channelStates[channel] != _BDMA_STATE_READY || ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_EN)) {
			channel_errors[channel] |= _DMA_ERROR_BUSY;
			return;
		}
		transfer_prepared[channel] = false;
		if (!ValidateTransfer(channel, dst_addr, src_addr, leng)) { channel_errors[channel] |= _DMA_ERROR_PARAM; return; }
		const bool transmit = ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_DIR);
		ChannelRegister(channel, 1) = uint32(leng);
		ChannelRegister(channel, 2) = uint32(_IMM(transmit ? dst_addr : src_addr));
		ChannelRegister(channel, 3) = uint32(_IMM(transmit ? src_addr : dst_addr));
		transfer_prepared[channel] = true;
	}
	void BDMA_t::setRequest(byte channel, stduint request_id) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		if (channelStates[channel] == _BDMA_STATE_BUSY) { channel_errors[channel] |= _DMA_ERROR_BUSY; return; }
		if (instance || request_id > (IsDualInstance() ? _BDMA_MUX_DFSDM2_REQUEST : _BDMA_MUX_REQUEST_MAX)) {
			channel_errors[channel] |= instance ? _DMA_ERROR_NOT_SUPPORTED : _DMA_ERROR_PARAM;
			if (!instance) request_valid[channel] = false;
			return;
		}
		if (!enClock() || ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_EN)) { channel_errors[channel] |= _DMA_ERROR_BUSY; return; }
		Reference(_BDMA_MUX_BASE + channel * _BDMA_REGISTER_STRIDE).maset(_BDMA_MUX_REQUEST_POSITION, _BDMA_MUX_REQUEST_WIDTH, request_id);
		request_valid[channel] = true;
	}
	void BDMA_t::setCallbacks(byte channel, const DMAStreamCallbacks& callbacks) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		if (channelStates[channel] == _BDMA_STATE_BUSY) { channel_errors[channel] |= _DMA_ERROR_BUSY; return; }
		if (callbacks.Memory1Complete || callbacks.Memory1HalfComplete) { channel_errors[channel] |= _DMA_ERROR_NOT_SUPPORTED; return; }
		channel_callbacks[channel] = callbacks;
	}
	DMAStreamCallbacks BDMA_t::getCallbacks(byte channel) const {
		RegisterGuard guard;
		return ValidChannel(channel) ? channel_callbacks[channel] : DMAStreamCallbacks();
	}
	uint32 BDMA_t::getError(byte channel) const { return ValidChannel(channel) ? channel_errors[channel] : _DMA_ERROR_PARAM; }
	byte BDMA_t::getState(byte channel) const { return ValidChannel(channel) ? channelStates[channel] : _BDMA_STATE_ERROR; }
	void BDMA_t::Notify(byte channel, byte event) {
		const DMAStreamCallbacks callbacks = channel_callbacks[channel];
		DMAStreamHandler handler = nullptr;
		Handler_t legacy = nullptr;
		switch (event) {
		case _BDMA_NOTIFY_COMPLETE: handler = callbacks.Complete; legacy = XferCpltCallback; break;
		case _BDMA_NOTIFY_HALF: handler = callbacks.HalfComplete; legacy = XferHalfCallback; break;
		case _BDMA_NOTIFY_ERROR: handler = callbacks.Error; legacy = XferErrorCallback; break;
		case _BDMA_NOTIFY_ABORT: handler = callbacks.Abort; legacy = XferAbortCallback; break;
		}
		if (handler) handler(callbacks.Context);
		else if (!callbacks.HasHandler() && !callbacks.Context && legacy) legacy();
	}
	void BDMA_t::setInterruptSub(bool ena_total, byte channel) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		const auto& callbacks = channel_callbacks[channel];
		const bool own = callbacks.HasHandler() || callbacks.Context;
		Reference control = ChannelRegister(channel, 0);
		control.setof(_BDMA_CCR_POS_TCIE, ena_total);
		control.setof(_BDMA_CCR_POS_TEIE, ena_total);
		control.setof(_BDMA_CCR_POS_HTIE, ena_total && (own ? callbacks.HalfComplete != nullptr : XferHalfCallback != nullptr));
	}
	void BDMA_t::setInterruptPriority(byte channel, byte preempt, byte sub_priority) {
		if (!ValidChannel(channel)) return;
		NVIC.setPriority(Request_t(instance ? _BDMA_IRQ_DFSDM : _BDMA_IRQ_FIRST + channel), preempt, sub_priority);
	}
	void BDMA_t::enInterruptNVIC(byte channel, bool ena) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		if (ena) nvic_users |= byte(1U << channel);
		else nvic_users &= byte(~(1U << channel));
		NVIC.setAble(Request_t(instance ? _BDMA_IRQ_DFSDM : _BDMA_IRQ_FIRST + channel), instance ? nvic_users != 0 : ena);
		if (!instance) NVIC.setAble(Request_t(_BDMA_IRQ_MUX), nvic_users != 0);
	}
	bool BDMA_t::Transfer(byte channel, pureptr_t dst_addr, pureptr_t src_addr, stduint leng, IOMethod method) {
		if (!ValidChannel(channel)) return false;
		if (method != IOMethod::Loop && method != IOMethod::Rupt) { channel_errors[channel] |= _DMA_ERROR_NOT_SUPPORTED; return false; }
		if (method == IOMethod::Loop && !PollClockReady()) { channel_errors[channel] |= _DMA_ERROR_PARAM; return false; }
		const uint64 interrupts = (uint64(_BDMA_TIMEOUT_MS) * SysTick::getFreq() + _BDMA_MILLISECONDS_PER_SECOND - 1U) /
			_BDMA_MILLISECONDS_PER_SECOND + 1U;
		const uint64 duration = interrupts * uwTickStep;
		if (method == IOMethod::Loop && duration > _BDMA_TICK_MAX) { channel_errors[channel] |= _DMA_ERROR_PARAM; return false; }
		uint32 generation;
		{
			RegisterGuard guard;
			if (channelStates[channel] != _BDMA_STATE_READY || ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_EN)) {
				channel_errors[channel] |= _DMA_ERROR_BUSY;
				return false;
			}
			if (!ValidateTransfer(channel, dst_addr, src_addr, leng)) { channel_errors[channel] |= _DMA_ERROR_PARAM; return false; }
			setTransfer(channel, dst_addr, src_addr, leng);
			channel_errors[channel] = _DMA_ERROR_NONE;
			self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
			if (!instance) {
				Reference(_BDMA_MUX_BASE + _BDMA_MUX_CLEAR_OFFSET) = uint32(1U << channel);
				const byte request = byte(Reference(_BDMA_MUX_BASE + channel * _BDMA_REGISTER_STRIDE).masof(_BDMA_MUX_REQUEST_POSITION, _BDMA_MUX_REQUEST_WIDTH));
				if (request && request <= _BDMA_MUX_GENERATOR_COUNT) {
					bool shared = false;
					for (byte other = 0; other < _BDMA_CHANNEL_COUNT; ++other)
						if (other != channel && channelStates[other] == _BDMA_STATE_BUSY &&
							Reference(_BDMA_MUX_BASE + other * _BDMA_REGISTER_STRIDE).masof(_BDMA_MUX_REQUEST_POSITION, _BDMA_MUX_REQUEST_WIDTH) == request) shared = true;
					if (!shared) Reference(_BDMA_MUX_BASE + _BDMA_MUX_GENERATOR_CLEAR_OFFSET) = uint32(1U << (request - 1U));
				}
			}
			generation = ++channel_generation[channel];
			channelStates[channel] = _BDMA_STATE_BUSY;
			setInterruptSub(method == IOMethod::Rupt, channel);
			if (method == IOMethod::Rupt) enInterruptNVIC(channel);
			_ASM volatile("dmb" : : : "memory");
			ChannelRegister(channel, 0).setof(_BDMA_CCR_POS_EN);
		}
		if (method == IOMethod::Rupt) return true;
		const uint32 started = uint32(SysTick::getTick());
		for (;;) {
			if (!instance) HandleMuxIRQ();
			bool complete = false, error = false;
			{
				RegisterGuard guard;
				if (channel_generation[channel] != generation || channelStates[channel] != _BDMA_STATE_BUSY) return false;
				const uint32 status = uint32(self[BDMAReg::ISR]) >> (channel * _BDMA_FLAG_STRIDE);
				if (status & _BDMA_FLAG_ERROR) {
					channel_errors[channel] |= _DMA_ERROR_TE;
					if (StopChannel(channel)) channelStates[channel] = _BDMA_STATE_ERROR;
					error = true;
				}
				else if (status & _BDMA_FLAG_COMPLETE) {
					const bool circular = ChannelRegister(channel, 0).bitof(_BDMA_CCR_POS_CIRC);
					if (!circular && !StopChannel(channel)) error = true;
					else { channelStates[channel] = circular ? _BDMA_STATE_BUSY : _BDMA_STATE_READY; complete = true; }
				}
				else if (uint32(uint32(SysTick::getTick()) - started) >= duration) {
					StopChannel(channel);
					channel_errors[channel] |= _DMA_ERROR_TIMEOUT;
					channelStates[channel] = _BDMA_STATE_TIMEOUT;
					error = true;
				}
				if (complete || error) self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
			}
			if (complete) { _ASM volatile("dmb" : : : "memory"); Notify(channel, _BDMA_NOTIFY_COMPLETE); return true; }
			if (error) { Notify(channel, _BDMA_NOTIFY_ERROR); return false; }
		}
	}
	bool BDMA_t::Abort(byte channel) {
		if (!ValidChannel(channel)) return false;
		RegisterGuard guard;
		if (channelStates[channel] == _BDMA_STATE_RESET) { channel_errors[channel] |= _DMA_ERROR_NO_XFER; return false; }
		++channel_generation[channel];
		const bool stopped = StopChannel(channel);
		self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
		enInterruptNVIC(channel, false);
		transfer_prepared[channel] = false;
		if (stopped) channelStates[channel] = _BDMA_STATE_READY;
		return stopped;
	}
	bool BDMA_t::AbortRupt(byte channel) {
		if (!Abort(channel)) return false;
		Notify(channel, _BDMA_NOTIFY_ABORT);
		return true;
	}
	void BDMA_t::HandleIRQ(byte channel) {
		if (!ValidChannel(channel)) return;
		RegisterGuard guard;
		const uint32 generation = channel_generation[channel];
		Reference control = ChannelRegister(channel, 0);
		const uint32 status = uint32(self[BDMAReg::ISR]) >> (channel * _BDMA_FLAG_STRIDE);
		if (channelStates[channel] != _BDMA_STATE_BUSY) {
			control.setof(_BDMA_CCR_POS_TCIE, false);
			control.setof(_BDMA_CCR_POS_HTIE, false);
			control.setof(_BDMA_CCR_POS_TEIE, false);
			self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
			return;
		}
		if ((status & _BDMA_FLAG_ERROR) && control.bitof(_BDMA_CCR_POS_TEIE)) {
			channel_errors[channel] |= _DMA_ERROR_TE;
			const bool stopped = StopChannel(channel);
			self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
			if (stopped) channelStates[channel] = _BDMA_STATE_ERROR;
			Notify(channel, _BDMA_NOTIFY_ERROR);
			return;
		}
		if ((status & _BDMA_FLAG_HALF) && control.bitof(_BDMA_CCR_POS_HTIE)) {
			self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_HALF << (channel * _BDMA_FLAG_STRIDE));
			if (!control.bitof(_BDMA_CCR_POS_CIRC)) control.setof(_BDMA_CCR_POS_HTIE, false);
			_ASM volatile("dmb" : : : "memory");
			Notify(channel, _BDMA_NOTIFY_HALF);
			if (channel_generation[channel] != generation || channelStates[channel] != _BDMA_STATE_BUSY) return;
		}
		if ((status & _BDMA_FLAG_COMPLETE) && control.bitof(_BDMA_CCR_POS_TCIE)) {
			self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_COMPLETE << (channel * _BDMA_FLAG_STRIDE));
			if (!control.bitof(_BDMA_CCR_POS_CIRC)) {
				if (!StopChannel(channel)) { Notify(channel, _BDMA_NOTIFY_ERROR); return; }
				channelStates[channel] = _BDMA_STATE_READY;
			}
			_ASM volatile("dmb" : : : "memory");
			Notify(channel, _BDMA_NOTIFY_COMPLETE);
		}
	}
	void BDMA_t::HandleMuxIRQ() {
		if (!Available() || instance) return;
		uint32 errors[_BDMA_CHANNEL_COUNT] = {};
		uint32 generations[_BDMA_CHANNEL_COUNT];
		{
			RegisterGuard guard;
			const uint32 sync_status = uint32(Reference(_BDMA_MUX_BASE + _BDMA_MUX_STATUS_OFFSET));
			const uint32 generator_status = uint32(Reference(_BDMA_MUX_BASE + _BDMA_MUX_GENERATOR_STATUS_OFFSET));
			uint32 enabled_generators = 0;
			for (byte generator = 0; generator < _BDMA_MUX_GENERATOR_COUNT; ++generator)
				if ((generator_status & (1U << generator)) &&
					Reference(_BDMA_MUX_BASE + _BDMA_MUX_GENERATOR_OFFSET + generator * _BDMA_REGISTER_STRIDE).bitof(_BDMA_MUX_OVERRUN_ENABLE))
					enabled_generators |= 1U << generator;
			uint32 clear_sync = 0;
			for (byte channel = 0; channel < _BDMA_CHANNEL_COUNT; ++channel) {
				generations[channel] = channel_generation[channel];
				Reference mux(_BDMA_MUX_BASE + channel * _BDMA_REGISTER_STRIDE);
				const byte request = byte(mux.masof(_BDMA_MUX_REQUEST_POSITION, _BDMA_MUX_REQUEST_WIDTH));
				if ((sync_status & (1U << channel)) && mux.bitof(_BDMA_MUX_OVERRUN_ENABLE)) {
					clear_sync |= 1U << channel;
					errors[channel] |= _DMA_ERROR_SYNC;
				}
				if (request && request <= _BDMA_MUX_GENERATOR_COUNT && (enabled_generators & (1U << (request - 1U))))
					errors[channel] |= _DMA_ERROR_REQGEN;
			}
			Reference(_BDMA_MUX_BASE + _BDMA_MUX_CLEAR_OFFSET) = clear_sync;
			Reference(_BDMA_MUX_BASE + _BDMA_MUX_GENERATOR_CLEAR_OFFSET) = enabled_generators;
			// Stop every affected transfer before invoking callbacks that could reuse another channel.
			for (byte channel = 0; channel < _BDMA_CHANNEL_COUNT; ++channel) {
				if (!errors[channel] || channelStates[channel] != _BDMA_STATE_BUSY) { errors[channel] = 0; continue; }
				channel_errors[channel] |= errors[channel];
				if (StopChannel(channel)) channelStates[channel] = _BDMA_STATE_ERROR;
				self[BDMAReg::IFCR] = uint32(_BDMA_FLAG_ALL << (channel * _BDMA_FLAG_STRIDE));
			}
		}
		for (byte channel = 0; channel < _BDMA_CHANNEL_COUNT; ++channel) {
			RegisterGuard guard;
			if (errors[channel] && generations[channel] == channel_generation[channel]) Notify(channel, _BDMA_NOTIFY_ERROR);
		}
	}
}
#endif
