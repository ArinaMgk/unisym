// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] System Management Bus
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_BUS_SERIAL_IIC_SMBUS
#define _INC_DEVICE_BUS_SERIAL_IIC_SMBUS
#include "../../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../../c/driver/IIC.h"
#include "../../../../c/driver/_predefine/predef.smbus.hpp"
namespace uni {
	enum class SMBUSPeripheralMode : byte { Host, Device, DeviceARP };
	enum class SMBUSAddressMode : byte { Bits7, Bits10 };
	enum class SMBUSDirection : byte { Transmit, Receive };
	enum class SMBUSState : uint32 {
		Reset = _SMBUS_STATE_RESET, Ready = _SMBUS_STATE_READY, Busy = _SMBUS_STATE_BUSY,
		MasterTransmit = _SMBUS_STATE_MASTER_BUSY_TX, MasterReceive = _SMBUS_STATE_MASTER_BUSY_RX,
		SlaveTransmit = _SMBUS_STATE_SLAVE_BUSY_TX, SlaveReceive = _SMBUS_STATE_SLAVE_BUSY_RX,
		Listen = _SMBUS_STATE_LISTEN, timeout_ms = _SMBUS_STATE_TIMEOUT, Error = _SMBUS_STATE_ERROR
	};
	enum class SMBUSFrameOption : uint32 {
		FirstFrame = _SMBUS_FIRST_FRAME,
		NextFrame = _SMBUS_NEXT_FRAME,
		FirstAndLastFrameNoPEC = _SMBUS_FIRST_AND_LAST_FRAME_NO_PEC,
		LastFrameNoPEC = _SMBUS_LAST_FRAME_NO_PEC,
		FirstAndLastFrameWithPEC = _SMBUS_FIRST_AND_LAST_FRAME_WITH_PEC,
		LastFrameWithPEC = _SMBUS_LAST_FRAME_WITH_PEC,
		OtherFrameNoPEC = _SMBUS_OTHER_FRAME_NO_PEC,
		OtherFrameWithPEC = _SMBUS_OTHER_FRAME_WITH_PEC,
		OtherAndLastFrameNoPEC = _SMBUS_OTHER_AND_LAST_FRAME_NO_PEC,
		OtherAndLastFrameWithPEC = _SMBUS_OTHER_AND_LAST_FRAME_WITH_PEC,
	};
	struct SMBUSConfig_t {
		uint32 timing = 0, bus_timeout = 0;
		SMBUSPeripheralMode peripheral_mode = SMBUSPeripheralMode::Device;
		SMBUSAddressMode address_mode = SMBUSAddressMode::Bits7;
		uint16 own_address1 = 0;
		byte own_address2 = 0, own_address2_mask = 0;
		bool analog_filter = true, dual_address = false, general_call = false;
		bool no_stretch = false, packet_error_check = false;
	};
	class SMBUS_t {
		IIC_HARD& iic;
		SMBUSConfig_t config;
		struct Settings {
			uint32 timing, analog_filter, own_address1, addressing_mode, dual_address;
			uint32 own_address2, own_address2_mask, general_call, no_stretch;
			uint32 packet_error_check, peripheral_mode, bus_timeout;
		} settings = {};
		volatile uint32 state = _SMBUS_STATE_RESET, previous_state = _SMBUS_STATE_READY;
		volatile uint32 error_code = 0, frame_option = 0;
		volatile bool locked = false, owned = false;
		byte* buffer = nullptr;
		uint16 chunk = 0;
		volatile uint16 remaining = 0;
		Reference Reg(IICReg reg) const;
		bool ValidTransfer(const byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address) const;
		static bool IsOtherFrame(uint32 option);
		static void DispatchEvent(pureptr_t context);
		static void DispatchError(pureptr_t context);
		// Program the disabled controller and retain the sequence state across non-STOP frame completions.
		uint32 Initialize();
		uint32 Deinitialize();
		uint32 MasterTransmit(uint16 address, byte *data, uint16 count, uint32 option);
		uint32 MasterReceive(uint16 address, byte *data, uint16 count, uint32 option);
		uint32 AbortMaster(uint16 address);
		uint32 SlaveTransmit(byte *data, uint16 count, uint32 option);
		uint32 SlaveReceive(byte *data, uint16 count, uint32 option);
		uint32 EnableListen();
		uint32 DisableListen();
		uint32 EnableAlert();
		uint32 DisableAlert();
		uint32 Probe(uint16 address, uint32 trials, uint32 timeout_ms);
		// IRQ engines preserve independent master and slave completion/STOP rules.
		uint32 MasterRupt();
		uint32 SlaveRupt();
		uint32 EnableSources(uint16 requests);
		uint32 DisableSources(uint16 requests);
		uint32 WaitFlag(uint32 flag, bool status, uint32 timeout_ms);
		void TransferConfig(uint16 address, byte count, uint32 mode, uint32 request);
		void ConvertFrameOption();
	public:
		explicit SMBUS_t(IIC_HARD& peripheral);
		SMBUS_t(const SMBUS_t&) = delete;
		SMBUS_t& operator=(const SMBUS_t&) = delete;
		// Claim an idle, disabled IIC; GPIO, kernel clock and NVIC setup remain board-owned.
		bool setMode(const SMBUSConfig_t& value);
		// Release only after STOP/idle; retain the object and buffers when cleanup is refused.
		bool canMode();
		/* Start an IRQ transfer; true means accepted, not completed. Buffers must outlive completion.
		   Master 7-bit addresses are shifted left once; 10-bit addresses are unshifted. Slave address must be zero.
		   Count includes PEC when requested: hardware transmits the final PEC; reception reserves its buffer byte.
		   SMBus 2.0 transaction framing remains application-owned; no implicit command or length prefix is added. */
		bool Transmit(const byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address = 0);
		bool Receive(byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address = 0);
		// Abort a completed non-STOP master sequence; completion uses its original direction callback.
		bool MasterAbort(uint16 address);
		// Address callbacks prepare a slave transfer; listen completion requires explicitly enabling listen again.
		bool enListen(bool enable = true);
		// Host receives alert notifications; device mode controls the hardware alert output.
		bool enAlert(bool enable = true);
		// Probe synchronously; timeout_ms is milliseconds per attempt. SysTick must keep advancing.
		bool IsDeviceReady(uint16 address, uint32 trials = _SMBUS_PROBE_TRIALS, uint32 timeout_ms = _SMBUS_PROBE_TIMEOUT_MS);
		// Slave busy states may include the Listen bit; inspect the underlying bitmask when necessary.
		// Slave transfer states include the Listen bit while address monitoring remains active.
		SMBUSState getState() const { return SMBUSState(state); }
		// Errors persist until the next accepted transfer or configuration reset.
		uint32 getError() const { return error_code; }
		// Return the last configuration successfully applied by setMode().
		const SMBUSConfig_t& getConfig() const { return config; }
		// Hardware IIC instance number; it does not identify a separate SMBus peripheral.
		byte getID() const;
		// Read ISR without consuming receive data; ClearFlags accepts only writable ICR flags.
		// Read ISR without consuming RXDR.
		uint32 getFlags() const;
		// Write supported ISR masks directly to ICR; clearing active transfer flags can disrupt progress.
		bool ClearFlags(uint32 flags);
		// These methods affect peripheral CR1 sources, not the NVIC event/error IRQ lines.
		uint32 getInterrupts() const;
		bool enInterrupts(uint32 mask, bool enable = true);
		// Enable/disable only an idle peripheral; busy or held continuous frames are refused.
		bool enAble(bool enable = true);
		// request a slave NACK without modifying unrelated CR2 transfer fields.
		bool GenerateNACK();
		// Called by the bound IIC event/error IRQ dispatch; never call concurrently from a polling loop.
		void EventRupt();
		void ErrorRupt();
		/* Callbacks execute in IRQ context. Do not block, destroy the object or release its mode there.
		   The address callback may start the matching slave transfer after the internal lock is released. */
		void (*handler_master_transmit_complete)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_master_receive_complete)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_slave_transmit_complete)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_slave_receive_complete)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_listen_complete)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_error)(SMBUS_t&, pureptr_t) = nullptr;
		void (*handler_address)(SMBUS_t&, SMBUSDirection, uint16, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
}
#endif
#endif
