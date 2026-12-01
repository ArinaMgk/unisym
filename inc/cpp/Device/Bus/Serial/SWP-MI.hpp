// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Single Wire Protocol Master Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_BUS_SERIAL_SWP_MI
#define _INC_DEVICE_BUS_SERIAL_SWP_MI
#include "../../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../../c/driver/_predefine/predef.swpmi.hpp"
#include "../../DMA"
namespace uni {
	enum class SWPMIVoltageClass : byte { B, C };
	enum class SWPMIBufferingMode : byte { Direct, MultipleBuffers };
	enum class SWPMIState : byte {
		Reset = 0x00, Ready = 0x01, Busy = 0x02, BusyTransmit = 0x12,
		BusyReceive = 0x22, BusyTransmitReceive = 0x32, Timeout = 0x03, Error = 0x04
	};
	struct SWPMIConfig_t {
		SWPMIVoltageClass voltage_class = SWPMIVoltageClass::C;
		byte bitrate_divider = 0;
		SWPMIBufferingMode transmit_buffering = SWPMIBufferingMode::Direct;
		SWPMIBufferingMode receive_buffering = SWPMIBufferingMode::Direct;
		uint32 ready_timeout_ms = _SWPMI_READY_TIMEOUT_MS;
		uint32 transmit_completion_timeout_ms = _SWPMI_TRANSMIT_COMPLETION_TIMEOUT_MS;
	};
	// Serialize foreground calls in the application/service; one core owns this peripheral and its DMA.
	class SWPMI_t {
		SWPMIConfig_t config;
		volatile SWPMIState state = SWPMIState::Reset;
		volatile uint32 error_code = 0;
		volatile bool owned = false, locked = false, active[2] = { false, false };
		bool waiting_transmit = false;
		uint32 completion_started_ms = 0;
		byte callback_depth = 0;
		IOMethod methods[2] = { IOMethod::Loop, IOMethod::Loop };
		const uint32* transmit_buffer = nullptr;
		uint32* receive_buffer = nullptr;
		stduint length[2] = { 0, 0 };
		volatile stduint remaining[2] = { 0, 0 };
		bool reporting[2] = { false, false };
		stduint callback_count[2] = { 0, 0 };
		struct Binding {
			SWPMI_t* owner = nullptr;
			byte path = 0;
			const DMAStream* stream = nullptr;
			DMAStreamCallbacks saved;
			bool owned = false, circular = false;
		} dma[2];
		Reference Reg(uint32 offset) const;
		bool Available() const;
		void UpdateState();
		void DisablePath(byte path);
		bool ReleaseDMA(byte path);
		bool StartDMA(byte path, pureptr_t memory, stduint count);
		bool Transfer(byte path, const uint32* source, uint32* destination, stduint count, IOMethod method, uint32 timeout_ms);
		bool Complete(byte path, bool notify);
		void Fail(byte paths, uint32 errors, bool notify);
		void Notify(byte path, bool half);
		void NotifyError();
		stduint Count(byte path) const;
		static void DMAComplete(pureptr_t context);
		static void DMAHalfComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
	public:
		SWPMI_t();
		SWPMI_t(const SWPMI_t&) = delete;
		SWPMI_t& operator=(const SWPMI_t&) = delete;
		// Claim SWPMI1 and wait for its transceiver; GPIO AF and the RCC kernel source remain board-owned.
		bool setMode(const SWPMIConfig_t& value);
		// Stop both directions and release the instance. Retain this object and buffers if cleanup fails.
		bool canMode();
		/* Count is 32-bit words (1..65535), not bytes; buffers require at least 4-byte alignment.
		   Loop waits for completion and uses timeout_ms for the entire call; Rupt/DMA return after starting.
		   DMA buffers must be reachable by DMA1/2; cache maintenance and 32-byte cache-line isolation are caller-owned. */
		bool Transmit(const uint32* data, stduint word_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _SWPMI_TRANSFER_TIMEOUT_MS);
		bool Receive(uint32* data, stduint word_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _SWPMI_TRANSFER_TIMEOUT_MS);
		// Bind idle DMA1/2 streams; nullptr removes a binding. CIRC selects normal/circular word transfers.
		bool setDMA(const DMAStream* transmit, const DMAStream* receive);
		// Stop DMA paths without completion notifications; preserve any non-DMA operation in the other direction.
		bool StopDMA();
		// Check only the pending normal-DMA transmit-completion deadline; call regularly from a service/main loop.
		void Poll();
		// Change loopback only while the protocol interface is inactive; setMode preserves this selection.
		bool enLoopback(bool enable = true);
		// Control SWPACT only while idle. Disabling does not change the SWPEN transceiver bit.
		bool enAble(bool enable = true);
		// Change SWPEN only with the protocol inactive; enabling waits for RDYF using ready_timeout_ms.
		bool enTransceiver(bool enable = true);
		// Software state includes both directions; a DMA transmitter can remain busy after NDTR reaches zero.
		SWPMIState getState() const { return state; }
		// Independent error bits persist until the next accepted operation or configuration reset.
		uint32 getError() const { return error_code; }
		// Return the last successfully applied configuration, including timeout values in milliseconds.
		const SWPMIConfig_t& getConfig() const { return config; }
		// Only instance 1 is supported; availability is checked against _IDN_BOARD before MMIO access.
		byte getID() const { return 1; }
		// IRQ 115 on supported H7 models; dual-core projects must select one owning core.
		Request_t getRequest() const { return IRQ_SWPMI1; }
		// Counts are words. Circular DMA reports this period; half/full callbacks report their boundary count.
		stduint getTransmitCount() const;
		stduint getReceiveCount() const;
		// Read ISR without consuming RDR; unsupported/unowned objects return zero.
		uint32 getFlags() const;
		// Write only supported ISR masks to ICR; reject flag clearing during an active transfer.
		bool ClearFlags(uint32 flags);
		// Read peripheral IER; this is separate from the NVIC IRQ enable.
		uint32 getInterrupts() const;
		// Change IER only while idle so application writes cannot stall the active state machine.
		bool enInterrupts(uint32 mask, bool enable = true);
		// Set the owning core's NVIC priority for SWPMI1.
		void setInterruptPriority(byte preempt, byte sub_priority = 0) const;
		// Refuse masking SWPMI1 while any asynchronous direction is active.
		bool enInterrupt(bool enable = true) const;
		// Called by SWPMI1_IRQHandler; do not call concurrently from a foreground polling loop.
		void Rupt();
		/* Data callbacks run in SWPMI/DMA IRQ context; Poll timeout errors run in the Poll caller's context.
		   Never block or destroy this object in callbacks. StopDMA is allowed; restart/rebind from the main loop.
		   Keep the object and asynchronous buffers alive until completion or successful cleanup. */
		void (*handler_transmit_complete)(SWPMI_t&, pureptr_t) = nullptr;
		// IRQ reception notifies when the requested words arrive; RXBFF separately releases the frame state.
		void (*handler_receive_complete)(SWPMI_t&, pureptr_t) = nullptr;
		void (*handler_transmit_half_complete)(SWPMI_t&, pureptr_t) = nullptr;
		void (*handler_receive_half_complete)(SWPMI_t&, pureptr_t) = nullptr;
		void (*handler_error)(SWPMI_t&, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
	extern SWPMI_t SWPMI1;
}
#endif
#endif
