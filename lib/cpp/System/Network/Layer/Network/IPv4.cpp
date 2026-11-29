// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Network] IPv4
// Codifiers: @AringMgk
// Attribute: <ArnCovenant> Any-Architect <Environment> <Reference/Dependence>
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../../inc/cpp/System/Network/Layer/Network/IPv4.hpp"

namespace uni {
namespace Network {
namespace {
	// Address fields inside protocol metadata can be byte-aligned.
	void CopyBytes(void* destination, const void* source, stduint bytes) {
		auto* output = (volatile uint8*)destination;
		const auto* input = (const volatile uint8*)source;
		for0(i, bytes) output[i] = input[i];
	}
	void ClearBytes(void* destination, stduint bytes) {
		auto* output = (volatile uint8*)destination;
		for0(i, bytes) output[i] = 0;
	}
	bool SameMAC(const MacAddress& a, const MacAddress& b) {
		for0(i, EthernetAddressLength) if (a.octet[i] != b.octet[i]) return false;
		return true;
	}
	bool LimitedBroadcast(const IPv4Address& address) {
		for0(i, IPv4AddressLength) if (address.octet[i] != 0xFFu) return false;
		return true;
	}
	bool SameSubnet(const IPv4Address& a, const IPv4Address& b, const IPv4Address& mask) {
		for0(i, IPv4AddressLength) if ((a.octet[i] & mask.octet[i]) != (b.octet[i] & mask.octet[i])) return false;
		return true;
	}
	uint32 AddressBits(const IPv4Address& address) {
		return (uint32(address.octet[0]) << 24) | (uint32(address.octet[1]) << 16) |
			(uint32(address.octet[2]) << 8) | address.octet[3];
	}
}

	bool IPv4Object::ReadMilliseconds(uint64& milliseconds) const {
		if (!handler_milliseconds) return false;
		milliseconds = handler_milliseconds();
		return !ready_ || milliseconds >= now_ms_;
	}

	bool IPv4Object::ValidateConfig(const NetworkConfigSnapshot& config) const {
		const uint32 mask = AddressBits(config.ipv4.netmask);
		const uint32 inverse = ~mask;
		if (inverse & (inverse + 1U)) return false;
		if (config.ipv4.dns_count > NetworkConfigDNSServerCapacity) return false;
		if (!config.ipv4.address.isZero() && config.ipv4.address.octet[0] >= 224) return false;
		if (!config.default_route.isDefault() || config.default_route.interface_index != config.interface_index)
			return false;
		if (!(config.ipv4.gateway == config.default_route.gateway)) return false;
		if (!config.ipv4.gateway.isZero() && (config.ipv4.gateway.octet[0] >= 224 ||
			config.ipv4.gateway == config.ipv4.address ||
			!SameSubnet(config.ipv4.address, config.ipv4.gateway, config.ipv4.netmask))) return false;
		return !config.default_route.up || !config.ipv4.gateway.isZero();
	}

