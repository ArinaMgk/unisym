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

#ifndef _INCPP_System_NETWORK_LAYER_APPLICATION_DHCP
#define _INCPP_System_NETWORK_LAYER_APPLICATION_DHCP

#include "../Application.hpp"
#include "../Link/Ethernet.hpp"
#include "../Network/IPv4.hpp"
#include "../Transport/UDP.hpp"

#ifndef NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT
#define NETWORK_DHCP_BUFFER_ALIGNMENT_SHIFT 5U
#endif
#ifndef NETWORK_DHCP_PACKET_CAPACITY
#define NETWORK_DHCP_PACKET_CAPACITY 576U
#endif
#ifndef NETWORK_DHCP_MIN_PACKET_LENGTH
#define NETWORK_DHCP_MIN_PACKET_LENGTH 300U
#endif
#ifndef NETWORK_DHCP_RETRY_INITIAL_MS
#define NETWORK_DHCP_RETRY_INITIAL_MS 4000ULL
#endif
#ifndef NETWORK_DHCP_RETRY_MAX_MS
#define NETWORK_DHCP_RETRY_MAX_MS 64000ULL
#endif
#ifndef NETWORK_DHCP_RETRY_JITTER_MS
#define NETWORK_DHCP_RETRY_JITTER_MS 1000ULL
#endif
#ifndef NETWORK_DHCP_RETRY_LIMIT
#define NETWORK_DHCP_RETRY_LIMIT 4U
#endif
#ifndef NETWORK_DHCP_RESTART_DELAY_MS
#define NETWORK_DHCP_RESTART_DELAY_MS 60000ULL
#endif
#ifndef NETWORK_DHCP_DECLINE_DELAY_MS
#define NETWORK_DHCP_DECLINE_DELAY_MS 10000ULL
#endif
#ifndef NETWORK_DHCP_CONFLICT_LIMIT
#define NETWORK_DHCP_CONFLICT_LIMIT 10U
#endif
#ifndef NETWORK_DHCP_CONFLICT_DELAY_MS
#define NETWORK_DHCP_CONFLICT_DELAY_MS 60000ULL
#endif
#ifndef NETWORK_DHCP_CHECK_TIMEOUT_MS
#define NETWORK_DHCP_CHECK_TIMEOUT_MS 10000ULL
#endif
#ifndef NETWORK_DHCP_RENEW_RETRY_MIN_MS
#define NETWORK_DHCP_RENEW_RETRY_MIN_MS 60000ULL
#endif
#ifndef NETWORK_DHCP_RELEASE_WAIT_MS
#define NETWORK_DHCP_RELEASE_WAIT_MS 5000ULL
#endif

namespace uni {
namespace Network {

	constexpr uint16 DHCPServerPort = 67;
	constexpr uint16 DHCPClientPort = 68;
	constexpr stduint DHCPFixedHeaderLength = 236;
	constexpr stduint DHCPMagicCookieOffset = 236;
	constexpr stduint DHCPOptionsOffset = 240;
	constexpr stduint DHCPMinMessageLength = 240;
	constexpr stduint DHCPDiscoverMinLength = 244;
	constexpr stduint DHCPRequestMinLength = 256;
	constexpr stduint DHCPReleaseMinLength = 250;
	constexpr uint32 DHCPMagicCookie = 0x63825363u;

	enum class DHCPMessageType : uint8 {
		Discover = 1,
		Offer = 2,
		Request = 3,
		Decline = 4,
		Ack = 5,
		Nak = 6,
		Release = 7,
		Inform = 8,
	};

	enum class DHCPOption : uint8 {
		Pad = 0,
		SubnetMask = 1,
		Router = 3,
		DomainNameServer = 6,
		RequestedAddress = 50,
		LeaseTime = 51,
		OptionOverload = 52,
		MessageType = 53,
		ServerIdentifier = 54,
		ParameterRequestList = 55,
		MaximumMessageSize = 57,
		RenewalTime = 58,
		RebindingTime = 59,
		End = 255,
	};

