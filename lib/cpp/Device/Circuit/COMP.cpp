// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Analog Comparator
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/Circuit/COMP.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/NVIC"
#include "../../../../inc/cpp/Device/SysTick"
extern "C" char _IDN_BOARD[16];
namespace uni {
	namespace {
		byte irq_users = 0;
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		void Stabilize(uint32 microseconds) {
			// Preserve the HAL calibrated volatile loop independently of the shared SysDelay counter.
			volatile uint32 remaining = microseconds * (SystemCoreClock / 2000000U);
			while (remaining) --remaining;
		}
		Reference Exti(uint32 offset) { return Reference(_COMP_EXTI_BASE + offset); }
	}
	COMP_t COMP1(1), COMP2(2);
	bool COMP_t::Available() const {
		if (id != 1 && id != 2) return false;
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return ((a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3')));
	}
	bool COMP_t::HasDAC2Input() const {
		return _IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B';
	}
	Reference COMP_t::Config() const {
		return Reference(_COMP_BASE + (id == 1 ? _COMP_CONFIG1_OFFSET : _COMP_CONFIG2_OFFSET));
	}
	void COMP_t::enClock(bool enable) {
		if (!Available()) return;
		RegisterGuard guard;
		RCC[RCCReg::APB4ENR].setof(_COMP_RCC_POSITION, enable);
		(void)RCC[RCCReg::APB4ENR].bitof(_COMP_RCC_POSITION);
	}
	bool COMP_t::setMode(const COMPConfig_t& config) {
		if (!Available()) return false;
		enClock();
		if (Config().bitof(_COMP_POS_LOCK)) return false;
		const byte power = byte(config.power_mode), plus = byte(config.input_plus);
		const byte minus = byte(config.input_minus), trigger = byte(config.trigger_mode);
		if (byte(config.window_mode) > 1 || (power != 0 && power != 1 && power != 3) ||
			plus > 2 || minus > 7 || byte(config.hysteresis) > 3 || byte(config.blanking_source) > 6 ||
			(plus == 2 && (!HasDAC2Input() || id != 1)) ||
			(trigger != 0 && trigger != 0x11 && trigger != 0x21 && trigger != 0x31 &&
			trigger != 0x12 && trigger != 0x22 && trigger != 0x32)) return false;
		const bool window = config.window_mode == COMPWindowMode::CommonInputPlus;
		Reference common(_COMP_BASE + _COMP_CONFIG2_OFFSET);
		if (common.bitof(_COMP_POS_LOCK) && common.bitof(_COMP_POS_WINDOW) != window) return false;
		const bool scaler_was_off = !Config().bitof(_COMP_POS_SCALER);
		{
			RegisterGuard guard;
			Config().maset(_COMP_POS_POWER, 2, power);
			Config().maset(_COMP_POS_MINUS, 3, minus);
			Config().setof(_COMP_POS_PLUS, plus == 1);
			if (HasDAC2Input()) Config().setof(_COMP_POS_PLUS_DAC2, plus == 2);
			Config().maset(_COMP_POS_BLANKING, 3, byte(config.blanking_source));
			Config().maset(_COMP_POS_HYSTERESIS, 2, byte(config.hysteresis));
			Config().setof(_COMP_POS_POLARITY, config.output_inverted);
			Config().setof(_COMP_POS_BRIDGE, minus < 3);
			Config().setof(_COMP_POS_SCALER, minus < 4);
			// WINMODE belongs to COMP2, including when configuration is requested through COMP1.
			common.setof(_COMP_POS_WINDOW, window);
		}
		if (minus < 4 && scaler_was_off) Stabilize(_COMP_SCALER_STABILIZATION_US);
		const byte line = id == 1 ? _COMP_EXTI_LINE1 : _COMP_EXTI_LINE2;
		{
			RegisterGuard guard;
			if (trigger) {
				Exti(_COMP_EXTI_RISING_OFFSET).setof(line, (trigger & 0x10) != 0);
				Exti(_COMP_EXTI_FALLING_OFFSET).setof(line, (trigger & 0x20) != 0);
				Exti(_COMP_EXTI_PENDING_OFFSET) = uint32(1U << line);
			}
			Exti(_COMP_EXTI_EVENT_OFFSET).setof(line, (trigger & 2) != 0);
			Exti(_COMP_EXTI_CPU_OFFSET).setof(line, (trigger & 1) != 0);
		}
		if (state == COMPState::Reset) state = COMPState::Ready;
		return true;
	}
	bool COMP_t::canMode() {
		if (!Available() || Config().bitof(_COMP_POS_LOCK)) return false;
		Config() = 0;
		state = COMPState::Reset;
		return true;
	}
	bool COMP_t::Start(IOMethod method) {
		if (!Available() || (method != IOMethod::Loop && method != IOMethod::Rupt) ||
			Config().bitof(_COMP_POS_LOCK) || state != COMPState::Ready) return false;
		Config().setof(_COMP_POS_ENABLE);
		if (method == IOMethod::Rupt) Config().setof(_COMP_POS_RUPT);
		state = COMPState::Busy;
		Stabilize(_COMP_STARTUP_US);
		return true;
	}
	bool COMP_t::Stop(IOMethod method) {
		if (!Available() || (method != IOMethod::Loop && method != IOMethod::Rupt)) return false;
		if (method == IOMethod::Rupt) {
			RegisterGuard guard;
			Exti(_COMP_EXTI_CPU_OFFSET).setof(id == 1 ? _COMP_EXTI_LINE1 : _COMP_EXTI_LINE2, false);
			Config().setof(_COMP_POS_RUPT, false);
		}
		if (Config().bitof(_COMP_POS_LOCK) || (state != COMPState::Busy && state != COMPState::Ready)) return false;
		Config().setof(_COMP_POS_ENABLE, false);
		state = COMPState::Ready;
		return true;
	}
	bool COMP_t::Lock() {
		if (!Available() || Config().bitof(_COMP_POS_LOCK)) return false;
		state = COMPState(byte(state) | 0x10);
		Config().setof(_COMP_POS_LOCK);
		return true;
	}
	bool COMP_t::getOutputLevel() const {
		return Available() && Reference(_COMP_BASE + _COMP_STATUS_OFFSET).bitof(id - 1);
	}
	void COMP_t::setInterrupt(Handler_t handler) const { handler_trigger = handler; }
	void COMP_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		if (Available()) NVIC.setPriority(IRQ_COMP, preempt, sub_priority);
	}
	void COMP_t::enInterrupt(bool enable) const {
		if (!Available()) return;
		RegisterGuard guard;
		Reference_T<byte> users(&irq_users);
		users.setof(id - 1, enable);
		NVIC.setAble(IRQ_COMP, irq_users != 0);
	}
	void COMP_t::HandleRupt() {
		if (!Available()) return;
		const byte line = id == 1 ? _COMP_EXTI_LINE1 : _COMP_EXTI_LINE2;
		if (Exti(_COMP_EXTI_PENDING_OFFSET).bitof(line)) {
			const bool window = Reference(_COMP_BASE + _COMP_CONFIG2_OFFSET).bitof(_COMP_POS_WINDOW);
			Exti(_COMP_EXTI_PENDING_OFFSET) = window
				? uint32((1U << _COMP_EXTI_LINE1) | (1U << _COMP_EXTI_LINE2)) : uint32(1U << line);
			if (handler_trigger) handler_trigger();
		}
		if (Config().bitof(_COMP_POS_RUPT)) {
			// The HAL direct-COMP path is one-shot and examines both common status flags.
			Reference status(_COMP_BASE + _COMP_STATUS_OFFSET);
			for (byte flag = _COMP_STATUS_FLAG1; flag <= _COMP_STATUS_FLAG2; ++flag) {
				if (status.bitof(flag)) {
					Reference(_COMP_BASE + _COMP_CLEAR_OFFSET) = uint32(1U << flag);
					Config().setof(_COMP_POS_RUPT, false);
				}
			}
			state = COMPState::Ready;
			if (handler_trigger) handler_trigger();
		}
	}
}
extern "C" void COMP_IRQHandler() {
	using namespace uni;
	if (!COMP1.Available()) return;
	// Snapshot direct sources before either handler clears the pair's shared flags.
	const uint32 status = Reference(_COMP_BASE + _COMP_STATUS_OFFSET);
	const bool first = Reference(_COMP_BASE + _COMP_CONFIG1_OFFSET).bitof(_COMP_POS_RUPT) &&
		(status & (1U << _COMP_STATUS_FLAG1));
	const bool second = Reference(_COMP_BASE + _COMP_CONFIG2_OFFSET).bitof(_COMP_POS_RUPT) &&
		(status & (1U << _COMP_STATUS_FLAG2));
	if (first || Reference(_COMP_EXTI_BASE + _COMP_EXTI_PENDING_OFFSET).bitof(_COMP_EXTI_LINE1)) COMP1.HandleRupt();
	if (second || Reference(_COMP_EXTI_BASE + _COMP_EXTI_PENDING_OFFSET).bitof(_COMP_EXTI_LINE2)) COMP2.HandleRupt();
}
#endif
