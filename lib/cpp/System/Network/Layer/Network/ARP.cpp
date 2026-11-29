// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Network] ARP
// Codifiers: @AringMgk
// Attribute: <ArnCovenant> Any-Architect <Environment> <Reference/Dependence>
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../../inc/cpp/System/Network/Layer/Network/ARP.hpp"

namespace uni {
namespace Network {

	bool ArpNeighborCache::Initialize(trait::Malloc& allocator, stduint capacity) {
		static_assert(NETWORK_ARP_BUFFER_ALIGNMENT_SHIFT >= 5 &&
			NETWORK_ARP_BUFFER_ALIGNMENT_SHIFT < sizeof(stduint) * 8, "ARP buffers require at least 32-byte alignment");
		if (!capacity || capacity > ~stduint(0) / sizeof(ArpNeighborEntry)) return false;
		Reset();
		entries_ = (ArpNeighborEntry*)allocator.allocate(capacity * sizeof(ArpNeighborEntry),
			NETWORK_ARP_BUFFER_ALIGNMENT_SHIFT);
		if (!entries_) return false;
		allocator_ = &allocator;
		capacity_ = capacity;
		Clear();
		return true;
	}

	void ArpNeighborCache::Reset() {
		if (allocator_ && entries_) allocator_->deallocate(entries_);
		entries_ = nullptr;
		allocator_ = nullptr;
		capacity_ = replacement_ = 0;
	}

	void ArpNeighborCache::Clear() {
		for0(i, capacity_) entries_[i] = {};
		replacement_ = 0;
	}

	void ArpNeighborCache::Poll(uint64 now_ms) {
		for0(i, capacity_) {
			auto& entry = entries_[i];
			if (!entry.valid) continue;
			const uint64 age = now_ms - entry.updated_ms;
			if (entry.state == ArpNeighborState::Reachable && age >= NETWORK_ARP_REACHABLE_MS)
				entry.state = ArpNeighborState::Stale;
			if ((entry.state == ArpNeighborState::Stale && age >= NETWORK_ARP_STALE_MS) ||
				(entry.state == ArpNeighborState::Failed && age >= NETWORK_ARP_FAILED_HOLD_MS))
				entry = {};
		}
	}

	ArpNeighborEntry* ArpNeighborCache::Resolve(const IPv4Address& address, uint64 now_ms) {
		if (address.isZero() || address.octet[0] >= 224) return nullptr;
		Poll(now_ms);
		for0(i, capacity_)
			if (entries_[i].valid && entries_[i].protocol == address) return entries_ + i;
		for0(n, capacity_) {
			const stduint index = (replacement_ + n) % capacity_;
			auto& entry = entries_[index];
			if (entry.valid && entry.state != ArpNeighborState::Stale &&
				entry.state != ArpNeighborState::Reachable) continue;
			entry = {};
			const auto* input = (const volatile uint8*)address.octet;
			auto* output = (volatile uint8*)entry.protocol.octet;
			for0(j, IPv4AddressLength) output[j] = input[j];
			entry.updated_ms = now_ms;
			entry.state = ArpNeighborState::Incomplete;
			entry.valid = true;
			replacement_ = (index + 1) % capacity_;
			return &entry;
		}
		return nullptr;
	}

	bool ArpNeighborCache::Lookup(const IPv4Address& address, MacAddress& hardware, uint64 now_ms) {
		Poll(now_ms);
		for0(i, capacity_) {
			auto& entry = entries_[i];
			if (!entry.valid || !(entry.protocol == address)) continue;
			if (entry.state == ArpNeighborState::Stale) {
				entry.state = ArpNeighborState::Probe;
				entry.request_count = 0;
				entry.next_request_ms = now_ms;
			}
			if (entry.state != ArpNeighborState::Reachable && entry.state != ArpNeighborState::Probe)
				return false;
			const auto* input = (const volatile uint8*)entry.hardware.octet;
			auto* output = (volatile uint8*)hardware.octet;
			for0(j, EthernetAddressLength) output[j] = input[j];
			return true;
		}
		return false;
	}

	bool ArpNeighborCache::Learn(const IPv4Address& address, const MacAddress& hardware, uint64 now_ms) {
		if (hardware.isZero() || hardware.isBroadcast() || (hardware.octet[0] & 1U)) return false;
		auto* entry = Resolve(address, now_ms);
		if (!entry) return false;
		const auto* input = (const volatile uint8*)hardware.octet;
		auto* output = (volatile uint8*)entry->hardware.octet;
		for0(i, EthernetAddressLength) output[i] = input[i];
		entry->updated_ms = now_ms;
		entry->last_request_ms = 0;
		entry->request_count = 0;
		entry->next_request_ms = 0;
		entry->state = ArpNeighborState::Reachable;
		return true;
	}

	void ArpNeighborCache::Invalidate(const IPv4Address& address) {
		for0(i, capacity_)
			if (entries_[i].valid && entries_[i].protocol == address) entries_[i] = {};
	}

	const ArpNeighborEntry* ArpNeighborCache::getEntry(stduint index) const {
		return index < capacity_ ? entries_ + index : nullptr;
	}
	ArpNeighborEntry* ArpNeighborCache::getEntry(stduint index) {
		return index < capacity_ ? entries_ + index : nullptr;
	}

	bool ArpNeighborCache::getNextDeadline(uint64 now_ms, uint64& deadline_ms) const {
		bool found = false;
		for0(i, capacity_) {
			const auto& entry = entries_[i];
			if (!entry.valid) continue;
			uint64 next = now_ms;
			switch (entry.state) {
			case ArpNeighborState::Incomplete:
			case ArpNeighborState::Probe:
				next = entry.next_request_ms > now_ms ? entry.next_request_ms : now_ms;
				break;
			case ArpNeighborState::Reachable: next = entry.updated_ms + NETWORK_ARP_REACHABLE_MS; break;
			case ArpNeighborState::Stale: next = entry.updated_ms + NETWORK_ARP_STALE_MS; break;
			case ArpNeighborState::Failed: next = entry.updated_ms + NETWORK_ARP_FAILED_HOLD_MS; break;
			default: continue;
			}
			if (!found || next < deadline_ms) { deadline_ms = next; found = true; }
		}
		return found;
	}
}
}
