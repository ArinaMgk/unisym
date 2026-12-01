// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Smart Card Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_BUS_SERIAL_UART_SMARTCARD
#define _INC_DEVICE_BUS_SERIAL_UART_SMARTCARD
#include "../../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../../c/driver/UART.h"
#include "../../../../c/driver/_predefine/predef.smartcard.hpp"
#include "../../DMA"
namespace uni {
	enum class SMARTCARDState : byte {
		Reset, Ready, BusyTransmit, BusyReceive, BusyTransmitReceive, Error, Timeout
	};
	enum class SMARTCARDTransmitCompletion : byte { AfterGuardTime, BeforeGuardTime };
	struct SMARTCARDConfig_t {
		stduint baudrate = 9600;
		UARTCheck parity = UARTCheck::Even;
		UARTStopBit stop_bits = UARTStopBit::OneHalf;
		bool transmit_enable = true, receive_enable = true;
		bool clock_polarity = false, clock_phase = false, clock_last_bit = false;
		byte clock_prescaler = 1, guard_time = 0, auto_retry_count = 0;
		bool nack_enable = true, one_bit_sampling = false;
		bool receiver_timeout_enable = false;
		uint32 receiver_timeout_bits = 0;
		byte block_length = 0;
		bool fifo_enable = false;
		XARTFIFOThreshold_E transmit_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		XARTFIFOThreshold_E receive_fifo_threshold = XARTFIFOThreshold_E::_1_8;
		bool transmit_inverted = false, receive_inverted = false, data_inverted = false;
		bool pins_swapped = false, overrun_disabled = false, dma_disable_on_receive_error = false;
		bool msb_first = false;
		SMARTCARDTransmitCompletion transmit_completion = SMARTCARDTransmitCompletion::AfterGuardTime;
	};
	class SMARTCARD_t {
		USART_t& uart;
		SMARTCARDConfig_t config;
		volatile SMARTCARDState state = SMARTCARDState::Reset;
		volatile uint32 error_code = 0, generation = 0;
		volatile bool owned = false, locked = false;
		volatile bool active[2] = { false, false };
		volatile byte abort_pending = 0;
		IOMethod methods[2] = { IOMethod::Loop, IOMethod::Loop };
		const byte* transmit_buffer = nullptr;
		byte* receive_buffer = nullptr;
		stduint length[2] = { 0, 0 };
		volatile stduint remaining[2] = { 0, 0 };
		struct Binding {
			SMARTCARD_t* owner = nullptr;
			byte path = 0;
			const DMAStream* stream = nullptr;
			DMAStreamCallbacks saved;
			bool owned = false;
		} dma[2];
		Reference Reg(uint32 offset) const;
		bool Available() const;
		uint32 ClockFrequency() const;
		void UpdateState();
		void SelectTransmit();
		void RestoreReceive();
		void DisablePath(byte path);
		bool ReleaseDMA(byte path);
		bool StartDMA(byte path, pureptr_t memory, stduint count);
		bool Transfer(byte path, const byte* source, byte* destination, stduint count, IOMethod method, uint32 timeout_ms);
		bool Stop(byte paths, IOMethod method);
		void Complete(byte path, bool notify);
		void HandleRupt();
		static void Dispatch(pureptr_t context);
		static void DMAComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
	public:
		explicit SMARTCARD_t(USART_t& peripheral);
		SMARTCARD_t(const SMARTCARD_t&) = delete;
		SMARTCARD_t& operator=(const SMARTCARD_t&) = delete;
		// Configure a disabled, idle USART; GPIO AF and card power/reset remain board-owned.
		bool setMode(const SMARTCARDConfig_t& value);
		// Stop both directions, reset registers and release the USART; retain this object if cleanup fails.
		bool canMode();
		// Loop waits for the entire transfer; Rupt/DMA return after starting. timeout_ms applies only to Loop.
		bool Transmit(const byte* data, stduint count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _SMARTCARD_TIMEOUT_MS);
		// Count is bytes (1..65535). Async buffers must remain valid until completion or successful abort.
		bool Receive(byte* data, stduint count, IOMethod method = IOMethod::Loop, uint32 timeout_ms = _SMARTCARD_TIMEOUT_MS);
		// Associate idle DMA1/2 streams; nullptr removes a binding. Transfers use byte width and normal mode.
		bool setDMA(const DMAStream* transmit, const DMAStream* receive);
		// Loop aborts synchronously; Rupt completes through the USART IRQ. DMA is not an abort method.
		bool Abort(IOMethod method = IOMethod::Loop);
		bool AbortTransmit(IOMethod method = IOMethod::Loop);
		bool AbortReceive(IOMethod method = IOMethod::Loop);
		// Update the 24-bit receiver timeout in baud periods, not milliseconds; permitted during reception.
		bool setReceiverTimeout(uint32 baud_periods);
		// Toggle hardware timeout detection when no transmit operation is active.
		bool enReceiverTimeout(bool enable = true);
		// Update the 8-bit T=1 receive block length; permitted during reception.
		bool setBlockLength(byte count);
		// Software state combines both directions; hardware flags are queried separately.
		SMARTCARDState getState() const { return state; }
		// Terminal errors persist until a new operation is accepted; nonfatal errors are visible during the callback.
		uint32 getError() const { return error_code; }
		// Read the applied configuration, including on-the-fly timeout and block-length changes.
		const SMARTCARDConfig_t& getConfig() const { return config; }
		// Hardware USART number, shared with the bound XART object.
		byte getID() const { return uart.getID(); }
		// Model-specific USART IRQ on the owning core.
		Request_t getRequest() const { return uart.getRequest(); }
		// Return bytes transferred; DMA progress is sampled from NDTR while its stream is owned.
		stduint getTransmitCount() const;
		stduint getReceiveCount() const;
		// Read USART ISR; EOBF remains observable inside the end-of-block receive callback.
		uint32 getFlags() const;
		// Clear writable ISR flags through ICR; pass _SMARTCARD_ISR_* flags, not ICR bit positions.
		bool ClearFlags(uint32 flags);
		// Send an RQR request; use the _SMARTCARD_RQR_* masks.
		bool SendRequest(uint32 requests);
		// Priority applies to the shared USART IRQ on its owning core.
		void setInterruptPriority(byte preempt, byte sub_priority = 0) const;
		// Do not mask the USART IRQ while an asynchronous operation is active.
		bool enInterrupt(bool enable = true) const;
		// Callbacks run in USART/DMA interrupt context; do not block or destroy this object there.
		void (*handler_transmit_complete)(SMARTCARD_t&, pureptr_t) = nullptr;
		void (*handler_receive_complete)(SMARTCARD_t&, pureptr_t) = nullptr;
		void (*handler_error)(SMARTCARD_t&, pureptr_t) = nullptr;
		void (*handler_abort_complete)(SMARTCARD_t&, pureptr_t) = nullptr;
		void (*handler_abort_transmit_complete)(SMARTCARD_t&, pureptr_t) = nullptr;
		void (*handler_abort_receive_complete)(SMARTCARD_t&, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
}
#endif
#endif