	bool IPv4Object::Initialize(LinkDevice& device, const NetworkConfigSnapshot& config,
		trait::Malloc& allocator, stduint neighbors, stduint pending) {
		static_assert(NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT >= 5 &&
			NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT < sizeof(stduint) * 8, "IPv4 buffers require at least 32-byte alignment");
		static_assert(NETWORK_IPV4_PENDING_TIMEOUT_MS && NETWORK_ARP_PROBE_INTERVAL_MS &&
			NETWORK_ARP_PROBE_LIMIT && NETWORK_IPV4_TX_RETRY_MS && NETWORK_IPV4_POLL_BUDGET &&
			NETWORK_IPV4_LINK_POLL_MS, "Network scheduling parameters must be nonzero");
		if (processing_ || !handler_milliseconds || !ValidateConfig(config) ||
			device.getMedium() != LinkMedium::Ethernet || device.getMtu() <= IPv4MinHeaderLength ||
			device.getMtu() > 65535U || !pending ||
			pending > ~stduint(0) / sizeof(PendingPacket)) return false;
		const stduint alignment = stduint(1) << NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT;
		const stduint payload_capacity = device.getMtu() - IPv4MinHeaderLength;
		if (payload_capacity > ~stduint(0) - (alignment - 1) ||
			device.getMtu() > ~stduint(0) - EthernetHeaderLength - (alignment - 1)) return false;
		const stduint stride = ceilAlign(alignment, payload_capacity);
		const stduint transmit_capacity = ceilAlign(alignment, EthernetHeaderLength + device.getMtu());
		if (pending > ~stduint(0) / stride) return false;
		Reset();
		allocator_ = &allocator;
		device_ = &device;
		CopyBytes(&config_, &config, sizeof(config_));
		mtu_ = device.getMtu();
		stride_ = stride;
		transmit_capacity_ = transmit_capacity;
		pending_ = (PendingPacket*)allocator.allocate(pending * sizeof(PendingPacket), NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT);
		payloads_ = (uint8*)allocator.allocate(pending * stride, NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT);
		transmit_ = (uint8*)allocator.allocate(transmit_capacity, NETWORK_IPV4_BUFFER_ALIGNMENT_SHIFT);
		if (!pending_ || !payloads_ || !transmit_ || !neighbors_.Initialize(allocator, neighbors)) {
			Reset();
			return false;
		}
		pending_capacity_ = pending;
		ClearBytes(pending_, pending * sizeof(PendingPacket));
		now_ms_ = handler_milliseconds();
		link_state_ = device.getLinkState();
		ready_ = true;
		return true;
	}

	void IPv4Object::FailPending(NetworkError error) {
		for0(i, pending_capacity_) if (pending_[i].state == PendingState::Waiting) {
			if (error == NetworkError::LinkDown && pending_[i].local) continue;
			pending_[i].error = error;
			pending_[i].state = PendingState::Failed;
		}
	}

	void IPv4Object::Notify() {
		for0(i, pending_capacity_) {
			auto& entry = pending_[i];
			const auto state = entry.state;
			if (state != PendingState::Sent && state != PendingState::Failed) continue;
			entry.state = PendingState::Notifying;
			if (state == PendingState::Sent) {
				if (handler_transmit) handler_transmit(entry.packet, entry.accepted_ms);
			} else if (handler_error) handler_error(entry.packet, entry.error);
			ClearBytes(&entry, sizeof(entry));
		}
	}

	void IPv4Object::Reset() {
		if (processing_) return;
		ready_ = false;
		processing_ = true;
		FailPending(NetworkError::Cancelled);
		Notify();
		neighbors_.Reset();
		if (allocator_) {
			if (pending_) allocator_->deallocate(pending_);
			if (payloads_) allocator_->deallocate(payloads_);
			if (transmit_) allocator_->deallocate(transmit_);
		}
		pending_ = nullptr; payloads_ = transmit_ = nullptr;
		allocator_ = nullptr; device_ = nullptr;
		pending_capacity_ = stride_ = transmit_capacity_ = mtu_ = 0;
		order_ = now_ms_ = 0;
		processing_ = false;
	}

	NetworkAddress IPv4Object::getAddress() const { return NetworkAddressIPv4(config_.ipv4.address); }
	stduint IPv4Object::getPayloadMtu() const {
		if (!device_) return 0;
		const stduint mtu = device_->getMtu() < mtu_ ? device_->getMtu() : mtu_;
		return mtu > IPv4MinHeaderLength ? mtu - IPv4MinHeaderLength : 0;
	}

