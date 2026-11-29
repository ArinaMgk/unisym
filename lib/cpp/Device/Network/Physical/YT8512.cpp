// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] YT8512 Ethernet Physical Layer Transceiver
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../../../inc/cpp/Device/Network/Physical/YT8512.hpp"
#include "../../../../../inc/cpp/reference"

namespace uni {
	bool YT8512_t::ReadRegister(byte reg, uint16& value) {
		value = 0;
		if (reg > 31 || configuration.address > 31) { error = -1; return false; }
		if (!configuration.io.handler_read) { error = -6; return false; }
		if (!configuration.io.handler_read(configuration.io.context, configuration.address, reg, value)) {
			error = -2; return false;
		}
		error = 0;
		return true;
	}
	bool YT8512_t::WriteRegister(byte reg, uint16 value) {
		if (reg > 31 || configuration.address > 31) { error = -1; return false; }
		if (!configuration.io.handler_write) { error = -6; return false; }
		if (!configuration.io.handler_write(configuration.io.context, configuration.address, reg, value)) {
			error = -3; return false;
		}
		error = 0;
		return true;
	}
	bool YT8512_t::setMode(const YT8512Config_t& config) {
		if (!config.io.handler_read || !config.io.handler_write || !config.io.handler_tick ||
			config.address > 31 || !config.timeout_ms) { error = -1; return false; }
		configuration = config;
		initialized = false;
		uint16 id1, id2;
		if (!ReadRegister(2, id1) || !ReadRegister(3, id2)) return false;
		// PHY identifier excludes the silicon revision in ID2[3:0].
		if (id1 != 0x0000 || (id2 & 0xFFF0U) != 0x0120U) { error = -5; return false; }
		if (!Reset()) return false;
		if (config.auto_negotiation) {
			if (!StartAutoNegotiation()) { initialized = false; return false; }
		} else {
			uint16 control;
			if (!ReadRegister(0, control)) { initialized = false; return false; }
			Reference_T<uint16> bits((pureptr_t)&control);
			bits.setof(12, false);
			bits.setof(9, false);
			bits.setof(6, false);
			if (!WriteRegister(0, control)) { initialized = false; return false; }
		}
		return true;
	}
	bool YT8512_t::canMode() {
		error = 0;
		bool success = true;
		if (initialized) success = enInterrupt(0xFC63, false);
		initialized = false;
		configuration = YT8512Config_t{};
		return success;
	}
	bool YT8512_t::WaitReset(uint32 timeout_ms) {
		const uint64 start = configuration.io.handler_tick(configuration.io.context);
		for (;;) {
			uint16 control;
			if (!ReadRegister(0, control)) return false;
			if (!(control & 0x8000U)) return true;
			if (configuration.io.handler_tick(configuration.io.context) - start >= timeout_ms) {
				error = -4; return false;
			}
		}
	}
	bool YT8512_t::Reset(uint32 timeout_ms) {
		if (!configuration.io.handler_tick) { error = -6; return false; }
		const uint32 timeout = timeout_ms ? timeout_ms : configuration.timeout_ms;
		if (!timeout) { error = -1; return false; }
		initialized = false;
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		// YT8512C/H register 0: software reset; preserve the current control configuration.
		Reference_T<uint16>((pureptr_t)&control).setof(15);
		if (!WriteRegister(0, control) || !WaitReset(timeout)) return false;
		initialized = true;
		return true;
	}
	bool YT8512_t::StartAutoNegotiation() {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16> bits((pureptr_t)&control);
		if (bits.bitof(11)) {
			bits.setof(11, false);
			if (!WriteRegister(0, control) || !WaitReset(configuration.timeout_ms) ||
				!ReadRegister(0, control)) return false;
		}
		bits.setof(10, false);
		bits.setof(12);
		bits.setof(9);
		return WriteRegister(0, control);
	}
	bool YT8512_t::setMode(bool speed_100m, bool full_duplex) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16> bits((pureptr_t)&control);
		bits.setof(12, false);
		bits.setof(9, false);
		bits.setof(6, false); // Never select the unsupported 1000 Mbps encoding.
		bits.setof(13, speed_100m);
		bits.setof(8, full_duplex);
		if (!WriteRegister(0, control)) return false;
		return true;
	}
	bool YT8512_t::getLinkInfo(YT8512LinkInfo& info) {
		info = YT8512LinkInfo{};
		if (!initialized) { error = -6; return false; }
		uint16 status, control, resolved;
		// BSR link is latch-low. Register 0x11 provides current link and resolved mode.
		if (!ReadRegister(1, status) || !ReadRegister(1, status) ||
			!ReadRegister(0, control) || !ReadRegister(0x11, resolved)) return false;
		if (!(status & 0x0004U) || !(resolved & 0x0400U) || (control & 0x0C00U)) {
			info.state = Network::LinkState::Down;
			return true;
		}
		if (control & 0x8000U) return true;
		const bool automatic = (control & 0x1000U) != 0;
		info.negotiation_complete = automatic && (status & 0x0020U) && (resolved & 0x0800U);
		if (!(resolved & 0x0800U) || (automatic && !info.negotiation_complete)) return true;
		const uint16 speed = (resolved >> 14) & 3U;
		if (speed > 1) return true; // Do not interpret reserved/1000 Mbps as 10 Mbps.
		info.speed_mbps = speed ? 100 : 10;
		info.full_duplex = (resolved & 0x2000U) != 0;
		info.state = Network::LinkState::Up;
		return true;
	}
	bool YT8512_t::enPowerDown(bool ena) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		if (bool(control & 0x0800U) == ena) return true;
		Reference_T<uint16>((pureptr_t)&control).setof(11, ena);
		if (!WriteRegister(0, control)) return false;
		// Register 0.11: wake-up initiates reset/negotiation; retain the selected control mode.
		return ena || WaitReset(configuration.timeout_ms);
	}
	bool YT8512_t::enLoopback(bool ena) {
		if (!initialized) { error = -6; return false; }
		uint16 control;
		if (!ReadRegister(0, control)) return false;
		Reference_T<uint16>((pureptr_t)&control).setof(14, ena);
		return WriteRegister(0, control);
	}
	bool YT8512_t::enInterrupt(uint16 mask, bool ena) {
		if (!initialized) { error = -6; return false; }
		if (mask & ~0xFC63U) { error = -1; return false; }
		uint16 value;
		if (!ReadRegister(0x12, value)) return false;
		Reference_T<uint16> bits((pureptr_t)&value);
		for (byte bit = 0; bit < 16; ++bit) if (mask & (1U << bit)) bits.setof(bit, ena);
		return WriteRegister(0x12, value);
	}
	bool YT8512_t::getInterruptStatus(uint16& events) {
		events = 0;
		if (!initialized) { error = -6; return false; }
		uint16 status;
		if (!ReadRegister(0x13, status)) return false;
		events = status & 0xFC63U;
		return true;
	}
}
