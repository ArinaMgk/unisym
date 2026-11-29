// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Application] DHCP
// Codifiers: @AringMgk
// Attribute: <ArnCovenant> Any-Architect <Environment> <Reference/Dependence>
// Copyright: UNISYM, under Apache License 2.0
/*
	Copyright 2026 ArinaMgk

	Licensed under the Apache License, Version 2.0 (the "License");
	you may not use this file except in compliance with the License.
	You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0
	http://unisym.org/license.html

	Unless required by applicable law or agreed to in writing, software
	distributed under the License is distributed on an "AS IS" BASIS,
	WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	See the License for the specific language governing permissions and
	limitations under the License.
*/


#include "../../../../../../inc/cpp/System/Network/Layer/Application/DHCP.hpp"

namespace uni {
namespace Network {
namespace {
	// Force byte accesses for potentially unaligned wire fields on embedded memory buses.
	uint32 Read32(const uint8* input) {
		const volatile uint8* p = input;
		return (uint32(p[0]) << 24) | (uint32(p[1]) << 16) | (uint32(p[2]) << 8) | p[3];
	}
	void CopyAddress(IPv4Address& address, const uint8* input) {
		volatile uint8* out = address.octet;
		const volatile uint8* in = input;
		for0(i, IPv4AddressLength) out[i] = in[i];
	}
	bool Unicast(const IPv4Address& address) {
		return address.octet[0] && address.octet[0] != 127 && address.octet[0] < 224 && !address.isZero();
	}
	uint32 Random(uint32& state) {
		state ^= state << 13; state ^= state >> 17; state ^= state << 5;
		if (!state) state = DHCPMagicCookie;
		return state;
	}

	// RFC 2132 section 9.3: overloaded file/sname areas contain ordinary bounded option streams.
	bool Options(const uint8* data, stduint length, DHCPClientConfig& config, uint32& seen,
		uint8& overload, bool main_area) {
		stduint offset = 0;
		while (offset < length) {
			const uint8 code = data[offset++];
			if (!code) continue;
			if (code == uint8(DHCPOption::End)) return true;
			if (offset == length) return false;
			const stduint count = data[offset++];
			if (count > length - offset) return false;
			const uint8* value = data + offset;
			offset += count;
			uint32 bit = 0;
			switch (DHCPOption(code)) {
			case DHCPOption::MessageType: bit = 1U; break;
			case DHCPOption::ServerIdentifier: bit = 2U; break;
			case DHCPOption::SubnetMask: bit = 4U; break;
			case DHCPOption::Router: bit = 8U; break;
			case DHCPOption::DomainNameServer: bit = 16U; break;
			case DHCPOption::LeaseTime: bit = 32U; break;
			case DHCPOption::RenewalTime: bit = 64U; break;
			case DHCPOption::RebindingTime: bit = 128U; break;
			case DHCPOption::OptionOverload: bit = 256U; break;
			default: continue;
			}
			if (seen & bit) return false;
			seen |= bit;
			switch (DHCPOption(code)) {
			case DHCPOption::MessageType:
				if (count != 1) return false;
				config.message_type = DHCPMessageType(value[0]); break;
			case DHCPOption::OptionOverload:
				if (!main_area || count != 1 || !value[0] || value[0] > 3) return false;
				overload = value[0]; break;
			case DHCPOption::SubnetMask:
				if (count != 4) return false;
				CopyAddress(config.netmask, value); config.has_netmask = true; break;
			case DHCPOption::ServerIdentifier:
				if (count != 4) return false;
				CopyAddress(config.server, value); config.has_server = true; break;
			case DHCPOption::Router:
				if (!count || count % 4) return false;
				CopyAddress(config.router, value); config.has_router = true; break;
			case DHCPOption::DomainNameServer:
				if (!count || count % 4) return false;
				config.dns_count = count / 4;
				if (config.dns_count > DHCPClientConfig::DNSAddressCapacity)
					config.dns_count = DHCPClientConfig::DNSAddressCapacity;
				for0(i, config.dns_count) {
					CopyAddress(config.dns_servers[i], value + i * 4);
					if (!Unicast(config.dns_servers[i])) return false;
				}
				config.dns = config.dns_servers[0]; config.has_dns = true; break;
			case DHCPOption::LeaseTime:
				if (count != 4) return false;
				config.lease_time = Read32(value); config.has_lease_time = true; break;
			case DHCPOption::RenewalTime:
				if (count != 4) return false;
				config.renewal_time = Read32(value); config.has_renewal_time = true; break;
			case DHCPOption::RebindingTime:
				if (count != 4) return false;
				config.rebinding_time = Read32(value); config.has_rebinding_time = true; break;
			default: break;
			}
		}
		return false;
	}
}

