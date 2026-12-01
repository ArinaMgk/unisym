// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Low Power Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_TIM_LOWPOW
#define _INC_DEVICE_TIM_LOWPOW
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.lptim.hpp"
#include "RCC"
#include "../../interrupt"
void _HandlerIRQ_LPTIM(byte id);
namespace uni {
	enum class LPTIMMode : byte { PWM, OnePulse, SetOnce, Encoder, Timeout, Counter };
	enum class LPTIMState : byte { Reset, Ready, Busy, Timeout, Error };
	struct LPTIMConfig_t {
		uint32 clock_source = _LPTIM_CLOCKSOURCE_APBCLOCK_LPOSC, prescaler = _LPTIM_PRESCALER_DIV1;
		uint32 clock_polarity = _LPTIM_CLOCKPOLARITY_RISING, clock_filter = _LPTIM_CLOCKSAMPLETIME_DIRECTTRANSITION;
		uint32 trigger_source = _LPTIM_TRIGSOURCE_SOFTWARE, trigger_edge = _LPTIM_ACTIVEEDGE_RISING;
		uint32 trigger_filter = _LPTIM_TRIGSAMPLETIME_DIRECTTRANSITION;
		uint32 output_polarity = _LPTIM_OUTPUTPOLARITY_HIGH, update_mode = _LPTIM_UPDATE_IMMEDIATE;
		uint32 counter_source = _LPTIM_COUNTERSOURCE_INTERNAL, input1_source = 0, input2_source = 0;
	};
	class LPTIM_t {
		friend void ::_HandlerIRQ_LPTIM(byte id);
		byte id;
		LPTIMConfig_t config;
		volatile LPTIMState state = LPTIMState::Reset;
		volatile uint32 error = 0, generation = 0;
		volatile bool running = false, locked = false;
		LPTIMMode mode = LPTIMMode::Counter;
		bool Wait(uint32 flag, bool bounded = false);
		bool Disable();
		void HandleRupt();
	public:
		// Bind one physical instance; GPIO and the owning core remain application-owned.
		explicit LPTIM_t(byte instance) : id(instance) {}
		LPTIM_t(const LPTIM_t&) = delete;
		LPTIM_t& operator=(const LPTIM_t&) = delete;
		// Apply configuration only while stopped; claim the instance until canMode succeeds.
		bool setMode(const LPTIMConfig_t& value);
		// Stop, reset and release this instance; keep the object alive on failure.
		bool canMode();
		/* Start hardware and return; Loop does not wait for a period to expire.
		   period/compare are raw ARR/CMP counts; Encoder/Counter require compare=0. */
		bool Start(LPTIMMode value, uint32 period, uint32 compare = 0, IOMethod method = IOMethod::Loop);
		// Stop the current mode and preserve configuration; no completion callback is generated.
		bool Stop();
		// Read hardware values without modifying the running configuration.
		uint32 getCounter() const;
		uint32 getPeriod() const;
		uint32 getCompare() const;
		// Request a counter reset, or enable hardware reset after reading CNT.
		bool ResetCounter();
		bool enResetAfterRead(bool enable = true);
		// Software state is independent of a single-shot hardware period ending.
		LPTIMState getState() const { return state; }
		uint32 getError() const { return error; }
		const LPTIMConfig_t& getConfig() const { return config; }
		byte getID() const { return id; }
		// Unsupported instance/model combinations return address zero and Request_None.
		stduint getAddress() const;
		Request_t getRequest() const;
		// Clock disable is refused while initialized; canMode must release the instance first.
		bool enClock(bool enable = true) const;
		bool isAble() const;
		// Read the RCC kernel source; external IN1 frequency is unknown and returns zero.
		ClockSource getClockSource() const;
		stduint getFrequency() const;
		// Flags use _LPTIM_ISR_*; clear by a direct ICR write, never read-modify-write.
		uint32 getFlags() const;
		bool ClearFlags(uint32 flags);
		// Enable peripheral events and the IRQ, or mask selected events.
		bool enInterrupt(uint32 events, bool enable = true);
		void setInterruptPriority(byte preempt, byte sub_priority = 0) const;
		// IRQ callbacks must not block or destroy this object.
		void (*handler_compare_match)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_period_match)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_trigger)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_compare_write)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_period_write)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_direction_up)(LPTIM_t&, pureptr_t) = nullptr;
		void (*handler_direction_down)(LPTIM_t&, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
}
#endif
#endif
