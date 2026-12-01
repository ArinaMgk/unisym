// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Digital Filter for Sigma-Delta Modulators
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/Circuit/DFSDM.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/SysTick"
#include "../../../../inc/cpp/Device/NVIC"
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
		DFSDM_t& Controller(byte id) { return id == 1 ? DFSDM1 : DFSDM2; }
		bool IsH7() {
			if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
			const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
			return (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
				(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
				(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
				(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		}
		byte CountBits(byte mask) { byte count = 0; while (mask) { count += mask & 1U; mask >>= 1; } return count; }
		bool ValidMask(byte instance, byte mask) {
			const byte count = Controller(instance).getChannelCount();
			return count && mask && !(uint32(mask) >> count);
		}
		bool Signed24(sint32 value) { return value >= _DFSDM_DATA_MIN && value <= _DFSDM_DATA_MAX; }
		sint32 Decode(uint32 raw, byte* channel) {
			if (channel) *channel = byte(raw & 7U);
			uint32 value = raw >> _DFSDM_DATA_SHIFT;
			return value & 0x800000U ? sint32(value) - 0x1000000 : sint32(value);
		}
		class Milliseconds {
			uint32 start, step, frequency, timeout;
		public:
			explicit Milliseconds(uint32 ms) : start(uint32(SysTick::getTick())), step(uwTickStep), frequency(SysTick::getFreq()), timeout(ms) {}
			bool CanWait() const {
				stduint exception, mask, priority_mask, fault_mask;
				_ASM volatile("mrs %0, ipsr" : "=r"(exception));
				_ASM volatile("mrs %0, primask" : "=r"(mask));
				_ASM volatile("mrs %0, basepri" : "=r"(priority_mask));
				_ASM volatile("mrs %0, faultmask" : "=r"(fault_mask));
				return !exception && !mask && !priority_mask && !fault_mask && step && frequency && (SysTick::ref().CTRL & 3U) == 3U;
			}
			bool Expired() const {
				if (timeout == _DFSDM_TIMEOUT_FOREVER) return false;
				if (!timeout) return true;
				const uint64 interrupts = uint32(uint32(SysTick::getTick()) - start) / step;
				const uint64 required = (uint64(timeout) * frequency + _DFSDM_MILLISECONDS_PER_SECOND - 1U) / _DFSDM_MILLISECONDS_PER_SECOND + 1U;
				return interrupts >= required;
			}
		};
	}
	DFSDM_t DFSDM1(1), DFSDM2(2);
	DFSDMChannel_t DFSDM_t::channels1[8] = { DFSDMChannel_t(1, 0), DFSDMChannel_t(1, 1), DFSDMChannel_t(1, 2), DFSDMChannel_t(1, 3), DFSDMChannel_t(1, 4), DFSDMChannel_t(1, 5), DFSDMChannel_t(1, 6), DFSDMChannel_t(1, 7) };
	DFSDMChannel_t DFSDM_t::channels2[2] = { DFSDMChannel_t(2, 0), DFSDMChannel_t(2, 1) };
	DFSDMFilter_t DFSDM_t::filters1[8] = { DFSDMFilter_t(1, 0), DFSDMFilter_t(1, 1), DFSDMFilter_t(1, 2), DFSDMFilter_t(1, 3), DFSDMFilter_t(1, 4), DFSDMFilter_t(1, 5), DFSDMFilter_t(1, 6), DFSDMFilter_t(1, 7) };
	DFSDMFilter_t DFSDM_t::filters2[1] = { DFSDMFilter_t(2, 0) };
	bool DFSDM_t::Dual() const { return _IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B'; }
	byte DFSDM_t::getChannelCount() const { return !IsH7() ? 0 : id == 1 ? 8 : id == 2 && Dual() ? 2 : 0; }
	byte DFSDM_t::getFilterCount() const { return !getChannelCount() ? 0 : id == 2 ? 1 : Dual() ? 8 : 4; }
	DFSDMChannel_t* DFSDM_t::getChannel(byte channel) {
		return channel < getChannelCount() ? &(id == 1 ? channels1[channel] : channels2[channel]) : nullptr;
	}
	DFSDMFilter_t* DFSDM_t::getFilter(byte filter) {
		return filter < getFilterCount() ? &(id == 1 ? filters1[filter] : filters2[filter]) : nullptr;
	}
	stduint DFSDM_t::Address() const { return id == 2 ? _DFSDM2_BASE : Dual() ? _DFSDM1_AB_BASE : _DFSDM1_BASE; }
	bool DFSDM_t::Clock(bool enable) const {
		if (!getChannelCount()) return false;
		RegisterGuard guard;
		if (!enable) {
			for (byte i = 0; i < getChannelCount(); ++i)
				if ((id == 1 ? channels1[i] : channels2[i]).state != DFSDMChannelState::Reset) return false;
			for (byte i = 0; i < getFilterCount(); ++i)
				if ((id == 1 ? filters1[i] : filters2[i]).state != DFSDMFilterState::Reset) return false;
		}
		Reference gate(id == 1 ? _DFSDM_RCC_APB2_ENABLE : _DFSDM_RCC_APB4_ENABLE);
		const byte position = id == 1 ? _DFSDM1_RCC_POSITION : _DFSDM2_RCC_POSITION;
		gate.setof(position, enable);
		return gate.bitof(position) == enable;
	}
	void DFSDM_t::enClock(bool enable) { Clock(enable); }
	void DFSDM_t::RefreshIRQ(byte filter) const {
		if (filter >= getFilterCount()) return;
		const uint32 irq = id == 2 ? _DFSDM2_IRQ : filter < 4 ? _DFSDM1_IRQ_FIRST + filter : _DFSDM1_IRQ_EXTRA_FIRST + filter - 4;
		const bool used = (irq_users & (1U << filter)) || (!filter && (clock_absence_users || short_circuit_users));
		NVIC.setAble(Request_t(irq), used);
	}
	Reference DFSDMChannel_t::Reg(uint32 offset) const {
		return Reference(Controller(instance).Address() + id * _DFSDM_CHANNEL_STRIDE + offset);
	}
	bool DFSDMChannel_t::setMode(const DFSDMChannelConfig_t& value) {
		DFSDM_t& parent = Controller(instance);
		if (!parent.getChannel(id) || byte(value.output_clock_source) > 1 || byte(value.input_source) > 2 ||
			(instance == 2 && value.input_source == DFSDMInputSource::ADC) || byte(value.data_packing) > 2 ||
			byte(value.input_pins) > 1 || byte(value.serial_mode) > 3 || byte(value.serial_clock) > 3 ||
			byte(value.watchdog_order) > 3 || !value.watchdog_oversampling || value.watchdog_oversampling > 32 ||
			!Signed24(value.offset) || value.right_shift > 31 || value.pulse_skip > 63 ||
			(value.pulse_skip && (instance != 1 || !parent.Dual())) || (value.output_clock_enabled &&
			(value.output_clock_divider < 2 || value.output_clock_divider > 256))) return false;
		RegisterGuard guard;
		if (state != DFSDMChannelState::Reset || configuring || !parent.Clock(true)) return false;
		bool first = true;
		for (byte i = 0; i < parent.getChannelCount(); ++i) {
			DFSDMChannel_t& other = *parent.getChannel(i);
			if (other.state == DFSDMChannelState::Reset) continue;
			first = false;
			if (other.config.output_clock_enabled != value.output_clock_enabled || other.config.output_clock_source != value.output_clock_source ||
				(value.output_clock_enabled && other.config.output_clock_divider != value.output_clock_divider)) return false;
		}
		Reference common = parent.getChannel(0)->Reg(_DFSDM_CHCFGR1);
		if (first) {
			common.setof(_DFSDM_CHCFGR1_CKOUTSRC_POS, value.output_clock_source == DFSDMOutputClockSource::Audio);
			common.maset(_DFSDM_CHCFGR1_CKOUTDIV_POS, 8, value.output_clock_enabled ? value.output_clock_divider - 1U : 0U);
			common.setof(_DFSDM_CHCFGR1_DFSDMEN_POS);
		}
		Reg(_DFSDM_CHCFGR1).maset(_DFSDM_CHCFGR1_DATMPX_POS, 2, byte(value.input_source));
		Reg(_DFSDM_CHCFGR1).maset(_DFSDM_CHCFGR1_DATPACK_POS, 2, byte(value.data_packing));
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_CHINSEL_POS, value.input_pins == DFSDMInputPins::FollowingChannel);
		Reg(_DFSDM_CHCFGR1).maset(_DFSDM_CHCFGR1_SITP_POS, 2, byte(value.serial_mode));
		Reg(_DFSDM_CHCFGR1).maset(_DFSDM_CHCFGR1_SPICKSEL_POS, 2, byte(value.serial_clock));
		Reg(_DFSDM_CHAWSCDR).maset(_DFSDM_CHAWSCDR_AWFORD_POS, 2, byte(value.watchdog_order));
		Reg(_DFSDM_CHAWSCDR).maset(_DFSDM_CHAWSCDR_AWFOSR_POS, 5, value.watchdog_oversampling - 1U);
		Reg(_DFSDM_CHCFGR2).maset(_DFSDM_CHCFGR2_OFFSET_POS, 24, uint32(value.offset));
		Reg(_DFSDM_CHCFGR2).maset(_DFSDM_CHCFGR2_DTRBS_POS, 5, value.right_shift);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_CHEN_POS);
		if (instance == 1 && parent.Dual()) Reg(_DFSDM_CHDLYR).maset(_DFSDM_CHDLYR_PLSSKP_POS, 6, value.pulse_skip);
		config = value;
		state = DFSDMChannelState::Ready;
		return true;
	}
	bool DFSDMChannel_t::canMode() {
		DFSDM_t& parent = Controller(instance);
		if (!parent.getChannel(id)) return false;
		RegisterGuard guard;
		if (state == DFSDMChannelState::Reset || configuring) return false;
		for (byte i = 0; i < parent.getFilterCount(); ++i) {
			DFSDMFilter_t& filter = *parent.getFilter(i);
			if (filter.active && ((filter.active & 1U && filter.regular_channel == id) || (filter.active & 2U && (filter.injected_channels & (1U << id))))) return false;
		}
		StopClockAbsenceDetection(IOMethod::Rupt);
		StopShortCircuitDetection(IOMethod::Rupt);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_CHEN_POS, false);
		state = DFSDMChannelState::Reset;
		bool last = true;
		for (byte i = 0; i < parent.getChannelCount(); ++i) if (parent.getChannel(i)->state != DFSDMChannelState::Reset) last = false;
		if (last) parent.getChannel(0)->Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_DFSDMEN_POS, false);
		return true;
	}
	bool DFSDMChannel_t::setOffset(sint32 value) {
		RegisterGuard guard;
		if (state != DFSDMChannelState::Ready || configuring || !Signed24(value)) return false;
		Reg(_DFSDM_CHCFGR2).maset(_DFSDM_CHCFGR2_OFFSET_POS, 24, uint32(value)); config.offset = value; return true;
	}
	bool DFSDMChannel_t::StartClockAbsenceDetection(IOMethod method) {
		if (state != DFSDMChannelState::Ready || (method != IOMethod::Loop && method != IOMethod::Rupt)) return false;
		Milliseconds timer(_DFSDM_CLOCK_ABSENCE_TIMEOUT_MS);
		if (!timer.CanWait()) return false;
		{ RegisterGuard guard; if (configuring) return false; configuring = true; }
		DFSDM_t& parent = Controller(instance);
		Reference status(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTISR);
		Reference clear(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTICR);
		const byte bit = _DFSDM_FLTISR_CKABF_POS + id;
		while (status.bitof(bit)) {
			clear = uint32(1U << bit);
			if (timer.Expired()) { configuring = false; return false; }
		}
		RegisterGuard guard;
		if (method == IOMethod::Rupt) parent.clock_absence_users |= byte(1U << id);
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_CKABIE_POS, parent.clock_absence_users != 0);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_CKABEN_POS);
		parent.RefreshIRQ(0); configuring = false; return true;
	}
	bool DFSDMChannel_t::StopClockAbsenceDetection(IOMethod method) {
		if (state != DFSDMChannelState::Ready || (method != IOMethod::Loop && method != IOMethod::Rupt)) return false;
		RegisterGuard guard; if (configuring) return false;
		DFSDM_t& parent = Controller(instance);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_CKABEN_POS, false);
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRCKABF_POS + id));
		if (method == IOMethod::Rupt) parent.clock_absence_users &= byte(~(1U << id));
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_CKABIE_POS, parent.clock_absence_users != 0);
		parent.RefreshIRQ(0); return true;
	}
	bool DFSDMChannel_t::StartShortCircuitDetection(uint32 threshold, byte break_mask, IOMethod method) {
		if (state != DFSDMChannelState::Ready || threshold > 255 || break_mask > 15 || (method != IOMethod::Loop && method != IOMethod::Rupt)) return false;
		RegisterGuard guard; if (configuring) return false;
		DFSDM_t& parent = Controller(instance);
		Reg(_DFSDM_CHAWSCDR).maset(_DFSDM_CHAWSCDR_SCDT_POS, 8, threshold);
		Reg(_DFSDM_CHAWSCDR).maset(_DFSDM_CHAWSCDR_BKSCD_POS, 4, break_mask);
		if (method == IOMethod::Rupt) parent.short_circuit_users |= byte(1U << id);
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_SCDIE_POS, parent.short_circuit_users != 0);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_SCDEN_POS);
		parent.RefreshIRQ(0); return true;
	}
	bool DFSDMChannel_t::StopShortCircuitDetection(IOMethod method) {
		if (state != DFSDMChannelState::Ready || (method != IOMethod::Loop && method != IOMethod::Rupt)) return false;
		RegisterGuard guard; if (configuring) return false;
		DFSDM_t& parent = Controller(instance);
		Reg(_DFSDM_CHCFGR1).setof(_DFSDM_CHCFGR1_SCDEN_POS, false);
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRSCDF_POS + id));
		if (method == IOMethod::Rupt) parent.short_circuit_users &= byte(~(1U << id));
		Reference(parent.Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_SCDIE_POS, parent.short_circuit_users != 0);
		parent.RefreshIRQ(0); return true;
	}
	bool DFSDMChannel_t::PollForClockAbsence(uint32 timeout_ms) {
		if (state != DFSDMChannelState::Ready) return false;
		Milliseconds timer(timeout_ms);
		Reference status(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTISR);
		while (!status.bitof(_DFSDM_FLTISR_CKABF_POS + id)) if (!timer.CanWait() || timer.Expired()) return false;
		Reference(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRCKABF_POS + id));
		return true;
	}
	bool DFSDMChannel_t::PollForShortCircuit(uint32 timeout_ms) {
		if (state != DFSDMChannelState::Ready) return false;
		Milliseconds timer(timeout_ms);
		Reference status(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTISR);
		while (!status.bitof(_DFSDM_FLTISR_SCDF_POS + id)) if (!timer.CanWait() || timer.Expired()) return false;
		Reference(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + _DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRSCDF_POS + id));
		return true;
	}
	sint16 DFSDMChannel_t::getWatchdogValue() const { return state == DFSDMChannelState::Ready ? sint16(uint32(Reg(_DFSDM_CHWDATAR))) : 0; }
	Reference DFSDMFilter_t::Reg(uint32 offset) const {
		return Reference(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + id * _DFSDM_FILTER_STRIDE + offset);
	}
	bool DFSDMFilter_t::Valid() const { return id < Controller(instance).getFilterCount(); }
	void DFSDMFilter_t::UpdateState() {
		state = active == 3 ? DFSDMFilterState::RegularInjected : active == 1 ? DFSDMFilterState::Regular : active == 2 ? DFSDMFilterState::Injected : DFSDMFilterState::Ready;
	}
	bool DFSDMFilter_t::TriggerCode(DFSDMExternalTrigger trigger, byte& code) const {
		static const byte selection[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 24, 25, 26, 27, 28, 29, 30, 11, 12 };
		const byte index = byte(trigger);
		if (index >= sizeof(selection)) return false;
		code = selection[index];
		const bool ab = Controller(instance).Dual();
		if (instance == 2) return code >= 24 && code <= 30;
		if (code == 29 || code == 30) return ab;
		if (code == 11 || code == 12) return _IDN_BOARD[7] == '2' || _IDN_BOARD[7] == '3';
		if (code == 9 || code == 10) return !ab && _IDN_BOARD[7] != '2' && _IDN_BOARD[7] != '3';
		return true;
	}
	bool DFSDMFilter_t::setMode(const DFSDMFilterConfig_t& value) {
		byte trigger_code = 0;
		if (!Valid() || byte(value.regular_trigger) > 1 || byte(value.injected_trigger) > 2 ||
			(!id && (value.regular_trigger == DFSDMTrigger::Synchronous || value.injected_trigger == DFSDMTrigger::Synchronous)) ||
			byte(value.order) > 5 || !value.oversampling || value.oversampling > 1024 ||
			!value.integrator_oversampling || value.integrator_oversampling > 256 ||
			(value.injected_trigger == DFSDMTrigger::External && (!TriggerCode(value.external_trigger, trigger_code) ||
			byte(value.external_trigger_edge) < 1 || byte(value.external_trigger_edge) > 3))) { error_code |= _DFSDM_ERROR_PARAM; return false; }
		RegisterGuard guard;
		if (locked || active || dma[0].owned || dma[1].owned) { error_code |= _DFSDM_ERROR_BUSY; return false; }
		if (!Controller(instance).Clock(true)) return false;
		Reg(_DFSDM_FLTCR1) = 0U;
		// Preserve channel-fault enables owned by the controller on Filter0.
		Reg(_DFSDM_FLTCR2).maset(0, 5, 0);
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_FAST_POS, value.regular_fast_mode);
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_JSCAN_POS, value.injected_scan);
		Reg(_DFSDM_FLTCR1).maset(_DFSDM_FLTCR1_JEXTSEL_POS, 5, trigger_code);
		Reg(_DFSDM_FLTFCR).maset(_DFSDM_FLTFCR_FORD_POS, 3, byte(value.order));
		Reg(_DFSDM_FLTFCR).maset(_DFSDM_FLTFCR_FOSR_POS, 10, value.oversampling - 1U);
		Reg(_DFSDM_FLTFCR).maset(_DFSDM_FLTFCR_IOSR_POS, 8, value.integrator_oversampling - 1U);
		Reg(_DFSDM_FLTICR) = uint32((1U << _DFSDM_FLTICR_CLRROVRF_POS) | (1U << _DFSDM_FLTICR_CLRJOVRF_POS));
		config = value; regular_channel = 0; injected_channels = 1; remaining = 1; continuous = false;
		Reg(_DFSDM_FLTJCHGR) = 1U;
		error_code = 0; state = DFSDMFilterState::Ready;
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS);
		return true;
	}
	bool DFSDMFilter_t::setRegularChannel(byte channel, bool enabled) {
		RegisterGuard guard;
		if (!Valid() || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error || locked || !Controller(instance).getChannel(channel)) return false;
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS, false);
		Reg(_DFSDM_FLTCR1).maset(_DFSDM_FLTCR1_RCH_POS, 3, channel);
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_RCONT_POS, enabled);
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS);
		if ((active & 2U) && config.injected_trigger == DFSDMTrigger::Software) Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_JSWSTART_POS);
		regular_channel = channel; continuous = enabled; return true;
	}
	bool DFSDMFilter_t::setInjectedChannels(byte mask) {
		RegisterGuard guard;
		if (!Valid() || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error || locked || !ValidMask(instance, mask)) return false;
		Reg(_DFSDM_FLTJCHGR).maset(_DFSDM_FLTJCHGR_JCHG_POS, 8, mask);
		injected_channels = mask; remaining = config.injected_scan ? CountBits(mask) : 1; return true;
	}
	void DFSDMFilter_t::Begin(byte path) {
		const byte other = path ^ 1U;
		const DFSDMTrigger trigger = path ? config.injected_trigger : config.regular_trigger;
		if (trigger == DFSDMTrigger::Software) Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JSWSTART_POS : _DFSDM_FLTCR1_RSWSTART_POS);
		else {
			Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS, false);
			if (trigger == DFSDMTrigger::Synchronous) Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JSYNC_POS : _DFSDM_FLTCR1_RSYNC_POS);
			else Reg(_DFSDM_FLTCR1).maset(_DFSDM_FLTCR1_JEXTEN_POS, 2, byte(config.external_trigger_edge));
			Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS);
			if ((active & (1U << other)) && (other ? config.injected_trigger : config.regular_trigger) == DFSDMTrigger::Software)
				Reg(_DFSDM_FLTCR1).setof(other ? _DFSDM_FLTCR1_JSWSTART_POS : _DFSDM_FLTCR1_RSWSTART_POS);
			if (other) remaining = config.injected_scan ? CountBits(injected_channels) : 1;
		}
		if (path) remaining = config.injected_scan ? CountBits(injected_channels) : 1;
		active |= byte(1U << path); ++generation[path]; UpdateState();
	}
	void DFSDMFilter_t::End(byte path) {
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS, false);
		if (path) {
			Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_JSYNC_POS, false);
			Reg(_DFSDM_FLTCR1).maset(_DFSDM_FLTCR1_JEXTEN_POS, 2, 0);
		} else Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_RSYNC_POS, false);
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS);
		active &= byte(~(1U << path)); ++generation[path];
		const byte other = path ^ 1U;
		if ((active & (1U << other)) && (other ? config.injected_trigger : config.regular_trigger) == DFSDMTrigger::Software)
			Reg(_DFSDM_FLTCR1).setof(other ? _DFSDM_FLTCR1_JSWSTART_POS : _DFSDM_FLTCR1_RSWSTART_POS);
		remaining = config.injected_scan ? CountBits(injected_channels) : 1;
		UpdateState();
	}
	bool DFSDMFilter_t::Start(DFSDMConversion conversion, IOMethod method) {
		const byte path = byte(conversion);
		RegisterGuard guard;
		if (!Valid() || path > 1 || (method != IOMethod::Loop && method != IOMethod::Rupt) ||
			state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) { error_code |= _DFSDM_ERROR_PARAM; return false; }
		if (locked || (active & (1U << path)) || dma[path].owned) { error_code |= _DFSDM_ERROR_BUSY; return false; }
		const byte mask = path ? injected_channels : byte(1U << regular_channel);
		for (byte i = 0; i < Controller(instance).getChannelCount(); ++i)
			if ((mask & (1U << i)) && Controller(instance).getChannel(i)->state != DFSDMChannelState::Ready) return false;
		methods[path] = method; error_code = 0;
		Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JDMAEN_POS : _DFSDM_FLTCR1_RDMAEN_POS, false);
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JEOCIE_POS : _DFSDM_FLTCR2_REOCIE_POS, method == IOMethod::Rupt);
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JOVRIE_POS : _DFSDM_FLTCR2_ROVRIE_POS, method == IOMethod::Rupt);
		error_code = 0;
		if (method == IOMethod::Rupt) enInterrupt();
		Begin(path); return true;
	}
	bool DFSDMFilter_t::setDMA(DFSDMConversion conversion, const DMAStream& stream) {
		const byte path = byte(conversion);
		RegisterGuard guard;
		if (!Valid() || path > 1 || instance != 1 || id > 3 || stream.getParent().getID() < 1 || stream.getParent().getID() > 2) return false;
		if (locked || (active & (1U << path)) || dma[path].owned || stream.getState() == _DMA_STATE_BUSY) return false;
		if (dma[path ^ 1U].stream == &stream) return false;
		dma[path].stream = &stream; dma[path].basic = nullptr; return true;
	}
	bool DFSDMFilter_t::setDMA(DFSDMConversion conversion, BDMA_t& controller, byte channel) {
		const byte path = byte(conversion);
		RegisterGuard guard;
		if (!Valid() || path > 1 || channel > 7 || !Controller(instance).Dual() ||
			(instance == 1 ? &controller != &BDMA1 || channel != id : &controller != &BDMA)) return false;
		if (locked || (active & (1U << path)) || dma[path].owned || controller.getState(channel) == _BDMA_STATE_BUSY) return false;
		if (dma[path ^ 1U].basic == &controller && dma[path ^ 1U].channel == channel) return false;
		dma[path].basic = &controller; dma[path].channel = channel; dma[path].stream = nullptr; return true;
	}
	bool DFSDMFilter_t::Start(DFSDMConversion conversion, sint32* buffer, stduint count) { return StartDMA(byte(conversion), buffer, count, 4); }
	bool DFSDMFilter_t::Start(DFSDMConversion conversion, sint16* buffer, stduint count) { return StartDMA(byte(conversion), buffer, count, 2); }
	bool DFSDMFilter_t::StartDMA(byte path, pureptr_t buffer, stduint count, byte width) {
		RegisterGuard guard;
		if (!Valid() || path > 1 || !buffer || !count || count > _DFSDM_DMA_COUNT_MAX || (_IMM(buffer) & (width - 1U)) ||
			state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) { error_code |= _DFSDM_ERROR_PARAM; return false; }
		Binding& binding = dma[path];
		if (locked || (active & (1U << path)) || binding.owned || (!binding.stream && !binding.basic)) { error_code |= _DFSDM_ERROR_BUSY; return false; }
		const byte mask = path ? injected_channels : byte(1U << regular_channel);
		for (byte i = 0; i < Controller(instance).getChannelCount(); ++i)
			if ((mask & (1U << i)) && Controller(instance).getChannel(i)->state != DFSDMChannelState::Ready) return false;
		for (byte controller_id = 1; controller_id <= 2; ++controller_id)
			for (byte filter_id = 0; filter_id < Controller(controller_id).getFilterCount(); ++filter_id) {
				DFSDMFilter_t& other = *Controller(controller_id).getFilter(filter_id);
				for (byte other_path = 0; other_path < 2; ++other_path) {
					const Binding& owned = other.dma[other_path];
					if (!owned.owned) continue;
					if ((binding.stream && binding.stream == owned.stream) ||
						(binding.basic && binding.basic == owned.basic && binding.channel == owned.channel)) {
						error_code |= _DFSDM_ERROR_BUSY; return false;
					}
				}
			}
		for (byte number = 1; number <= 2; ++number) {
			DFSDM_t& parent = Controller(number);
			for (byte index = 0; index < parent.getFilterCount(); ++index)
				for (byte route = 0; route < 2; ++route) {
					Binding& other = parent.getFilter(index)->dma[route];
					if (&other == &binding || !other.owned) continue;
					if ((binding.stream && other.stream == binding.stream) ||
						(binding.basic && other.basic == binding.basic && other.channel == binding.channel)) {
						error_code |= _DFSDM_ERROR_BUSY; return false;
					}
				}
		}
		locked = true;
		binding.owner = this; binding.path = path;
		DMAStreamCallbacks callbacks;
		callbacks.Complete = DMAComplete; callbacks.Error = DMAError; callbacks.Context = &binding;
		bool configured = false;
		if (binding.stream) {
			const DMAStream& stream = *binding.stream;
			DMA_t& parent = stream.getParent();
			parent.enClock();
			Reference control = parent[DMAReg::CR[stream.getID()]];
			if (control.bitof(_DMA_SxCR_POS_EN) || stream.getState() == _DMA_STATE_BUSY) { locked = false; error_code |= _DFSDM_ERROR_BUSY; return false; }
			binding.circular = control.bitof(_DMA_SxCR_POS_CIRC);
			callbacks.HalfComplete = binding.circular ? DMAHalfComplete : nullptr;
			configured = stream[0].setMode(true, false, false, true, binding.circular, width == 2 ? 3 : 4, width == 2 ? 3 : 4);
			if (configured) {
				stream.setRequest(_DFSDM1_DMA_REQUEST_FIRST + id);
				binding.saved = parent.streamCallbacks[stream.getID()];
				stream.setCallbacks(callbacks);
			}
		} else {
			BDMA_t& basic = *binding.basic;
			if (!basic.enClock()) { locked = false; error_code |= _DFSDM_ERROR_DMA; return false; }
			if (!basic.enClock() || basic.getState(binding.channel) == _BDMA_STATE_BUSY) { locked = false; error_code |= _DFSDM_ERROR_BUSY; return false; }
			binding.circular = basic[BDMAReg::BDMARegType(BDMAReg::CCR1 + binding.channel * 5)].bitof(_BDMA_CCR_POS_CIRC);
			configured = basic.setMode(binding.channel, true, false, false, true, width, width, binding.circular);
			if (configured) {
				if (instance == 2) basic.setRequest(binding.channel, _DFSDM2_DMA_REQUEST);
				binding.saved = basic.getCallbacks(binding.channel);
				basic.setCallbacks(binding.channel, callbacks);
			}
		}
		if (!configured) { locked = false; error_code |= _DFSDM_ERROR_DMA; return false; }
		binding.owned = true;
		const bool single_software = (path ? config.injected_trigger : config.regular_trigger) == DFSDMTrigger::Software && (path || !continuous);
		const stduint sequence_count = path && config.injected_scan ? CountBits(injected_channels) : 1;
		if (single_software && (binding.circular || (path ? count > remaining : count != sequence_count))) { ReleaseDMA(path); locked = false; error_code |= _DFSDM_ERROR_PARAM; return false; }
		Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JDMAEN_POS : _DFSDM_FLTCR1_RDMAEN_POS);
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JEOCIE_POS : _DFSDM_FLTCR2_REOCIE_POS, false);
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JOVRIE_POS : _DFSDM_FLTCR2_ROVRIE_POS);
		pureptr_t source = (pureptr_t)(Controller(instance).Address() + _DFSDM_FILTER_OFFSET + id * _DFSDM_FILTER_STRIDE +
			(path ? _DFSDM_FLTJDATAR : _DFSDM_FLTRDATAR) + (width == 2 ? 2U : 0U));
		const bool started = binding.stream ? binding.stream->Transfer(buffer, source, count, IOMethod::Rupt) :
			binding.basic->Transfer(binding.channel, buffer, source, count, IOMethod::Rupt);
		if (!started) {
			Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JDMAEN_POS : _DFSDM_FLTCR1_RDMAEN_POS, false);
			ReleaseDMA(path); locked = false; error_code |= _DFSDM_ERROR_DMA; return false;
		}
		methods[path] = IOMethod::DMA; error_code = 0; enInterrupt(); Begin(path); locked = false; return true;
	}
	bool DFSDMFilter_t::ReleaseDMA(byte path) {
		Binding& binding = dma[path];
		if (!binding.owned) return true;
		if (binding.stream) {
			const DMAStream& stream = *binding.stream;
			DMA_t& parent = stream.getParent();
			stream.setInterruptSub(false);
			Reference control = parent[DMAReg::CR[stream.getID()]];
			control.setof(_DMA_SxCR_POS_EN, false);
			uint32 limit = _DFSDM_DMA_STOP_POLL_LIMIT;
			while (control.bitof(_DMA_SxCR_POS_EN) && limit) --limit;
			if (!limit) { error_code |= _DFSDM_ERROR_DMA; return false; }
			const byte index = stream.getID();
			const byte shift = (index & 2U ? 16 : 0) + (index & 1U ? 6 : 0);
			parent[index < 4 ? DMAReg::LIFCR : DMAReg::HIFCR] = uint32(0x3FU << shift);
			parent.streamStates[index] = _DMA_STATE_READY;
			stream.setCallbacks(binding.saved);
		} else {
			if (!binding.basic->Abort(binding.channel)) { error_code |= _DFSDM_ERROR_DMA; return false; }
			binding.basic->setCallbacks(binding.channel, binding.saved);
		}
		binding.owned = false; return true;
	}
	bool DFSDMFilter_t::Stop(DFSDMConversion conversion) {
		const byte path = byte(conversion);
		RegisterGuard guard;
		if (!Valid() || path > 1 || state == DFSDMFilterState::Reset || locked) return false;
		if (!(active & (1U << path)) && !dma[path].owned) return false;
		locked = true;
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JEOCIE_POS : _DFSDM_FLTCR2_REOCIE_POS, false);
		Reg(_DFSDM_FLTCR2).setof(path ? _DFSDM_FLTCR2_JOVRIE_POS : _DFSDM_FLTCR2_ROVRIE_POS, false);
		Reg(_DFSDM_FLTCR1).setof(path ? _DFSDM_FLTCR1_JDMAEN_POS : _DFSDM_FLTCR1_RDMAEN_POS, false);
		if (!ReleaseDMA(path)) { locked = false; state = DFSDMFilterState::Error; return false; }
		End(path);
		Reg(_DFSDM_FLTICR) = uint32(1U << (path ? _DFSDM_FLTICR_CLRJOVRF_POS : _DFSDM_FLTICR_CLRROVRF_POS));
		locked = false; return true;
	}
	void DFSDMFilter_t::ConversionComplete(byte path) {
		if (!path) {
			if (!continuous && config.regular_trigger == DFSDMTrigger::Software) {
				Reg(_DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_REOCIE_POS, false); active &= byte(~1U); UpdateState();
			}
		} else if (remaining && !--remaining) {
			if (config.injected_trigger == DFSDMTrigger::Software) {
				Reg(_DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_JEOCIE_POS, false); active &= byte(~2U); UpdateState();
			}
			remaining = config.injected_scan ? CountBits(injected_channels) : 1;
		}
	}
	void DFSDMFilter_t::DMAComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		if (!binding.owned || !(binding.owner->active & (1U << binding.path))) return;
		_ASM volatile("dmb" : : : "memory");
		Handler_t handler = binding.path ? binding.owner->handler_injected_complete : binding.owner->handler_regular_complete;
		if (handler) handler();
	}
	void DFSDMFilter_t::DMAHalfComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		if (!binding.owned || !binding.circular || !(binding.owner->active & (1U << binding.path))) return;
		_ASM volatile("dmb" : : : "memory");
		Handler_t handler = binding.path ? binding.owner->handler_injected_half_complete : binding.owner->handler_regular_half_complete;
		if (handler) handler();
	}
	void DFSDMFilter_t::DMAError(pureptr_t context) {
		Binding& binding = *(Binding*)context;
		DFSDMFilter_t& owner = *binding.owner;
		if (!binding.owned) return;
		owner.error_code |= _DFSDM_ERROR_DMA;
		owner.Stop(DFSDMConversion(binding.path));
		owner.state = DFSDMFilterState::Error;
		if (owner.handler_error) owner.handler_error();
	}
	bool DFSDMFilter_t::PollForConversion(DFSDMConversion conversion, uint32 timeout_ms) {
		const byte path = byte(conversion);
		if (!Valid() || path > 1 || !(active & (1U << path)) || methods[path] != IOMethod::Loop) return false;
		Milliseconds timer(timeout_ms);
		const uint32 token = generation[path];
		while (!Reg(_DFSDM_FLTISR).bitof(path ? _DFSDM_FLTISR_JEOCF_POS : _DFSDM_FLTISR_REOCF_POS)) {
			if (!(active & (1U << path)) || token != generation[path]) return false;
			if (!timer.CanWait() || timer.Expired()) { error_code |= _DFSDM_ERROR_TIMEOUT; return false; }
		}
		RegisterGuard guard;
		if (Reg(_DFSDM_FLTISR).bitof(path ? _DFSDM_FLTISR_JOVRF_POS : _DFSDM_FLTISR_ROVRF_POS)) {
			error_code |= path ? _DFSDM_ERROR_INJECTED_OVERRUN : _DFSDM_ERROR_REGULAR_OVERRUN;
			Reg(_DFSDM_FLTICR) = uint32(1U << (path ? _DFSDM_FLTICR_CLRJOVRF_POS : _DFSDM_FLTICR_CLRROVRF_POS));
		}
		ConversionComplete(path); return true;
	}
	sint32 DFSDMFilter_t::getValue(DFSDMConversion conversion, byte* channel) {
		if (!Valid() || byte(conversion) > 1 || state == DFSDMFilterState::Reset) return 0;
		const uint32 value = uint32(Reg(conversion == DFSDMConversion::Injected ? _DFSDM_FLTJDATAR : _DFSDM_FLTRDATAR));
		return Decode(value, channel);
	}
	bool DFSDMFilter_t::StartWatchdog(const DFSDMWatchdogConfig_t& value) {
		if (!Valid() || byte(value.source) > 1 || !ValidMask(instance, value.channel_mask) || !Signed24(value.low_threshold) ||
			!Signed24(value.high_threshold) || value.low_threshold > value.high_threshold || value.low_break_mask > 15 || value.high_break_mask > 15) return false;
		RegisterGuard guard;
		if (locked || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) return false;
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_AWFSEL_POS, value.source == DFSDMWatchdogSource::Channel);
		Reg(_DFSDM_FLTCR2).maset(_DFSDM_FLTCR2_AWDCH_POS, 8, value.channel_mask);
		Reg(_DFSDM_FLTAWHTR).maset(_DFSDM_FLTAWHTR_AWHT_POS, 24, uint32(value.high_threshold));
		Reg(_DFSDM_FLTAWHTR).maset(_DFSDM_FLTAWHTR_BKAWH_POS, 4, value.high_break_mask);
		Reg(_DFSDM_FLTAWLTR).maset(_DFSDM_FLTAWLTR_AWLT_POS, 24, uint32(value.low_threshold));
		Reg(_DFSDM_FLTAWLTR).maset(_DFSDM_FLTAWLTR_BKAWL_POS, 4, value.low_break_mask);
		Reg(_DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_AWDIE_POS); enInterrupt(); return true;
	}
	bool DFSDMFilter_t::StopWatchdog() {
		RegisterGuard guard;
		if (!Valid() || locked || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) return false;
		Reg(_DFSDM_FLTCR2).setof(_DFSDM_FLTCR2_AWDIE_POS, false);
		Reg(_DFSDM_FLTCR2).maset(_DFSDM_FLTCR2_AWDCH_POS, 8, 0);
		Reg(_DFSDM_FLTAWCFR) = 0xFFFFU;
		Reg(_DFSDM_FLTAWHTR) = 0U; Reg(_DFSDM_FLTAWLTR) = 0U;
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_AWFSEL_POS, false); return true;
	}
	bool DFSDMFilter_t::StartExtremeDetection(byte mask) {
		RegisterGuard guard;
		if (!Valid() || locked || !ValidMask(instance, mask) || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) return false;
		Reg(_DFSDM_FLTCR2).maset(_DFSDM_FLTCR2_EXCH_POS, 8, mask); return true;
	}
	bool DFSDMFilter_t::StopExtremeDetection() {
		RegisterGuard guard;
		if (!Valid() || locked || state == DFSDMFilterState::Reset || state == DFSDMFilterState::Error) return false;
		Reg(_DFSDM_FLTCR2).maset(_DFSDM_FLTCR2_EXCH_POS, 8, 0);
		(void)uint32(Reg(_DFSDM_FLTEXMAX)); (void)uint32(Reg(_DFSDM_FLTEXMIN)); return true;
	}
	sint32 DFSDMFilter_t::getMaximumValue(byte* channel) {
		if (!Valid() || state == DFSDMFilterState::Reset) return 0;
		const uint32 value = uint32(Reg(_DFSDM_FLTEXMAX)); return Decode(value, channel);
	}
	sint32 DFSDMFilter_t::getMinimumValue(byte* channel) {
		if (!Valid() || state == DFSDMFilterState::Reset) return 0;
		const uint32 value = uint32(Reg(_DFSDM_FLTEXMIN)); return Decode(value, channel);
	}
	uint32 DFSDMFilter_t::getConversionTime() const {
		return Valid() && state != DFSDMFilterState::Reset ? uint32(Reg(_DFSDM_FLTCNVTIMR)) >> _DFSDM_FLTCNVTIMR_CNVCNT_POS : 0;
	}
	bool DFSDMFilter_t::canMode() {
		RegisterGuard guard;
		if (!Valid() || locked) return false;
		for (byte path = 0; path < 2; ++path)
			if ((active & (1U << path)) || dma[path].owned) if (!Stop(DFSDMConversion(path))) return false;
		if (state == DFSDMFilterState::Reset) return true;
		Reg(_DFSDM_FLTCR1).setof(_DFSDM_FLTCR1_DFEN_POS, false);
		for (byte offset = _DFSDM_FLTCR1; offset <= _DFSDM_FLTFCR; offset += 4) {
			if (offset == _DFSDM_FLTISR) continue;
			if (offset == _DFSDM_FLTCR2) {
				Reg(offset).maset(0, 5, 0);
				Reg(offset).maset(_DFSDM_FLTCR2_EXCH_POS, 8, 0);
				Reg(offset).maset(_DFSDM_FLTCR2_AWDCH_POS, 8, 0);
			}
			else Reg(offset) = 0U;
		}
		Reg(_DFSDM_FLTAWCFR) = 0xFFFFU;
		Reg(_DFSDM_FLTAWHTR) = 0U; Reg(_DFSDM_FLTAWLTR) = 0U;
		(void)uint32(Reg(_DFSDM_FLTEXMAX)); (void)uint32(Reg(_DFSDM_FLTEXMIN));
		Reg(_DFSDM_FLTICR) = uint32((1U << _DFSDM_FLTICR_CLRJOVRF_POS) | (1U << _DFSDM_FLTICR_CLRROVRF_POS));
		(void)uint32(Reg(_DFSDM_FLTJDATAR)); (void)uint32(Reg(_DFSDM_FLTRDATAR));
		enInterrupt(false); active = 0; state = DFSDMFilterState::Reset; return true;
	}
	void DFSDMFilter_t::setInterrupt(Handler_t handler) const { handler_regular_complete = handler; }
	void DFSDMFilter_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (!Valid()) return;
		const uint32 irq = instance == 2 ? _DFSDM2_IRQ : id < 4 ? _DFSDM1_IRQ_FIRST + id : _DFSDM1_IRQ_EXTRA_FIRST + id - 4;
		NVIC.setPriority(Request_t(irq), preempt, sub_priority);
	}
	void DFSDMFilter_t::enInterrupt(bool enable) const {
		if (!Valid()) return;
		RegisterGuard guard; DFSDM_t& parent = Controller(instance);
		if (enable) parent.irq_users |= byte(1U << id); else parent.irq_users &= byte(~(1U << id));
		parent.RefreshIRQ(id);
	}
	void DFSDM_t::HandleRupt(byte index) {
		DFSDMFilter_t* filter = getFilter(index); if (!filter) return;
		const uint32 flags = uint32(filter->Reg(_DFSDM_FLTISR));
		const uint32 enables = uint32(filter->Reg(_DFSDM_FLTCR2));
		for (byte path = 0; path < 2; ++path) {
			const byte overrun = path ? _DFSDM_FLTISR_JOVRF_POS : _DFSDM_FLTISR_ROVRF_POS;
			const byte enable = path ? _DFSDM_FLTCR2_JOVRIE_POS : _DFSDM_FLTCR2_ROVRIE_POS;
			if ((flags & (1U << overrun)) && (enables & (1U << enable))) {
				filter->Reg(_DFSDM_FLTICR) = uint32(1U << overrun);
				filter->error_code |= path ? _DFSDM_ERROR_INJECTED_OVERRUN : _DFSDM_ERROR_REGULAR_OVERRUN;
				if (filter->handler_error) filter->handler_error();
				return;
			}
		}
		for (byte path = 0; path < 2; ++path) {
			const byte complete = path ? _DFSDM_FLTISR_JEOCF_POS : _DFSDM_FLTISR_REOCF_POS;
			const byte enable = path ? _DFSDM_FLTCR2_JEOCIE_POS : _DFSDM_FLTCR2_REOCIE_POS;
			if ((flags & (1U << complete)) && (enables & (1U << enable))) {
				const uint32 token = filter->generation[path];
				Handler_t handler = path ? filter->handler_injected_complete : filter->handler_regular_complete;
				if (handler) handler(); else (void)filter->getValue(DFSDMConversion(path));
				if (token == filter->generation[path]) filter->ConversionComplete(path);
				return;
			}
		}
		if ((flags & (1U << _DFSDM_FLTISR_AWDF_POS)) && (enables & (1U << _DFSDM_FLTCR2_AWDIE_POS))) {
			const uint32 pending = uint32(filter->Reg(_DFSDM_FLTAWSR));
			for (byte threshold = 0; threshold < 2; ++threshold)
				for (byte channel = 0; channel < getChannelCount(); ++channel) {
					const byte bit = channel + (threshold ? _DFSDM_FLTAWSR_AWHTF_POS : _DFSDM_FLTAWSR_AWLTF_POS);
					if (pending & (1U << bit)) {
						filter->Reg(_DFSDM_FLTAWCFR) = uint32(1U << bit);
						if (filter->handler_watchdog) filter->handler_watchdog(channel, DFSDMThreshold(threshold));
						return;
					}
				}
		}
		if (index) return;
		for (byte channel = 0; channel < getChannelCount(); ++channel) {
			DFSDMChannel_t& input = *getChannel(channel);
			if ((clock_absence_users & (1U << channel)) && (flags & (1U << (_DFSDM_FLTISR_CKABF_POS + channel))) &&
				(enables & (1U << _DFSDM_FLTCR2_CKABIE_POS)) && input.Reg(_DFSDM_CHCFGR1).bitof(_DFSDM_CHCFGR1_CKABEN_POS)) {
				filter->Reg(_DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRCKABF_POS + channel));
				if (input.handler_clock_absence) input.handler_clock_absence();
			}
			if ((short_circuit_users & (1U << channel)) && (flags & (1U << (_DFSDM_FLTISR_SCDF_POS + channel))) &&
				(enables & (1U << _DFSDM_FLTCR2_SCDIE_POS)) && input.Reg(_DFSDM_CHCFGR1).bitof(_DFSDM_CHCFGR1_SCDEN_POS)) {
				filter->Reg(_DFSDM_FLTICR) = uint32(1U << (_DFSDM_FLTICR_CLRSCDF_POS + channel));
				if (input.handler_short_circuit) input.handler_short_circuit();
			}
		}
	}
}
#endif