	bool DHCPClientObject::Initialize(TransportInterface& transport, trait::Malloc& allocator, const MacAddress& mac) {
		static_assert(NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT >= 5 &&
			NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT < sizeof(stduint) * 8, "DHCP requires at least 32-byte alignment");
		static_assert(NETWORK_DHCP_PACKET_CAPACITY >= NETWORK_DHCP_MIN_PACKET_LENGTH &&
			NETWORK_DHCP_MIN_PACKET_LENGTH >= DHCPRequestMinLength + 16 &&
			NETWORK_DHCP_PACKET_CAPACITY + IPv4MinHeaderLength + UDPHeaderLength >= 576U &&
			NETWORK_DHCP_PACKET_CAPACITY <= 65535U - IPv4MinHeaderLength - UDPHeaderLength,
			"Invalid DHCP packet capacity");
		static_assert(NETWORK_DHCP_RETRY_INITIAL_MS && NETWORK_DHCP_RETRY_MAX_MS >= NETWORK_DHCP_RETRY_INITIAL_MS &&
			NETWORK_DHCP_RETRY_LIMIT && NETWORK_DHCP_RESTART_DELAY_MS && NETWORK_DHCP_CHECK_TIMEOUT_MS &&
			NETWORK_DHCP_DECLINE_DELAY_MS && NETWORK_DHCP_RENEW_RETRY_MIN_MS &&
			NETWORK_DHCP_RELEASE_WAIT_MS && NETWORK_DHCP_CONFLICT_LIMIT && NETWORK_DHCP_CONFLICT_DELAY_MS, "DHCP intervals must be nonzero milliseconds");
		if (runtime_ || transport.getProtocol() != TransportProtocol::UDP || mac.isZero() ||
			(mac.octet[0] & 1U) || !handler_config || !handler_check) return false;
		const stduint alignment = stduint(1) << NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT;
		const stduint offset = (sizeof(Runtime) + alignment - 1) & ~(alignment - 1);
		void* memory = allocator.allocate(offset + NETWORK_DHCP_PACKET_CAPACITY, NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT);
		if (!memory) return false;
		runtime_ = new (memory) Runtime{};
		runtime_->allocator = &allocator;
		runtime_->transport = &transport;
		runtime_->mac = mac;
		runtime_->packet = reinterpret_cast<uint8*>(memory) + offset;
		runtime_->random = DHCPMagicCookie;
		for0(i, EthernetAddressLength) runtime_->random = runtime_->random * 33U + mac.octet[i];
		return true;
	}

	void DHCPClientObject::Withdraw() {
		const bool active = runtime_->leased;
		runtime_->leased = false;
		bound_ = {};
		if (active && handler_config) handler_config(nullptr);
	}

	bool DHCPClientObject::Start(uint32 xid, uint64 now_ms) {
		if (!runtime_ || !xid) return false;
		Stop();
		Begin(xid);
		runtime_->running = true;
		runtime_->now_ms = runtime_->transaction_ms = runtime_->next_ms = now_ms;
		runtime_->attempts = 0; runtime_->request_sent = false;
		runtime_->retry_ms = NETWORK_DHCP_RETRY_INITIAL_MS;
		runtime_->error = TransportError{};
		return true;
	}

	void DHCPClientObject::Stop() {
		if (!runtime_) return;
		Withdraw();
		Reset();
	}

	void DHCPClientObject::BeginTransaction(DHCPClientState state) {
		xid_ = Random(runtime_->random);
		state_ = state;
		runtime_->transaction_ms = runtime_->next_ms = runtime_->now_ms;
		runtime_->attempts = 0; runtime_->request_sent = false;
		runtime_->retry_ms = NETWORK_DHCP_RETRY_INITIAL_MS;
		runtime_->error = TransportError{};
	}

