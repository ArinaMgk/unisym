// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Management Data Input Output Slave Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_BUS_SERIAL_MDIO_SLAVER
#define _INC_DEVICE_BUS_SERIAL_MDIO_SLAVER
#include "../../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../../c/driver/_predefine/predef.mdios.hpp"
#include "../../../reference"
#include "../../../interrupt"
#undef MDIOS
namespace uni {
	enum class MDIOSState : byte { Reset = 0x00, Ready = 0x01, Busy = 0x02, Error = 0x04 };
	enum class MDIOSWakeUpEdge : byte { Rising, Falling, Both };
	enum class MDIOSInterrupt : byte { Global, WakeUp };
	struct MDIOSConfig_t {
		byte port_address = 0;
		bool preamble_check = true;
	};
	// Serialize foreground calls; one core owns MDIOS and EXTI 42, independently of the ETH MDIO master.
	class MDIOS_t {
		MDIOSConfig_t config;
		volatile MDIOSState state = MDIOSState::Reset;
		volatile bool owned = false;
		byte callback_depth = 0;
		bool wake_configured = false;
		Reference Reg(uint32 offset) const;
		bool Available() const;
		bool Accessible() const;
	public:
		MDIOS_t() = default;
		MDIOS_t(const MDIOS_t&) = delete;
		MDIOS_t& operator=(const MDIOS_t&) = delete;
		// Claim the instance and configure its local address (0..31); GPIO mux and power policy remain board-owned.
		bool setMode(const MDIOSConfig_t& value);
		// Disable both IRQ paths, reset MDIOS and release it; never call from a callback.
		bool canMode();
		// Read the 16-bit DIN value written by the external master; index is 0..31, never a bitmask.
		bool ReadRegister(byte index, uint16& value);
		// Prepare a 16-bit DOUT value for the external master to read; no external transaction is initiated.
		bool WriteRegister(byte index, uint16 value);
		// Gate the slave interface; pending read/write/error flags are retained.
		bool enAble(bool enable = true);
		// Return the bitmap of DIN registers written by the external master.
		uint32 getWriteFlags() const;
		// Return the bitmap of DOUT registers read by the external master.
		uint32 getReadFlags() const;
		// Clear selected write-event bits with a direct write-one-to-clear access; bit n represents register n.
		bool ClearWriteFlags(uint32 mask);
		// Clear selected read-event bits; 0xFFFFFFFF clears all 32 flags, not register number 31.
		bool ClearReadFlags(uint32 mask);
		// Toggle all three peripheral event sources; the NVIC line is controlled separately by enInterrupt().
		bool enEvents(bool enable = true);
		// Software configuration state; protocol errors remain available through getError()/handler_error.
		MDIOSState getState() const { return state; }
		// Read current hardware error flags; IRQ callbacks receive a snapshot because those flags are already cleared.
		uint32 getError() const;
		// Return the last successfully applied configuration, also after canMode().
		const MDIOSConfig_t& getConfig() const { return config; }
		// Read the WRIE/RDIE/EIE enable bitmap in CR.
		uint32 getInterrupts() const;
		// Change selected CR event sources without changing the address, preamble check or interface enable.
		bool enInterrupts(uint32 mask, bool enable = true);
		// Select global EXTI 42 edges without changing other lines or discarding an existing pending event.
		bool setWakeUpEdge(MDIOSWakeUpEdge edge);
		// Mask/unmask EXTI 42 for this core; default to a rising edge if no edge has been configured.
		bool enWakeUp(bool enable = true);
		// Read this core's PR2 bit for EXTI 42; no acknowledgement is performed.
		bool getWakeUpPending() const;
		// Acknowledge only EXTI 42 by a direct PR2 write; unrelated pending events are preserved.
		bool ClearWakeUp();
		// Set SWIER2 for EXTI 42; repeated triggers may coalesce until the pending event is acknowledged.
		bool GenerateWakeUp();
		// Return IRQ 120 (Global), IRQ 119 (WakeUp), or Request_None for an invalid selector.
		Request_t getRequest(MDIOSInterrupt line = MDIOSInterrupt::Global) const;
		// Configure the selected IRQ priority on the owning core.
		void setInterruptPriority(byte preempt, byte sub_priority = 0, MDIOSInterrupt line = MDIOSInterrupt::Global) const;
		// Control only the selected NVIC line; CR sources and the EXTI mask are independent.
		bool enInterrupt(bool enable = true, MDIOSInterrupt line = MDIOSInterrupt::Global) const;
		// Global IRQ: snapshot enabled events, acknowledge exactly that snapshot, then notify the application.
		void Rupt();
		// Wakeup IRQ: acknowledge this core's EXTI pending bit before notifying the application.
		void WakeUpRupt();
		/* Callbacks execute in IRQ context and carry external-master event bitmaps, not register indices.
		   ReadRegister/WriteRegister are allowed; never block, destroy, reconfigure or release this object here.
		   Repeated accesses to one register can coalesce; the hardware flags are not a transaction queue. */
		void (*handler_master_write)(MDIOS_t&, uint32 register_mask, pureptr_t) = nullptr;
		void (*handler_master_read)(MDIOS_t&, uint32 register_mask, pureptr_t) = nullptr;
		void (*handler_error)(MDIOS_t&, uint32 errors, pureptr_t) = nullptr;
		void (*handler_wake_up)(MDIOS_t&, pureptr_t) = nullptr;
		pureptr_t handler_context = nullptr;
	};
	extern MDIOS_t MDIOS;
}
#endif
#endif
