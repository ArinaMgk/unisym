// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) SysTick
// Codifiers: @dosconio: 20240511
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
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

#include "../../../inc/cpp/Device/RCC/RCC"
#include "../../../inc/cpp/Device/SysTick"
#include "../../../inc/cpp/Device/NVIC"
#ifdef _MCU_STM32
#include "../../../inc/c/proctrl/ARM.h"
#else
#define HALT()
#endif

#define SysTick_CTRL_CLKSOURCE (1UL << 2)
#define SysTick_CTRL_TICKINT   (1UL << 1) 
#define SysTick_CTRL_ENABLE    (1UL << 0)

stduint SysTickHz = 1000;

#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x)
volatile uint32 uwTickStep = 1;// AKA HAL uwTickFreq
static uint32 uwTickPrio = 15;// AKA HAL uwTickPrio (1 << __NVIC_PRIO_BITS) - 1
extern "C" volatile uint32 uwTick = 0;// AKA HAL uwTick
#endif

#ifdef _MCU_STM32F1x
namespace uni {
	bool SysTick::enClock(uint32 Hz) {
		NVIC_t nvic;
		SysTick_Map* st = (SysTick_Map*)ADDR_SysTick_Map;
		if (!Hz || SystemCoreClock / Hz > 0xFFFFFF) return false;
		SysTickHz = Hz;
		uwTickStep = 1000 / Hz;
		uwTickPrio = (1 << _NVIC_PRIO_BITS) - 1;
		st->LOAD = SystemCoreClock / Hz - 1;
		nvic.setPriority(IRQ_SysTick, uwTickPrio);
		st->VAL = 0;// SysTick Counter Value
		st->CTRL = SysTick_CTRL_CLKSOURCE | SysTick_CTRL_TICKINT | SysTick_CTRL_ENABLE;// Enable SysTick IRQ and SysTick Timer
		return true;
	}

}

#elif defined(_MCU_STM32F4x)

namespace uni {
	bool SysTick::enClock(uint32 Hz) {
		//aka HAL_SYSTICK_Config core_cm4::SysTick_Config
		if (!Hz || SystemCoreClock / Hz - 1 > 0xFFFFFF/*wo CortexM4*/) return false;
		SysTickHz = Hz;
		uwTickStep = 1000 / Hz;
		uwTickPrio = (1 << _NVIC_PRIO_BITS) - 1;
		ref().LOAD = SystemCoreClock / Hz - 1;
		NVIC.setPriority(IRQ_SysTick, uwTickPrio);
		ref().VAL = 0;
		ref().CTRL = SysTick_CTRL_CLKSOURCE | SysTick_CTRL_TICKINT | SysTick_CTRL_ENABLE;
		return true;
	}
}
#elif defined(_MCU_STM32H7x)

