// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Transport] UDP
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

#include "../../../../../../inc/cpp/System/Network/Layer/Transport/UDP.hpp"

namespace uni {
namespace Network {

	// Keep byte-aligned endpoint metadata copies from becoming wider unaligned accesses.
	static void CopyUDPDatagram(UDPDatagramContext& destination, const UDPDatagramContext& source) {
		auto* output = reinterpret_cast<volatile uint8*>(&destination);
		const auto* input = reinterpret_cast<const volatile uint8*>(&source);
		for0(i, sizeof(UDPDatagramContext)) output[i] = input[i];
	}

	UDPDatagramQueue::UDPDatagramQueue() :
		entries_(nullptr), payloads_(nullptr), capacity_(0), payload_capacity_(0),
		head_(0), tail_(0), count_(0), drops_(0) {}

	bool UDPDatagramQueue::setBuffer(UDPDatagramContext* entries, stduint capacity,
		void* payloads, stduint payload_bytes) {
		if (!entries && !capacity && !payloads && !payload_bytes) {
			entries_ = nullptr;
			payloads_ = nullptr;
			capacity_ = payload_capacity_ = 0;
		} else {
			if (!entries || !capacity || !payloads || payload_bytes < capacity) return false;
			entries_ = entries;
			payloads_ = reinterpret_cast<uint8*>(payloads);
			capacity_ = capacity;
			payload_capacity_ = payload_bytes / capacity;
		}
		Clear();
		drops_ = 0;
		return true;
	}

	stdsint UDPDatagramQueue::Enqueue(const UDPDatagramContext& datagram) {
		if (!capacity_) return stdsint(TransportError::NotReady);
		if (!datagram.payload && datagram.payload_length) return stdsint(TransportError::InvalidArgument);
		if (datagram.payload_length > payload_capacity_ || datagram.payload_length > (~stduint(0) >> 1)) {
			++drops_;
			return stdsint(TransportError::BufferTooSmall);
		}
		if (count_ == capacity_) {
			++drops_;
			return stdsint(TransportError::QueueFull);
		}
		auto* slot = payloads_ + tail_ * payload_capacity_;
		for0(i, datagram.payload_length) slot[i] = datagram.payload[i];
		CopyUDPDatagram(entries_[tail_], datagram);
		entries_[tail_].payload = slot;
		if (++tail_ == capacity_) tail_ = 0;
		++count_;
		return stdsint(datagram.payload_length);
	}

	stdsint UDPDatagramQueue::Dequeue(UDPDatagramContext& datagram, void* payload, stduint capacity) {
		datagram = {};
		if (!capacity_) return stdsint(TransportError::NotReady);
		if (!count_) return stdsint(TransportError::WouldBlock);
		const auto& entry = entries_[head_];
		if (capacity < entry.payload_length) {
			CopyUDPDatagram(datagram, entry);
			datagram.payload = nullptr;
			return stdsint(TransportError::BufferTooSmall);
		}
		if (!payload && entry.payload_length) return stdsint(TransportError::InvalidArgument);
		auto* output = reinterpret_cast<uint8*>(payload);
		for0(i, entry.payload_length) output[i] = entry.payload[i];
		CopyUDPDatagram(datagram, entry);
		datagram.payload = output;
		if (++head_ == capacity_) head_ = 0;
		--count_;
		return stdsint(datagram.payload_length);
	}

	const UDPDatagramContext* UDPDatagramQueue::getDatagram(stduint index) const {
		if (index >= count_) return nullptr;
		const stduint remaining = capacity_ - head_;
		return entries_ + (index < remaining ? head_ + index : index - remaining);
	}

	stduint UDPDatagramQueue::getCount() const { return count_; }
	stduint UDPDatagramQueue::getDropCount() const { return drops_; }
	stduint UDPDatagramQueue::getCapacity() const { return capacity_; }
	stduint UDPDatagramQueue::getPayloadCapacity() const { return payload_capacity_; }
	void UDPDatagramQueue::Clear() { head_ = tail_ = count_ = 0; }