	void DHCPClientObject::Restart(uint64 delay_ms) {
		Withdraw();
		offer_ = {};
		state_ = DHCPClientState::Failed;
		runtime_->next_ms = runtime_->now_ms + delay_ms;
		runtime_->check_started = false;
	}

	bool DHCPClientObject::ReadOptions(const DHCPMessageView& message, DHCPClientConfig& config) {
		config = {};
		CopyAddress(config.address, message.header->yiaddr);
		config.has_address = !config.address.isZero();
		uint32 seen = 0;
		uint8 overload = 0;
		if (!Options(message.options, message.options_length, config, seen, overload, true)) return false;
		if ((overload & 1U) && !Options(message.header->file, sizeof(message.header->file), config, seen, overload, false)) return false;
		if ((overload & 2U) && !Options(message.header->sname, sizeof(message.header->sname), config, seen, overload, false)) return false;
		return (seen & 3U) == 3U && Unicast(config.server);
	}

	bool DHCPClientObject::ValidateLease(DHCPClientConfig& config) {
		if (!Unicast(config.address) || !config.has_netmask || !config.has_lease_time || !config.lease_time) return false;
		const uint32 mask = Read32(config.netmask.octet), inverse = ~mask;
		const uint32 address = Read32(config.address.octet);
		if (!mask || (inverse & (inverse + 1U)) ||
			(inverse > 1 && (!(address & inverse) || (address & inverse) == inverse))) return false;
		if (config.has_router && !config.router.isZero() && (!Unicast(config.router) ||
			config.router == config.address || ((Read32(config.router.octet) ^ address) & mask))) return false;
		return true;
	}

	bool DHCPClientObject::Send(DHCPMessageType type) {
		auto& r = *runtime_;
		uint8* buffer = r.packet;
		for0(i, NETWORK_DHCP_PACKET_CAPACITY) buffer[i] = 0;
		auto* header = reinterpret_cast<DHCPHeader*>(buffer);
		header->op = 1; header->htype = 1; header->hlen = EthernetAddressLength;
		DHCPWrite32(header->xid, xid_);
		const uint64 seconds = (r.now_ms - r.transaction_ms) / 1000ULL;
		EthernetWrite16(header->secs, uint16(seconds > 65535U ? 65535U : seconds));
		for0(i, EthernetAddressLength) header->chaddr[i] = r.mac.octet[i];
		DHCPWriteMagicCookie(header->cookie);
		const bool renewal = state_ == DHCPClientState::Renewing || state_ == DHCPClientState::Rebinding;
		const bool unicast = state_ == DHCPClientState::Renewing || type == DHCPMessageType::Release;
		const IPv4Address broadcast{{255, 255, 255, 255}};
		const IPv4Address empty{};
		const IPv4Address& source = renewal || type == DHCPMessageType::Release ? bound_.address : empty;
		const IPv4Address& target = unicast ? bound_.server : broadcast;
		if (!source.isZero()) IPv4WriteAddress(header->ciaddr, source);
		if (!unicast && !renewal) EthernetWrite16(header->flags, 0x8000U);
		uint8* option = DHCPAppendMessageType(buffer + DHCPOptionsOffset, type);
		if (type == DHCPMessageType::Decline) {
			option = DHCPAppendIPv4Option(option, DHCPOption::RequestedAddress, r.incoming.address);
			option = DHCPAppendIPv4Option(option, DHCPOption::ServerIdentifier, r.incoming.server);
		} else if (type == DHCPMessageType::Release) {
			option = DHCPAppendIPv4Option(option, DHCPOption::ServerIdentifier, bound_.server);
		} else if (type == DHCPMessageType::Request && !renewal) {
			option = DHCPAppendIPv4Option(option, DHCPOption::RequestedAddress, offer_.address);
			option = DHCPAppendIPv4Option(option, DHCPOption::ServerIdentifier, offer_.server);
		}
		if (type == DHCPMessageType::Discover || type == DHCPMessageType::Request) {
			const uint8 parameters[] = {1, 3, 6, 51, 58, 59};
			option = DHCPAppendOption(option, uint8(DHCPOption::ParameterRequestList), parameters, sizeof(parameters));
			uint8 maximum[2];
			EthernetWrite16(maximum, uint16(NETWORK_DHCP_PACKET_CAPACITY + IPv4MinHeaderLength + UDPHeaderLength));
			option = DHCPAppendOption(option, uint8(DHCPOption::MaximumMessageSize), maximum, sizeof(maximum));
		}
		*option++ = uint8(DHCPOption::End);
		stduint length = option - buffer;
		if (length < NETWORK_DHCP_MIN_PACKET_LENGTH) length = NETWORK_DHCP_MIN_PACKET_LENGTH;
		auto& local = r.payload.connection.local;
		auto& remote = r.payload.connection.remote;
		local.address.family = remote.address.family = NetworkAddressFamily::IPv4;
		local.address.length = remote.address.length = IPv4AddressLength;
		volatile uint8* local_bytes = local.address.octet;
		volatile uint8* remote_bytes = remote.address.octet;
		for0(i, IPv4AddressLength) { local_bytes[i] = source.octet[i]; remote_bytes[i] = target.octet[i]; }
		local.port = DHCPClientPort; remote.port = DHCPServerPort;
		r.payload.payload = buffer; r.payload.payload_length = length;
		const stdsint sent = r.transport->Send(r.payload);
		r.error = sent == stdsint(length) ? TransportError{} :
			(sent < 0 ? TransportError(sent) : TransportError::Failure);
		if (sent != stdsint(length)) return false;
		if (type == DHCPMessageType::Request && !r.request_sent) {
			r.request_ms = r.now_ms;
			r.request_sent = true;
		}
		return true;
	}