	_PACKED(struct) DHCPHeader {
		uint8 op;
		uint8 htype;
		uint8 hlen;
		uint8 hops;
		uint8 xid[4];
		uint8 secs[2];
		uint8 flags[2];
		uint8 ciaddr[IPv4AddressLength];
		uint8 yiaddr[IPv4AddressLength];
		uint8 siaddr[IPv4AddressLength];
		uint8 giaddr[IPv4AddressLength];
		uint8 chaddr[16];
		uint8 sname[64];
		uint8 file[128];
		uint8 cookie[4];
	};

	struct DHCPOptionView {
		uint8 code;
		const uint8* data;
		stduint length;
	};

	struct DHCPMessageView {
		const DHCPHeader* header;
		const uint8* options;
		stduint options_length;
		uint32 xid;
		IPv4Address client_address;
		IPv4Address your_address;
		IPv4Address server_address;
		IPv4Address relay_address;
	};

	struct DHCPClientConfig {
		static constexpr stduint DNSAddressCapacity = 4;

		IPv4Address address;
		IPv4Address netmask;
		IPv4Address router;
		IPv4Address server;
		IPv4Address dns;
		IPv4Address dns_servers[DNSAddressCapacity];
		stduint dns_count;
		uint32 lease_time;
		uint32 renewal_time;
		uint32 rebinding_time;
		DHCPMessageType message_type;
		bool has_address;
		bool has_netmask;
		bool has_router;
		bool has_server;
		bool has_dns;
		bool has_lease_time;
		bool has_renewal_time;
		bool has_rebinding_time;
	};

	enum class DHCPClientState : uint8 {
		Init,
		Discovering,
		Offered,
		Requesting,
		Bound,
		Nak,
		Checking,
		Renewing,
		Rebinding,
		Declining,
		Releasing,
		Failed,
	};

	inline void DHCPWrite32(uint8* data, uint32 value) {
		data[0] = uint8(value >> 24);
		data[1] = uint8(value >> 16);
		data[2] = uint8(value >> 8);
		data[3] = uint8(value);
	}

	inline uint32 DHCPRead32(const uint8* data) {
		return (uint32(data[0]) << 24) | (uint32(data[1]) << 16) |
			(uint32(data[2]) << 8) | uint32(data[3]);
	}

	inline void DHCPWriteMagicCookie(uint8* data) {
		DHCPWrite32(data, DHCPMagicCookie);
	}

	inline bool DHCPHasMagicCookie(const uint8* data) {
		return data && DHCPRead32(data) == DHCPMagicCookie;
	}

	inline bool ParseDHCPMessage(const uint8* payload, stduint length, DHCPMessageView& message) {
		if (!payload || length < DHCPMinMessageLength) return false;
		const auto* header = reinterpret_cast<const DHCPHeader*>(payload);
		if (!DHCPHasMagicCookie(header->cookie)) return false;
		message.header = header;
		message.options = payload + DHCPOptionsOffset;
		message.options_length = length - DHCPOptionsOffset;
		message.xid = DHCPRead32(header->xid);
		IPv4CopyAddress(message.client_address, header->ciaddr);
		IPv4CopyAddress(message.your_address, header->yiaddr);
		IPv4CopyAddress(message.server_address, header->siaddr);
		IPv4CopyAddress(message.relay_address, header->giaddr);
		return true;
	}

	inline bool DHCPFindOption(const DHCPMessageView& message, DHCPOption option, DHCPOptionView& view) {
		stduint index = 0;
		while (index < message.options_length) {
			const uint8 code = message.options[index++];
			if (code == uint8(DHCPOption::Pad)) continue;
			if (code == uint8(DHCPOption::End)) break;
			if (index >= message.options_length) break;
			const uint8 length = message.options[index++];
			if (index + length > message.options_length) break;
			if (code == uint8(option)) {
				view.code = code;
				view.data = message.options + index;
				view.length = length;
				return true;
			}
			index += length;
		}
		return false;
	}

	inline bool DHCPReadMessageType(const DHCPMessageView& message, DHCPMessageType& type) {
		DHCPOptionView option{};
		if (!DHCPFindOption(message, DHCPOption::MessageType, option) || option.length != 1) return false;
		type = DHCPMessageType(option.data[0]);
		return true;
	}