	UDPObject::UDPObject(NetworkInterface* network, void* packet_buffer, stduint packet_capacity) :
		receive_queue_(nullptr),
		network_(network),
		packet_buffer_(reinterpret_cast<uint8*>(packet_buffer)),
		packet_capacity_(packet_capacity),
		local_(),
		remote_(),
		identification_(1),
		bound_(false),
		connected_(false) {}

	NetworkInterface* UDPObject::getNetwork() const {
		return network_;
	}

	void UDPObject::setNetwork(NetworkInterface* network) {
		network_ = network;
	}

	void UDPObject::setPacketBuffer(void* packet_buffer, stduint packet_capacity) {
		packet_buffer_ = reinterpret_cast<uint8*>(packet_buffer);
		packet_capacity_ = packet_capacity;
	}

	void UDPObject::setIdentification(uint16 identification) {
		identification_ = identification;
	}

	void UDPObject::setReceiveQueue(UDPDatagramQueue* queue) { receive_queue_ = queue; }

	void UDPObject::Disconnect() {
		remote_ = {};
		connected_ = false;
		if (receive_queue_) receive_queue_->Clear();
	}

	void UDPObject::Reset() {
		Disconnect();
		local_ = {};
		bound_ = false;
		identification_ = 1;
	}

	stdsint UDPObject::Input(const IPv4PacketView& packet) {
		if (!bound_) return stdsint(TransportError::NotMatched);
		if (!packet.header || packet.protocol != uint8(IPv4Protocol::UDP))
			return stdsint(TransportError::InvalidPacket);
		if (EthernetRead16(packet.header->flags_fragment) & 0xBFFFu)
			return stdsint(TransportError::InvalidPacket);
		UDPDatagramView datagram{};
		if (!ParseUDPDatagram(packet, datagram) || !ValidateUDPIPv4Checksum(packet, datagram))
			return stdsint(TransportError::InvalidPacket);
		IPv4Address local{};
		if (!NetworkReadIPv4Address(local_.address, local)) return stdsint(TransportError::NotReady);
		if (datagram.destination_port != local_.port || (!local.isZero() && !(local == packet.destination)))
			return stdsint(TransportError::NotMatched);
		if (connected_) {
			IPv4Address remote{};
			if (!NetworkReadIPv4Address(remote_.address, remote) ||
				!(remote == packet.source) || remote_.port != datagram.source_port)
				return stdsint(TransportError::NotMatched);
		}
		if (!receive_queue_) return stdsint(TransportError::NotReady);
		return receive_queue_->Enqueue({
			{packet.source, datagram.source_port}, {packet.destination, datagram.destination_port},
			datagram.payload, datagram.payload_length});
	}

	bool UDPObject::isBound() const {
		return bound_;
	}

	bool UDPObject::isConnected() const {
		return connected_;
	}

	stdsint UDPObject::Bind(const TransportEndpoint& local) {
		IPv4Address address{};
		if (!local.port || !NetworkReadIPv4Address(local.address, address))
			return stdsint(TransportError::InvalidArgument);
		if (receive_queue_) receive_queue_->Clear();
		local_ = local;
		bound_ = true;
		return 0;
	}

	stdsint UDPObject::Connect(const TransportEndpoint& remote) {
		IPv4Address address{};
		if (!remote.port || !NetworkReadIPv4Address(remote.address, address) || address.isZero())
			return stdsint(TransportError::InvalidArgument);
		if (receive_queue_) receive_queue_->Clear();
		remote_ = remote;
		connected_ = true;
		return 0;
	}

	stdsint UDPObject::Listen(stduint backlog) {
		(void)backlog;
		return stdsint(TransportError::NotSupported);
	}

	stdsint UDPObject::Accept(TransportConnectionContext& connection) {
		(void)connection;
		return stdsint(TransportError::NotSupported);
	}