	bool IPv4Object::ResolveRoute(const IPv4Address& target, IPv4Route& route) const {
		route = {};
		if (!ready_ || target.isZero()) return false;
		CopyBytes(&route.source, &config_.ipv4.address, sizeof(route.source));
		CopyBytes(&route.next_hop, &target, sizeof(target));
		if (target == config_.ipv4.address || target.octet[0] == 127) {
			route.local = true;
			if (target.octet[0] == 127) route.source = {{127, 0, 0, 1}};
			return true;
		}
		const uint32 mask = AddressBits(config_.ipv4.netmask);
		const bool subnet_broadcast = !config_.ipv4.address.isZero() && mask && mask < 0xFFFFFFFEU &&
			AddressBits(target) == (AddressBits(config_.ipv4.address) | ~mask);
		if (LimitedBroadcast(target) || subnet_broadcast) { route.broadcast = true; return true; }
		if (target.octet[0] >= 224 || config_.ipv4.address.isZero()) return false;
		if (SameSubnet(target, config_.ipv4.address, config_.ipv4.netmask)) return true;
		if (!config_.default_route.up || config_.ipv4.gateway.isZero()) return false;
		CopyBytes(&route.next_hop, &config_.ipv4.gateway, sizeof(route.next_hop));
		route.gateway = true;
		return true;
	}

	stdsint IPv4Object::SendPacket(const NetworkPacketContext& packet) {
		if (!ready_) return stdsint(NetworkError::NotReady);
		uint64 now = 0;
		if (!ReadMilliseconds(now)) return stdsint(NetworkError::NotReady);
		now_ms_ = now;
		IPv4Address source{}, target{};
		if ((!packet.payload && packet.payload_length) || !packet.ttl ||
			!NetworkReadIPv4Address(packet.source, source) ||
			!NetworkReadIPv4Address(packet.destination, target)) return stdsint(NetworkError::InvalidArgument);
		if (packet.payload_length > getPayloadMtu() ||
			packet.payload_length > 65535U - IPv4MinHeaderLength) return stdsint(NetworkError::PacketTooLarge);
		IPv4Route route{};
		if (!ResolveRoute(target, route)) return stdsint(NetworkError::NoRoute);
		// RFC 1122 3.2.1.3 permits the zero source while acquiring an address.
		if (!(source == route.source) && !(route.local && target.octet[0] == 127 && source.octet[0] == 127) &&
			!(source.isZero() && LimitedBroadcast(target)))
			return stdsint(NetworkError::InvalidArgument);
		if (!route.local && device_->getLinkState() != LinkState::Up) return stdsint(NetworkError::LinkDown);
		PendingPacket* slot = nullptr;
		for0(i, pending_capacity_) {
			if (packet.request_id && pending_[i].state != PendingState::Empty &&
				pending_[i].packet.request_id == packet.request_id) return stdsint(NetworkError::InvalidArgument);
			if (!slot && pending_[i].state == PendingState::Empty) slot = pending_ + i;
		}
		if (!slot) return 0;
		const stduint index = stduint(slot - pending_);
		CopyBytes(&slot->packet, &packet, sizeof(packet));
		auto* output = payloads_ + index * stride_;
		CopyBytes(output, packet.payload, packet.payload_length);
		slot->packet.payload = output;
		CopyBytes(&slot->next_hop, &route.next_hop, sizeof(route.next_hop));
		slot->queued_ms = now;
		slot->order = order_++;
		slot->retry_ms = now;
		slot->local = route.local;
		slot->broadcast = route.broadcast;
		slot->state = PendingState::Waiting;
		if (!route.local && !route.broadcast) (void)neighbors_.Resolve(route.next_hop, now);
		return stdsint(IPv4MinHeaderLength + packet.payload_length);
	}