	bool DHCPClientObject::Release(uint64 now_ms) {
		if (!runtime_ || !runtime_->leased || now_ms < runtime_->now_ms) return false;
		runtime_->now_ms = now_ms;
		if (!Send(DHCPMessageType::Release)) return false;
		state_ = DHCPClientState::Releasing;
		runtime_->next_ms = now_ms + NETWORK_DHCP_RELEASE_WAIT_MS;
		return true;
	}

	void DHCPClientObject::CommitLease() {
		auto& r = *runtime_;
		bound_ = r.incoming;
		r.leased = true;
		state_ = DHCPClientState::Bound;
		r.infinite = bound_.lease_time == 0xFFFFFFFFU;
		// RFC 2131 section 4.4.5: wire seconds are widened before conversion; lease starts at REQUEST.
		const uint64 duration = uint64(bound_.lease_time) * 1000ULL;
		uint64 renewal = bound_.has_renewal_time ? uint64(bound_.renewal_time) * 1000ULL : duration / 2;
		uint64 rebind = bound_.has_rebinding_time ? uint64(bound_.rebinding_time) * 1000ULL : duration * 7 / 8;
		if (!renewal || renewal >= rebind || rebind >= duration) { renewal = duration / 2; rebind = duration * 7 / 8; }
		r.lease_ms = r.request_ms;
		r.renewal_ms = r.lease_ms + renewal;
		r.rebinding_ms = r.request_ms + rebind;
		r.expiry_ms = r.request_ms + duration;
		r.error = TransportError{};
		if (handler_config) handler_config(&bound_);
	}

