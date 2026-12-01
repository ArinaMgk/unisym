// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Digital Filter for Sigma-Delta Modulators
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_CIRCUIT_DFSDM
#define _INC_DEVICE_CIRCUIT_DFSDM
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.dfsdm.hpp"
#include "../../reference"
#include "../../interrupt"
#include "../DMA"
#include "../BDMA"
#undef DFSDM1
#undef DFSDM2
namespace uni {
	enum class DFSDMConversion : byte { Regular, Injected };
	enum class DFSDMInputSource : byte { External, ADC, Register };
	enum class DFSDMDataPacking : byte { Standard, Interleaved, Dual };
	enum class DFSDMInputPins : byte { SameChannel, FollowingChannel };
	enum class DFSDMSerialMode : byte { SPIRising, SPIFalling, ManchesterRising, ManchesterFalling };
	enum class DFSDMSerialClock : byte { External, Internal, InternalDiv2Falling, InternalDiv2Rising };
	enum class DFSDMOutputClockSource : byte { System, Audio };
	enum class DFSDMFilterOrder : byte { FastSinc, Sinc1, Sinc2, Sinc3, Sinc4, Sinc5 };
	enum class DFSDMTrigger : byte { Software, Synchronous, External };
	enum class DFSDMTriggerEdge : byte { Rising = 1, Falling, Both };
	enum class DFSDMWatchdogSource : byte { Filter, Channel };
	enum class DFSDMThreshold : byte { Low, High };
	enum class DFSDMExternalTrigger : byte {
		TIM1TRGO, TIM1TRGO2, TIM8TRGO, TIM8TRGO2, TIM3TRGO, TIM4TRGO,
		TIM16OC1, TIM6TRGO, TIM7TRGO, HRTIM1ADCTRG1, HRTIM1ADCTRG3,
		EXTI11, EXTI15, LPTIM1, LPTIM2, LPTIM3, COMP1Output, COMP2Output, TIM23TRGO, TIM24TRGO
	};
	enum class DFSDMChannelState : byte { Reset, Ready, Error };
	enum class DFSDMFilterState : byte { Reset, Ready, Regular, Injected, RegularInjected, Error };
	struct DFSDMChannelConfig_t {
		bool output_clock_enabled = false;
		DFSDMOutputClockSource output_clock_source = DFSDMOutputClockSource::System;
		uint16 output_clock_divider = 2; // Shared by all channels of this instance; valid enabled divider is 2..256.
		DFSDMInputSource input_source = DFSDMInputSource::External;
		DFSDMDataPacking data_packing = DFSDMDataPacking::Standard;
		DFSDMInputPins input_pins = DFSDMInputPins::SameChannel;
		DFSDMSerialMode serial_mode = DFSDMSerialMode::SPIRising;
		DFSDMSerialClock serial_clock = DFSDMSerialClock::External;
		DFSDMFilterOrder watchdog_order = DFSDMFilterOrder::FastSinc; // Channel watchdog supports orders through Sinc3 only.
		byte watchdog_oversampling = 1;
		sint32 offset = 0;
		byte right_shift = 0;
		byte pulse_skip = 0; // H7A/B DFSDM1 only, 0..63; other instances require zero.
	};
	struct DFSDMFilterConfig_t {
		DFSDMTrigger regular_trigger = DFSDMTrigger::Software;
		bool regular_fast_mode = false;
		DFSDMTrigger injected_trigger = DFSDMTrigger::Software;
		bool injected_scan = false;
		DFSDMExternalTrigger external_trigger = DFSDMExternalTrigger::TIM1TRGO;
		DFSDMTriggerEdge external_trigger_edge = DFSDMTriggerEdge::Rising;
		DFSDMFilterOrder order = DFSDMFilterOrder::Sinc3;
		uint16 oversampling = 1;
		uint16 integrator_oversampling = 1;
	};
	struct DFSDMWatchdogConfig_t {
		DFSDMWatchdogSource source = DFSDMWatchdogSource::Filter;
		byte channel_mask = 1;
		sint32 low_threshold = _DFSDM_DATA_MIN, high_threshold = _DFSDM_DATA_MAX;
		byte low_break_mask = 0, high_break_mask = 0;
	};
	class DFSDM_t;
	class DFSDMChannel_t {
		friend class DFSDM_t;
		friend class DFSDMFilter_t;
		byte instance, id;
		volatile DFSDMChannelState state = DFSDMChannelState::Reset;
		DFSDMChannelConfig_t config;
		volatile bool configuring = false;
		DFSDMChannel_t(byte instance, byte id) : instance(instance), id(id) {}
		Reference Reg(uint32 offset) const;
	public:
		Handler_t handler_clock_absence = nullptr, handler_short_circuit = nullptr;
		// Configure and enable the input; GPIO/ADC/clock-tree selection remains caller-owned.
		bool setMode(const DFSDMChannelConfig_t& config);
		// Disable this channel and its fault subscriptions; reject removal while an active filter selects it.
		bool canMode();
		// Change the signed 24-bit offset of a Ready channel.
		bool setOffset(sint32 offset);
		// Start from main/thread context with a running SysTick; clear old absence flags with a bounded wait.
		bool StartClockAbsenceDetection(IOMethod method = IOMethod::Loop);
		// Stop this channel's detector; Rupt also releases its shared Filter0 notification subscription.
		bool StopClockAbsenceDetection(IOMethod method = IOMethod::Loop);
		// Wait for and acknowledge an absence event; milliseconds, zero checks once, FOREVER waits without expiry.
		bool PollForClockAbsence(uint32 timeout_ms);
		// Configure a 0..255 threshold and four-bit break mask; only Loop/Rupt are supported.
		bool StartShortCircuitDetection(uint32 threshold, byte break_mask, IOMethod method = IOMethod::Loop);
		// Stop this channel's detector without masking another channel's subscription.
		bool StopShortCircuitDetection(IOMethod method = IOMethod::Loop);
		// Wait for and acknowledge a short-circuit event; same timing contract as PollForClockAbsence.
		bool PollForShortCircuit(uint32 timeout_ms);
		// Read the signed channel-watchdog result.
		sint16 getWatchdogValue() const;
		// Borrow the saved configuration; do not read concurrently with configuration updates.
		const DFSDMChannelConfig_t& getConfig() const { return config; }
		// Return this channel's lifecycle state.
		DFSDMChannelState getState() const { return state; }
		// Return the hardware channel index, starting at zero.
		byte getID() const { return id; }
	};
	class DFSDMFilter_t : public RuptTrait {
		friend class DFSDM_t;
		friend class DFSDMChannel_t;
		byte instance, id;
		DFSDMFilterConfig_t config;
		volatile DFSDMFilterState state = DFSDMFilterState::Reset;
		volatile uint32 error_code = 0;
		volatile bool locked = false;
		volatile byte active = 0;
		byte regular_channel = 0, injected_channels = 1, remaining = 1;
		bool continuous = false;
		IOMethod methods[2] = { IOMethod::Loop, IOMethod::Loop };
		volatile uint32 generation[2] = {};
		struct Binding {
			const DMAStream* stream = nullptr;
			BDMA_t* basic = nullptr;
			byte channel = 0;
			DMAStreamCallbacks saved;
			DFSDMFilter_t* owner = nullptr;
			byte path = 0;
			bool owned = false, circular = false;
		} dma[2];
		DFSDMFilter_t(byte instance, byte id) : instance(instance), id(id) {}
		Reference Reg(uint32 offset) const;
		bool Valid() const;
		void UpdateState();
		void Begin(byte path);
		void End(byte path);
		bool StartDMA(byte path, pureptr_t buffer, stduint count, byte width);
		bool ReleaseDMA(byte path);
		bool TriggerCode(DFSDMExternalTrigger trigger, byte& code) const;
		void ConversionComplete(byte path);
		static void DMAComplete(pureptr_t context);
		static void DMAHalfComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
	public:
		using RuptTrait::enInterrupt;
		mutable Handler_t handler_regular_complete = nullptr;
		Handler_t handler_regular_half_complete = nullptr;
		Handler_t handler_injected_complete = nullptr, handler_injected_half_complete = nullptr;
		Handler_t handler_error = nullptr;
		void (*handler_watchdog)(byte channel, DFSDMThreshold threshold) = nullptr;
		// Configure a stopped filter; Filter0 cannot synchronize to itself.
		bool setMode(const DFSDMFilterConfig_t& config);
		// Stop both paths, restore owned DMA callbacks and reset only this filter.
		bool canMode();
		// Select a zero-based regular channel and single/continuous conversion mode.
		bool setRegularChannel(byte channel, bool continuous = false);
		// Select a nonempty injected-channel bitmask; no channel-number encoding is mixed into the mask.
		bool setInjectedChannels(byte channel_mask);
		// Start Loop/Rupt without waiting; Loop users call PollForConversion then getValue.
		bool Start(DFSDMConversion conversion, IOMethod method = IOMethod::Loop);
		// Start DMA of raw 32-bit register words, including channel/status bits; count is in elements.
		bool Start(DFSDMConversion conversion, sint32* buffer, stduint sample_count);
		// Start DMA of signed high-halfword results; buffer remains borrowed until Stop completes.
		bool Start(DFSDMConversion conversion, sint16* buffer, stduint sample_count);
		// Stop the selected path using its recorded I/O method; preserve/restart the other path when required.
		bool Stop(DFSDMConversion conversion);
		// Thread/main polling in milliseconds; does not read data or acknowledge end-of-conversion by itself.
		bool PollForConversion(DFSDMConversion conversion, uint32 timeout_ms);
		// Read, acknowledge and sign-extend a 24-bit result; optional channel receives its hardware index.
		sint32 getValue(DFSDMConversion conversion, byte* channel = nullptr);
		// Enable threshold notification and optional break outputs; signed thresholds must fit 24 bits.
		bool StartWatchdog(const DFSDMWatchdogConfig_t& config);
		// Disable watchdog notification and clear pending threshold flags.
		bool StopWatchdog();
		// Replace the set of channels monitored for extrema.
		bool StartExtremeDetection(byte channel_mask);
		// Disable extrema monitoring and read both extreme registers to clear their accumulated values.
		bool StopExtremeDetection();
		// Read the signed maximum and its channel; reading acknowledges the hardware extreme value.
		sint32 getMaximumValue(byte* channel = nullptr);
		// Read the signed minimum and its channel; reading acknowledges the hardware extreme value.
		sint32 getMinimumValue(byte* channel = nullptr);
		// Return conversion time in kernel-clock periods, not milliseconds.
		uint32 getConversionTime() const;
		// Bind an idle DMA1/2 stream; the selected path borrows it until Stop/canMode.
		bool setDMA(DFSDMConversion conversion, const DMAStream& stream);
		// Bind BDMA1 for DFSDM1 or BDMA2 for DFSDM2; reject incompatible controllers/channels.
		bool setDMA(DFSDMConversion conversion, BDMA_t& controller, byte channel);
		// Borrow the saved filter configuration; external synchronization is required for concurrent readers.
		const DFSDMFilterConfig_t& getConfig() const { return config; }
		// Includes independently active regular and injected paths.
		DFSDMFilterState getState() const { return state; }
		// Return accumulated, distinct error bits; successful initialization/start clears prior errors.
		uint32 getError() const { return error_code; }
		// Return the zero-based hardware filter index.
		byte getID() const { return id; }
		// Set the regular-conversion completion callback; other events have separately named handlers.
		void setInterrupt(Handler_t handler) const override;
		// This filter has one NVIC priority, shared with channel fault detection on Filter0.
		void setInterruptPriority(byte preempt, byte sub_priority) const override;
		// Request/release this filter's NVIC use without disabling channel-fault users.
		void enInterrupt(bool enable = true) const override;
	};
	class DFSDM_t {
		friend class DFSDMChannel_t;
		friend class DFSDMFilter_t;
		byte id;
		byte clock_absence_users = 0, short_circuit_users = 0;
		mutable byte irq_users = 0;
		static DFSDMChannel_t channels1[8], channels2[2];
		static DFSDMFilter_t filters1[8], filters2[1];
		bool Dual() const;
		stduint Address() const;
		bool Clock(bool enable) const;
		void RefreshIRQ(byte filter) const;
	public:
		explicit DFSDM_t(byte instance) : id(instance) {}
		// Return an owned channel, or nullptr when the model/index has no such hardware.
		DFSDMChannel_t* getChannel(byte channel);
		// Return an owned filter, or nullptr when the model/index has no such hardware.
		DFSDMFilter_t* getFilter(byte filter);
		// Return the model-specific number of channels, or zero for an unsupported instance.
		byte getChannelCount() const;
		// Return the model-specific number of filters, or zero for an unsupported instance.
		byte getFilterCount() const;
		// Disabling a gate while configured channels/filters still use it is rejected.
		void enClock(bool enable = true);
		// Dispatch the selected filter IRQ and Filter0 channel-fault notifications.
		void HandleRupt(byte filter);
	};
	extern DFSDM_t DFSDM1, DFSDM2;
}
#endif
#endif