namespace uni {
	namespace {
		SysTickClockSource selected_systick_source = SysTickClockSource::HCLK;
		class TickRegisterGuard {
			stduint mask;
		public:
			TickRegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~TickRegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		bool TickReload(SysTickClockSource source, uint32 hz, uint32& reload) {
			if (!hz || (source != SysTickClockSource::HCLK && source != SysTickClockSource::HCLKDiv8)) return false;
			const uint32 clock = SystemCoreClock / (source == SysTickClockSource::HCLK ? 1U : 8U);
			const uint32 cycles = clock / hz;
			if (!cycles || cycles - 1 > SysTick_LOAD_RELOAD_Msk) return false;
			reload = cycles - 1; return true;
		}
	}
	Handler_t SysTick::handler_tick = nullptr;
	SysTickClockSource SysTick::getClockSource() {
		return selected_systick_source;
	}
	bool SysTick::setClockSource(SysTickClockSource source) {
		TickRegisterGuard guard;
		uint32 reload;
		if (!TickReload(source, SysTickHz, reload)) return false;
		const uint32 control = ref().CTRL;
		ref().CTRL = control & ~SysTick_CTRL_ENABLE_Msk;
		ref().LOAD = reload; ref().VAL = 0;
		selected_systick_source = source;
		ref().CTRL = (control & ~SysTick_CTRL_CLKSOURCE_Msk) |
			(source == SysTickClockSource::HCLK ? SysTick_CTRL_CLKSOURCE_Msk : 0U);
		_ASM volatile("dsb 0xF\n\tisb 0xF" : : : "memory");
		return true;
	}
	bool SysTick::enClock(uint32 _Hz) {
		TickRegisterGuard guard;
		uint32 reload;
		if (!TickReload(selected_systick_source, _Hz, reload)) return false;
		SysTickHz = _Hz;
		uwTickStep = 1000 / _Hz;
		uwTickPrio = 4;//! (1 << _NVIC_PRIO_BITS) - 1;
		//aka HAL_SYSTICK_Config SysTick_Config
		ref().CTRL &= ~SysTick_CTRL_ENABLE_Msk;
		ref().LOAD = reload; /* set reload register */
		NVIC.setPriority(IRQ_SysTick, uwTickPrio);
		ref().VAL = 0UL; /* Load the SysTick Counter Value */
		ref().CTRL = SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk |
			(selected_systick_source == SysTickClockSource::HCLK ? SysTick_CTRL_CLKSOURCE_Msk : 0U);
		return true;
	}
}
#elif defined(_MPU_STM32MP13)

#include "../../../inc/c/proctrl/ARM/cortex_a7.h"


extern stduint HSE_VALUE, HSI_VALUE;
namespace uni {
	bool SysTick::enClock(uint32 _Hz) {
		_TEMP stduint TICK_INT_PRIORITY = 0x0FU;
		if (!_Hz) return false;
		SysTickHz = _Hz;
		if (0 _TODO) { // defined(USE_ST_CASIS)
			//{TODO} HAL_SYSTICK_Config(SystemCoreClock / Hz);
		}
		else if (0 _TODO) { // def (USE_PL1_SecurePhysicalTimer_IRQ)
			//{TODO}
		}
		else {
			// Cortex Related
			// PL1_SetCounterFrequency(HSI_VALUE);// Set Counter Frequency {__set_CNTFRQ(HSI_VALUE);+__ISB}
			{
				__set_CP(15, 0, HSI_VALUE, 14, 0, 0);
				__ISB();
			}
			// PL1_SetLoadValue(0x1U);// Initialize Counter {__set_CNTP_TVAL(0x1U);+__ISB}
			{
				__set_CP(15, 0, 0x1U, 14, 2, 0);
				__ISB();
			}
		}
		return true;
	}

	uint64 SysTick::getTickPhysical() {
		uint64 PL1_GetCurrentPhysicalValue;// AKA IT
		__get_CP64(15, 0, PL1_GetCurrentPhysicalValue, 14);
		return PL1_GetCurrentPhysicalValue;
	}
	
	uint64 SysTick::getTick() {
		using namespace RCCReg;
		bool hse = 0x1/*HSE*/ == RCC[STGENCKSELR].masof(0, 2);// STGENSRC
		return getTickPhysical() / ((hse ? HSE_VALUE : HSI_VALUE) / SysTickHz);
	}
}

#endif

#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x)
namespace uni {
	void SysTick::WaitBit(stduint tick, Reference& reg, stduint bit, bool state) {
		if (reg.bitof(bit) == state || !tick) return;
		volatile SysTick_Map& systick = *(volatile SysTick_Map*)ADDR_SysTick_Map;
		if (!(systick.CTRL & SysTick_CTRL_ENABLE_Msk) || !systick.LOAD) return;
		uint32 lastValue = systick.VAL;
		stduint elapsedTicks = 0;
		while (reg.bitof(bit) != state) {
			uint32 currentValue = systick.VAL;
			if (currentValue > lastValue && ++elapsedTicks >= tick) return;
			lastValue = currentValue;
		}
	}

