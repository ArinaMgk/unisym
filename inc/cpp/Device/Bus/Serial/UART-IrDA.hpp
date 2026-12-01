// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Infrared Data Association Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_BUS_SERIAL_UART_IRDA
#define _INC_DEVICE_BUS_SERIAL_UART_IRDA
#include "../../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../../c/driver/UART.h"
#include "../../../../c/driver/_predefine/predef.irda.hpp"
#include "../../DMA"
namespace uni {
	enum class IRDAPowerMode : byte { Normal, LowPower };
	enum class IRDAState : byte { Reset, Ready, BusyTransmit, BusyReceive, BusyTransmitReceive, Error, Timeout };
	struct IRDAConfig_t {
		stduint baudrate = 9600;
		WordLength_E word_length = WordLength_E::Bits8;
		UARTCheck parity = UARTCheck::None;
		bool transmit_enable = true, receive_enable = true;
		IRDAPowerMode power_mode = IRDAPowerMode::Normal;
		byte pulse_prescaler = 1;
	};
	class IRDA_t {
		UART_t& uart;
		IRDAConfig_t config;
		volatile IRDAState state = IRDAState::Reset;
		volatile uint32 error_code = 0, generation[2] = { 0, 0 };
		volatile bool owned = false, locked = false, active[2] = { false, false };
		volatile byte abort_pending = 0;
		byte element_bytes = 1;
		uint16 data_mask = 0xFF;
		IOMethod methods[2] = { IOMethod::Loop, IOMethod::Loop };
		const byte* transmit_buffer = nullptr;
		byte* receive_buffer = nullptr;
		stduint length[2] = { 0, 0 };
		volatile stduint remaining[2] = { 0, 0 };
		bool reporting[2] = { false, false };
		stduint callback_count[2] = { 0, 0 };
		bool in_half_callback = false;
		struct Binding {
			IRDA_t* owner = nullptr;
			byte path = 0;
			const DMAStream* stream = nullptr;
			DMAStreamCallbacks saved;
			bool owned = false, circular = false, paused = false, waiting_complete = false;
		} dma[2];
		Reference Reg(uint32 offset) const;
		bool Available() const;
		uint32 ClockFrequency() const;
		void UpdateState();
		void DisablePath(byte path);
		void ReadElement();
		void WriteElement();
		bool StartDMA(byte path, pureptr_t memory, stduint count);
		bool ReleaseDMA(byte path);
		bool Transfer(byte path, const byte* source, byte* destination, stduint count, byte width, IOMethod method, uint32 timeout_ms);
		bool Stop(byte paths, IOMethod method);
		void Complete(byte path, bool notify);
		void HandleRupt();
		static void Dispatch(pureptr_t context);
		static void DMAComplete(pureptr_t context);
		static void DMAHalfComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
	public:
		explicit IRDA_t(UART_t& peripheral);
		IRDA_t(const IRDA_t&) = delete;
		IRDA_t& operator=(const IRDA_t&) = delete;
		// Claim a disabled, idle UART/USART; GPIO AF and the optical transceiver remain board-owned.
		bool setMode(const IRDAConfig_t& value);
		// Stop both directions and release the mode; retain this object and buffers if cleanup fails.
		bool canMode();
		// Loop returns on completion/timeout; Rupt/DMA return after starting. timeout_ms applies only to Loop.
		bool Transmit(const byte* data, stduint element_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _IRDA_TIMEOUT_MS);
		/* Byte buffers require at most 8 payload bits; count is elements, not buffer capacity.
		   DMA preserves the RDR representation; interpret only the configured payload bits. */
		bool Receive(byte* data, stduint element_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _IRDA_TIMEOUT_MS);
		// uint16 buffers are required only for 9-bit frames without parity; count uint16 elements, not bytes.
		bool Transmit(const uint16* data, stduint element_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _IRDA_TIMEOUT_MS);
		bool Receive(uint16* data, stduint element_count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _IRDA_TIMEOUT_MS);
		// Bind idle DMA1/2 streams; normal/circular mode follows their CIRC setting when starting.
		bool setDMA(const DMAStream* transmit, const DMAStream* receive);
		// Pause only active DMA requests; progress and stream ownership are retained.
		bool PauseDMA();
		// Resume paused requests; reception clears stale error flags but cannot recover lost input data.
		bool ResumeDMA();
		// Stop DMA-originated operations without completion/abort callbacks; other backends are unaffected.
		bool StopDMA();
		// Loop aborts synchronously; Rupt completes through the USART/UART IRQ. DMA is not an abort method.
		bool Abort(IOMethod method = IOMethod::Loop);
		bool AbortTransmit(IOMethod method = IOMethod::Loop);
		bool AbortReceive(IOMethod method = IOMethod::Loop);
		// Combined software state does not imply a physically full-duplex optical link.
		IRDAState getState() const { return state; }
		// Terminal errors persist; nonfatal receive errors are visible during the error callback.
		uint32 getError() const { return error_code; }
		// Return the configuration last applied by setMode().
		const IRDAConfig_t& getConfig() const { return config; }
		// Hardware UART/USART instance number shared with the bound XART object.
		byte getID() const { return uart.getID(); }
		// Return the model-specific UART/USART IRQ on its owning core.
		Request_t getRequest() const { return uart.getRequest(); }
		// Counts are elements; circular mode reports progress in the current period (full length in its completion callback).
		stduint getTransmitCount() const;
		stduint getReceiveCount() const;
		// Read ISR without consuming receive data.
		uint32 getFlags() const;
		// Clear supported _IRDA_ISR_* flags by direct ICR write-one-to-clear.
		bool ClearFlags(uint32 flags);
		// Send _IRDA_RQR_RXFRQ/TXFRQ requests; explicit FIFO flush requests can discard data.
		bool SendRequest(uint32 requests);
		// Set priority of the bound UART/USART IRQ on its owning core.
		void setInterruptPriority(byte preempt, byte sub_priority = 0) const;
		// Refuse masking while an asynchronous operation or abort is pending.
		bool enInterrupt(bool enable = true) const;
		/* Callbacks run in IRQ context; retain buffers/object until successful cleanup.
		   A half-completion callback may stop DMA; restart/rebind only after returning to the main loop. */
		void (*handler_transmit_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_receive_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_transmit_half_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_receive_half_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_error)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_abort_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_abort_transmit_complete)(IRDA_t&, pureptr_t) = nullptr;
		void (*handler_abort_receive_complete)(IRDA_t&, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
}
#endif
#endif