	bool DHCPClientObject::Input(const IPv4PacketView& packet) {
		if (!runtime_ || !runtime_->running || !packet.header || !packet.header->ttl ||
			(EthernetRead16(packet.header->flags_fragment) & 0x3FFFU) || !Unicast(packet.source)) return false;
		if (state_ != DHCPClientState::Discovering && state_ != DHCPClientState::Requesting &&
			state_ != DHCPClientState::Renewing && state_ != DHCPClientState::Rebinding) return false;
		auto& r = *runtime_;
		auto& datagram = r.datagram;
		if (!ParseUDPDatagram(packet, datagram) || datagram.source_port != DHCPServerPort ||
			datagram.destination_port != DHCPClientPort || !ValidateUDPIPv4Checksum(packet, datagram) ||
			datagram.payload_length > NETWORK_DHCP_PACKET_CAPACITY) return false;
		if (datagram.payload_length < DHCPMinMessageLength) return false;
		r.message.header = reinterpret_cast<const DHCPHeader*>(datagram.payload);
		r.message.options = datagram.payload + DHCPOptionsOffset;
		r.message.options_length = datagram.payload_length - DHCPOptionsOffset;
		if (Read32(r.message.header->cookie) != DHCPMagicCookie) return false;
		const auto* header = r.message.header;
		if (header->op != 2 || header->htype != 1 || header->hlen != EthernetAddressLength ||
			Read32(header->xid) != xid_ || !xid_) return false;
		for0(i, EthernetAddressLength) if (header->chaddr[i] != r.mac.octet[i]) return false;
		if (!ReadOptions(r.message, r.incoming)) return false;
		auto& config = r.incoming;
		const IPv4Address broadcast{{255, 255, 255, 255}};
		const bool destination_matches = packet.destination == broadcast || packet.destination == config.address ||
			(r.leased && packet.destination == bound_.address);
		if (!destination_matches) return false;
		if (state_ == DHCPClientState::Discovering && config.message_type == DHCPMessageType::Offer) {
			if (!Unicast(config.address)) return false;
			offer_ = config;
			state_ = DHCPClientState::Requesting;
			r.attempts = 0; r.request_sent = false;
			r.retry_ms = NETWORK_DHCP_RETRY_INITIAL_MS; r.next_ms = r.now_ms;
			return true;
		}
		const bool selecting = state_ == DHCPClientState::Requesting;
		const bool renewing = state_ == DHCPClientState::Renewing;
		if (!selecting && !renewing && state_ != DHCPClientState::Rebinding) return false;
		if ((selecting && !(config.server == offer_.server)) || (renewing && !(config.server == bound_.server))) return false;
		if (config.message_type == DHCPMessageType::Nak) {
			Restart(NETWORK_DHCP_RESTART_DELAY_MS);
			state_ = DHCPClientState::Nak;
			return true;
		}
		if (config.message_type != DHCPMessageType::Ack || !r.request_sent) return false;
		const DHCPClientConfig& previous = selecting ? offer_ : bound_;
		if (!config.has_address && !selecting) { config.address = previous.address; config.has_address = true; }
		if (selecting && !(config.address == offer_.address)) return false;
		if (!config.has_netmask) { config.netmask = previous.netmask; config.has_netmask = previous.has_netmask; }
		if (!config.has_router) { config.router = previous.router; config.has_router = previous.has_router; }
		if (!config.has_dns) {
			config.dns = previous.dns; config.dns_count = previous.dns_count; config.has_dns = previous.has_dns;
			for0(i, config.dns_count) config.dns_servers[i] = previous.dns_servers[i];
		}
		if (!ValidateLease(config)) return false;
		if (r.leased && config.address == bound_.address) CommitLease();
		else {
			Withdraw();
			state_ = DHCPClientState::Checking;
			r.check_ms = r.now_ms; r.check_started = false;
		}
		return true;
	}

	void DHCPClientObject::ConfirmAddress(bool available) {
		if (!runtime_ || (!runtime_->leased && state_ != DHCPClientState::Checking)) return;
		auto& r = *runtime_;
		if (available && state_ != DHCPClientState::Checking) return;
		if (r.leased) r.incoming = bound_;
		if (!available) {
			Withdraw();
			Send(DHCPMessageType::Decline);
			state_ = DHCPClientState::Declining;
			++r.conflicts;
			const uint64 delay = r.conflicts >= NETWORK_DHCP_CONFLICT_LIMIT &&
				NETWORK_DHCP_CONFLICT_DELAY_MS > NETWORK_DHCP_DECLINE_DELAY_MS ?
				NETWORK_DHCP_CONFLICT_DELAY_MS : NETWORK_DHCP_DECLINE_DELAY_MS;
			r.next_ms = r.now_ms + delay;
			return;
		}
		if (r.incoming.lease_time != 0xFFFFFFFFU &&
			r.now_ms - r.request_ms >= uint64(r.incoming.lease_time) * 1000ULL) {
			Restart(NETWORK_DHCP_RESTART_DELAY_MS);
			return;
		}
		CommitLease();
	}

