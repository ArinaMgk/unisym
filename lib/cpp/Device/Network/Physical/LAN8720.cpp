// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] LAN8720 Ethernet Physical Layer Transceiver
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../../../inc/cpp/Device/Network/Physical/LAN8720.hpp"
#include "../../../../../inc/cpp/reference"

namespace uni {
	bool LAN8720_t::ReadRegister(byte reg, uint16& value) {
		value = 0;
		if (reg > 31 || configuration.address > 31) { error = -1; return false; }
		if (!configuration.io.handler_read) { error = -6; return false; }
		if (!configuration.io.handler_read(configuration.io.context, configuration.address, reg, value)) {
			error = -2; return false;
		}
		error = 0;
		return true;
	}
	bool LAN8720_t::WriteRegister(byte reg, uint16 value) {
		if (reg > 31 || configuration.address > 31) { error = -1; return false; }
		if (!configuration.io.handler_write) { error = -6; return false; }
		if (!configuration.io.handler_write(configuration.io.context, configuration.address, reg, value)) {
			error = -3; return false;
		}
		error = 0;
		return true;
	}
	bool LAN8720_t::setMode(const LAN8720Config_t& config) {
		if (!config.io.handler_read || !config.io.handler_write || !config.io.handler_tick ||
			config.address > 31 || !config.timeout_ms) { error = -1; return false; }
		configuration = config;
		initialized = false;
		uint16 id1, id2;
		if (!ReadRegister(2, id1) || !ReadRegister(3, id2)) return false;
		// PHY identifier excludes the silicon revision in ID2[3:0].
		if (id1 != 0x0007 || (id2 & 0xFFF0U) != 0xC0F0U) { error = -5; return false; }
		if (!Reset()) return false;
		if (config.auto_negotiation) {
			if (!StartAutoNegotiation()) { initialized = false; return false; }
		} else {
			uint16 control;
			if (!ReadRegister(0, control)) { initialized = false; return false; }
			Reference_T<uint16> bits((pureptr_t)&control);
			bits.setof(12, false);
			bits.setof(9, false);
			if (!WriteRegister(0, control)) { initialized = false; return false; }
		}
		return true;
	}
	bool LAN8720_t::canMode() {
		error = 0;
		bool success = true;
		if (initialized) success = enInterrupt(0x00FE, false);
		initialized = false;
		resume_auto_negotiation = false;
		configuration = LAN8720Config_t{};
		return success;
	}
	bool LAN8720_t::Reset(uint32 timeout_ms) {
		if (!configuration.io.handler_tick) { error = -6; return false; }
		const uint32 timeout = timeout_ms ? timeout_ms : configuration.timeout_ms;
		if (!timeout) { error = -1; return false; }
		const uint64 start = configuration.io.handler_tick(configuration.io.context);
		// DS00002165B section 4.2.1: write only RESET, not other control bits.
		initialized = false;
		if (!WriteRegister(0, 0x8000)) return false;
		for (;;) {
			uint16 control;
			if (!ReadRegister(0, control)) return false;
			if (!(control & 0x8000U)) {
				initialized = true;
				resume_auto_negotiation = false;
				return true;
			}
			if (configuration.io.handler_tick(configuration.io.context) - start >= timeout) {
				error = -4; return false;
			}
		}
	}
	bool LAN8720_t::StartAutoNegotiation() {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16> bits((pureptr_t)&control);
		bits.setof(11, false);
		bits.setof(10, false);
		bits.setof(12);
		bits.setof(9);
		return WriteRegister(0, control);
	}
	bool LAN8720_t::setMode(bool speed_100m, bool full_duplex) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16> bits((pureptr_t)&control);
		bits.setof(12, false);
		bits.setof(9, false);
		bits.setof(13, speed_100m);
		bits.setof(8, full_duplex);
		if (!WriteRegister(0, control)) return false;
		resume_auto_negotiation = false;
		return true;
	}
	bool LAN8720_t::getLinkInfo(LAN8720LinkInfo& info) {
		info = LAN8720LinkInfo{};
		if (!initialized) { error = -6; return false; }
		uint16 status, control;
		// BSR link status is latch-low. Discard the historical read, then sample current state.
		if (!ReadRegister(1, status) || !ReadRegister(1, status) || !ReadRegister(0, control)) return false;
		if (!(status & 0x0004U) || (control & (0x0800U | 0x0400U))) {
			info.state = Network::LinkState::Down;
			return true;
		}
		if (!(control & 0x1000U)) {
			info.speed_mbps = control & 0x2000U ? 100 : 10;
			info.full_duplex = (control & 0x0100U) != 0;
		} else {
			uint16 special;
			if (!ReadRegister(31, special)) return false;
			info.negotiation_complete = (status & 0x0020U) && (special & 0x1000U);
			if (!info.negotiation_complete) return true;
			switch (special & 0x001CU) {
			case 0x0004: info.speed_mbps = 10; break;
			case 0x0014: info.speed_mbps = 10; info.full_duplex = true; break;
			case 0x0008: info.speed_mbps = 100; break;
			case 0x0018: info.speed_mbps = 100; info.full_duplex = true; break;
			default: return true; // Invalid resolution is Unknown, never guessed as 10 Mbps.
			}
		}
		info.state = Network::LinkState::Up;
		return true;
	}
	bool LAN8720_t::enPowerDown(bool ena) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16> bits((pureptr_t)&control);
		if (ena) {
			if (bits.bitof(11)) return true;
			resume_auto_negotiation = resume_auto_negotiation || bits.bitof(12);
			// DS00002165B 4.2.1: disable negotiation in a separate write before power down.
			bits.setof(12, false);
			bits.setof(9, false);
			if (!WriteRegister(0, control)) return false;
			bits.setof(11);
			return WriteRegister(0, control);
		}
		if (bits.bitof(11)) {
			bits.setof(11, false);
			if (!WriteRegister(0, control)) return false;
		}
		if (resume_auto_negotiation && !StartAutoNegotiation()) return false;
		resume_auto_negotiation = false;
		return true;
	}
	bool LAN8720_t::enLoopback(bool ena) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16>((pureptr_t)&control).setof(14, ena);
		return WriteRegister(0, control);
	}
	bool LAN8720_t::enInterrupt(uint16 mask, bool ena) {
		if (!initialized) { error = -6; return false; }
		if (mask & ~0x00FEU) { error = -1; return false; }
		uint16 value;
		if (!ReadRegister(30, value)) return false;
		Reference_T<uint16> bits((pureptr_t)&value);
		for (byte bit = 1; bit <= 7; ++bit) if (mask & (1U << bit)) bits.setof(bit, ena);
		return WriteRegister(30, value);
	}
	bool LAN8720_t::getInterruptStatus(uint16& events) {
		events = 0;
		if (!initialized) { error = -6; return false; }
		uint16 mode, status;
		if (!ReadRegister(17, mode) || !ReadRegister(29, status)) return false;
		events = status & 0x00FEU;
		// Primary mode is read-clear. Alternate mode needs a write-one acknowledgement.
		if ((mode & 0x0040U) && events) return WriteRegister(29, events);
		return true;
	}
}
