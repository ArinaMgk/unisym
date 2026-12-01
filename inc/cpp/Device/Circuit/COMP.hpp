// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Analog Comparator
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_CIRCUIT_COMP
#define _INC_DEVICE_CIRCUIT_COMP
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.comp.hpp"
#include "../../reference"
#include "../../interrupt"
#undef COMP1
#undef COMP2
extern "C" void COMP_IRQHandler();
namespace uni {
	enum class COMPState : byte {
		Reset = 0, Ready = 1, Busy = 2,
		ResetLocked = 0x10, ReadyLocked = 0x11, BusyLocked = 0x12
	};
	enum class COMPWindowMode : byte { Independent, CommonInputPlus };
	enum class COMPPowerMode : byte { HighSpeed = 0, MediumSpeed = 1, UltraLowPower = 3 };
	enum class COMPInputPlus : byte { IO1, IO2, DAC2Channel1 };
	enum class COMPInputMinus : byte {
		QuarterReference, HalfReference, ThreeQuarterReference, Reference,
		DAC1Channel1, DAC1Channel2, IO1, IO2
	};
	enum class COMPHysteresis : byte { None, Low, Medium, High };
	enum class COMPBlankingSource : byte { None, TIM1OC5, TIM2OC3, TIM3OC3, TIM3OC4, TIM8OC5, TIM15OC1 };
	enum class COMPTriggerMode : byte {
		None = 0, RuptRising = 0x11, RuptFalling = 0x21, RuptBoth = 0x31,
		EventRising = 0x12, EventFalling = 0x22, EventBoth = 0x32
	};
	struct COMPConfig_t {
		COMPWindowMode window_mode = COMPWindowMode::Independent;
		COMPPowerMode power_mode = COMPPowerMode::HighSpeed;
		COMPInputPlus input_plus = COMPInputPlus::IO1;
		COMPInputMinus input_minus = COMPInputMinus::Reference;
		COMPHysteresis hysteresis = COMPHysteresis::None;
		bool output_inverted = false;
		COMPBlankingSource blanking_source = COMPBlankingSource::None;
		COMPTriggerMode trigger_mode = COMPTriggerMode::None;
	};
	class COMP_t : public RuptTrait {
		byte id;
		volatile COMPState state = COMPState::Reset;
		mutable Handler_t handler_trigger = nullptr;
		Reference Config() const;
		bool Available() const;
		bool HasDAC2Input() const;
		void HandleRupt();
		friend void ::COMP_IRQHandler();
	public:
		using RuptTrait::enInterrupt;
		explicit COMP_t(byte instance) : id(instance) {}
		// Configure the analog inputs and EXTI; GPIO analog mode remains board-owned.
		bool setMode(const COMPConfig_t& config);
		// Reset this instance without disabling the shared RCC clock or NVIC line.
		bool canMode();
		// Loop and Rupt follow the corresponding HAL start paths; DMA is unsupported.
		bool Start(IOMethod method = IOMethod::Loop);
		// Pass Rupt for HAL Stop_IT semantics, including EXTI masking before stopping.
		bool Stop(IOMethod method = IOMethod::Loop);
		// Hardware configuration lock persists until the peripheral is reset.
		bool Lock();
		// Read the output after configured polarity has been applied.
		bool getOutputLevel() const;
		// Locked states retain the underlying Reset, Ready or Busy state.
		COMPState getState() const { return state; }
		byte getID() const { return id; }
		// Both comparators share this gate; disabling it affects the entire pair.
		void enClock(bool enable = true);
		// Each instance stores its own trigger callback on the shared IRQ.
		void setInterrupt(Handler_t handler) const override;
		// IRQ priority is shared by both comparators on the current CPU.
		void setInterruptPriority(byte preempt, byte sub_priority) const override;
		// Disable the NVIC line only after both instances have relinquished it.
		void enInterrupt(bool enable = true) const override;
	};
	extern COMP_t COMP1, COMP2;
}
#endif
#endif