	stdsint IPv4Object::SendFrame(PendingPacket& pending, const MacAddress& hardware) {
		const auto& packet = pending.packet;
		auto* ethernet = (EthernetHeader*)transmit_;
		const auto local = device_->getAddress();
		EthernetWriteAddress(ethernet->destination, hardware);
		EthernetWriteAddress(ethernet->source, local);
		EthernetWrite16(ethernet->type, uint16(EthernetType::IPv4));
		IPv4Address source{}, destination{};
		if (!NetworkReadIPv4Address(packet.source, source) ||
			!NetworkReadIPv4Address(packet.destination, destination)) return -1;
		const stduint ip_length = IPv4MinHeaderLength + packet.payload_length;
		const stduint frame_length = EthernetHeaderLength + ip_length;
		if (frame_length > transmit_capacity_ || ip_length > device_->getMtu()) return -1;
		BuildIPv4Header(*(IPv4Header*)(transmit_ + EthernetHeaderLength), source, destination,
			packet.protocol, uint16(ip_length), packet.identification, packet.ttl);
		CopyBytes(transmit_ + EthernetHeaderLength + IPv4MinHeaderLength, packet.payload, packet.payload_length);
		if (pending.local) {
			return handler_input ? stdsint(frame_length) : -1;
		}
		return device_->Send({transmit_, frame_length});
	}

	void IPv4Object::ProcessNeighbors(uint64 now_ms) {
		neighbors_.Poll(now_ms);
		stduint budget = NETWORK_IPV4_POLL_BUDGET;
		for0(i, neighbors_.getCapacity()) {
			auto* entry = neighbors_.getEntry(i);
			if (!entry->valid || (entry->state != ArpNeighborState::Incomplete &&
				entry->state != ArpNeighborState::Probe) || now_ms < entry->next_request_ms) continue;
			if (entry->request_count >= NETWORK_ARP_PROBE_LIMIT) {
				entry->state = ArpNeighborState::Failed;
				entry->updated_ms = now_ms;
				continue;
			}
			if (!budget) break;
			--budget;
			const stduint length = BuildArpEthernetIPv4Request(transmit_, transmit_capacity_,
				device_->getAddress(), config_.ipv4.address, entry->protocol);
			const stdsint sent = length ? device_->Send({transmit_, length}) : -1;
			if (sent == stdsint(length) && length) {
				entry->last_request_ms = now_ms;
				++entry->request_count;
				entry->next_request_ms = now_ms + NETWORK_ARP_PROBE_INTERVAL_MS;
			} else if (!sent) entry->next_request_ms = now_ms + NETWORK_IPV4_TX_RETRY_MS;
			else {
				entry->state = ArpNeighborState::Failed;
				entry->updated_ms = now_ms;
			}
		}
	}

	void IPv4Object::Poll() {
		if (!ready_ || processing_) return;
		processing_ = true;
		uint64 now = 0;
		if (!ReadMilliseconds(now)) {
			ready_ = false;
			FailPending(NetworkError::NotReady);
			Notify();
			processing_ = false;
			return;
		}
		now_ms_ = now;
		const auto link = device_->getLinkState();
		if (link != link_state_) {
			if (link != LinkState::Up) FailPending(NetworkError::LinkDown);
			neighbors_.Clear();
			link_state_ = link;
		}
		if (link == LinkState::Up) ProcessNeighbors(now);
		stduint budget = NETWORK_IPV4_POLL_BUDGET;
		for0(i, pending_capacity_) {
			auto& entry = pending_[i];
			if (entry.state != PendingState::Waiting) continue;
			NetworkError failure = NetworkError::Failure;
			bool failed = false;
			if (!entry.local && link != LinkState::Up) { failure = NetworkError::LinkDown; failed = true; }
			else if (now - entry.queued_ms >= NETWORK_IPV4_PENDING_TIMEOUT_MS) {
				failure = NetworkError::ResolutionTimeout; failed = true;
			}
			if (failed) { entry.error = failure; entry.state = PendingState::Failed; continue; }
			if (now < entry.retry_ms || !budget) continue;
			bool older = false;
			for0(j, pending_capacity_) if (pending_[j].state == PendingState::Waiting &&
				pending_[j].next_hop == entry.next_hop && pending_[j].order < entry.order) { older = true; break; }
			if (older) continue;
			MacAddress hardware{};
			if (entry.local) hardware = device_->getAddress();
			else if (entry.broadcast) for0(j, EthernetAddressLength) hardware.octet[j] = 0xFFu;
			else if (!neighbors_.Lookup(entry.next_hop, hardware, now)) {
				auto* neighbor = neighbors_.Resolve(entry.next_hop, now);
				if (neighbor && neighbor->state == ArpNeighborState::Failed) {
					entry.error = NetworkError::ResolutionTimeout;
					entry.state = PendingState::Failed;
				}
				continue;
			}
			--budget;
			const stdsint sent = SendFrame(entry, hardware);
			const stduint expected = EthernetHeaderLength + IPv4MinHeaderLength + entry.packet.payload_length;
			if (sent == stdsint(expected)) {
				uint64 accepted_ms = now;
				if (ReadMilliseconds(accepted_ms)) now_ms_ = accepted_ms;
				else accepted_ms = now;
				entry.accepted_ms = accepted_ms;
				entry.state = PendingState::Sent;
				if (entry.local) {
					EthernetFrameView frame{};
					if (ParseEthernetFrame({transmit_, expected}, frame)) {
						// Publish acceptance before local input can synchronously acknowledge these bytes.
						Notify();
						handler_input(frame);
					}
				}
			}
			else if (!sent) entry.retry_ms = now + NETWORK_IPV4_TX_RETRY_MS;
			else { entry.error = NetworkError::Failure; entry.state = PendingState::Failed; }
		}
		Notify();
		processing_ = false;
	}