	bool DHCPClientObject::getNextDeadline(uint64& deadline_ms) const {
		if (!runtime_ || !runtime_->running) return false;
		const auto& r = *runtime_;
		if (state_ == DHCPClientState::Bound && r.infinite) return false;
		if (state_ == DHCPClientState::Checking) deadline_ms = r.check_started ? r.check_ms + NETWORK_DHCP_CHECK_TIMEOUT_MS : r.now_ms;
		else if (state_ == DHCPClientState::Bound) deadline_ms = r.renewal_ms;
		else deadline_ms = r.next_ms;
		if (r.leased && !r.infinite) {
			if (r.expiry_ms < deadline_ms) deadline_ms = r.expiry_ms;
			if (state_ == DHCPClientState::Renewing && r.rebinding_ms < deadline_ms) deadline_ms = r.rebinding_ms;
		}
		return true;
	}

	void DHCPClientObject::getLeaseTiming(uint64 now_ms, uint32& age, uint32& renewal, uint32& rebinding) const {
		age = renewal = rebinding = 0;
		if (!runtime_ || !runtime_->leased) return;
		const auto& r = *runtime_;
		const uint64 elapsed = now_ms > r.lease_ms ? (now_ms - r.lease_ms) / 1000ULL : 0;
		age = elapsed > 0xFFFFFFFFULL ? 0xFFFFFFFFU : uint32(elapsed);
		renewal = r.infinite ? 0xFFFFFFFFU : uint32((r.renewal_ms - r.lease_ms) / 1000ULL);
		rebinding = r.infinite ? 0xFFFFFFFFU : uint32((r.rebinding_ms - r.lease_ms) / 1000ULL);
	}

	void DHCPClientObject::Poll(uint64 now_ms) {
		if (!runtime_ || !runtime_->running) return;
		auto& r = *runtime_;
		if (now_ms < r.now_ms) { r.error = TransportError::InvalidArgument; return; }
		r.now_ms = now_ms;
		if (state_ == DHCPClientState::Releasing) {
			if (now_ms >= r.next_ms || (!r.infinite && now_ms >= r.expiry_ms)) Stop();
			return;
		}
		if (r.leased && !r.infinite && now_ms >= r.expiry_ms) { Restart(0); return; }
		if (state_ == DHCPClientState::Checking) {
			if (now_ms - r.check_ms >= NETWORK_DHCP_CHECK_TIMEOUT_MS) { r.error = TransportError::TimedOut; Restart(0); }
			else if (!r.check_started && handler_check) r.check_started = handler_check(r.incoming.address);
			return;
		}
		if (state_ == DHCPClientState::Bound) {
			if (r.infinite || now_ms < r.renewal_ms) return;
			BeginTransaction(DHCPClientState::Renewing);
		}
		if (state_ == DHCPClientState::Renewing && now_ms >= r.rebinding_ms) {
			state_ = DHCPClientState::Rebinding; r.next_ms = now_ms;
		}
		if (now_ms < r.next_ms) return;
		if (state_ == DHCPClientState::Failed || state_ == DHCPClientState::Nak || state_ == DHCPClientState::Declining)
			BeginTransaction(DHCPClientState::Discovering);
		const bool renewing = state_ == DHCPClientState::Renewing || state_ == DHCPClientState::Rebinding;
		if (!renewing && r.attempts >= NETWORK_DHCP_RETRY_LIMIT) { r.error = TransportError::TimedOut; Restart(NETWORK_DHCP_RESTART_DELAY_MS); return; }
		if (state_ != DHCPClientState::Discovering && state_ != DHCPClientState::Requesting && !renewing) return;
		Send(state_ == DHCPClientState::Discovering ? DHCPMessageType::Discover : DHCPMessageType::Request);
		++r.attempts;
		uint64 delay = r.retry_ms;
		if (renewing) {
			const uint64 remaining = (state_ == DHCPClientState::Renewing ? r.rebinding_ms : r.expiry_ms) - now_ms;
			delay = remaining / 2;
			if (delay < NETWORK_DHCP_RENEW_RETRY_MIN_MS) delay = NETWORK_DHCP_RENEW_RETRY_MIN_MS;
		} else {
			const uint64 jitter = Random(r.random) % (NETWORK_DHCP_RETRY_JITTER_MS + 1ULL);
			delay = (Random(r.random) & 1U) ? delay + jitter : (delay > jitter ? delay - jitter : 1);
			r.retry_ms = r.retry_ms > NETWORK_DHCP_RETRY_MAX_MS / 2 ? NETWORK_DHCP_RETRY_MAX_MS : r.retry_ms * 2;
		}
		r.next_ms = now_ms + delay;
	}
}
}