	inline bool DHCPReadIPv4Option(const DHCPMessageView& message, DHCPOption option, IPv4Address& address) {
		DHCPOptionView view{};
		if (!DHCPFindOption(message, option, view) || view.length < IPv4AddressLength) return false;
		IPv4CopyAddress(address, view.data);
		return true;
	}

	inline stduint DHCPReadIPv4ListOption(const DHCPMessageView& message, DHCPOption option,
		IPv4Address* addresses, stduint capacity) {
		if (!addresses || !capacity) return 0;
		DHCPOptionView view{};
		if (!DHCPFindOption(message, option, view) || view.length < IPv4AddressLength) return 0;
		stduint count = view.length / IPv4AddressLength;
		if (count > capacity) count = capacity;
		for0(i, count) IPv4CopyAddress(addresses[i], view.data + i * IPv4AddressLength);
		return count;
	}

	inline bool DHCPReadU32Option(const DHCPMessageView& message, DHCPOption option, uint32& value) {
		DHCPOptionView view{};
		if (!DHCPFindOption(message, option, view) || view.length != 4) return false;
		value = DHCPRead32(view.data);
		return true;
	}

	inline bool DHCPReadClientConfig(const DHCPMessageView& message, DHCPClientConfig& config) {
		config = {};
		config.address = message.your_address;
		config.has_address = !config.address.isZero();
		if (!DHCPReadMessageType(message, config.message_type)) return false;
		config.has_netmask = DHCPReadIPv4Option(message, DHCPOption::SubnetMask, config.netmask);
		config.has_router = DHCPReadIPv4Option(message, DHCPOption::Router, config.router);
		config.has_server = DHCPReadIPv4Option(message, DHCPOption::ServerIdentifier, config.server);
		config.dns_count = DHCPReadIPv4ListOption(message, DHCPOption::DomainNameServer,
			config.dns_servers, DHCPClientConfig::DNSAddressCapacity);
		config.has_dns = config.dns_count != 0;
		if (config.has_dns) config.dns = config.dns_servers[0];
		config.has_lease_time = DHCPReadU32Option(message, DHCPOption::LeaseTime, config.lease_time);
		config.has_renewal_time = DHCPReadU32Option(message, DHCPOption::RenewalTime, config.renewal_time);
		config.has_rebinding_time = DHCPReadU32Option(message, DHCPOption::RebindingTime, config.rebinding_time);
		return true;
	}

	inline uint8* DHCPAppendOption(uint8* cursor, uint8 code, const void* data, uint8 length) {
		*cursor++ = code;
		*cursor++ = length;
		const auto* bytes = reinterpret_cast<const uint8*>(data);
		for0(i, length) *cursor++ = bytes[i];
		return cursor;
	}

	inline uint8* DHCPAppendMessageType(uint8* cursor, DHCPMessageType type) {
		const uint8 value = uint8(type);
		return DHCPAppendOption(cursor, uint8(DHCPOption::MessageType), &value, 1);
	}

	inline uint8* DHCPAppendIPv4Option(uint8* cursor, DHCPOption option, const IPv4Address& address) {
		return DHCPAppendOption(cursor, uint8(option), address.octet, IPv4AddressLength);
	}

	inline stduint BuildDHCPDiscover(uint8* buffer, stduint capacity, const MacAddress& mac, uint32 xid) {
		if (!buffer || capacity < DHCPDiscoverMinLength || mac.isZero()) return 0;
		for0(i, capacity) buffer[i] = 0;
		auto* header = reinterpret_cast<DHCPHeader*>(buffer);
		header->op = 1;
		header->htype = 1;
		header->hlen = EthernetAddressLength;
		DHCPWrite32(header->xid, xid);
		EthernetWrite16(header->flags, 0x8000u);
		for0(i, EthernetAddressLength) header->chaddr[i] = mac.octet[i];
		DHCPWriteMagicCookie(header->cookie);
		auto* option = buffer + DHCPOptionsOffset;
		option = DHCPAppendMessageType(option, DHCPMessageType::Discover);
		*option++ = uint8(DHCPOption::End);
		return stduint(option - buffer);
	}