	// AKA HAL_GetTick
	uint64 SysTick::getTick() { return uwTick; }
	// AKA HAL_GetTickFreq
	stduint SysTick::getFreq() { return SysTickHz; }
	// AKA HAL_SetTickFreq
	bool SysTick::setFreq(stduint Hz) { return enClock(Hz); }
	// AKA HAL_GetTickPrio
	uint32 SysTick::getPriority() { return uwTickPrio; }
	// AKA HAL_SuspendTick
	void SysTick::Suspend() {
		((volatile SysTick_Map*)ADDR_SysTick_Map)->CTRL &= ~SysTick_CTRL_TICKINT_Msk;
	}
	// AKA HAL_ResumeTick
	void SysTick::Resume() {
		((volatile SysTick_Map*)ADDR_SysTick_Map)->CTRL |= SysTick_CTRL_TICKINT_Msk;
	}
}
#endif

extern "C" {
	extern volatile stduint delay_count;
	void SysTick_Handler(void);
}

// Retained for legacy callers; SysDelay() no longer writes or waits on this countdown.
volatile stduint delay_count = 0;
#if !defined(_MPU_STM32MP13)
static volatile uint32 delay_ticks = 0;
#endif
void SysTick_Handler(void) {
	#if defined(_MCU_STM32) && !defined(_MPU_STM32MP13)
	uwTick += uwTickStep;// AKA HAL_IncTick
	#endif
	#if !defined(_MPU_STM32MP13)
	++delay_ticks;
	#endif
	asserv(delay_count)--;
	#if defined(_MCU_STM32H7x)
	const Handler_t callback = uni::SysTick::handler_tick;
	if (callback) callback();
	#endif
}
namespace {
	void DelayTicks(uint64 units, bool halt_wait) {
		if (!units) return;
		#if defined(_MPU_STM32MP13)
		const uint64 start = uni::SysTick::getTick();
		while (uint64(uni::SysTick::getTick() - start) < units) {}
		#else
		constexpr uint32 MaxDelayChunk = 0x7FFFFFFFu;
		while (units) {
			const uint32 count = units > MaxDelayChunk ? MaxDelayChunk : uint32(units);
			const uint32 start = delay_ticks;
			// Same-width unsigned subtraction handles wrap; every caller owns its start value.
			while (uint32(delay_ticks - start) < count) {
				if (halt_wait) HALT();
			}
			units -= count;
		}
		#endif
	}

	void DelayScaled(stduint duration, stduint scale, bool halt_wait) {
		if (!SysTickHz) return;
		// Bound each product even when stduint is wider than the supported 32-bit MCUs.
		const uint64 max_duration = ~uint64(0) / SysTickHz;
		while (duration) {
			const stduint part = uint64(duration) > max_duration ? stduint(max_duration) : duration;
			const uint64 scaled = uint64(part) * SysTickHz;
			const uint64 units = scaled / scale + (scaled % scale != 0);
			DelayTicks(units, halt_wait);
			duration -= part;
		}
	}
}

void SysDelay(stduint unit, bool halt_wait) {
	DelayTicks(unit, halt_wait);
}
void SysDelay_ms(stduint ms, bool halt_wait) {
	DelayScaled(ms, 1000, halt_wait);
}

void SysDelay_us(stduint us, bool halt_wait) {
	constexpr stduint MicrosecondsPerSecond = 1000000;
	if (!SysTickHz || us <= (MicrosecondsPerSecond - 1) / SysTickHz) {
		for (volatile stduint i = 0; i < SystemCoreClock / 1000000 * us; i++);
	}
	else DelayScaled(us, MicrosecondsPerSecond, halt_wait);
}

#if defined(_MPU_STM32MP13)
void SecurePhysicalTimer_IRQHandler(void) {
	uni::GIC[IRQ_SecurePhyTimer].setPending(false);
	/*
		_ASM volatile(	"MRC p15, 0, r3, c14, c2, 0" "\n"
						"ADD r3, r3, #47872"         "\n"
						"ADD r3, r3, #128"           "\n"
						"MCR p15, 0, r3, c14, c2, 0":::"r3");
			Measured error with (-O0) is 6 CLK/tick = 6/48000 = 0.01 % = 0.1ms/s (34 CLK/tick ... 0.7ms/s for C)
			Measured error with (-O2) is 6 CLK/tick = 6/48000 = 0.01 % = 0.1ms/s
	*/
	PL1_SetLoadValue((HSI_VALUE / 1000U) +
		PL1_GetCurrentValue()// compensates. decrements below 0 after IRQ trigger, negative time since triggered
	);
	SysTick_Handler();// HAL_IncTick
}// TICK
void NonSecurePhysicalTimer_IRQHandler(void) {}
#endif