	stdsint IPv4Object::Input(const EthernetFrameView& frame) {
		if (!ready_) return stdsint(NetworkError::NotReady);
		const auto local = device_->getAddress();
		if ((!SameMAC(frame.destination, local) && !frame.destination.isBroadcast()) ||
			frame.source.isZero() || (frame.source.octet[0] & 1U)) return 0;
		if (frame.type == uint16(EthernetType::IPv4)) {
			IPv4PacketView packet{};
			if (!ParseIPv4Packet(frame, packet) || !packet.header->ttl ||
				(EthernetRead16(packet.header->flags_fragment) & 0xBFFFu)) return 0;
			IPv4Route route{};
			if (!ResolveRoute(packet.destination, route) || (!route.local && !route.broadcast)) return 0;
			return handler_input && handler_input(frame) ? 1 : 0;
		}
		if (frame.type != uint16(EthernetType::ARP)) return 0;
		ArpEthernetIPv4View arp{};
		if (!ParseArpEthernetIPv4(frame, arp) || !SameMAC(frame.source, arp.sender_hardware) ||
			(arp.operation != uint16(ArpOperation::Request) && arp.operation != uint16(ArpOperation::Reply)))
			return 0;
		uint64 now = 0;
		if (!ReadMilliseconds(now)) return stdsint(NetworkError::NotReady);
		now_ms_ = now;
		bool existing = false;
		for0(i, neighbors_.getCapacity()) {
			const auto* entry = neighbors_.getEntry(i);
			if (entry->valid && entry->protocol == arp.sender_protocol) { existing = true; break; }
		}
		const bool for_local = !config_.ipv4.address.isZero() && arp.target_protocol == config_.ipv4.address;
		if (!arp.sender_protocol.isZero() && !(arp.sender_protocol == config_.ipv4.address) &&
			SameSubnet(arp.sender_protocol, config_.ipv4.address, config_.ipv4.netmask) &&
			(existing || (for_local && (arp.operation == uint16(ArpOperation::Request) ||
				SameMAC(arp.target_hardware, local)))))
			neighbors_.Learn(arp.sender_protocol, arp.sender_hardware, now);
		if (for_local && arp.operation == uint16(ArpOperation::Request) && !processing_) {
			const stduint length = BuildArpEthernetIPv4Reply(transmit_, transmit_capacity_, local,
				config_.ipv4.address, arp.sender_hardware, arp.sender_protocol);
			return length && device_->Send({transmit_, length}) == stdsint(length) ? 1 : -1;
		}
		return 1;
	}

	stdsint IPv4Object::ReadConfig(NetworkConfigSnapshot& config) const {
		if (!ready_) return stdsint(NetworkError::NotReady);
		CopyBytes(&config, &config_, sizeof(config));
		config.link_up = device_->getLinkState() == LinkState::Up;
		return 0;
	}