	inline stduint BuildDHCPRequest(uint8* buffer, stduint capacity, const MacAddress& mac,
		uint32 xid, const IPv4Address& requested_address, const IPv4Address& server_identifier) {
		if (!buffer || capacity < DHCPRequestMinLength || mac.isZero() ||
			requested_address.isZero() || server_identifier.isZero()) return 0;
		for0(i, capacity) buffer[i] = 0;
		auto* header = reinterpret_cast<DHCPHeader*>(buffer);
		header->op = 1;
		header->htype = 1;
		header->hlen = EthernetAddressLength;
		DHCPWrite32(header->xid, xid);
		EthernetWrite16(header->flags, 0x8000u);
		for0(i, EthernetAddressLength) header->chaddr[i] = mac.octet[i];
		DHCPWriteMagicCookie(header->cookie);
		auto* option = buffer + DHCPOptionsOffset;
		option = DHCPAppendMessageType(option, DHCPMessageType::Request);
		option = DHCPAppendIPv4Option(option, DHCPOption::RequestedAddress, requested_address);
		option = DHCPAppendIPv4Option(option, DHCPOption::ServerIdentifier, server_identifier);
		*option++ = uint8(DHCPOption::End);
		return stduint(option - buffer);
	}

	inline stduint BuildDHCPRelease(uint8* buffer, stduint capacity, const MacAddress& mac,
		uint32 xid, const IPv4Address& client_address, const IPv4Address& server_identifier) {
		if (!buffer || capacity < DHCPReleaseMinLength || mac.isZero() ||
			client_address.isZero() || server_identifier.isZero()) return 0;
		for0(i, capacity) buffer[i] = 0;
		auto* header = reinterpret_cast<DHCPHeader*>(buffer);
		header->op = 1;
		header->htype = 1;
		header->hlen = EthernetAddressLength;
		DHCPWrite32(header->xid, xid);
		IPv4WriteAddress(header->ciaddr, client_address);
		for0(i, EthernetAddressLength) header->chaddr[i] = mac.octet[i];
		DHCPWriteMagicCookie(header->cookie);
		auto* option = buffer + DHCPOptionsOffset;
		option = DHCPAppendMessageType(option, DHCPMessageType::Release);
		option = DHCPAppendIPv4Option(option, DHCPOption::ServerIdentifier, server_identifier);
		*option++ = uint8(DHCPOption::End);
		return stduint(option - buffer);
	}

	// RFC 2131/2132 client; the owner serializes Input, Poll and callbacks in one execution context.
	class DHCPClientObject {
		struct Runtime {
			trait::Malloc* allocator;
			TransportInterface* transport;
			MacAddress mac;
			uint8* packet;
			DHCPClientConfig incoming;
			DHCPMessageView message;
			UDPDatagramView datagram;
			TransportPayloadContext payload;
			uint64 now_ms, transaction_ms, request_ms, next_ms, retry_ms;
			uint64 lease_ms, renewal_ms, rebinding_ms, expiry_ms, check_ms;
			uint32 random, attempts, conflicts;
			TransportError error;
			bool running, leased, request_sent, check_started, infinite;
		};
	public:
		// A null configuration withdraws the lease; a non-null view is borrowed until the next call.
		void (*handler_config)(const DHCPClientConfig*) = nullptr;
		// Start asynchronous ARP checking; call ConfirmAddress after probes complete or a conflict arrives.
		bool (*handler_check)(const IPv4Address&) = nullptr;
		~DHCPClientObject() { if (runtime_) runtime_->allocator->deallocate(runtime_); }
		DHCPClientObject(const DHCPClientObject&) = delete;
		DHCPClientObject& operator=(const DHCPClientObject&) = delete;

