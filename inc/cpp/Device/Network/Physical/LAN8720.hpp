// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] LAN8720 Ethernet Physical Layer Transceiver
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#ifndef _INC_DEVICE_NETWORK_PHYSICAL_LAN8720
#define _INC_DEVICE_NETWORK_PHYSICAL_LAN8720
#include "../../../../c/stdinc.h"
#include "../../../System/Network/Layer/Link.hpp"

namespace uni {
	struct LAN8720IO_t {
		void* context = nullptr;
		bool (*handler_read)(void*, byte address, byte reg, uint16& value) = nullptr;
		bool (*handler_write)(void*, byte address, byte reg, uint16 value) = nullptr;
		// Monotonic milliseconds; the clock must advance during blocking reset polling.
		uint64 (*handler_tick)(void*) = nullptr;
	};
	struct LAN8720Config_t {
		LAN8720IO_t io{};
		byte address = 0;
		uint32 timeout_ms = 500;
		// False disables negotiation and retains the strap-selected speed/duplex.
		bool auto_negotiation = true;
	};
	struct LAN8720LinkInfo {
		Network::LinkState state = Network::LinkState::Unknown;
		uint32 speed_mbps = 0;
		bool full_duplex = false;
		bool negotiation_complete = false;
	};
	class LAN8720_t {
	public:
		bool setMode(const LAN8720Config_t& config);
		// Select forced 10/100 Mbps and duplex; disable auto-negotiation.
		bool setMode(bool speed_100m, bool full_duplex);
		bool canMode();
		bool ReadRegister(byte reg, uint16& value);
		bool WriteRegister(byte reg, uint16 value);
		bool Reset(uint32 timeout_ms = 0);
		bool StartAutoNegotiation();
		bool getLinkInfo(LAN8720LinkInfo& info);
		bool enPowerDown(bool ena = true);
		bool enLoopback(bool ena = true);
		// Register 30 mask: bits 1..7. Does not configure the host GPIO/EXTI.
		bool enInterrupt(uint16 mask, bool ena = true);
		/* Reads all interrupt events, acknowledging read-clear flags in primary mode.
		   In alternate mode, also writes the observed flags back; an active cause may persist. */
		bool getInterruptStatus(uint16& events);
		// 0=OK, -1=argument, -2=read, -3=write, -4=timeout, -5=identity, -6=not ready.
		stdsint getError() const { return error; }
	private:
		LAN8720Config_t configuration{};
		stdsint error = 0;
		bool initialized = false;
		bool resume_auto_negotiation = false;
	};
}
#endif