	stdsint IPv4Object::ApplyConfig(const NetworkConfigSnapshot& config) {
		if (!ready_ || processing_) return stdsint(NetworkError::NotReady);
		if (!ValidateConfig(config)) return stdsint(NetworkError::InvalidArgument);
		const bool changed = !(config.ipv4.address == config_.ipv4.address) ||
			!(config.ipv4.netmask == config_.ipv4.netmask) || !(config.ipv4.gateway == config_.ipv4.gateway) ||
			config.default_route.up != config_.default_route.up || config.interface_index != config_.interface_index;
		CopyBytes(&config_, &config, sizeof(config));
		if (changed) {
			neighbors_.Clear();
			FailPending(NetworkError::Cancelled);
		}
		return 0;
	}

	stduint IPv4Object::AllocateRequestID() {
		if (!ready_) return 0;
		for0(attempt, pending_capacity_ + 1) {
			if (!++next_request_id_) ++next_request_id_;
			bool occupied = false;
			for0(i, pending_capacity_) if (pending_[i].state != PendingState::Empty &&
				pending_[i].packet.request_id == next_request_id_) { occupied = true; break; }
			if (!occupied) return next_request_id_;
		}
		return 0;
	}

	bool IPv4Object::CancelPacket(stduint request_id) {
		if (!request_id) return false;
		for0(i, pending_capacity_) if (pending_[i].state == PendingState::Waiting &&
			pending_[i].packet.request_id == request_id) {
			pending_[i].state = PendingState::Failed;
			pending_[i].error = NetworkError::Cancelled;
			return true;
		}
		return false;
	}

	stduint IPv4Object::getPendingCount() const {
		stduint count = 0;
		for0(i, pending_capacity_) if (pending_[i].state == PendingState::Waiting) ++count;
		return count;
	}

	const NetworkPacketContext* IPv4Object::getPendingPacket(stduint ordinal, uint64* queued_ms) const {
		for0(i, pending_capacity_) if (pending_[i].state == PendingState::Waiting) {
			if (ordinal--) continue;
			if (queued_ms) *queued_ms = pending_[i].queued_ms;
			return &pending_[i].packet;
		}
		return nullptr;
	}

	bool IPv4Object::getNextDeadline(uint64& deadline_ms) const {
		if (!ready_) return false;
		uint64 now = 0;
		if (!ReadMilliseconds(now)) return false;
		deadline_ms = now + NETWORK_IPV4_LINK_POLL_MS;
		uint64 candidate = 0;
		if (neighbors_.getNextDeadline(now, candidate) && candidate < deadline_ms) deadline_ms = candidate;
		for0(i, pending_capacity_) {
			const auto& entry = pending_[i];
			if (entry.state == PendingState::Sent || entry.state == PendingState::Failed) deadline_ms = now;
			if (entry.state != PendingState::Waiting) continue;
			candidate = entry.queued_ms + NETWORK_IPV4_PENDING_TIMEOUT_MS;
			if (candidate < deadline_ms) deadline_ms = candidate;
			bool resolved = entry.local || entry.broadcast;
			for0(j, neighbors_.getCapacity()) {
				const auto* neighbor = neighbors_.getEntry(j);
				if (neighbor->valid && neighbor->protocol == entry.next_hop &&
					(neighbor->state == ArpNeighborState::Reachable || neighbor->state == ArpNeighborState::Stale ||
					neighbor->state == ArpNeighborState::Probe)) resolved = true;
			}
			bool older = false;
			for0(j, pending_capacity_) if (pending_[j].state == PendingState::Waiting &&
				pending_[j].next_hop == entry.next_hop && pending_[j].order < entry.order) older = true;
			if (resolved && !older && entry.retry_ms < deadline_ms)
				deadline_ms = entry.retry_ms > now ? entry.retry_ms : now;
		}
		return true;
	}
}
}