		// Borrow a UDP transport bound to port 68; allocate aligned protocol scratch storage on the heap.
		bool Initialize(TransportInterface& transport, trait::Malloc& allocator, const MacAddress& mac);
		// Start acquisition with a nonzero transaction ID; now_ms is monotonic time in milliseconds (1 ms).
		bool Start(uint32 xid, uint64 now_ms);
		// Withdraw the lease and stop processing; the allocated runtime remains reusable.
		void Stop();
		// Queue a best-effort RELEASE; continue Poll during NETWORK_DHCP_RELEASE_WAIT_MS before withdrawal.
		bool Release(uint64 now_ms);
		// Feed a checksum-validated IPv4 view, including pre-address replies; UDP and BOOTP are checked here.
		bool Input(const IPv4PacketView& packet);
		// Call regularly even without packets; now_ms has the same monotonic 1 ms unit as Start.
		void Poll(uint64 now_ms);
		// Report the probe result, or a conflict on an active lease; false sends DECLINE before restarting.
		void ConfirmAddress(bool available);
		// Absolute monotonic milliseconds; false means no protocol timer is armed.
		bool getNextDeadline(uint64& deadline_ms) const;
		// Report effective lease timings in seconds, including server overrides; infinite leases return 0xffffffff.
		void getLeaseTiming(uint64 now_ms, uint32& age, uint32& renewal, uint32& rebinding) const;
		stduint getRetryCount() const { return runtime_ ? runtime_->attempts : 0; }
		TransportError getError() const { return runtime_ ? runtime_->error : TransportError::NotReady; }

		DHCPClientObject() {
			Reset();
		}

		void Reset() {
			if (runtime_) {
				const bool active = runtime_->leased;
				runtime_->running = false; runtime_->leased = false;
				runtime_->attempts = 0;
				if (active && handler_config) handler_config(nullptr);
			}
			xid_ = 0;
			state_ = DHCPClientState::Init;
			offer_ = {};
			bound_ = {};
		}

		void Begin(uint32 xid) {
			Reset();
			xid_ = xid;
			state_ = DHCPClientState::Discovering;
			offer_ = {};
			bound_ = {};
		}

		DHCPClientState getState() const {
			return state_;
		}

		uint32 getTransactionId() const {
			return xid_;
		}

		const DHCPClientConfig& getOffer() const {
			return offer_;
		}

		const DHCPClientConfig& getBoundConfig() const {
			return bound_;
		}

		bool hasOffer() const {
			return state_ == DHCPClientState::Offered || state_ == DHCPClientState::Requesting ||
				state_ == DHCPClientState::Bound;
		}

		bool isBound() const {
			return runtime_ ? runtime_->leased : state_ == DHCPClientState::Bound;
		}

		stduint BuildDiscover(uint8* buffer, stduint capacity, const MacAddress& mac) const {
			if (!xid_) return 0;
			return BuildDHCPDiscover(buffer, capacity, mac, xid_);
		}

		stduint BuildRequest(uint8* buffer, stduint capacity, const MacAddress& mac) {
			if (!hasOffer() || !offer_.has_address || !offer_.has_server) return 0;
			const stduint length = BuildDHCPRequest(buffer, capacity, mac,
				xid_, offer_.address, offer_.server);
			if (length) state_ = DHCPClientState::Requesting;
			return length;
		}

		stduint BuildRelease(uint8* buffer, stduint capacity, const MacAddress& mac) const {
			if (!isBound() || !bound_.has_address || !bound_.has_server) return 0;
			return BuildDHCPRelease(buffer, capacity, mac, xid_, bound_.address, bound_.server);
		}

		bool AcceptMessage(const uint8* payload, stduint length, DHCPClientConfig& config) {
			DHCPMessageView message{};
			if (!ParseDHCPMessage(payload, length, message)) return false;
			if (xid_ && message.xid != xid_) return false;
			if (!DHCPReadClientConfig(message, config)) return false;
			switch (config.message_type) {
			case DHCPMessageType::Offer:
				offer_ = config;
				state_ = DHCPClientState::Offered;
				return true;
			case DHCPMessageType::Ack:
				bound_ = config;
				state_ = DHCPClientState::Bound;
				return true;
			case DHCPMessageType::Nak:
				state_ = DHCPClientState::Nak;
				return true;
			default:
				return true;
			}
		}

	private:
		Runtime* runtime_ = nullptr;
		bool Send(DHCPMessageType type);
		void Restart(uint64 delay_ms);
		void Withdraw();
		void BeginTransaction(DHCPClientState state);
		bool ReadOptions(const DHCPMessageView& message, DHCPClientConfig& config);
		bool ValidateLease(DHCPClientConfig& config);
		void CommitLease();
	protected:
		uint32 xid_;
		DHCPClientState state_;
		DHCPClientConfig offer_;
		DHCPClientConfig bound_;
	};

}
}

#endif