	stdsint UDPObject::BuildPacket(NetworkPacketContext& packet, const TransportPayloadContext& payload) {
		if (!network_ || !packet_buffer_) return stdsint(TransportError::NotReady);
		if (!payload.payload && payload.payload_length) return stdsint(TransportError::InvalidArgument);
		TransportEndpoint local = payload.connection.local.port ? payload.connection.local : local_;
		TransportEndpoint remote = payload.connection.remote.port ? payload.connection.remote : remote_;
		IPv4Address source{}, destination{}, bound_address{}, connected_address{};
		if (!local.port || !remote.port || !NetworkReadIPv4Address(local.address, source) ||
			!NetworkReadIPv4Address(remote.address, destination) || destination.isZero())
			return stdsint(TransportError::InvalidArgument);
		if (source.isZero()) {
			local.address = network_->getAddress();
			if (!NetworkReadIPv4Address(local.address, source)) return stdsint(TransportError::InvalidArgument);
		}
		if (bound_ && (!NetworkReadIPv4Address(local_.address, bound_address) ||
			local.port != local_.port || (!bound_address.isZero() && !(bound_address == source))))
			return stdsint(TransportError::InvalidArgument);
		if (connected_ && (!NetworkReadIPv4Address(remote_.address, connected_address) ||
			remote.port != remote_.port || !(connected_address == destination)))
			return stdsint(TransportError::InvalidArgument);

		// RFC 768 / IPv4: bound the payload before adding the UDP header.
		const stduint mtu = network_->getPayloadMtu();
		if (packet_capacity_ < UDPHeaderLength || mtu < UDPHeaderLength ||
			payload.payload_length > 65535u - IPv4MinHeaderLength - UDPHeaderLength ||
			payload.payload_length > packet_capacity_ - UDPHeaderLength ||
			payload.payload_length > mtu - UDPHeaderLength)
			return stdsint(TransportError::BufferTooSmall);
		const stduint udp_length = UDPHeaderLength + payload.payload_length;

		auto* udp = reinterpret_cast<UDPHeader*>(packet_buffer_);
		BuildUDPHeader(*udp, local.port, remote.port, uint16(udp_length));
		auto* data = packet_buffer_ + UDPHeaderLength;
		const auto* source_data = reinterpret_cast<const uint8*>(payload.payload);
		for0(i, payload.payload_length) data[i] = source_data[i];
		const uint16 checksum = UDPIPv4Checksum(source, destination, udp, udp_length);
		EthernetWrite16(udp->checksum, checksum);

		packet = {
			local.address,
			remote.address,
			uint8(IPv4Protocol::UDP),
			packet_buffer_,
			udp_length,
			identification_++,
			64,
		};
		return stdsint(payload.payload_length);
	}

	stdsint UDPObject::Send(const TransportPayloadContext& payload) {
		NetworkPacketContext packet{};
		const stdsint built = BuildPacket(packet, payload);
		if (built < 0) return built;
		const stdsint sent = network_->SendPacket(packet);
		if (sent < 0) return stdsint(TransportError::Failure);
		if (!sent) return stdsint(TransportError::WouldBlock);
		return stdsint(payload.payload_length);
	}

	stdsint UDPObject::Receive(TransportMutablePayloadContext& payload) {
		payload.connection = {};
		payload.payload_length = 0;
		if (!bound_ || !receive_queue_) return stdsint(TransportError::NotReady);
		UDPDatagramContext datagram{};
		const stdsint received = receive_queue_->Dequeue(datagram, payload.payload, payload.capacity);
		if (received >= 0 || received == stdsint(TransportError::BufferTooSmall)) {
			auto& local = payload.connection.local;
			auto& remote = payload.connection.remote;
			local.address.family = remote.address.family = NetworkAddressFamily::IPv4;
			local.address.length = remote.address.length = IPv4AddressLength;
			const auto* destination = reinterpret_cast<const volatile uint8*>(datagram.destination.address.octet);
			const auto* source = reinterpret_cast<const volatile uint8*>(datagram.source.address.octet);
			auto* local_octet = reinterpret_cast<volatile uint8*>(local.address.octet);
			auto* remote_octet = reinterpret_cast<volatile uint8*>(remote.address.octet);
			for0(i, IPv4AddressLength) {
				local_octet[i] = destination[i];
				remote_octet[i] = source[i];
			}
			local.port = datagram.destination.port;
			remote.port = datagram.source.port;
			payload.payload_length = datagram.payload_length;
		}
		return received;
	}

	stdsint UDPObject::Control(stduint command, void* args) {
		(void)command;
		(void)args;
		return stdsint(TransportError::NotSupported);
	}

}
}
