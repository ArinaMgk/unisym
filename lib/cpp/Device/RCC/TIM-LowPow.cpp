// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Low Power Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/RCC/TIM-LowPow.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/SysTick"
#include "../../../../inc/cpp/Device/NVIC"
extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;
namespace uni {
	namespace {
		LPTIM_t* owners[5] = {};
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		bool Model(byte id) {
			if (!id || id > 5 || _IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
			const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
			if ((a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'))) return id <= 3;
			return (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
				(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
				(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7'));
		}
	}
	bool LPTIM_t::Wait(uint32 flag, bool bounded) {
		const uint32 start = uint32(SysTick::getTick()), step = uwTickStep, frequency = SysTick::getFreq();
		uint32 polls = _LPTIM_RESTORE_POLL_LIMIT;
		for (;;) {
			if (Reference(getAddress() + _LPTIM_REGISTER_ISR) & flag) return true;
			if (bounded) { if (!polls--) break; }
			else {
				stduint mask, exception, priority, fault;
				_ASM volatile("mrs %0, primask" : "=r"(mask));
				_ASM volatile("mrs %0, ipsr" : "=r"(exception));
				_ASM volatile("mrs %0, basepri" : "=r"(priority));
				_ASM volatile("mrs %0, faultmask" : "=r"(fault));
				if (mask || exception || priority || fault || !step || !frequency || (SysTick::ref().CTRL & 3U) != 3U ||
					uint64(uint32(uint32(SysTick::getTick()) - start) / step) >= (uint64(_LPTIM_TIMEOUT_MS) * frequency + 999U) / 1000U + 1U) break;
			}
		}
		error |= _LPTIM_ERROR_TIMEOUT; state = LPTIMState::Timeout; return false;
	}
	stduint LPTIM_t::getAddress() const {
		return !Model(id) ? 0 : id == 1 ? D2_APB1PERIPH_BASE + 0x2400U : D3_APB1PERIPH_BASE + 0x2400U + (id - 2U) * 0x400U;
	}
	Request_t LPTIM_t::getRequest() const {
		static const Request_t requests[5] = { IRQ_LPTIM1, IRQ_LPTIM2, IRQ_LPTIM3, IRQ_LPTIM4, IRQ_LPTIM5 };
		return Model(id) ? requests[id - 1] : Request_None;
	}
	bool LPTIM_t::isAble() const {
		return Model(id) && RCC[id == 1 ? RCCReg::APB1LENR : RCCReg::APB4ENR].bitof(id == 1 ? 9 : id + 7);
	}
	bool LPTIM_t::enClock(bool enable) const {
		RegisterGuard guard;
		if (!Model(id) || (!enable && owners[id - 1])) return false;
		Reference reg = RCC[id == 1 ? RCCReg::APB1LENR : RCCReg::APB4ENR];
		reg.setof(id == 1 ? 9 : id + 7, enable); return reg.bitof(id == 1 ? 9 : id + 7) == enable;
	}
	ClockSource LPTIM_t::getClockSource() const {
		return Model(id) ? RCC.getPeriphClock(id == 1 ? PeriphClock::LPTIM1 : id == 2 ? PeriphClock::LPTIM2 : PeriphClock::LPTIM345) : ClockSource::Bus;
	}
	stduint LPTIM_t::getFrequency() const {
		if (!Model(id) || config.clock_source == _LPTIM_CLOCKSOURCE_ULPTIM) return 0;
		switch (getClockSource()) {
		case ClockSource::Bus: return id == 1 ? RCC.getFrequencyPCLK1() : RCC.getFrequencyD3PCLK1();
		case ClockSource::PLL2: return RCC.PLL2.getFrequencyP();
		case ClockSource::PLL3: return RCC.PLL3.getFrequencyR();
		case ClockSource::LSE: return RCC.LSE.getFrequency();
		case ClockSource::LSI: return RCC.LSI.getFrequency();
		case ClockSource::CKPER:
			switch (RCC[RCCReg::D1CCIPR].masof(28, 2)) {
			case 0: return HSI_VALUE;
			case 1: return CSI_VALUE;
			case 2: return HSE_VALUE;
			default: return 0;
			}
		default: return 0;
		}
	}
	bool LPTIM_t::setMode(const LPTIMConfig_t& value) {
		if (!Model(id) || (value.clock_source & ~_LPTIM_CFGR_CKSEL) || (value.prescaler & ~_LPTIM_CFGR_PRESC) ||
			(value.clock_polarity & ~_LPTIM_CFGR_CKPOL) || (value.clock_filter & ~_LPTIM_CFGR_CKFLT) ||
			(value.trigger_source != _LPTIM_TRIGSOURCE_SOFTWARE && (value.trigger_source & ~_LPTIM_CFGR_TRIGSEL)) ||
			(value.trigger_edge & ~_LPTIM_CFGR_TRIGEN) || !value.trigger_edge || (value.trigger_filter & ~_LPTIM_CFGR_TRGFLT) ||
			(value.output_polarity & ~_LPTIM_CFGR_WAVPOL) || (value.update_mode & ~_LPTIM_CFGR_PRELOAD) ||
			(value.counter_source & ~_LPTIM_CFGR_COUNTMODE) || value.input1_source > (id == 1 ? 1U : id == 2 ? 3U : id == 3 ? 2U : 0U) ||
			(value.input2_source & ~_LPTIM_CFGR2_IN2SEL) || (value.input2_source >> _LPTIM_CFGR2_IN2SEL_Pos) > (id <= 2 ? 1U : 0U)) {
			error |= _LPTIM_ERROR_PARAM; return false;
		}
		RegisterGuard guard;
		if (locked || running || (owners[id - 1] && owners[id - 1] != this)) { error |= _LPTIM_ERROR_BUSY; return false; }
		if (!enClock()) { error |= _LPTIM_ERROR_CLOCK; return false; }
		if (!owners[id - 1] && (Reference(getAddress() + _LPTIM_REGISTER_CR) & _LPTIM_CR_ENABLE)) { error |= _LPTIM_ERROR_BUSY; return false; }
		owners[id - 1] = this; ++generation; config = value;
		Reference(getAddress() + _LPTIM_REGISTER_IER) = 0;
		Reference(getAddress() + _LPTIM_REGISTER_CR) = 0;
		uint32 bits = value.clock_source | value.prescaler | value.output_polarity | value.update_mode | value.counter_source;
		if (value.clock_source == _LPTIM_CLOCKSOURCE_ULPTIM) bits |= value.clock_polarity | value.clock_filter;
		if (value.trigger_source != _LPTIM_TRIGSOURCE_SOFTWARE) bits |= value.trigger_source | value.trigger_edge | value.trigger_filter;
		Reference(getAddress() + _LPTIM_REGISTER_CFGR) = bits;
		Reference(getAddress() + _LPTIM_REGISTER_CFGR2) = value.input1_source | value.input2_source;
		Reference(getAddress() + _LPTIM_REGISTER_ICR) = _LPTIM_ALL_EVENTS;
		error = 0; state = LPTIMState::Ready; return true;
	}
	bool LPTIM_t::Start(LPTIMMode value, uint32 period, uint32 compare, IOMethod method) {
		const bool count_only = value == LPTIMMode::Counter || value == LPTIMMode::Encoder;
		if (!Model(id) || byte(value) > byte(LPTIMMode::Counter) || !period || period > 0xFFFFU || compare > 0xFFFFU ||
			(count_only && compare) || (method != IOMethod::Loop && method != IOMethod::Rupt) ||
			(value == LPTIMMode::Counter && config.counter_source == _LPTIM_COUNTERSOURCE_EXTERNAL && config.prescaler) ||
			(value == LPTIMMode::Encoder && (id > 2 || config.clock_source != _LPTIM_CLOCKSOURCE_APBCLOCK_LPOSC || config.prescaler))) {
			error |= _LPTIM_ERROR_PARAM; return false;
		}
		{
			RegisterGuard guard;
			if (owners[id - 1] != this || locked || running || state != LPTIMState::Ready) { error |= _LPTIM_ERROR_BUSY; return false; }
			locked = true; running = true; ++generation; mode = value; state = LPTIMState::Busy; error = 0;
			uint32 bits = Reference(getAddress() + _LPTIM_REGISTER_CFGR);
			bits &= ~uint32(_LPTIM_CFGR_WAVE | _LPTIM_CFGR_ENC | _LPTIM_CFGR_TIMOUT);
			if (value == LPTIMMode::SetOnce) bits |= _LPTIM_CFGR_WAVE;
			if (value == LPTIMMode::Timeout) bits |= _LPTIM_CFGR_TIMOUT;
			if (value == LPTIMMode::Encoder) bits = (bits & ~uint32(_LPTIM_CFGR_CKPOL)) | _LPTIM_CFGR_ENC | config.clock_polarity;
			Reference(getAddress() + _LPTIM_REGISTER_CFGR) = bits;
			Reference(getAddress() + _LPTIM_REGISTER_ICR) = _LPTIM_ALL_EVENTS;
			Reference(getAddress() + _LPTIM_REGISTER_IER) = 0;
			Reference(getAddress() + _LPTIM_REGISTER_CR) = _LPTIM_CR_ENABLE;
		}
		Reference(getAddress() + _LPTIM_REGISTER_ARR) = period;
		bool success = Wait(_LPTIM_ISR_ARROK, false);
		if (success && !count_only) { Reference(getAddress() + _LPTIM_REGISTER_CMP) = compare; success = Wait(_LPTIM_ISR_CMPOK, false); }
		RegisterGuard guard;
		if (!success) { Disable(); locked = false; running = false; state = LPTIMState::Timeout; return false; }
		uint32 events = 0;
		if (method == IOMethod::Rupt) {
			events = value == LPTIMMode::Encoder ? _LPTIM_IER_UPIE | _LPTIM_IER_DOWNIE : _LPTIM_IER_ARROKIE | _LPTIM_IER_ARRMIE;
			if (!count_only) events |= _LPTIM_IER_CMPOKIE | _LPTIM_IER_CMPMIE;
			if (config.trigger_source != _LPTIM_TRIGSOURCE_SOFTWARE && value != LPTIMMode::Encoder) events |= _LPTIM_IER_EXTTRIGIE;
			NVIC.setAble(getRequest());
		}
		Reference(getAddress() + _LPTIM_REGISTER_IER) = events;
		Reference(getAddress() + _LPTIM_REGISTER_CR).setof(value == LPTIMMode::OnePulse || value == LPTIMMode::SetOnce ? _LPTIM_CR_SNGSTRT_Pos : _LPTIM_CR_CNTSTRT_Pos);
		locked = false; state = LPTIMState::Ready; return true;
	}
	bool LPTIM_t::Disable() {
		// Reset and restore configuration without changing the shared kernel clock selector.
		const stduint address = getAddress();
		const uint32 cfgr = Reference(address + _LPTIM_REGISTER_CFGR), inputs = Reference(address + _LPTIM_REGISTER_CFGR2);
		const uint32 arr = Reference(address + _LPTIM_REGISTER_ARR), cmp = Reference(address + _LPTIM_REGISTER_CMP);
		Reference reset = RCC[id == 1 ? RCCReg::APB1LRSTR : RCCReg::APB4RSTR];
		reset.setof(id == 1 ? 9 : id + 7); reset.setof(id == 1 ? 9 : id + 7, false);
		Reference(address + _LPTIM_REGISTER_CFGR) = cfgr & ~uint32(_LPTIM_CFGR_WAVE | _LPTIM_CFGR_ENC | _LPTIM_CFGR_TIMOUT);
		Reference(address + _LPTIM_REGISTER_CFGR2) = inputs;
		Reference(address + _LPTIM_REGISTER_CR) = _LPTIM_CR_ENABLE;
		Reference(address + _LPTIM_REGISTER_ARR) = arr;
		bool success = Wait(_LPTIM_ISR_ARROK, true);
		Reference(address + _LPTIM_REGISTER_CMP) = cmp;
		success = Wait(_LPTIM_ISR_CMPOK, true) && success;
		Reference(address + _LPTIM_REGISTER_CR) = 0;
		Reference(address + _LPTIM_REGISTER_ICR) = _LPTIM_ALL_EVENTS;
		return success;
	}
	bool LPTIM_t::Stop() {
		RegisterGuard guard;
		if (!Model(id) || owners[id - 1] != this || locked) { error |= _LPTIM_ERROR_BUSY; return false; }
		locked = true; ++generation;
		Reference(getAddress() + _LPTIM_REGISTER_IER) = 0;
		bool success = Disable(); running = false; locked = false;
		if (success) { error = 0; state = LPTIMState::Ready; } return success;
	}
	bool LPTIM_t::canMode() {
		RegisterGuard guard;
		if (Model(id) && owners[id - 1] == nullptr && state == LPTIMState::Reset) return true;
		if (!Stop()) return false;
		Reference(getAddress() + _LPTIM_REGISTER_CFGR) = 0; Reference(getAddress() + _LPTIM_REGISTER_CFGR2) = 0;
		owners[id - 1] = nullptr; state = LPTIMState::Reset; return true;
	}
	uint32 LPTIM_t::getCounter() const { return isAble() ? uint32(Reference(getAddress() + _LPTIM_REGISTER_CNT)) : 0; }
	uint32 LPTIM_t::getPeriod() const { return isAble() ? uint32(Reference(getAddress() + _LPTIM_REGISTER_ARR)) : 0; }
	uint32 LPTIM_t::getCompare() const { return isAble() ? uint32(Reference(getAddress() + _LPTIM_REGISTER_CMP)) : 0; }
	uint32 LPTIM_t::getFlags() const { return isAble() ? uint32(Reference(getAddress() + _LPTIM_REGISTER_ISR)) : 0; }
	bool LPTIM_t::ClearFlags(uint32 flags) {
		if (!Model(id) || owners[id - 1] != this || (flags & ~_LPTIM_ALL_EVENTS)) return false;
		Reference(getAddress() + _LPTIM_REGISTER_ICR) = flags; return true;
	}
	bool LPTIM_t::ResetCounter() {
		RegisterGuard guard;
		if (!Model(id) || owners[id - 1] != this || locked || !(Reference(getAddress() + _LPTIM_REGISTER_CR) & _LPTIM_CR_ENABLE)) return false;
		Reference(getAddress() + _LPTIM_REGISTER_CR).setof(_LPTIM_CR_COUNTRST_Pos); return true;
	}
	bool LPTIM_t::enResetAfterRead(bool enable) {
		RegisterGuard guard;
		if (!Model(id) || owners[id - 1] != this || locked) return false;
		Reference(getAddress() + _LPTIM_REGISTER_CR).setof(_LPTIM_CR_RSTARE_Pos, enable); return true;
	}
	bool LPTIM_t::enInterrupt(uint32 events, bool enable) {
		RegisterGuard guard;
		if (!Model(id) || owners[id - 1] != this || locked || (events & ~_LPTIM_ALL_EVENTS)) return false;
		Reference reg(getAddress() + _LPTIM_REGISTER_IER);
		if (enable) { reg |= events; NVIC.setAble(getRequest()); } else reg &= ~events;
		return true;
	}
	void LPTIM_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (Model(id)) NVIC.setPriority(getRequest(), preempt, sub_priority);
	}
	void LPTIM_t::HandleRupt() {
		if (!Model(id) || owners[id - 1] != this || locked) return;
		const uint32 version = generation;
		const uint32 flags = getFlags() & uint32(Reference(getAddress() + _LPTIM_REGISTER_IER)) & _LPTIM_ALL_EVENTS;
		void (*handlers[7])(LPTIM_t&, pureptr_t) = { handler_compare_match, handler_period_match, handler_trigger,
			handler_compare_write, handler_period_write, handler_direction_up, handler_direction_down };
		for (byte bit = 0; bit < 7; ++bit) if (flags & (1U << bit)) {
			Reference(getAddress() + _LPTIM_REGISTER_ICR) = 1U << bit;
			if (handlers[bit]) handlers[bit](*this, handler_context);
			if (generation != version || owners[id - 1] != this) return;
		}
	}
}
void _HandlerIRQ_LPTIM(byte id) {
	using namespace uni;
	if (Model(id) && owners[id - 1]) owners[id - 1]->HandleRupt();
}
#endif
