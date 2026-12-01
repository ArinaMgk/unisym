// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] High Resolution Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_TIM_HIGRES
#define _INC_DEVICE_TIM_HIGRES
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.hrtim.hpp"
#include "../../interrupt"
#include "../DMA"
#include "RCC"
void _HandlerIRQ_HRTIM(byte unit);
namespace uni {
	enum class HRTIMTimer : byte { Master = 5, A = 0, B = 1, C = 2, D = 3, E = 4 };
	enum class HRTIMCompareUnit : byte { Compare1 = 1, Compare2 = 2, Compare3 = 3, Compare4 = 4 };
	enum class HRTIMCaptureUnit : byte { Capture1 = 1, Capture2 = 2 };
	enum class HRTIMState : byte { Reset, Ready, Busy, Timeout, Error };
	enum class HRTIMTimerMask : uint32 {
		None = 0, Master = _HRTIM_MCR_MCEN, A = _HRTIM_MCR_TACEN, B = _HRTIM_MCR_TBCEN,
		C = _HRTIM_MCR_TCCEN, D = _HRTIM_MCR_TDCEN, E = _HRTIM_MCR_TECEN,
		All = _HRTIM_MCR_MCEN | _HRTIM_MCR_TACEN | _HRTIM_MCR_TBCEN | _HRTIM_MCR_TCCEN | _HRTIM_MCR_TDCEN | _HRTIM_MCR_TECEN
	};
	enum class HRTIMOutputMask : uint32 { None = 0, A1 = 1, A2 = 2, B1 = 4, B2 = 8, C1 = 16, C2 = 32, D1 = 64, D2 = 128, E1 = 256, E2 = 512, All = 1023 };
	inline HRTIMTimerMask operator|(HRTIMTimerMask a, HRTIMTimerMask b) { return HRTIMTimerMask(uint32(a) | uint32(b)); }
	inline HRTIMOutputMask operator|(HRTIMOutputMask a, HRTIMOutputMask b) { return HRTIMOutputMask(uint32(a) | uint32(b)); }
	struct HRTIMConfig_t {
		uint32 interrupt_requests = 0;
		uint32 sync_options = 0;
		uint32 sync_input_source = 0;
		uint32 sync_output_source = 0;
		uint32 sync_output_polarity = 0;
	};
	struct HRTIMTimeBaseConfig_t {
		uint32 period = 0xFFDFU;
		uint32 repetition_counter = 0;
		uint32 prescaler_ratio = _HRTIM_PRESCALERRATIO_DIV1;
		uint32 mode = _HRTIM_MCR_CONT;
	};
	struct HRTIMOutputCompareConfig_t {
		uint32 mode = 0;
		uint32 pulse = 0;
		uint32 polarity = 0;
		uint32 idle_level = 0;
	};
	struct HRTIMPWMConfig_t {
		uint32 pulse = 0;
		uint32 polarity = 0;
		uint32 idle_level = 0;
	};
	struct HRTIMInputCaptureConfig_t {
		uint32 event = 0;
		uint32 event_polarity = 0;
		uint32 event_sensitivity = 0;
		uint32 event_filter = 0;
	};
	struct HRTIMOnePulseConfig_t {
		uint32 pulse = 0;
		uint32 output_polarity = 0;
		uint32 output_idle_level = 0;
		uint32 event = 0;
		uint32 event_polarity = 0;
		uint32 event_sensitivity = 0;
		uint32 event_filter = 0;
	};
	struct HRTIMTimerConfig_t {
		uint32 interrupt_requests = 0;
		uint32 dma_requests = 0;
		uint32 half_mode_enable = 0;
		uint32 start_on_sync = 0;
		uint32 reset_on_sync = 0;
		uint32 dac_synchro = 0;
		uint32 preload_enable = 0;
		uint32 update_gating = 0;
		uint32 burst_mode = 0;
		uint32 repetition_update = 0;
		uint32 push_pull = 0;
		uint32 fault_enable = 0;
		uint32 fault_lock = 0;
		uint32 dead_time_insertion = 0;
		uint32 delayed_protection_mode = 0;
		uint32 update_trigger = 0;
		uint32 reset_trigger = 0;
		uint32 reset_update = 0;
	};
	struct HRTIMCompareConfig_t {
		uint32 compare_value = 0;
		uint32 auto_delayed_mode = 0;
		uint32 auto_delayed_timeout = 0;
	};
	struct HRTIMCaptureConfig_t {
		uint32 trigger = 0;
	};
	struct HRTIMOutputConfig_t {
		uint32 polarity = 0;
		uint32 set_source = 0;
		uint32 reset_source = 0;
		uint32 idle_mode = 0;
		uint32 idle_level = 0;
		uint32 fault_level = 0;
		uint32 chopper_mode_enable = 0;
		uint32 burst_mode_entry_delayed = 0;
	};
	struct HRTIMEventFilterConfig_t {
		uint32 filter = 0;
		uint32 latch = 0;
	};
	struct HRTIMDeadTimeConfig_t {
		uint32 prescaler = _HRTIM_DTR_DTPRSC_1 | _HRTIM_DTR_DTPRSC_0;
		uint32 rising_value = 0;
		uint32 rising_sign = 0;
		uint32 rising_lock = 0;
		uint32 rising_sign_lock = 0;
		uint32 falling_value = 0;
		uint32 falling_sign = 0;
		uint32 falling_lock = 0;
		uint32 falling_sign_lock = 0;
	};
	struct HRTIMChopperConfig_t {
		uint32 carrier_frequency = 0;
		uint32 duty_cycle = 0;
		uint32 start_pulse = 0;
	};
	struct HRTIMEventConfig_t {
		uint32 source = 0;
		uint32 polarity = 0;
		uint32 sensitivity = 0;
		uint32 filter = 0;
		uint32 fast_mode = 0;
	};
	struct HRTIMFaultConfig_t {
		uint32 source = 0;
		uint32 polarity = 0;
		uint32 filter = 0;
		uint32 lock = 0;
	};
	struct HRTIMBurstConfig_t {
		uint32 mode = 0;
		uint32 clock_source = 0;
		uint32 prescaler = 0;
		uint32 preload_enable = 0;
		uint32 trigger = 0;
		uint32 idle_duration = 0;
		uint32 period = 0;
	};
	struct HRTIMADCTriggerConfig_t {
		uint32 update_source = 0;
		uint32 trigger = 0;
	};
	struct HRTIMDMATransfer_t {
		pureptr_t source = nullptr, destination = nullptr;
		stduint word_count = 0;
	};
	class HRTIM_t {
		friend void ::_HandlerIRQ_HRTIM(byte unit);
		HRTIMConfig_t config;
		volatile HRTIMState state = HRTIMState::Reset;
		volatile uint32 error = 0, generation = 0;
		uint32 interrupt_requests[6] = {}, dma_requests[6] = {};
		uint32 capture_triggers[5][2] = {};
		byte simple_kind[5][2] = {};
		byte simple_active[6] = {};
		IOMethod running_method[6] = {};
		struct Binding {
			HRTIM_t* owner = nullptr;
			byte timer = 0;
			const DMAStream* stream = nullptr;
			DMAStreamCallbacks saved;
			HRTIMDMATransfer_t transfer;
			bool owned = false, circular = false, burst = false;
		} dma[6];
		Reference Reg(HRTIMTimer timer, uint32 offset) const;
		Reference Common(uint32 offset) const;
		bool Access(HRTIMTimer timer, bool timing_only = false, bool stopped = true);
		bool StartSimple(HRTIMTimer timer, byte channel, byte kind, IOMethod method);
		bool StopSimple(HRTIMTimer timer, byte channel, byte kind);
		bool StartDMA(byte timer, bool burst);
		bool ReleaseDMA(byte timer);
		void HandleRupt(byte unit);
		void DispatchEvents(byte unit, uint32 flags);
		static void DMAComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
	public:
		// One object owns Master, A-E and common resources until canMode succeeds.
		HRTIM_t();
		HRTIM_t(const HRTIM_t&) = delete;
		HRTIM_t& operator=(const HRTIM_t&) = delete;
		// Claim idle H74/75 hardware; GPIO and clock-source selection remain board-owned.
		bool setMode(const HRTIMConfig_t& value);
		// Disable outputs/counters, stop owned DMA, then release the peripheral.
		bool canMode();
		// Configure stopped units; values are native register encodings from predef.hrtim.hpp.
		bool setTimeBase(HRTIMTimer timer, const HRTIMTimeBaseConfig_t& value);
		bool setTimer(HRTIMTimer timer, const HRTIMTimerConfig_t& value);
		bool setOutputCompare(HRTIMTimer timer, byte output, const HRTIMOutputCompareConfig_t& value);
		bool setPWM(HRTIMTimer timer, byte output, const HRTIMPWMConfig_t& value);
		bool setInputCapture(HRTIMTimer timer, HRTIMCaptureUnit capture, const HRTIMInputCaptureConfig_t& value);
		bool setOnePulse(HRTIMTimer timer, byte output, const HRTIMOnePulseConfig_t& value);
		// Loop starts hardware and returns; Rupt enables events; DMA uses setDMATransfer().
		bool StartBase(HRTIMTimer timer, IOMethod method = IOMethod::Loop);
		bool StopBase(HRTIMTimer timer);
		bool StartOutputCompare(HRTIMTimer timer, byte output, IOMethod method = IOMethod::Loop);
		bool StopOutputCompare(HRTIMTimer timer, byte output);
		bool StartPWM(HRTIMTimer timer, byte output, IOMethod method = IOMethod::Loop);
		bool StopPWM(HRTIMTimer timer, byte output);
		bool StartCapture(HRTIMTimer timer, HRTIMCaptureUnit capture, IOMethod method = IOMethod::Loop);
		bool StopCapture(HRTIMTimer timer, HRTIMCaptureUnit capture);
		// OnePulse accepts Loop/Rupt only; output/capture numbers are 1 or 2 within timer A-E.
		bool StartOnePulse(HRTIMTimer timer, byte output, IOMethod method = IOMethod::Loop);
		bool StopOnePulse(HRTIMTimer timer, byte output);
		// Configure waveform compare/capture/output resources on stopped units.
		bool setCompare(HRTIMTimer timer, HRTIMCompareUnit compare, const HRTIMCompareConfig_t& value);
		bool setCapture(HRTIMTimer timer, HRTIMCaptureUnit capture, const HRTIMCaptureConfig_t& value);
		bool setOutput(HRTIMTimer timer, byte output, const HRTIMOutputConfig_t& value);
		// Force an output through its software set/reset event; this does not enable its pin.
		bool setOutputLevel(HRTIMTimer timer, byte output, bool active);
		// Counter and output enable masks are distinct; outputs may be enabled after counters.
		bool StartCounters(HRTIMTimerMask timers, IOMethod method = IOMethod::Loop);
		bool StopCounters(HRTIMTimerMask timers);
		bool StartOutputs(HRTIMOutputMask outputs);
		bool StopOutputs(HRTIMOutputMask outputs);
		// Shared event/fault numbers are 1-10 / 1-5; filters use event-1 encodings.
		bool setEvent(byte event, const HRTIMEventConfig_t& value);
		bool setEventPrescaler(uint32 value);
		bool setFault(byte fault, const HRTIMFaultConfig_t& value);
		bool setFaultPrescaler(uint32 value);
		bool enFault(uint32 faults, bool enable = true);
		bool setEventFilter(HRTIMTimer timer, byte event, const HRTIMEventFilterConfig_t& value);
		bool setDeadTime(HRTIMTimer timer, const HRTIMDeadTimeConfig_t& value);
		bool setChopper(HRTIMTimer timer, const HRTIMChopperConfig_t& value);
		bool setADCTrigger(byte trigger, const HRTIMADCTriggerConfig_t& value);
		bool setBurst(const HRTIMBurstConfig_t& value);
		bool enBurst(bool enable = true);
		bool TriggerBurst();
		// Explicit software capture, preload update and counter reset requests.
		bool TriggerCapture(HRTIMTimer timer, HRTIMCaptureUnit capture);
		bool Update(HRTIMTimerMask timers);
		bool ResetCounters(HRTIMTimerMask timers);
		bool enUpdate(HRTIMTimerMask timers, bool enable = true);
		// Bind distinct idle DMA1/2 streams; buffers remain caller-owned until successful cleanup.
		bool setDMA(HRTIMTimer timer, const DMAStream* stream);
		bool setDMATransfer(HRTIMTimer timer, const HRTIMDMATransfer_t& value);
		bool setBurstDMA(HRTIMTimer timer, uint32 register_mask);
		// word_count counts uint32 elements, not bytes; no internal allocation or cache maintenance.
		bool TransferBurstDMA(HRTIMTimer timer, const uint32* data, stduint word_count);
		// Read/write raw counter values; direct writes are refused while this unit owns DMA.
		uint32 getCounter(HRTIMTimer timer) const;
		bool setCounter(HRTIMTimer timer, uint32 count);
		uint32 getPeriod(HRTIMTimer timer) const;
		bool setPeriod(HRTIMTimer timer, uint32 period);
		// Prescaler values use _HRTIM_PRESCALERRATIO_DIV1/DIV2/DIV4; changes require a stopped unit.
		uint32 getClockPrescaler(HRTIMTimer timer) const;
		bool setClockPrescaler(HRTIMTimer timer, uint32 ratio);
		uint32 getCompare(HRTIMTimer timer, HRTIMCompareUnit compare) const;
		// Return enabled peripheral interrupt bits, excluding DMA request bits.
		uint32 getInterrupts(byte unit = 5) const;
		// DMA request masks use native MDIER/TIMDIER bits (16-30); pausing retains stream ownership.
		uint32 getDMARequests(HRTIMTimer timer) const;
		bool enDMARequests(HRTIMTimer timer, uint32 requests, bool enable = true);
		// Read software state/error and hardware status without consuming capture data.
		HRTIMState getState() const { return state; }
		uint32 getError() const { return error; }
		uint32 getCapturedValue(HRTIMTimer timer, HRTIMCaptureUnit capture) const;
		uint32 getOutputLevel(HRTIMTimer timer, byte output) const;
		uint32 getOutputState(HRTIMTimer timer, byte output) const;
		uint32 getDelayedProtectionState(HRTIMTimer timer) const;
		uint32 getBurstState() const;
		uint32 getCurrentPushPullState(HRTIMTimer timer) const;
		uint32 getIdlePushPullState(HRTIMTimer timer) const;
		// unit=5 selects Master and unit=6 selects the common/fault IRQ.
		stduint getAddress() const;
		Request_t getRequest(byte unit = 5) const;
		bool enClock(bool enable = true) const;
		bool isAble() const;
		stduint getFrequency() const;
		uint32 getFlags(byte unit = 5) const;
		bool ClearFlags(byte unit, uint32 flags);
		bool enInterrupt(byte unit, uint32 events, bool enable = true);
		void setInterruptPriority(byte unit, byte preempt, byte sub_priority = 0) const;
		// Callbacks run in IRQ context; do not block, destroy the owner or reuse an active buffer.
		void (*handler_fault)(HRTIM_t&, byte, pureptr_t) = nullptr;
		void (*handler_system_fault)(HRTIM_t&, pureptr_t) = nullptr;
		void (*handler_burst_period)(HRTIM_t&, pureptr_t) = nullptr;
		void (*handler_synchronization)(HRTIM_t&, pureptr_t) = nullptr;
		void (*handler_register_update)(HRTIM_t&, HRTIMTimer, pureptr_t) = nullptr;
		void (*handler_repetition)(HRTIM_t&, HRTIMTimer, pureptr_t) = nullptr;
		void (*handler_compare)(HRTIM_t&, HRTIMTimer, HRTIMCompareUnit, pureptr_t) = nullptr;
		void (*handler_capture)(HRTIM_t&, HRTIMTimer, HRTIMCaptureUnit, pureptr_t) = nullptr;
		void (*handler_delayed_protection)(HRTIM_t&, HRTIMTimer, pureptr_t) = nullptr;
		void (*handler_counter_reset)(HRTIM_t&, HRTIMTimer, pureptr_t) = nullptr;
		void (*handler_output_set)(HRTIM_t&, HRTIMTimer, byte, pureptr_t) = nullptr;
		void (*handler_output_reset)(HRTIM_t&, HRTIMTimer, byte, pureptr_t) = nullptr;
		void (*handler_burst_dma_complete)(HRTIM_t&, HRTIMTimer, pureptr_t) = nullptr;
		void (*handler_error)(HRTIM_t&, HRTIMTimer, uint32, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
}
#endif
#endif
