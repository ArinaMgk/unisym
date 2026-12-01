// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] High Resolution Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/RCC/TIM-HigRes.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/NVIC"
extern "C" char _IDN_BOARD[16];
namespace uni {
	namespace {
		HRTIM_t* owner = nullptr;
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		bool Valid(HRTIMTimer timer) { return byte(timer) <= 5; }
		uint32 Enable(HRTIMTimer timer) { return byte(timer) == 5 ? _HRTIM_MCR_MCEN : _HRTIM_MCR_TACEN << byte(timer); }
		uint32 Events(byte unit) { return unit == 5 ? _HRTIM_MASTER_EVENTS : unit == 6 ? _HRTIM_COMMON_EVENTS : _HRTIM_TIMER_EVENTS; }
		bool Field(uint32 value, uint32 mask) { return !(value & ~mask); }
	}
	HRTIM_t::HRTIM_t() { for (byte i = 0; i < 6; ++i) { dma[i].owner = this; dma[i].timer = i; } }
	stduint HRTIM_t::getAddress() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return 0;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return ((a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7'))) ? _HRTIM_BASE_H7 : 0;
	}
	Reference HRTIM_t::Reg(HRTIMTimer timer, uint32 offset) const { return getAddress() + (byte(timer) == 5 ? 0 : (byte(timer) + 1U) * _HRTIM_TIMER_STRIDE) + offset; }
	Reference HRTIM_t::Common(uint32 offset) const { return getAddress() + _HRTIM_COMMON_OFFSET + offset; }
	bool HRTIM_t::Access(HRTIMTimer timer, bool timing_only, bool stopped) {
		if (!getAddress() || !Valid(timer) || (timing_only && byte(timer) == 5)) { error |= _HRTIM_ERROR_PARAM; return false; }
		if (owner != this || state == HRTIMState::Reset || state == HRTIMState::Error || state == HRTIMState::Timeout ||
			(stopped && ((Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) & Enable(timer)) || simple_active[byte(timer)] || dma[byte(timer)].owned))) { error |= _HRTIM_ERROR_BUSY; return false; }
		return true;
	}
	bool HRTIM_t::isAble() const { return getAddress() && RCC[RCCReg::APB2ENR].bitof(_HRTIM_RCC_GATE_POS); }
	bool HRTIM_t::enClock(bool enable) const {
		RegisterGuard guard;
		if (!getAddress() || (!enable && owner)) return false;
		RCC[RCCReg::APB2ENR].setof(_HRTIM_RCC_GATE_POS, enable); return RCC[RCCReg::APB2ENR].bitof(_HRTIM_RCC_GATE_POS) == enable;
	}
	Request_t HRTIM_t::getRequest(byte unit) const {
		static const Request_t requests[7] = { IRQ_HRTIM1_TIMA, IRQ_HRTIM1_TIMB, IRQ_HRTIM1_TIMC, IRQ_HRTIM1_TIMD, IRQ_HRTIM1_TIME, IRQ_HRTIM1_Master, IRQ_HRTIM1_FLT };
		return getAddress() && unit < 7 ? requests[unit] : Request_None;
	}
	stduint HRTIM_t::getFrequency() const {
		if (!getAddress()) return 0;
		static const byte shifts[16] = { 0,0,0,0,0,0,0,0,1,2,3,4,6,7,8,9 };
		if (RCC[RCCReg::CFGR].bitof(_HRTIM_RCC_CLOCK_SOURCE_POS)) return RCC.Sysclock.getFrequency() >> shifts[RCC[RCCReg::D1CFGR].masof(8, 4)];
		const uint32 divisor = RCC[RCCReg::D2CFGR].masof(8, 3);
		const stduint pclk = RCC.getFrequencyPCLK2();
		return RCC[RCCReg::CFGR].bitof(_HRTIM_RCC_TIMPRE_POS) ? divisor <= 5 ? RCC.getFrequencyHCLK() : pclk * 4U : divisor < 4 ? pclk : pclk * 2U;
	}
	bool HRTIM_t::setMode(const HRTIMConfig_t& value) {
		RegisterGuard guard;
		if (!getAddress() || !Field(value.interrupt_requests, _HRTIM_COMMON_EVENTS) || value.sync_options > 3 ||
			!Field(value.sync_input_source, _HRTIM_MCR_SYNC_IN) || !Field(value.sync_output_source, _HRTIM_MCR_SYNC_SRC) ||
			!Field(value.sync_output_polarity, _HRTIM_MCR_SYNC_OUT) || value.sync_input_source == _HRTIM_MCR_SYNC_IN_0 || value.sync_output_polarity == _HRTIM_MCR_SYNC_OUT_0) { error |= _HRTIM_ERROR_PARAM; return false; }
		if (owner && owner != this) { error |= _HRTIM_ERROR_BUSY; return false; }
		if (!enClock()) { error |= _HRTIM_ERROR_CLOCK; return false; }
		if (Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) & _HRTIM_ALL_COUNTERS) { error |= _HRTIM_ERROR_BUSY; return false; }
		for (byte i = 0; i < 6; ++i) if (dma[i].owned) { error |= _HRTIM_ERROR_BUSY; return false; }
		owner = this; config = value; ++generation;
		Common(_HRTIM_REGISTER_COMMON_ODISR) = uint32(HRTIMOutputMask::All);
		Reference control = Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR);
		uint32 bits = control;
		bits &= ~uint32(_HRTIM_MCR_SYNC_IN | _HRTIM_MCR_SYNC_SRC | _HRTIM_MCR_SYNC_OUT);
		if (value.sync_options & 1U) bits |= value.sync_output_source | value.sync_output_polarity;
		if (value.sync_options & 2U) bits |= value.sync_input_source;
		control = bits;
		Common(_HRTIM_REGISTER_COMMON_IER) = value.interrupt_requests;
		Common(_HRTIM_REGISTER_COMMON_ICR) = _HRTIM_COMMON_EVENTS;
		for (byte i = 0; i < 6; ++i) {
			Reg(HRTIMTimer(i), _HRTIM_REGISTER_MASTER_MDIER) = 0;
			interrupt_requests[i] = dma_requests[i] = 0; simple_active[i] = 0;
		}
		if (value.interrupt_requests) NVIC.setAble(getRequest(6));
		error = 0; state = HRTIMState::Ready; return true;
	}
	bool HRTIM_t::canMode() {
		RegisterGuard guard;
		if (!owner && state == HRTIMState::Reset) return true;
		if (owner != this) return false;
		Common(_HRTIM_REGISTER_COMMON_ODISR) = uint32(HRTIMOutputMask::All);
		Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) &= ~uint32(_HRTIM_ALL_COUNTERS);
		bool success = true;
		for (byte i = 0; i < 6; ++i) { Reg(HRTIMTimer(i), _HRTIM_REGISTER_MASTER_MDIER) = 0; if (!ReleaseDMA(i)) success = false; }
		Common(_HRTIM_REGISTER_COMMON_IER) = 0;
		if (!success) return false;
		RCC[RCCReg::APB2RSTR].setof(_HRTIM_RCC_GATE_POS); RCC[RCCReg::APB2RSTR].setof(_HRTIM_RCC_GATE_POS, false);
		for (byte i = 0; i < 6; ++i) { interrupt_requests[i] = dma_requests[i] = 0; simple_active[i] = 0; }
		for (byte i = 0; i < 5; ++i) for (byte channel = 0; channel < 2; ++channel) { capture_triggers[i][channel] = 0; simple_kind[i][channel] = 0; }
		owner = nullptr; ++generation; error = 0; state = HRTIMState::Reset; return true;
	}
	bool HRTIM_t::setTimeBase(HRTIMTimer timer, const HRTIMTimeBaseConfig_t& value) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		if (value.prescaler_ratio < 5 || value.prescaler_ratio > 7 || value.period < 3 || value.period > 0xFFDFU ||
			value.repetition_counter > 255 || (!Field(value.mode, _HRTIM_MCR_CONT | _HRTIM_MCR_RETRIG) || value.mode == (_HRTIM_MCR_CONT | _HRTIM_MCR_RETRIG))) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reference control = Reg(timer, _HRTIM_REGISTER_MASTER_MCR);
		control = (uint32(control) & ~uint32(_HRTIM_MCR_CK_PSC | _HRTIM_MCR_CONT | _HRTIM_MCR_RETRIG)) | value.prescaler_ratio | value.mode;
		Reg(timer, _HRTIM_REGISTER_MASTER_MPER) = value.period;
		Reg(timer, _HRTIM_REGISTER_MASTER_MREP) = value.repetition_counter;
		return true;
	}
	bool HRTIM_t::setTimer(HRTIMTimer timer, const HRTIMTimerConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		const byte id = byte(timer);
		const uint32 updates = _HRTIM_TIMCR_TAU | _HRTIM_TIMCR_TBU | _HRTIM_TIMCR_TCU | _HRTIM_TIMCR_TDU | _HRTIM_TIMCR_TEU | _HRTIM_TIMCR_MSTU;
		if (!Field(v.interrupt_requests, Events(id)) || !Field(v.dma_requests, (Events(id) & ~uint32(_HRTIM_MISR_SYNC)) << 16) ||
			!Field(v.half_mode_enable, _HRTIM_MCR_HALF) || !Field(v.start_on_sync, _HRTIM_MCR_SYNCSTRTM) ||
			!Field(v.reset_on_sync, _HRTIM_MCR_SYNCRSTM) || !Field(v.dac_synchro, _HRTIM_MCR_DACSYNC) ||
			!Field(v.preload_enable, _HRTIM_MCR_PREEN) || !Field(v.burst_mode, _HRTIM_BMCR_MTBM) ||
			!Field(v.repetition_update, _HRTIM_MCR_MREPU) || !Field(v.update_gating, _HRTIM_TIMCR_UPDGAT) ||
			((v.update_gating >> _HRTIM_TIMCR_UPDGAT_Pos) > (id == 5 ? 2U : 8U)) ||
			!Field(v.push_pull, _HRTIM_TIMCR_PSHPLL) || !Field(v.fault_enable, 31U) || !Field(v.fault_lock, _HRTIM_FLTR_FLTLCK) ||
			!Field(v.dead_time_insertion, _HRTIM_OUTR_DTEN) || !Field(v.delayed_protection_mode, _HRTIM_OUTR_DLYPRT | _HRTIM_OUTR_DLYPRTEN) ||
			!Field(v.update_trigger, updates) || !Field(v.reset_update, _HRTIM_TIMCR_TRSTU) ||
			(v.reset_trigger & 0x80000001U) || (v.push_pull && v.dead_time_insertion) ||
			(!v.push_pull && v.delayed_protection_mode && ((v.delayed_protection_mode & _HRTIM_OUTR_DLYPRT) == (_HRTIM_OUTR_DLYPRT_1 | _HRTIM_OUTR_DLYPRT_0) || (v.delayed_protection_mode & _HRTIM_OUTR_DLYPRT) == _HRTIM_OUTR_DLYPRT))) { error |= _HRTIM_ERROR_PARAM; return false; }
		if (id < 5) {
			const uint32 fault = Reg(timer, _HRTIM_REGISTER_TIMER_FLTxR);
			if ((fault & _HRTIM_FLTR_FLTLCK) && (fault & (31U | _HRTIM_FLTR_FLTLCK)) != (v.fault_enable | v.fault_lock)) { error |= _HRTIM_ERROR_BUSY; return false; }
		}
		if (id == 5) {
			const uint32 mask = _HRTIM_MCR_HALF | _HRTIM_MCR_SYNCSTRTM | _HRTIM_MCR_SYNCRSTM | _HRTIM_MCR_DACSYNC | _HRTIM_MCR_PREEN | _HRTIM_MCR_BRSTDMA | _HRTIM_MCR_MREPU;
			Reference reg = Reg(timer, _HRTIM_REGISTER_MASTER_MCR);
			reg = (uint32(reg) & ~mask) | v.half_mode_enable | v.start_on_sync | v.reset_on_sync | v.dac_synchro | v.preload_enable | (v.update_gating << 2) | v.repetition_update;
		} else {
			const uint32 mask = _HRTIM_TIMCR_HALF | _HRTIM_TIMCR_SYNCSTRT | _HRTIM_TIMCR_SYNCRST | _HRTIM_TIMCR_DACSYNC | _HRTIM_TIMCR_PREEN | _HRTIM_TIMCR_UPDGAT | _HRTIM_TIMCR_TREPU | _HRTIM_TIMCR_PSHPLL | _HRTIM_TIMCR_TRSTU | updates;
			Reference reg = Reg(timer, _HRTIM_REGISTER_TIMER_TIMxCR);
			reg = (uint32(reg) & ~mask) | v.half_mode_enable | v.start_on_sync | v.reset_on_sync | v.dac_synchro | v.preload_enable | v.update_gating | (v.repetition_update ? _HRTIM_TIMCR_TREPU : 0) | v.push_pull | v.reset_update | v.update_trigger;
			Reference fault = Reg(timer, _HRTIM_REGISTER_TIMER_FLTxR);
			const uint32 desired = v.fault_enable | v.fault_lock;
			if ((fault & _HRTIM_FLTR_FLTLCK) && uint32(fault) != desired) { error |= _HRTIM_ERROR_BUSY; return false; }
			fault = desired;
			Reference output = Reg(timer, _HRTIM_REGISTER_TIMER_OUTxR);
			output = (uint32(output) & ~uint32(_HRTIM_OUTR_DTEN | _HRTIM_OUTR_DLYPRT | _HRTIM_OUTR_DLYPRTEN)) | v.dead_time_insertion | v.delayed_protection_mode;
			Reg(timer, _HRTIM_REGISTER_TIMER_RSTxR) = v.reset_trigger;
		}
		const byte shift = id == 5 ? 0 : id + 1;
		Reference burst = Common(_HRTIM_REGISTER_COMMON_BMCR);
		burst = (uint32(burst) & ~uint32(_HRTIM_BMCR_MTBM << shift)) | (v.burst_mode << shift);
		interrupt_requests[id] = v.interrupt_requests; dma_requests[id] = v.dma_requests;
		return Update(HRTIMTimerMask(Enable(timer)));
	}
	bool HRTIM_t::setCompare(HRTIMTimer timer, HRTIMCompareUnit unit, const HRTIMCompareConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		const byte n = byte(unit);
		if (n < 1 || n > 4 || v.compare_value > 0xFFFFU || v.auto_delayed_timeout > 0xFFFFU ||
			!Field(v.auto_delayed_mode, _HRTIM_TIMCR_DELCMP2) || (v.auto_delayed_mode && (byte(timer) == 5 || (n != 2 && n != 4)))) { error |= _HRTIM_ERROR_PARAM; return false; }
		const uint32 offsets[4] = { _HRTIM_REGISTER_MASTER_MCMP1R, _HRTIM_REGISTER_MASTER_MCMP2R, _HRTIM_REGISTER_MASTER_MCMP3R, _HRTIM_REGISTER_MASTER_MCMP4R };
		Reg(timer, offsets[n - 1]) = v.compare_value;
		if (byte(timer) != 5 && (n == 2 || n == 4)) {
			const byte shift = n == 2 ? 0 : 2;
			Reference reg = Reg(timer, _HRTIM_REGISTER_TIMER_TIMxCR);
			reg = (uint32(reg) & ~uint32(_HRTIM_TIMCR_DELCMP2 << shift)) | (v.auto_delayed_mode << shift);
			if (v.auto_delayed_mode == _HRTIM_TIMCR_DELCMP2_1) Reg(timer, _HRTIM_REGISTER_TIMER_CMP1xR) = v.auto_delayed_timeout;
			if (v.auto_delayed_mode == _HRTIM_TIMCR_DELCMP2) Reg(timer, _HRTIM_REGISTER_TIMER_CMP3xR) = v.auto_delayed_timeout;
		}
		return true;
	}
	bool HRTIM_t::setCapture(HRTIMTimer timer, HRTIMCaptureUnit unit, const HRTIMCaptureConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true)) return false;
		if (byte(unit) < 1 || byte(unit) > 2) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reg(timer, byte(unit) == 1 ? _HRTIM_REGISTER_TIMER_CPT1xCR : _HRTIM_REGISTER_TIMER_CPT2xCR) = v.trigger;
		capture_triggers[byte(timer)][byte(unit) - 1] = v.trigger; return true;
	}
	bool HRTIM_t::setOutput(HRTIMTimer timer, byte output, const HRTIMOutputConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true)) return false;
		if (output < 1 || output > 2 || !Field(v.polarity, _HRTIM_OUTR_POL1) || !Field(v.idle_mode, _HRTIM_OUTR_IDLM1) ||
			!Field(v.idle_level, _HRTIM_OUTR_IDLES1) || !Field(v.fault_level, _HRTIM_OUTR_FAULT1) ||
			!Field(v.chopper_mode_enable, _HRTIM_OUTR_CHP1) || !Field(v.burst_mode_entry_delayed, _HRTIM_OUTR_DIDL1)) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reg(timer, output == 1 ? _HRTIM_REGISTER_TIMER_SETx1R : _HRTIM_REGISTER_TIMER_SETx2R) = v.set_source;
		Reg(timer, output == 1 ? _HRTIM_REGISTER_TIMER_RSTx1R : _HRTIM_REGISTER_TIMER_RSTx2R) = v.reset_source;
		const byte shift = output == 1 ? 0 : 16;
		const uint32 mask = _HRTIM_OUTR_POL1 | _HRTIM_OUTR_IDLM1 | _HRTIM_OUTR_IDLES1 | _HRTIM_OUTR_FAULT1 | _HRTIM_OUTR_CHP1 | _HRTIM_OUTR_DIDL1;
		uint32 bits = v.polarity | v.idle_mode | v.idle_level | v.fault_level | v.chopper_mode_enable;
		if (v.idle_level && !(Reg(timer, _HRTIM_REGISTER_TIMER_DTxR) & (_HRTIM_DTR_SDTR | _HRTIM_DTR_SDTF))) bits |= v.burst_mode_entry_delayed;
		Reference reg = Reg(timer, _HRTIM_REGISTER_TIMER_OUTxR); reg = (uint32(reg) & ~(mask << shift)) | (bits << shift); return true;
	}
	bool HRTIM_t::setOutputLevel(HRTIMTimer timer, byte output, bool active) {
		RegisterGuard guard;
		if (!Access(timer, true, false) || output < 1 || output > 2) return false;
		Reg(timer, active ? output == 1 ? _HRTIM_REGISTER_TIMER_SETx1R : _HRTIM_REGISTER_TIMER_SETx2R : output == 1 ? _HRTIM_REGISTER_TIMER_RSTx1R : _HRTIM_REGISTER_TIMER_RSTx2R).setof(0);
		return true;
	}
	bool HRTIM_t::setEvent(byte event, const HRTIMEventConfig_t& v) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false)) return false;
		if (event < 1 || event > 10 || !Field(v.source, _HRTIM_EECR1_EE1SRC) || !Field(v.polarity, _HRTIM_EECR1_EE1POL) ||
			!Field(v.sensitivity, _HRTIM_EECR1_EE1SNS) || !Field(v.fast_mode, _HRTIM_EECR1_EE1FAST) || !Field(v.filter, _HRTIM_EECR3_EE6F) ||
			(event <= 5 ? v.filter != 0 : v.fast_mode != 0)) { error |= _HRTIM_ERROR_PARAM; return false; }
		const byte shift = ((event - 1) % 5) * 6;
		const uint32 mask = _HRTIM_EECR1_EE1SRC | _HRTIM_EECR1_EE1POL | _HRTIM_EECR1_EE1SNS | (event <= 5 ? _HRTIM_EECR1_EE1FAST : 0);
		Reference reg = Common(event <= 5 ? _HRTIM_REGISTER_COMMON_EECR1 : _HRTIM_REGISTER_COMMON_EECR2);
		const uint32 bits = (uint32(reg) & ~(mask << shift)) | ((v.source | v.polarity | v.sensitivity) << shift);
		reg = bits;
		if (event <= 5) reg = bits | (v.fast_mode << shift);
		else { Reference filter = Common(_HRTIM_REGISTER_COMMON_EECR3); filter = (uint32(filter) & ~uint32(_HRTIM_EECR3_EE6F << shift)) | (v.filter << shift); }
		return true;
	}
	bool HRTIM_t::setEventPrescaler(uint32 value) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !Field(value, _HRTIM_EECR3_EEVSD)) return false;
		Reference reg = Common(_HRTIM_REGISTER_COMMON_EECR3); reg = (uint32(reg) & ~uint32(_HRTIM_EECR3_EEVSD)) | value; return true;
	}
	bool HRTIM_t::setEventFilter(HRTIMTimer timer, byte event, const HRTIMEventFilterConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true)) return false;
		if (event > 10 || !Field(v.filter, _HRTIM_EEFR1_EE1FLTR) || !Field(v.latch, _HRTIM_EEFR1_EE1LTCH)) { error |= _HRTIM_ERROR_PARAM; return false; }
		if (!event) { Reg(timer, _HRTIM_REGISTER_TIMER_EEFxR1) = 0; Reg(timer, _HRTIM_REGISTER_TIMER_EEFxR2) = 0; return true; }
		const byte shift = ((event - 1) % 5) * 6;
		Reference reg = Reg(timer, event <= 5 ? _HRTIM_REGISTER_TIMER_EEFxR1 : _HRTIM_REGISTER_TIMER_EEFxR2);
		reg = (uint32(reg) & ~uint32((_HRTIM_EEFR1_EE1FLTR | _HRTIM_EEFR1_EE1LTCH) << shift)) | ((v.filter | v.latch) << shift); return true;
	}
	bool HRTIM_t::setFault(byte fault, const HRTIMFaultConfig_t& v) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false)) return false;
		if (fault < 1 || fault > 5 || !Field(v.source, _HRTIM_FLTINR1_FLT1SRC) || !Field(v.polarity, _HRTIM_FLTINR1_FLT1P) ||
			!Field(v.filter, _HRTIM_FLTINR1_FLT1F) || !Field(v.lock, _HRTIM_FLTINR1_FLT1LCK)) { error |= _HRTIM_ERROR_PARAM; return false; }
		const byte shift = fault == 5 ? 0 : (fault - 1) * 8;
		Reference reg = Common(fault == 5 ? _HRTIM_REGISTER_COMMON_FLTINR2 : _HRTIM_REGISTER_COMMON_FLTINR1);
		const uint32 mask = (_HRTIM_FLTINR1_FLT1SRC | _HRTIM_FLTINR1_FLT1P | _HRTIM_FLTINR1_FLT1F | _HRTIM_FLTINR1_FLT1LCK) << shift;
		const uint32 desired = (uint32(reg) & ~mask) | ((v.source | v.polarity | v.filter | v.lock) << shift);
		if ((reg & (_HRTIM_FLTINR1_FLT1LCK << shift)) && uint32(reg) != desired) { error |= _HRTIM_ERROR_BUSY; return false; }
		reg = desired; return true;
	}
	bool HRTIM_t::enFault(uint32 faults, bool enable) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !faults || !Field(faults, 31U)) return false;
		for (byte fault = 1; fault <= 5; ++fault) if (faults & (1U << (fault - 1)))
			Common(fault == 5 ? _HRTIM_REGISTER_COMMON_FLTINR2 : _HRTIM_REGISTER_COMMON_FLTINR1).setof(fault == 5 ? 0 : (fault - 1) * 8, enable);
		return true;
	}
	bool HRTIM_t::setFaultPrescaler(uint32 value) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !Field(value, _HRTIM_FLTINR2_FLTSD)) return false;
		Reference reg = Common(_HRTIM_REGISTER_COMMON_FLTINR2); reg = (uint32(reg) & ~uint32(_HRTIM_FLTINR2_FLTSD)) | value; return true;
	}
	bool HRTIM_t::setDeadTime(HRTIMTimer timer, const HRTIMDeadTimeConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true)) return false;
		if (!Field(v.prescaler, _HRTIM_DTR_DTPRSC) || (v.prescaler >> _HRTIM_DTR_DTPRSC_Pos) < 3 || !Field(v.rising_value, _HRTIM_DTR_DTR) || v.falling_value > (_HRTIM_DTR_DTF >> 16) ||
			!Field(v.rising_sign, _HRTIM_DTR_SDTR) || !Field(v.falling_sign, _HRTIM_DTR_SDTF) || !Field(v.rising_lock, _HRTIM_DTR_DTRLK) ||
			!Field(v.falling_lock, _HRTIM_DTR_DTFLK) || !Field(v.rising_sign_lock, _HRTIM_DTR_DTRSLK) || !Field(v.falling_sign_lock, _HRTIM_DTR_DTFSLK)) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reference reg = Reg(timer, _HRTIM_REGISTER_TIMER_DTxR);
		const uint32 desired = v.prescaler | v.rising_value | v.rising_sign | v.rising_lock | v.rising_sign_lock | (v.falling_value << 16) | v.falling_sign | v.falling_lock | v.falling_sign_lock;
		const uint32 current = reg;
		const uint32 locks = _HRTIM_DTR_DTRLK | _HRTIM_DTR_DTFLK | _HRTIM_DTR_DTRSLK | _HRTIM_DTR_DTFSLK;
		if (current & locks & ~desired) { error |= _HRTIM_ERROR_BUSY; return false; }
		if ((current & (_HRTIM_DTR_DTRLK | _HRTIM_DTR_DTFLK | _HRTIM_DTR_DTRSLK | _HRTIM_DTR_DTFSLK)) & ~desired) { error |= _HRTIM_ERROR_BUSY; return false; }
		if (((current & _HRTIM_DTR_DTRLK) && ((desired ^ current) & (_HRTIM_DTR_DTR | _HRTIM_DTR_DTPRSC))) ||
			((current & _HRTIM_DTR_DTFLK) && ((desired ^ current) & (_HRTIM_DTR_DTF | _HRTIM_DTR_DTPRSC))) ||
			((current & _HRTIM_DTR_DTRSLK) && ((desired ^ current) & _HRTIM_DTR_SDTR)) ||
			((current & _HRTIM_DTR_DTFSLK) && ((desired ^ current) & _HRTIM_DTR_SDTF))) { error |= _HRTIM_ERROR_BUSY; return false; }
		reg = desired; return true;
	}
	bool HRTIM_t::setChopper(HRTIMTimer timer, const HRTIMChopperConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true)) return false;
		if (!Field(v.carrier_frequency, _HRTIM_CHPR_CARFRQ) || !Field(v.duty_cycle, _HRTIM_CHPR_CARDTY) || !Field(v.start_pulse, _HRTIM_CHPR_STRPW)) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reg(timer, _HRTIM_REGISTER_TIMER_CHPxR) = v.carrier_frequency | v.duty_cycle | v.start_pulse; return true;
	}
	bool HRTIM_t::setADCTrigger(byte trigger, const HRTIMADCTriggerConfig_t& v) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || trigger < 1 || trigger > 4 || !Field(v.update_source, _HRTIM_CR1_ADC1USRC) || (v.update_source >> _HRTIM_CR1_ADC1USRC_Pos) > 5) return false;
		const byte shift = (trigger - 1) * 3;
		Reference reg = Common(_HRTIM_REGISTER_COMMON_CR1);
		reg = (uint32(reg) & ~uint32(_HRTIM_CR1_ADC1USRC << shift)) | (v.update_source << shift);
		Common(_HRTIM_REGISTER_COMMON_ADC1R + (trigger - 1) * 4U) = v.trigger; return true;
	}
	bool HRTIM_t::setBurst(const HRTIMBurstConfig_t& v) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false)) return false;
		if (!Field(v.mode, _HRTIM_BMCR_BMOM) || !Field(v.clock_source, _HRTIM_BMCR_BMCLK) || (v.clock_source >> _HRTIM_BMCR_BMCLK_Pos) == 9U || (v.clock_source >> _HRTIM_BMCR_BMCLK_Pos) > 10U || !Field(v.prescaler, _HRTIM_BMCR_BMPRSC) ||
			!Field(v.preload_enable, _HRTIM_BMCR_BMPREN) || v.period > 0xFFFFU || v.idle_duration > 0xFFFFU) { error |= _HRTIM_ERROR_PARAM; return false; }
		Reference reg = Common(_HRTIM_REGISTER_COMMON_BMCR);
		if (reg & _HRTIM_BMCR_BME) { error |= _HRTIM_ERROR_BUSY; return false; }
		reg = (uint32(reg) & ~uint32(_HRTIM_BMCR_BMOM | _HRTIM_BMCR_BMCLK | _HRTIM_BMCR_BMPRSC | _HRTIM_BMCR_BMPREN)) | v.mode | v.clock_source | v.prescaler | v.preload_enable;
		Common(_HRTIM_REGISTER_COMMON_BMTRGR) = v.trigger;
		Common(_HRTIM_REGISTER_COMMON_BMCMPR) = v.idle_duration;
		Common(_HRTIM_REGISTER_COMMON_BMPER) = v.period; return true;
	}
	bool HRTIM_t::enBurst(bool enable) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false)) return false;
		Common(_HRTIM_REGISTER_COMMON_BMCR).setof(_HRTIM_BMCR_BME_Pos, enable); return true;
	}
	bool HRTIM_t::TriggerBurst() {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false)) return false;
		Common(_HRTIM_REGISTER_COMMON_BMTRGR).setof(_HRTIM_BMTRGR_SW_Pos); return true;
	}
	bool HRTIM_t::TriggerCapture(HRTIMTimer timer, HRTIMCaptureUnit capture) {
		RegisterGuard guard;
		if (!Access(timer, true, false) || byte(capture) < 1 || byte(capture) > 2) return false;
		Reg(timer, byte(capture) == 1 ? _HRTIM_REGISTER_TIMER_CPT1xCR : _HRTIM_REGISTER_TIMER_CPT2xCR).setof(0); return true;
	}
	bool HRTIM_t::Update(HRTIMTimerMask timers) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !uint32(timers) || !Field(uint32(timers), _HRTIM_ALL_COUNTERS)) return false;
		Common(_HRTIM_REGISTER_COMMON_CR2) = uint32(timers) >> 16; return true;
	}
	bool HRTIM_t::ResetCounters(HRTIMTimerMask timers) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !uint32(timers) || !Field(uint32(timers), _HRTIM_ALL_COUNTERS)) return false;
		Common(_HRTIM_REGISTER_COMMON_CR2) = uint32(timers) >> 8; return true;
	}
	bool HRTIM_t::enUpdate(HRTIMTimerMask timers, bool enable) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !Field(uint32(timers), _HRTIM_ALL_COUNTERS)) return false;
		Reference reg = Common(_HRTIM_REGISTER_COMMON_CR1);
		if (enable) reg &= ~(uint32(timers) >> 16); else reg |= uint32(timers) >> 16; return true;
	}
	bool HRTIM_t::setOutputCompare(HRTIMTimer timer, byte output, const HRTIMOutputCompareConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true) || output < 1 || output > 2 || v.mode > 2 || v.pulse > 0xFFFFU || !Field(v.polarity, _HRTIM_OUTR_POL1) || !Field(v.idle_level, _HRTIM_OUTR_IDLES1)) return false;
		HRTIMCompareConfig_t compare; compare.compare_value = v.pulse;
		HRTIMOutputConfig_t out; out.polarity = v.polarity; out.idle_level = v.idle_level;
		const uint32 event = output == 1 ? _HRTIM_SET1R_CMP1 : _HRTIM_SET1R_CMP2;
		out.set_source = v.mode == 2 ? 0 : event; out.reset_source = v.mode == 1 ? 0 : event;
		if (!setCompare(timer, HRTIMCompareUnit(output), compare) || !setOutput(timer, output, out)) return false;
		simple_kind[byte(timer)][output - 1] = 1; return true;
	}
	bool HRTIM_t::setPWM(HRTIMTimer timer, byte output, const HRTIMPWMConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true) || output < 1 || output > 2 || v.pulse > 0xFFFFU || !Field(v.polarity, _HRTIM_OUTR_POL1) || !Field(v.idle_level, _HRTIM_OUTR_IDLES1)) return false;
		HRTIMCompareConfig_t compare; compare.compare_value = v.pulse;
		HRTIMOutputConfig_t out; out.polarity = v.polarity; out.idle_level = v.idle_level;
		out.set_source = output == 1 ? _HRTIM_SET1R_CMP1 : _HRTIM_SET1R_CMP2; out.reset_source = _HRTIM_RST1R_PER;
		if (!setCompare(timer, HRTIMCompareUnit(output), compare) || !setOutput(timer, output, out)) return false;
		Reg(timer, _HRTIM_REGISTER_TIMER_TIMxCR).setof(_HRTIM_TIMCR_PREEN_Pos);
		simple_kind[byte(timer)][output - 1] = 2; return true;
	}
	bool HRTIM_t::setInputCapture(HRTIMTimer timer, HRTIMCaptureUnit capture, const HRTIMInputCaptureConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true) || byte(capture) < 1 || byte(capture) > 2 || v.event < 1 || v.event > 10) return false;
		HRTIMEventConfig_t event; event.polarity = v.event_polarity; event.sensitivity = v.event_sensitivity; event.filter = v.event_filter;
		if (!setEvent(byte(v.event), event)) return false;
		HRTIMCaptureConfig_t cfg; cfg.trigger = _HRTIM_CPT1CR_EXEV1CPT << (v.event - 1);
		if (!setCapture(timer, capture, cfg)) return false;
		// Arm the saved trigger only when StartCapture is called.
		Reg(timer, byte(capture) == 1 ? _HRTIM_REGISTER_TIMER_CPT1xCR : _HRTIM_REGISTER_TIMER_CPT2xCR) = 0;
		simple_kind[byte(timer)][byte(capture) - 1] = 3; return true;
	}
	bool HRTIM_t::setOnePulse(HRTIMTimer timer, byte output, const HRTIMOnePulseConfig_t& v) {
		RegisterGuard guard;
		if (!Access(timer, true) || output < 1 || output > 2 || v.event < 1 || v.event > 10 || v.pulse > 0xFFFFU ||
			!Field(v.output_polarity, _HRTIM_OUTR_POL1) || !Field(v.output_idle_level, _HRTIM_OUTR_IDLES1)) return false;
		HRTIMEventConfig_t event; event.polarity = v.event_polarity; event.sensitivity = v.event_sensitivity; event.filter = v.event_filter;
		if (!setEvent(byte(v.event), event)) return false;
		HRTIMCompareConfig_t compare; compare.compare_value = v.pulse;
		HRTIMOutputConfig_t out; out.polarity = v.output_polarity; out.idle_level = v.output_idle_level;
		out.set_source = output == 1 ? _HRTIM_SET1R_CMP1 : _HRTIM_SET1R_CMP2; out.reset_source = _HRTIM_RST1R_PER;
		if (!setCompare(timer, HRTIMCompareUnit(output), compare) || !setOutput(timer, output, out)) return false;
		Reg(timer, _HRTIM_REGISTER_TIMER_RSTxR) = _HRTIM_RSTR_EXTEVNT1 << (v.event - 1);
		simple_kind[byte(timer)][output - 1] = 4; return true;
	}
	bool HRTIM_t::setDMA(HRTIMTimer timer, const DMAStream* stream) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		if (stream) {
			const stduint raw = _IMM(stream), controller = raw >> 8;
			if ((raw & ~stduint(_DEV_MASK_DMA & ~7U)) || (controller != 1 && controller != 2)) { error |= _HRTIM_ERROR_PARAM; return false; }
			if (stream->getState() == _DMA_STATE_BUSY || stream->getState() == _DMA_STATE_ABORT) { error |= _HRTIM_ERROR_BUSY; return false; }
			for (byte i = 0; i < 6; ++i) if (i != byte(timer) && dma[i].stream == stream) { error |= _HRTIM_ERROR_BUSY; return false; }
		}
		dma[byte(timer)].stream = stream; return true;
	}
	bool HRTIM_t::setDMATransfer(HRTIMTimer timer, const HRTIMDMATransfer_t& value) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		const stduint source = _IMM(value.source), destination = _IMM(value.destination);
		if (!source || !destination || ((source | destination) & 3U) || !value.word_count || value.word_count > 65535U) { error |= _HRTIM_ERROR_PARAM; return false; }
		const stduint span = (value.word_count - 1) * 4U;
		if (source + span < source || destination + span < destination) { error |= _HRTIM_ERROR_PARAM; return false; }
		dma[byte(timer)].transfer = value; return true;
	}
	bool HRTIM_t::setBurstDMA(HRTIMTimer timer, uint32 register_mask) {
		RegisterGuard guard;
		if (!Access(timer)) return false;
		const uint32 allowed = byte(timer) == 5 ? _HRTIM_BDMUPR_MCR | _HRTIM_BDMUPR_MICR | _HRTIM_BDMUPR_MDIER | _HRTIM_BDMUPR_MCNT | _HRTIM_BDMUPR_MPER | _HRTIM_BDMUPR_MREP | _HRTIM_BDMUPR_MCMP1 | _HRTIM_BDMUPR_MCMP2 | _HRTIM_BDMUPR_MCMP3 | _HRTIM_BDMUPR_MCMP4 : 0x1FFFFFU;
		if (!Field(register_mask, allowed)) { error |= _HRTIM_ERROR_PARAM; return false; }
		Common(byte(timer) == 5 ? _HRTIM_REGISTER_COMMON_BDMUPR : _HRTIM_REGISTER_COMMON_BDTAUPR + byte(timer) * 4U) = register_mask; return true;
	}
	bool HRTIM_t::StartDMA(byte id, bool burst) {
		Binding& binding = dma[id];
		if (!binding.stream || binding.owned) { error |= _HRTIM_ERROR_BUSY; return false; }
		const DMAStream& stream = *binding.stream;
		DMA_t& parent = stream.getParent();
		if (!parent.enClock()) { error |= _HRTIM_ERROR_CLOCK; return false; }
		const byte index = stream.getID(); Reference control = parent[DMAReg::CR[index]];
		if (control.bitof(_DMA_SxCR_POS_EN) || stream.getState() == _DMA_STATE_BUSY || stream.getState() == _DMA_STATE_ABORT || parent.streamCallbacks[index].HasHandler()) { error |= _HRTIM_ERROR_BUSY; return false; }
		const HRTIMDMATransfer_t& transfer = binding.transfer;
		const stduint source = _IMM(transfer.source), destination = _IMM(transfer.destination), base = getAddress();
		const bool from_peripheral = source >= base && source < base + _HRTIM_REGISTER_SPAN;
		const bool to_peripheral = destination >= base && destination < base + _HRTIM_REGISTER_SPAN;
		if (from_peripheral == to_peripheral || !source || !destination || ((source | destination) & 3U) || !transfer.word_count || transfer.word_count > 65535U) { error |= _HRTIM_ERROR_PARAM; return false; }
		binding.circular = control.bitof(_DMA_SxCR_POS_CIRC); binding.burst = burst;
		binding.saved = parent.streamCallbacks[index];
		if (!stream[0].setMode(from_peripheral, to_peripheral, false, true, binding.circular, DMADataWidth::Word, DMADataWidth::Word)) { error |= _HRTIM_ERROR_DMA; return false; }
		control.setof(_DMA_SxCR_POS_PFCTRL, false);
		stream.setRequest(id == 5 ? _HRTIM_DMA_REQUEST_MASTER : _HRTIM_DMA_REQUEST_TIMER_A + id);
		DMAStreamCallbacks callbacks; callbacks.Complete = DMAComplete; callbacks.Error = DMAError; callbacks.Context = &binding;
		binding.owned = true; stream.setCallbacks(callbacks);
		_ASM volatile("dmb sy" : : : "memory");
		if (!stream.Transfer(transfer.destination, transfer.source, transfer.word_count, IOMethod::Rupt)) { error |= _HRTIM_ERROR_DMA; ReleaseDMA(id); return false; }
		return true;
	}
	bool HRTIM_t::ReleaseDMA(byte id) {
		Binding& binding = dma[id];
		if (!binding.owned) return true;
		const DMAStream& stream = *binding.stream; DMA_t& parent = stream.getParent(); const byte index = stream.getID();
		stream.setInterruptSub(false); Reference control = parent[DMAReg::CR[index]];
		control.setof(_DMA_SxCR_POS_EN, false);
		uint32 polls = _HRTIM_DMA_STOP_POLL_LIMIT;
		while (control.bitof(_DMA_SxCR_POS_EN) && polls) --polls;
		if (control.bitof(_DMA_SxCR_POS_EN)) { error |= _HRTIM_ERROR_DMA | _HRTIM_ERROR_TIMEOUT; state = HRTIMState::Error; parent.streamStates[index] = _DMA_STATE_ERROR; return false; }
		const byte shift = (index & 2U ? 16 : 0) + (index & 1U ? 6 : 0);
		parent[index < 4 ? DMAReg::LIFCR : DMAReg::HIFCR] = 0x3FU << shift;
		parent.streamStates[index] = _DMA_STATE_READY;
		_ASM volatile("dmb sy" : : : "memory");
		stream.setCallbacks(binding.saved); binding.owned = false; return true;
	}
	bool HRTIM_t::TransferBurstDMA(HRTIMTimer timer, const uint32* data, stduint word_count) {
		RegisterGuard guard;
		if (!Access(timer, false, false) || dma[byte(timer)].owned) return false;
		const stduint address = _IMM(data);
		if (!data || (address & 3U) || !word_count || word_count > 65535U || address + (word_count - 1U) * 4U < address) { error |= _HRTIM_ERROR_PARAM; return false; }
		Binding& binding = dma[byte(timer)];
		binding.transfer.source = (pureptr_t)data;
		binding.transfer.destination = (pureptr_t)(getAddress() + _HRTIM_COMMON_OFFSET + _HRTIM_REGISTER_COMMON_BDMADR);
		binding.transfer.word_count = word_count;
		const byte id = byte(timer);
		if (!dma_requests[id] || !uint32(Common(id == 5 ? _HRTIM_REGISTER_COMMON_BDMUPR : _HRTIM_REGISTER_COMMON_BDTAUPR + id * 4U))) { error |= _HRTIM_ERROR_PARAM; return false; }
		if (!StartDMA(id, true)) return false;
		Reg(timer, _HRTIM_REGISTER_MASTER_MDIER) |= dma_requests[id]; return true;
	}
	void HRTIM_t::DMAComplete(pureptr_t context) {
		Binding& binding = *(Binding*)context; HRTIM_t& device = *binding.owner;
		RegisterGuard guard;
		if (owner != &device || !binding.owned) return;
		if (binding.stream->getError()) return; // The DMA dispatcher delivers the error after completion processing.
		const byte id = binding.timer;
		uint32 flags = uint32(device.Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MDIER)) >> 16;
		const bool burst = binding.burst;
		if (!binding.circular) {
			device.Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MDIER) &= 0xFFFFU;
			if (!device.ReleaseDMA(id)) { if (device.handler_error) device.handler_error(device, HRTIMTimer(id), device.error, device.handler_context); return; }
		}
		if (burst) { if (device.handler_burst_dma_complete) device.handler_burst_dma_complete(device, HRTIMTimer(id), device.handler_context); }
		else { flags &= Events(id); flags &= 0U - flags; device.DispatchEvents(id, flags); }
	}
	void HRTIM_t::DMAError(pureptr_t context) {
		Binding& binding = *(Binding*)context; HRTIM_t& device = *binding.owner;
		RegisterGuard guard;
		if (owner != &device || !binding.owned) return;
		const byte id = binding.timer; device.error |= _HRTIM_ERROR_DMA; ++device.generation;
		device.Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MDIER) &= 0xFFFFU;
		device.ReleaseDMA(id);
		if (device.handler_error) device.handler_error(device, HRTIMTimer(id), device.error, device.handler_context);
	}
	bool HRTIM_t::StartCounters(HRTIMTimerMask timers, IOMethod method) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !uint32(timers) || !Field(uint32(timers), _HRTIM_ALL_COUNTERS) ||
			(method != IOMethod::Loop && method != IOMethod::Rupt && method != IOMethod::DMA)) return false;
		if (Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) & uint32(timers)) { error |= _HRTIM_ERROR_BUSY; return false; }
		for (byte id = 0; id < 6; ++id) if (uint32(timers) & Enable(HRTIMTimer(id))) {
			if ((dma[id].owned && !dma[id].burst) || simple_active[id]) { error |= _HRTIM_ERROR_BUSY; return false; }
			if ((Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MCR) & _HRTIM_MCR_CK_PSC) < 5U || getPeriod(HRTIMTimer(id)) < 3U) { error |= _HRTIM_ERROR_PARAM; return false; }
			if (method == IOMethod::DMA && !dma_requests[id]) { error |= _HRTIM_ERROR_PARAM; return false; }
		}
		uint32 started = 0;
		for (byte id = 0; id < 6; ++id) if (uint32(timers) & Enable(HRTIMTimer(id))) {
			if (method == IOMethod::DMA && !dma[id].owned && !StartDMA(id, false)) {
				for (byte previous = 0; previous < 6; ++previous) if (started & Enable(HRTIMTimer(previous))) ReleaseDMA(previous);
				return false;
			}
			if (method == IOMethod::DMA && !dma[id].burst) started |= Enable(HRTIMTimer(id));
		}
		for (byte id = 0; id < 6; ++id) if (uint32(timers) & Enable(HRTIMTimer(id))) {
			ClearFlags(id, Events(id));
			Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MDIER) = (method == IOMethod::Rupt ? interrupt_requests[id] : 0) | ((method == IOMethod::DMA || dma[id].owned) ? dma_requests[id] : 0);
			if (method == IOMethod::Rupt) NVIC.setAble(getRequest(id));
			running_method[id] = method;
		}
		Common(_HRTIM_REGISTER_COMMON_IER) = config.interrupt_requests;
		if (config.interrupt_requests) NVIC.setAble(getRequest(6));
		Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) |= uint32(timers); return true;
	}
	bool HRTIM_t::StopCounters(HRTIMTimerMask timers) {
		RegisterGuard guard;
		if (owner != this || !uint32(timers) || !Field(uint32(timers), _HRTIM_ALL_COUNTERS)) return false;
		++generation;
		Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) &= ~uint32(timers);
		bool success = true;
		for (byte id = 0; id < 6; ++id) if (uint32(timers) & Enable(HRTIMTimer(id))) {
			Reg(HRTIMTimer(id), _HRTIM_REGISTER_MASTER_MDIER) = 0;
			if (!ReleaseDMA(id)) success = false;
			simple_active[id] = 0;
		}
		if (success && state == HRTIMState::Error) { bool retained = false; for (byte id = 0; id < 6; ++id) retained |= dma[id].owned; if (!retained) state = HRTIMState::Ready; }
		return success;
	}
	bool HRTIM_t::StartOutputs(HRTIMOutputMask outputs) {
		RegisterGuard guard;
		if (!Access(HRTIMTimer::Master, false, false) || !uint32(outputs) || !Field(uint32(outputs), uint32(HRTIMOutputMask::All))) return false;
		Common(_HRTIM_REGISTER_COMMON_OENR) = uint32(outputs); return true;
	}
	bool HRTIM_t::StopOutputs(HRTIMOutputMask outputs) {
		RegisterGuard guard;
		if (owner != this || !Field(uint32(outputs), uint32(HRTIMOutputMask::All))) return false;
		Common(_HRTIM_REGISTER_COMMON_ODISR) = uint32(outputs); return true;
	}
	bool HRTIM_t::StartSimple(HRTIMTimer timer, byte channel, byte kind, IOMethod method) {
		RegisterGuard guard;
		if (!Access(timer, kind != 0, false) || (method != IOMethod::Loop && method != IOMethod::Rupt && method != IOMethod::DMA) ||
			(kind == 4 && method == IOMethod::DMA) || (kind && (channel < 1 || channel > 2))) return false;
		const byte id = byte(timer), active_bit = kind ? 1U << (channel - 1) : 4;
		if ((kind && simple_kind[id][channel - 1] != kind) || (simple_active[id] & active_bit) ||
			((Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) & Enable(timer)) && !simple_active[id]) ||
			(simple_active[id] && (running_method[id] != method || method == IOMethod::DMA)) || dma[id].owned) { error |= _HRTIM_ERROR_BUSY; return false; }
		if ((Reg(timer, _HRTIM_REGISTER_MASTER_MCR) & _HRTIM_MCR_CK_PSC) < 5U || getPeriod(timer) < 3U) { error |= _HRTIM_ERROR_PARAM; return false; }
		const uint32 event = !kind ? _HRTIM_TIMISR_REP : kind == 3 ? _HRTIM_TIMISR_CPT1 << (channel - 1) : _HRTIM_TIMISR_CMP1 << (channel - 1);
		if (method == IOMethod::DMA && !StartDMA(id, false)) return false;
		ClearFlags(id, event);
		if (!simple_active[id]) Reg(timer, _HRTIM_REGISTER_MASTER_MDIER) = 0;
		if (method == IOMethod::Rupt) { Reg(timer, _HRTIM_REGISTER_MASTER_MDIER) |= event; NVIC.setAble(getRequest(id)); }
		if (method == IOMethod::DMA) Reg(timer, _HRTIM_REGISTER_MASTER_MDIER) |= event << 16;
		if (kind == 3) Reg(timer, channel == 1 ? _HRTIM_REGISTER_TIMER_CPT1xCR : _HRTIM_REGISTER_TIMER_CPT2xCR) = capture_triggers[id][channel - 1];
		if (kind && kind != 3) Common(_HRTIM_REGISTER_COMMON_OENR) = 1U << (id * 2 + channel - 1);
		Common(_HRTIM_REGISTER_COMMON_IER) = config.interrupt_requests;
		if (config.interrupt_requests) NVIC.setAble(getRequest(6));
		simple_active[id] |= active_bit; running_method[id] = method;
		Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) |= Enable(timer); return true;
	}
	bool HRTIM_t::StopSimple(HRTIMTimer timer, byte channel, byte kind) {
		RegisterGuard guard;
		if (owner != this || !Valid(timer) || (kind && (byte(timer) == 5 || channel < 1 || channel > 2))) return false;
		const byte id = byte(timer), active_bit = kind ? 1U << (channel - 1) : 4;
		if (kind && simple_kind[id][channel - 1] != kind) return false;
		if (!(simple_active[id] & active_bit) && !dma[id].owned) return true;
		++generation;
		const uint32 event = !kind ? _HRTIM_TIMISR_REP : kind == 3 ? _HRTIM_TIMISR_CPT1 << (channel - 1) : _HRTIM_TIMISR_CMP1 << (channel - 1);
		Reg(timer, _HRTIM_REGISTER_MASTER_MDIER) &= ~(event | (event << 16));
		if (kind == 3) Reg(timer, channel == 1 ? _HRTIM_REGISTER_TIMER_CPT1xCR : _HRTIM_REGISTER_TIMER_CPT2xCR) = 0;
		if (kind && kind != 3) Common(_HRTIM_REGISTER_COMMON_ODISR) = 1U << (id * 2 + channel - 1);
		simple_active[id] &= ~active_bit;
		if (!simple_active[id]) { Reg(HRTIMTimer::Master, _HRTIM_REGISTER_MASTER_MCR) &= ~Enable(timer); return ReleaseDMA(id); }
		return true;
	}
	bool HRTIM_t::StartBase(HRTIMTimer timer, IOMethod method) { return StartSimple(timer, 0, 0, method); }
	bool HRTIM_t::StopBase(HRTIMTimer timer) { return StopSimple(timer, 0, 0); }
	bool HRTIM_t::StartOutputCompare(HRTIMTimer timer, byte output, IOMethod method) { return StartSimple(timer, output, 1, method); }
	bool HRTIM_t::StopOutputCompare(HRTIMTimer timer, byte output) { return StopSimple(timer, output, 1); }
	bool HRTIM_t::StartPWM(HRTIMTimer timer, byte output, IOMethod method) { return StartSimple(timer, output, 2, method); }
	bool HRTIM_t::StopPWM(HRTIMTimer timer, byte output) { return StopSimple(timer, output, 2); }
	bool HRTIM_t::StartCapture(HRTIMTimer timer, HRTIMCaptureUnit capture, IOMethod method) { return StartSimple(timer, byte(capture), 3, method); }
	bool HRTIM_t::StopCapture(HRTIMTimer timer, HRTIMCaptureUnit capture) { return StopSimple(timer, byte(capture), 3); }
	bool HRTIM_t::StartOnePulse(HRTIMTimer timer, byte output, IOMethod method) { return StartSimple(timer, output, 4, method); }
	bool HRTIM_t::StopOnePulse(HRTIMTimer timer, byte output) { return StopSimple(timer, output, 4); }
	uint32 HRTIM_t::getCounter(HRTIMTimer timer) const {
		return isAble() && Valid(timer) ? uint32(Reg(timer, _HRTIM_REGISTER_MASTER_MCNTR)) : 0;
	}
	bool HRTIM_t::setCounter(HRTIMTimer timer, uint32 count) {
		RegisterGuard guard;
		if (!Access(timer, false, false) || dma[byte(timer)].owned || count > 0xFFFFU) return false;
		Reg(timer, _HRTIM_REGISTER_MASTER_MCNTR) = count; return true;
	}
	uint32 HRTIM_t::getPeriod(HRTIMTimer timer) const {
		return isAble() && Valid(timer) ? uint32(Reg(timer, _HRTIM_REGISTER_MASTER_MPER)) : 0;
	}
	bool HRTIM_t::setPeriod(HRTIMTimer timer, uint32 period) {
		RegisterGuard guard;
		if (!Access(timer, false, false) || dma[byte(timer)].owned || period < 3 || period > 0xFFDFU) return false;
		Reg(timer, _HRTIM_REGISTER_MASTER_MPER) = period; return true;
	}
	uint32 HRTIM_t::getClockPrescaler(HRTIMTimer timer) const {
		return isAble() && Valid(timer) ? uint32(Reg(timer, _HRTIM_REGISTER_MASTER_MCR)) & _HRTIM_MCR_CK_PSC : 0;
	}
	bool HRTIM_t::setClockPrescaler(HRTIMTimer timer, uint32 ratio) {
		RegisterGuard guard;
		if (!Access(timer) || ratio < _HRTIM_PRESCALERRATIO_DIV1 || ratio > _HRTIM_PRESCALERRATIO_DIV4) return false;
		Reg(timer, _HRTIM_REGISTER_MASTER_MCR).maset(_HRTIM_MCR_CK_PSC_Pos, 3, ratio); return true;
	}
	uint32 HRTIM_t::getCompare(HRTIMTimer timer, HRTIMCompareUnit compare) const {
		if (!isAble() || !Valid(timer) || byte(compare) < 1 || byte(compare) > 4) return 0;
		static const uint32 offsets[4] = { _HRTIM_REGISTER_MASTER_MCMP1R, _HRTIM_REGISTER_MASTER_MCMP2R, _HRTIM_REGISTER_MASTER_MCMP3R, _HRTIM_REGISTER_MASTER_MCMP4R };
		return Reg(timer, offsets[byte(compare) - 1]);
	}
	uint32 HRTIM_t::getInterrupts(byte unit) const {
		return !isAble() || unit > 6 ? 0 : uint32(unit == 6 ? Common(_HRTIM_REGISTER_COMMON_IER) : Reg(HRTIMTimer(unit), _HRTIM_REGISTER_MASTER_MDIER)) & Events(unit);
	}
	uint32 HRTIM_t::getDMARequests(HRTIMTimer timer) const {
		return isAble() && Valid(timer) ? uint32(Reg(timer, _HRTIM_REGISTER_MASTER_MDIER)) & 0xFFFF0000U : 0;
	}
	bool HRTIM_t::enDMARequests(HRTIMTimer timer, uint32 requests, bool enable) {
		RegisterGuard guard;
		if (!Access(timer, false, false) || !requests || !Field(requests, (Events(byte(timer)) & ~uint32(_HRTIM_MISR_SYNC)) << 16)) return false;
		if (enable && !dma[byte(timer)].owned) { error |= _HRTIM_ERROR_BUSY; return false; }
		Reference reg = Reg(timer, _HRTIM_REGISTER_MASTER_MDIER);
		if (enable) reg |= requests; else reg &= ~requests; return true;
	}
	uint32 HRTIM_t::getCapturedValue(HRTIMTimer timer, HRTIMCaptureUnit capture) const {
		return isAble() && byte(timer) < 5 && byte(capture) >= 1 && byte(capture) <= 2 ? uint32(Reg(timer, byte(capture) == 1 ? _HRTIM_REGISTER_TIMER_CPT1xR : _HRTIM_REGISTER_TIMER_CPT2xR)) : 0;
	}
	uint32 HRTIM_t::getOutputLevel(HRTIMTimer timer, byte output) const {
		return isAble() && byte(timer) < 5 && output >= 1 && output <= 2 ? Reg(timer, _HRTIM_REGISTER_TIMER_TIMxISR).bitof(output == 1 ? _HRTIM_TIMISR_O1CPY_Pos : _HRTIM_TIMISR_O2CPY_Pos) : 0;
	}
	uint32 HRTIM_t::getOutputState(HRTIMTimer timer, byte output) const {
		if (!isAble() || byte(timer) >= 5 || output < 1 || output > 2) return 0;
		const uint32 mask = 1U << (byte(timer) * 2 + output - 1);
		return (Common(_HRTIM_REGISTER_COMMON_OENR) & mask) ? _HRTIM_OUTPUTSTATE_RUN : (Common(_HRTIM_REGISTER_COMMON_ODSR) & mask) ? _HRTIM_OUTPUTSTATE_FAULT : _HRTIM_OUTPUTSTATE_IDLE;
	}
	uint32 HRTIM_t::getDelayedProtectionState(HRTIMTimer timer) const {
		return isAble() && byte(timer) < 5 ? Reg(timer, _HRTIM_REGISTER_TIMER_TIMxISR).masof(_HRTIM_TIMISR_O1STAT_Pos, 2) : 0;
	}
	uint32 HRTIM_t::getBurstState() const { return isAble() ? Common(_HRTIM_REGISTER_COMMON_BMCR).bitof(_HRTIM_BMCR_BMSTAT_Pos) : 0; }
	uint32 HRTIM_t::getCurrentPushPullState(HRTIMTimer timer) const { return isAble() && byte(timer) < 5 ? Reg(timer, _HRTIM_REGISTER_TIMER_TIMxISR).bitof(_HRTIM_TIMISR_CPPSTAT_Pos) : 0; }
	uint32 HRTIM_t::getIdlePushPullState(HRTIMTimer timer) const { return isAble() && byte(timer) < 5 ? Reg(timer, _HRTIM_REGISTER_TIMER_TIMxISR).bitof(_HRTIM_TIMISR_IPPSTAT_Pos) : 0; }
	uint32 HRTIM_t::getFlags(byte unit) const { return !isAble() || unit > 6 ? 0 : uint32(unit == 6 ? Common(_HRTIM_REGISTER_COMMON_ISR) : Reg(HRTIMTimer(unit), _HRTIM_REGISTER_MASTER_MISR)); }
	bool HRTIM_t::ClearFlags(byte unit, uint32 flags) {
		if (owner != this || unit > 6 || !Field(flags, Events(unit))) return false;
		if (unit == 6) Common(_HRTIM_REGISTER_COMMON_ICR) = flags; else Reg(HRTIMTimer(unit), _HRTIM_REGISTER_MASTER_MICR) = flags; return true;
	}
	bool HRTIM_t::enInterrupt(byte unit, uint32 events, bool enable) {
		RegisterGuard guard;
		if (owner != this || unit > 6 || !Field(events, Events(unit))) return false;
		Reference reg = unit == 6 ? Common(_HRTIM_REGISTER_COMMON_IER) : Reg(HRTIMTimer(unit), _HRTIM_REGISTER_MASTER_MDIER);
		if (enable) { reg |= events; NVIC.setAble(getRequest(unit)); } else reg &= ~events; return true;
	}
	void HRTIM_t::setInterruptPriority(byte unit, byte preempt, byte sub_priority) const { if (getAddress() && unit < 7) NVIC.setPriority(getRequest(unit), preempt, sub_priority); }
	void HRTIM_t::DispatchEvents(byte unit, uint32 flags) {
		const uint32 version = generation;
		const HRTIMTimer timer = HRTIMTimer(unit);
		for (byte bit = 0; bit < 18; ++bit) if (flags & (1U << bit)) {
			if (unit == 6) {
				if (bit < 5 && handler_fault) handler_fault(*this, bit + 1, handler_context);
				if (bit == 5 && handler_system_fault) handler_system_fault(*this, handler_context);
				if (bit == 17 && handler_burst_period) handler_burst_period(*this, handler_context);
			} else {
				if (bit < 4 && handler_compare) handler_compare(*this, timer, HRTIMCompareUnit(bit + 1), handler_context);
				if (bit == 4 && handler_repetition) handler_repetition(*this, timer, handler_context);
				if (bit == 5 && unit == 5 && handler_synchronization) handler_synchronization(*this, handler_context);
				if (bit == 6 && handler_register_update) handler_register_update(*this, timer, handler_context);
				if ((bit == 7 || bit == 8) && unit < 5 && handler_capture) handler_capture(*this, timer, HRTIMCaptureUnit(bit - 6), handler_context);
				if ((bit == 9 || bit == 11) && unit < 5 && handler_output_set) handler_output_set(*this, timer, bit == 9 ? 1 : 2, handler_context);
				if ((bit == 10 || bit == 12) && unit < 5 && handler_output_reset) handler_output_reset(*this, timer, bit == 10 ? 1 : 2, handler_context);
				if (bit == 13 && unit < 5 && handler_counter_reset) handler_counter_reset(*this, timer, handler_context);
				if (bit == 14 && unit < 5 && handler_delayed_protection) handler_delayed_protection(*this, timer, handler_context);
			}
			if (owner != this || version != generation) return;
		}
	}
	void HRTIM_t::HandleRupt(byte unit) {
		if (owner != this || unit > 6) return;
		const uint32 enabled = unit == 6 ? uint32(Common(_HRTIM_REGISTER_COMMON_IER)) : uint32(Reg(HRTIMTimer(unit), _HRTIM_REGISTER_MASTER_MDIER));
		const uint32 flags = getFlags(unit) & enabled & Events(unit);
		ClearFlags(unit, flags); DispatchEvents(unit, flags);
	}
}
void _HandlerIRQ_HRTIM(byte unit) { using namespace uni; if (owner) owner->HandleRupt(unit); }
#endif
