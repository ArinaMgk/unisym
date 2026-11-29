// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Transport] TCP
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

#include "../../../../../../inc/cpp/System/Network/Layer/Transport/TCP.hpp"

namespace uni {
namespace Network {

namespace {
	// Endpoints can place IPv4 octets at halfword offsets; keep address transfers byte-wise on Cortex-M7.
	void SetTCPPacketAddresses(NetworkPacketContext& packet, const IPv4Address& source, const IPv4Address& destination) {
		packet.source.family = packet.destination.family = NetworkAddressFamily::IPv4;
		packet.source.length = packet.destination.length = IPv4AddressLength;
		const auto* source_bytes = (const volatile uint8*)source.octet;
		const auto* destination_bytes = (const volatile uint8*)destination.octet;
		auto* output_source = (volatile uint8*)packet.source.octet;
		auto* output_destination = (volatile uint8*)packet.destination.octet;
		for0(i, IPv4AddressLength) {
			output_source[i] = source_bytes[i];
			output_destination[i] = destination_bytes[i];
		}
	}
}

	bool TCPSequenceBefore(uint32 lhs, uint32 rhs) { return int32(lhs - rhs) < 0; }
	bool TCPSequenceAfter(uint32 lhs, uint32 rhs) { return TCPSequenceBefore(rhs, lhs); }
	bool TCPSequenceInWindow(uint32 sequence, uint32 first, uint16 window) {
		return !window ? sequence == first :
			!TCPSequenceBefore(sequence, first) && TCPSequenceBefore(sequence, first + uint32(window));
	}

	uint16 TCPReadMSS(const TCPSegmentView& segment) {
		if (!segment.header || segment.header_length <= TCPMinHeaderLength) return 0;
		const auto* bytes = (const uint8*)segment.header;
		stduint offset = TCPMinHeaderLength;
		while (offset < segment.header_length) {
			const uint8 kind = bytes[offset++];
			if (!kind) return 0;
			if (kind == 1) continue;
			if (offset >= segment.header_length) return 0;
			const uint8 length = bytes[offset++];
			if (length < 2 || length - 2U > segment.header_length - offset) return 0;
			if (kind == 2 && length == 4) return EthernetRead16(bytes + offset);
			offset += length - 2;
		}
		return 0;
	}
	bool TCPSequenceAcceptable(uint32 expected, uint16 window, const TCPSegmentView& segment) {
		const uint32 length = TCPSequenceLength(segment);
		if (!length) return TCPSequenceInWindow(segment.sequence, expected, window);
		if (!window) return false;
		return !TCPSequenceBefore(segment.sequence + length - 1, expected) &&
			!TCPSequenceAfter(segment.sequence, expected + uint32(window) - 1);
	}
	stdsint TCPObject::SendSegment(uint8 flags, uint32 sequence, uint32 acknowledgment, uint16 window,
		uint16 mss, const void* payload, stduint length, stduint request_id) {
		return SubmitSegment(control_.context.local, control_.context.remote, flags, sequence,
			acknowledgment, window, mss, payload, length, request_id);
	}
	stdsint TCPObject::SubmitSegment(const TCPEndpoint& local, const TCPEndpoint& remote, uint8 flags,
		uint32 sequence, uint32 acknowledgment, uint16 window, uint16 mss, const void* payload, stduint length, stduint request_id) {
		if (!network_ || !packet_buffer_ || !local.port || !remote.port || local.address.isZero() ||
			remote.address.isZero() || (!payload && length)) return stdsint(NetworkError::InvalidArgument);
		const stduint header_length = TCPMinHeaderLength + (((flags & TCPFlagSYN) && mss) ? 4 : 0);
		if (header_length > packet_capacity_ || length > packet_capacity_ - header_length ||
			header_length > network_->getPayloadMtu() || length > network_->getPayloadMtu() - header_length)
			return stdsint(NetworkError::PacketTooLarge);
		auto* header = (TCPHeader*)packet_buffer_;
		BuildTCPHeader(*header, local.port, remote.port, sequence, acknowledgment, flags, window, 0, 0, uint8(header_length));
		if (header_length != TCPMinHeaderLength) {
			packet_buffer_[TCPMinHeaderLength] = 2; packet_buffer_[TCPMinHeaderLength + 1] = 4;
			EthernetWrite16(packet_buffer_ + TCPMinHeaderLength + 2, mss);
		}
		const auto* input = (const uint8*)payload;
		for0(i, length) packet_buffer_[header_length + i] = input[i];
		EthernetWrite16(header->checksum, TCPIPv4Checksum(local.address, remote.address, header, header_length + length));
		NetworkPacketContext packet{};
		SetTCPPacketAddresses(packet, local.address, remote.address);
		packet.protocol = uint8(IPv4Protocol::TCP); packet.payload = packet_buffer_; packet.payload_length = header_length + length;
		packet.identification = identification_++; packet.ttl = NETWORK_IPV4_DEFAULT_TTL; packet.request_id = request_id;
		return network_->SendPacket(packet);
	}

	TCPConnectionState TCPObject::getConnectionState() const { return control_.state; }

	struct TCPObject::Runtime {
		IPv4Object* ipv4;
		trait::Malloc* allocator;
		TCPConfig_t config;
		uint8* packet;
		stduint packet_capacity, control_id, control_count;
		uint32 control_sequence;
		uint16 peer_window, peer_mss;
		uint8 control_flags;
		uint64 started_ms, control_ms, finish_ms, progress_ms, probe_ms, now_ms;
		TransportError error;
		bool acknowledgment, closing, control_sent;
	};

	bool TCPObject::Initialize(IPv4Object& ipv4, trait::Malloc& allocator, const TCPConfig_t& config) {
		if (runtime_ || !ipv4.handler_milliseconds || !config.initial_rto_ms ||
			config.maximum_rto_ms < config.initial_rto_ms || !config.retry_limit ||
			!config.connect_timeout_ms || !config.close_timeout_ms || !config.time_wait_ms ||
			!config.window_probe_ms || !config.stall_timeout_ms || ipv4.getPayloadMtu() <= TCPMinHeaderLength + 4) return false;
		auto* runtime = (Runtime*)allocator.allocate(sizeof(Runtime), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		if (!runtime) return false;
		auto* packet = (uint8*)allocator.allocate(ipv4.getPayloadMtu(), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		if (!packet) { allocator.deallocate(runtime); return false; }
		new (runtime) Runtime{};
		runtime->ipv4 = &ipv4; runtime->allocator = &allocator; runtime->config = config;
		runtime->packet = packet; runtime->packet_capacity = ipv4.getPayloadMtu();
		runtime->peer_mss = NETWORK_TCP_DEFAULT_PEER_MSS;
		runtime->now_ms = ipv4.handler_milliseconds();
		if (!InitializeReceive(allocator) || !InitializeTransmit(allocator)) {
			allocator.deallocate(packet); allocator.deallocate(runtime); return false;
		}
		runtime_ = runtime; network_ = &ipv4; packet_buffer_ = packet; packet_capacity_ = runtime->packet_capacity;
		control_.state = TCPConnectionState::Closed;
		return true;
	}
	void TCPObject::ReleaseRuntime() {
		if (!runtime_) return;
		if (runtime_->control_id) runtime_->ipv4->CancelPacket(runtime_->control_id);
		for0(i, getTransmitCapacity()) {
			auto* record = getTransmitRecord(i);
			if (record->request_id) runtime_->ipv4->CancelPacket(record->request_id);
		}
		auto* allocator = runtime_->allocator;
		allocator->deallocate(runtime_->packet); allocator->deallocate(runtime_); runtime_ = nullptr;
	}
	TransportError TCPObject::getError() const { return runtime_ ? runtime_->error : TransportError(0); }
	void TCPObject::RuntimeFail(TransportError error) {
		if (!runtime_) return;
		auto& run = *runtime_;
		if (run.control_id) run.ipv4->CancelPacket(run.control_id);
		run.control_id = 0; run.control_flags = 0; run.error = error;
		for0(i, getTransmitCapacity()) {
			auto* record = getTransmitRecord(i);
			if (record->request_id) run.ipv4->CancelPacket(record->request_id);
		}
		ResetTransmit(); NotifyReceiveError(error); connected_ = false;
		control_.state = TCPConnectionState::Closed;
	}
	bool TCPObject::NotifyError(stduint id, NetworkError error) {
		if (!runtime_ || !id) return false;
		bool matched = runtime_->control_id == id;
		for0(i, getTransmitCapacity()) if (getTransmitRecord(i)->request_id == id) matched = true;
		if (matched) RuntimeFail(error == NetworkError::ResolutionTimeout ? TransportError::TimedOut : TransportError::Failure);
		return matched;
	}
	bool TCPObject::RuntimeSend(uint8 flags, uint32 sequence, const uint8* data, stduint length, TCPTransmitRecord* record) {
		auto& run = *runtime_;
		const uint16 mss = (flags & TCPFlagSYN) ?
			uint16(minof(stduint(NETWORK_TCP_TRANSMIT_PAYLOAD), run.packet_capacity - TCPMinHeaderLength)) : 0;
		const stduint header_length = TCPMinHeaderLength + (mss ? 4 : 0);
		if (header_length > run.packet_capacity || length > run.packet_capacity - header_length) {
			RuntimeFail(TransportError::BufferTooSmall); return false;
		}
		const bool tracked_control = (flags & (TCPFlagSYN | TCPFlagFIN)) != 0;
		const stduint id = record || tracked_control ? run.ipv4->AllocateRequestID() : 0;
		if ((record || tracked_control) && !id) return false;
		if (record) { record->request_id = id; record->submitted_length = length; }
		if (tracked_control) run.control_id = id;
		const stdsint accepted = SendSegment(flags, sequence,
			(flags & TCPFlagACK) ? control_.remote_next_sequence : 0, getReceiveWindow(), mss, data, length, id);
		if (accepted <= 0) {
			if (record) { record->request_id = 0; record->submitted_length = 0; }
			if (tracked_control) run.control_id = 0;
			if (accepted < 0) RuntimeFail(TransportError::Failure);
			return false;
		}
		return true;
	}
	void TCPObject::RuntimePeerFin() {
		auto& run = *runtime_;
		switch (control_.state) {
		case TCPConnectionState::FinWait1: control_.state = TCPConnectionState::Closing; break;
		case TCPConnectionState::FinWait2:
			control_.state = TCPConnectionState::TimeWait;
			run.finish_ms = run.ipv4->handler_milliseconds() + run.config.time_wait_ms; break;
		case TCPConnectionState::Established: control_.state = TCPConnectionState::CloseWait; break;
		default: break;
		}
		run.acknowledgment = true;
	}
	stdsint TCPObject::Input(const IPv4PacketView& packet) {
		if (!runtime_) return stdsint(TransportError::NotReady);
		TCPSegmentView segment{};
		if (!ParseTCPSegment(packet, segment) || !ValidateTCPIPv4Checksum(packet, segment))
			return stdsint(TransportError::InvalidPacket);
		if (!(packet.destination == control_.context.local.address) || !(packet.source == control_.context.remote.address) ||
			segment.destination_port != control_.context.local.port || segment.source_port != control_.context.remote.port)
			return stdsint(TransportError::NotMatched);
		auto& run = *runtime_;
		// Negotiate only MSS; unsupported options are skipped by their advertised lengths.
		if (segment.flags & TCPFlagSYN) {
			stduint offset = TCPMinHeaderLength;
			const auto* bytes = (const uint8*)segment.header;
			while (offset < segment.header_length) {
				const uint8 kind = bytes[offset++];
				if (!kind) break;
				if (kind == 1) continue;
				if (offset >= segment.header_length) return stdsint(TransportError::InvalidPacket);
				const uint8 size = bytes[offset++];
				if (size < 2 || size - 2U > segment.header_length - offset) return stdsint(TransportError::InvalidPacket);
				if (kind == 2 && size == 4) { const uint16 mss = EthernetRead16(bytes + offset); if (mss) run.peer_mss = mss; }
				offset += size - 2;
			}
		}
		const uint64 now = run.ipv4->handler_milliseconds();
		if (segment.flags & TCPFlagRST) {
			if (control_.state == TCPConnectionState::TimeWait) return 0;
			if ((control_.state == TCPConnectionState::SynSent && (segment.flags & TCPFlagACK) &&
				segment.acknowledgment == control_.local_next_sequence) ||
				(control_.state != TCPConnectionState::SynSent && segment.sequence == control_.remote_next_sequence))
				RuntimeFail(TransportError::ConnectionReset);
			// RFC 9293 3.10.7.4: silently discard out-of-window resets; challenge only in-window, non-exact resets.
			else if (control_.state != TCPConnectionState::SynSent &&
				TCPSequenceInWindow(segment.sequence, control_.remote_next_sequence, getReceiveWindow()))
				run.acknowledgment = true;
			return 0;
		}
		if (control_.state == TCPConnectionState::Closed || control_.state == TCPConnectionState::Listen) return 0;
		if (control_.state == TCPConnectionState::SynSent) {
			if ((segment.flags & (TCPFlagSYN | TCPFlagACK)) != (TCPFlagSYN | TCPFlagACK) ||
				segment.acknowledgment != control_.local_next_sequence) return 0;
			control_.remote_next_sequence = segment.sequence + 1;
			control_.state = TCPConnectionState::Established; connected_ = true; run.acknowledgment = true;
		} else if (control_.state == TCPConnectionState::SynReceived) {
			if ((segment.flags & TCPFlagSYN) && !(segment.flags & TCPFlagACK)) {
				if (!run.control_id) run.control_sent = false;
				return 0;
			}
			if (!(segment.flags & TCPFlagACK) || segment.acknowledgment != control_.local_next_sequence ||
				segment.sequence != control_.remote_next_sequence) return 0;
			control_.state = TCPConnectionState::Established; connected_ = true;
		} else {
			if (segment.flags & TCPFlagSYN) { run.acknowledgment = true; return 0; }
			const uint32 expected = control_.remote_next_sequence;
			const uint16 window = getReceiveWindow();
			const bool duplicate_fin = (segment.flags & TCPFlagFIN) && !segment.payload_length &&
				isReceiveClosed() && segment.sequence + 1 == expected;
			if (duplicate_fin) {
				run.acknowledgment = true;
				if (control_.state == TCPConnectionState::TimeWait) run.finish_ms = now + run.config.time_wait_ms;
			}
			if (!duplicate_fin && !TCPSequenceAcceptable(expected, window, segment)) {
				run.acknowledgment = true;
				if (control_.state == TCPConnectionState::TimeWait && (segment.flags & TCPFlagFIN))
					run.finish_ms = now + run.config.time_wait_ms;
				return 0;
			}
			if (!(segment.flags & TCPFlagACK) || TCPSequenceAfter(segment.acknowledgment, control_.local_next_sequence)) {
				run.acknowledgment = true; return 0;
			}
			if (getTransmitCount() && !isTransmitAcknowledgmentValid(segment.acknowledgment)) {
				run.acknowledgment = true; return 0;
			}
		}
		if (control_.state == TCPConnectionState::Established && run.control_flags & TCPFlagSYN) {
			if (run.control_id) run.ipv4->CancelPacket(run.control_id);
			run.control_id = 0; run.control_flags = 0; run.control_count = 0;
		}
		run.peer_window = segment.window;
		if (segment.flags & TCPFlagACK) {
			// Cancel retransmissions whose owned records are about to be trimmed or released.
			if (isTransmitAcknowledgmentValid(segment.acknowledgment)) {
				for0(i, getTransmitCapacity()) {
					auto* record = getTransmitRecord(i);
					if (record->valid && record->request_id && TCPSequenceAfter(segment.acknowledgment, record->sequence)) {
						run.ipv4->CancelPacket(record->request_id); record->request_id = 0;
					}
				}
				if (AcknowledgeTransmit(segment.acknowledgment, now)) run.progress_ms = now;
			}
			if ((run.control_flags & TCPFlagFIN) && run.control_sent &&
				segment.acknowledgment == run.control_sequence + 1) {
				if (run.control_id) run.ipv4->CancelPacket(run.control_id);
				run.control_id = 0; run.control_flags = 0;
				if (control_.state == TCPConnectionState::FinWait1) control_.state = TCPConnectionState::FinWait2;
				else if (control_.state == TCPConnectionState::Closing) {
					control_.state = TCPConnectionState::TimeWait; run.finish_ms = now + run.config.time_wait_ms;
				} else if (control_.state == TCPConnectionState::LastAck) {
					control_.state = TCPConnectionState::Closed; connected_ = false;
				}
			}
		}
		if (segment.flags & TCPFlagSYN) ++segment.sequence;
		if (control_.state != TCPConnectionState::TimeWait && control_.state != TCPConnectionState::Closed) {
			if (segment.payload_length) { (void)ConsumePayload(segment); run.acknowledgment = true; }
			if (segment.flags & TCPFlagFIN) { (void)ConsumeReceiveFin(segment); run.acknowledgment = true; }
		}
		return 1;
	}
	void TCPObject::Poll() {
		if (!runtime_) return;
		auto& run = *runtime_;
		const uint64 now = run.ipv4->handler_milliseconds();
		if (now < run.now_ms) { RuntimeFail(TransportError::Failure); return; }
		run.now_ms = now;
		const auto state = control_.state;
		if (state == TCPConnectionState::Closed || state == TCPConnectionState::Listen) return;
		if ((state == TCPConnectionState::SynSent || state == TCPConnectionState::SynReceived) &&
			now - run.started_ms >= run.config.connect_timeout_ms) { RuntimeFail(TransportError::TimedOut); return; }
		if (state == TCPConnectionState::TimeWait) {
			if (now >= run.finish_ms) { control_.state = TCPConnectionState::Closed; connected_ = false; }
		} else if (run.closing && now >= run.finish_ms) { RuntimeFail(TransportError::TimedOut); return; }
		if (run.acknowledgment && RuntimeSend(TCPFlagACK, control_.local_next_sequence, nullptr, 0)) run.acknowledgment = false;
		if (control_.state == TCPConnectionState::Closed) return;
		if (run.control_flags && !run.control_id) {
			uint64 timeout = run.config.initial_rto_ms;
			for (stduint retry = 1; retry < run.control_count && timeout < run.config.maximum_rto_ms; ++retry)
				timeout = minof(run.config.maximum_rto_ms, timeout > run.config.maximum_rto_ms / 2 ? run.config.maximum_rto_ms : timeout * 2);
			if (!run.control_sent || now - run.control_ms >= timeout) {
				if (run.control_count >= run.config.retry_limit) { RuntimeFail(TransportError::TimedOut); return; }
				(void)RuntimeSend(run.control_flags, run.control_sequence, nullptr, 0);
			}
			return;
		}
		if (getTransmitCount() && connected_) {
			auto* record = getTransmitRecord(getTransmitHead());
			if (record->request_id) return;
			if (!run.peer_window) {
				if (now - run.progress_ms >= run.config.stall_timeout_ms) { RuntimeFail(TransportError::TimedOut); return; }
				if (now >= run.probe_ms) {
					(void)RuntimeSend(TCPFlagACK, record->sequence - 1, getTransmitPayload(getTransmitHead()), 1);
					run.probe_ms = now + run.config.window_probe_ms;
				}
				return;
			}
			uint64 timeout = run.config.initial_rto_ms;
			for0(i, record->retry_count) timeout = minof(run.config.maximum_rto_ms,
				timeout > run.config.maximum_rto_ms / 2 ? run.config.maximum_rto_ms : timeout * 2);
			if (!record->transmitted || now - record->last_ms >= timeout) {
				if (record->retry_count >= run.config.retry_limit) { RuntimeFail(TransportError::TimedOut); return; }
				const stduint length = minof(record->length, stduint(run.peer_window));
				(void)RuntimeSend(TCPFlagACK | TCPFlagPSH, record->sequence, getTransmitPayload(getTransmitHead()), length, record);
			}
			return;
		}
		if (run.closing && !getTransmitCount() && !run.control_flags &&
			(state == TCPConnectionState::Established || state == TCPConnectionState::CloseWait)) {
			run.control_sequence = control_.local_next_sequence++;
			run.control_flags = TCPFlagFIN | TCPFlagACK; run.control_count = 0; run.control_sent = false;
			control_.state = state == TCPConnectionState::CloseWait ? TCPConnectionState::LastAck : TCPConnectionState::FinWait1;
		}
	}
	bool TCPObject::getNextDeadline(uint64& deadline_ms) const {
		if (!runtime_ || control_.state == TCPConnectionState::Closed || control_.state == TCPConnectionState::Listen) return false;
		// The bounded service interval also handles receive-window changes and a newly queued close.
		deadline_ms = runtime_->ipv4->handler_milliseconds() + minof(runtime_->config.initial_rto_ms, uint64(NETWORK_IPV4_TX_RETRY_MS));
		if (runtime_->acknowledgment) deadline_ms = runtime_->ipv4->handler_milliseconds();
		return true;
	}

	struct TCPObject::TransmitState {
		trait::Malloc* allocator;
		TCPTransmitRecord* records;
		uint8* bytes;
		stduint capacity, payload_capacity, stride, head, tail, count;
	};

	bool TCPObject::InitializeTransmit(trait::Malloc& allocator, stduint capacity, stduint payload_capacity) {
		const stduint alignment = stduint(1) << NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT;
		if (!capacity || !payload_capacity || payload_capacity > 65535U - TCPMinHeaderLength ||
			payload_capacity > ~stduint(0) - (alignment - 1)) return false;
		const stduint stride = ceilAlign(alignment, payload_capacity);
		if (capacity > ~stduint(0) / stride || capacity > ~stduint(0) / sizeof(TCPTransmitRecord)) return false;
		if (transmit_) return transmit_->allocator == &allocator && transmit_->capacity == capacity &&
			transmit_->payload_capacity == payload_capacity;
		auto* state = (TransmitState*)allocator.allocate(sizeof(TransmitState), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		if (!state) return false;
		auto* records = (TCPTransmitRecord*)allocator.allocate(capacity * sizeof(TCPTransmitRecord), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		uint8* bytes = nullptr;
		if (!records) {
			if (records) allocator.deallocate(records);
			if (bytes) allocator.deallocate(bytes);
			allocator.deallocate(state); return false;
		}
		state->allocator = &allocator; state->records = records; state->bytes = bytes;
		state->capacity = capacity; state->payload_capacity = payload_capacity; state->stride = stride;
		transmit_ = state; ResetTransmit(); return true;
	}
	void TCPObject::ReleaseTransmit() {
		if (!transmit_) return;
		auto* allocator = transmit_->allocator;
		if (transmit_->bytes) allocator->deallocate(transmit_->bytes);
		allocator->deallocate(transmit_->records);
		allocator->deallocate(transmit_); transmit_ = nullptr;
	}
	void TCPObject::ResetTransmit() {
		if (!transmit_) return;
		transmit_->head = transmit_->tail = transmit_->count = 0;
		for0(i, transmit_->capacity) transmit_->records[i] = {};
	}
	stduint TCPObject::getTransmitCount() const { return transmit_ ? transmit_->count : 0; }
	stduint TCPObject::getTransmitCapacity() const { return transmit_ ? transmit_->capacity : 0; }
	stduint TCPObject::getTransmitHead() const { return transmit_ ? transmit_->head : 0; }
	TCPTransmitRecord* TCPObject::getTransmitRecord(stduint index) {
		return transmit_ && index < transmit_->capacity ? transmit_->records + index : nullptr;
	}
	const TCPTransmitRecord* TCPObject::getTransmitRecord(stduint index) const {
		return transmit_ && index < transmit_->capacity ? transmit_->records + index : nullptr;
	}
	uint8* TCPObject::getTransmitPayload(stduint index) {
		return transmit_ && transmit_->bytes && index < transmit_->capacity ? transmit_->bytes + index * transmit_->stride : nullptr;
	}
	bool TCPObject::QueueTransmit(uint32 sequence, const void* payload, stduint length, uint64 now_ms) {
		if (!transmit_ || (!payload && length) || !length || length > transmit_->payload_capacity ||
			transmit_->count == transmit_->capacity) return false;
		auto& state = *transmit_;
		if (state.count) {
			const auto& last = state.records[(state.tail + state.capacity - 1) % state.capacity];
			if (last.sequence + uint32(last.length) != sequence) return false;
		}
		if (!state.bytes) {
			state.bytes = (uint8*)state.allocator->allocate(state.capacity * state.stride, NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
			if (!state.bytes) return false;
		}
		auto* destination = getTransmitPayload(state.tail);
		const auto* source = (const uint8*)payload;
		for0(i, length) destination[i] = source[i];
		auto& record = state.records[state.tail];
		record = {}; record.sequence = sequence; record.length = length; record.last_ms = now_ms; record.valid = true;
		state.tail = (state.tail + 1) % state.capacity; ++state.count; return true;
	}
	void TCPObject::CancelNewestTransmit() {
		if (!transmit_ || !transmit_->count) return;
		auto& state = *transmit_;
		state.tail = (state.tail + state.capacity - 1) % state.capacity;
		state.records[state.tail] = {}; --state.count;
		if (!state.count) state.head = state.tail;
	}
	bool TCPObject::NotifyTransmit(stduint request_id, uint64 accepted_ms) {
		if (runtime_ && request_id && runtime_->control_id == request_id) {
			runtime_->control_id = 0; runtime_->control_ms = accepted_ms;
			runtime_->control_sent = true; ++runtime_->control_count; return true;
		}
		if (!transmit_ || !request_id) return false;
		for0(i, transmit_->capacity) {
			auto& record = transmit_->records[i];
			if (!record.valid || record.request_id != request_id) continue;
			if (!record.submitted_length || record.submitted_length > record.length) return false;
			if (record.transmitted) { record.retransmitted = true; ++record.retry_count; }
			else record.first_ms = accepted_ms;
			record.transmitted = true; record.last_ms = accepted_ms;
			if (record.submitted_length > record.transmitted_length)
				record.transmitted_length = record.submitted_length;
			record.request_id = 0; record.submitted_length = 0; return true;
		}
		return false;
	}
	bool TCPObject::isTransmitAcknowledgmentValid(uint32 acknowledgment) const {
		if (!transmit_) return false;
		const auto& state = *transmit_;
		// Reject ACKs beyond the contiguous prefix actually accepted by the link.
		uint32 sent_end = state.count ? state.records[state.head].sequence : acknowledgment;
		for0(i, state.count) {
			const auto& record = state.records[(state.head + i) % state.capacity];
			if (!record.transmitted || record.sequence != sent_end) break;
			sent_end += uint32(record.transmitted_length);
			if (record.transmitted_length < record.length) break;
		}
		return !TCPSequenceAfter(acknowledgment, sent_end);
	}

	stduint TCPObject::AcknowledgeTransmit(uint32 acknowledgment, uint64 now_ms, uint64* sample_ms) {
		if (sample_ms) *sample_ms = 0;
		if (!transmit_) return 0;
		auto& state = *transmit_;
		if (!isTransmitAcknowledgmentValid(acknowledgment)) return 0;
		stduint consumed = 0;
		while (state.count) {
			auto& record = state.records[state.head];
			if (!TCPSequenceAfter(acknowledgment, record.sequence)) break;
			if (sample_ms && record.transmitted && !record.retransmitted && !record.rtt_sampled && now_ms >= record.first_ms) {
				*sample_ms = now_ms > record.first_ms ? now_ms - record.first_ms : 1;
				record.rtt_sampled = true;
			}
			const stduint length = minof(stduint(acknowledgment - record.sequence), record.length);
			consumed += length;
			if (length == record.length) {
				record = {}; state.head = (state.head + 1) % state.capacity; --state.count;
				continue;
			}
			auto* bytes = getTransmitPayload(state.head);
			for0(i, record.length - length) bytes[i] = bytes[length + i];
			record.sequence += uint32(length); record.length -= length; record.transmitted_length -= length;
			if (!record.transmitted_length) {
				record.transmitted = record.retransmitted = record.rtt_sampled = false;
				record.retry_count = 0; record.first_ms = 0;
			}
			break;
		}
		if (consumed && state.count) state.records[state.head].last_ms = now_ms;
		return consumed;
	}

	struct TCPObject::ReceiveState {
		struct Segment { uint32 sequence; stduint length; bool valid; };
		trait::Malloc* allocator;
		uint8* bytes;
		Segment* segments;
		uint8* payloads;
		stduint capacity, head, tail, count, slots, segment_capacity, stride;
		uint32 fin_sequence;
		bool fin_pending, closed, shutdown;
		TransportError error;
		TCPReceiveStatistics statistics;
	};

	TCPObject::~TCPObject() { ReleaseRuntime(); ReleaseTransmit(); ReleaseReceive(); }

	void TCPObject::ReleaseReceive() {
		if (!receive_) return;
		auto* allocator = receive_->allocator;
		if (receive_->payloads) allocator->deallocate(receive_->payloads);
		if (receive_->segments) allocator->deallocate(receive_->segments);
		allocator->deallocate(receive_->bytes);
		allocator->deallocate(receive_);
		receive_ = nullptr;
	}

	bool TCPObject::InitializeReceive(trait::Malloc& allocator, stduint capacity,
		stduint out_of_order, stduint segment_capacity) {
		static_assert(NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT >= 5 &&
			NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT < sizeof(stduint) * 8, "TCP receive alignment must be at least 32 bytes");
		const stduint alignment = stduint(1) << NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT;
		if (!capacity || capacity > 65535U || !segment_capacity || segment_capacity > 65535U ||
			segment_capacity > ~stduint(0) - (alignment - 1)) return false;
		const stduint stride = ceilAlign(alignment, segment_capacity);
		if (out_of_order > ~stduint(0) / stride || out_of_order > ~stduint(0) / sizeof(ReceiveState::Segment)) return false;
		if (receive_) return receive_->allocator == &allocator && receive_->capacity == capacity &&
			receive_->slots == out_of_order && receive_->segment_capacity == segment_capacity;
		auto* state = (ReceiveState*)allocator.allocate(sizeof(ReceiveState), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		if (!state) return false;
		auto* bytes = (uint8*)allocator.allocate(capacity, NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
		if (!bytes) { allocator.deallocate(state); return false; }
		auto* clear = (volatile uint8*)state;
		for0(i, sizeof(ReceiveState)) clear[i] = 0;
		state->allocator = &allocator; state->bytes = bytes; state->capacity = capacity;
		state->slots = out_of_order; state->segment_capacity = segment_capacity; state->stride = stride;
		receive_ = state;
		return true;
	}

	void TCPObject::ResetReceive() {
		if (!receive_) return;
		auto& state = *receive_;
		state.head = state.tail = state.count = 0;
		state.fin_pending = state.closed = state.shutdown = false;
		state.error = TransportError(0);
		state.statistics = {};
		if (state.segments) for0(i, state.slots) state.segments[i].valid = false;
	}

	void TCPObject::ShutdownReceive() {
		if (!receive_) return;
		// A local read shutdown must not forget a peer FIN already waiting behind a gap.
		receive_->head = receive_->tail = receive_->count = 0;
		if (receive_->segments) for0(i, receive_->slots) receive_->segments[i].valid = false;
		receive_->shutdown = true;
	}
	void TCPObject::NotifyReceiveError(TransportError error) { if (receive_) receive_->error = error; }
	stduint TCPObject::getReceiveSize() const { return receive_ ? receive_->count : 0; }
	uint16 TCPObject::getReceiveWindow() const {
		return receive_ ? uint16(receive_->capacity - receive_->count) : 0;
	}
	bool TCPObject::isReceiveClosed() const { return receive_ && receive_->closed; }
	void TCPObject::getReceiveStatistics(TCPReceiveStatistics& statistics) const {
		statistics = receive_ ? receive_->statistics : TCPReceiveStatistics{};
	}

	bool TCPObject::AppendReceive(const uint8* payload, stduint length) {
		if (!receive_ || (!payload && length)) return false;
		auto& state = *receive_;
		if (state.shutdown) return true;
		if (length > state.capacity - state.count) { ++state.statistics.window_full; return false; }
		for0(i, length) {
			state.bytes[state.tail] = payload[i];
			state.tail = (state.tail + 1) % state.capacity;
		}
		state.count += length;
		return true;
	}

	bool TCPObject::StoreReceive(const TCPSegmentView& segment) {
		auto& state = *receive_;
		if (state.shutdown) return true;
		if (!state.slots || segment.payload_length > state.segment_capacity) return false;
		if (!state.segments) {
			state.segments = (ReceiveState::Segment*)state.allocator->allocate(
				state.slots * sizeof(ReceiveState::Segment), NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
			if (!state.segments) return false;
			for0(i, state.slots) state.segments[i].valid = false;
		}
		if (!state.payloads) {
			state.payloads = (uint8*)state.allocator->allocate(state.slots * state.stride, NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT);
			if (!state.payloads) return false;
		}
		stduint slot = state.slots;
		for0(i, state.slots) {
			auto& cached = state.segments[i];
			if (cached.valid && cached.sequence == segment.sequence) {
				if (cached.length >= segment.payload_length) return true;
				slot = i; break;
			}
			if (!cached.valid && slot == state.slots) slot = i;
		}
		if (slot == state.slots) return false;
		auto* target = state.payloads + slot * state.stride;
		for0(i, segment.payload_length) target[i] = segment.payload[i];
		auto& cached = state.segments[slot];
		cached.sequence = segment.sequence; cached.length = segment.payload_length; cached.valid = true;
		return true;
	}

	bool TCPObject::ConsumePendingReceiveFin() {
		if (!receive_ || !receive_->fin_pending || receive_->closed) return false;
		auto& state = *receive_;
		if (TCPSequenceBefore(state.fin_sequence, control_.remote_next_sequence)) {
			state.fin_pending = false; return false;
		}
		if (state.fin_sequence != control_.remote_next_sequence) return false;
		++control_.remote_next_sequence;
		state.fin_pending = false; state.closed = true;
		if (runtime_) RuntimePeerFin();
		else if (control_.state != TCPConnectionState::LastAck) control_.state = TCPConnectionState::CloseWait;
		if (state.segments) for0(i, state.slots) state.segments[i].valid = false;
		return true;
	}

	bool TCPObject::ConsumeReceiveFin(const TCPSegmentView& segment) {
		if (!receive_ || !(segment.flags & TCPFlagFIN) || receive_->closed) return false;
		auto& state = *receive_;
		const uint32 sequence = segment.sequence + uint32(segment.payload_length);
		if (TCPSequenceBefore(sequence, control_.remote_next_sequence)) return false;
		if (sequence != control_.remote_next_sequence &&
			!TCPSequenceInWindow(sequence, control_.remote_next_sequence, getReceiveWindow())) return false;
		if (!state.fin_pending || TCPSequenceBefore(sequence, state.fin_sequence)) {
			state.fin_sequence = sequence; state.fin_pending = true;
		}
		return ConsumePendingReceiveFin();
	}

	bool TCPObject::DrainReceive() {
		if (!receive_) return false;
		auto& state = *receive_;
		while (!state.closed && state.segments) {
			const uint32 expected = control_.remote_next_sequence;
			stduint slot = state.slots;
			for0(i, state.slots) {
				auto& cached = state.segments[i];
				if (!cached.valid) continue;
				if (!TCPSequenceAfter(cached.sequence + uint32(cached.length), expected)) { cached.valid = false; continue; }
				if (!TCPSequenceAfter(cached.sequence, expected) &&
					(slot == state.slots || TCPSequenceBefore(cached.sequence, state.segments[slot].sequence))) slot = i;
			}
			if (slot == state.slots) break;
			auto& cached = state.segments[slot];
			const stduint offset = stduint(expected - cached.sequence);
			stduint length = cached.length - offset;
			if (state.fin_pending && TCPSequenceAfter(expected + uint32(length), state.fin_sequence))
				length = stduint(state.fin_sequence - expected);
			if (!AppendReceive(state.payloads + slot * state.stride + offset, length)) return false;
			control_.remote_next_sequence += uint32(length);
			cached.valid = false;
			if (ConsumePendingReceiveFin()) break;
		}
		(void)ConsumePendingReceiveFin();
		return true;
	}

	bool TCPObject::ConsumePayload(const TCPSegmentView& input) {
		if (!receive_ || (!input.payload && input.payload_length) || input.payload_length > 65535U) return false;
		if (!input.payload_length || receive_->closed) return true;
		auto& state = *receive_;
		const uint32 expected = control_.remote_next_sequence;
		const uint32 end = input.sequence + uint32(input.payload_length);
		if (!TCPSequenceAfter(end, expected)) { ++state.statistics.duplicate_segments; return true; }
		const stduint offset = TCPSequenceBefore(input.sequence, expected) ? stduint(expected - input.sequence) : 0;
		const uint32 first = input.sequence + uint32(offset);
		if (!TCPSequenceInWindow(first, expected, getReceiveWindow())) { ++state.statistics.window_full; return false; }
		stduint length = input.payload_length - offset;
		const stduint available = getReceiveWindow() - stduint(first - expected);
		if (length > available) length = available;
		if (state.fin_pending) {
			if (!TCPSequenceBefore(first, state.fin_sequence)) return true;
			if (length > stduint(state.fin_sequence - first)) length = stduint(state.fin_sequence - first);
		}
		if (!length) return true;
		if (first != expected) {
			++state.statistics.out_of_order_segments;
			auto segment = input;
			segment.sequence = first; segment.payload = input.payload + offset; segment.payload_length = length;
			return StoreReceive(segment);
		}
		if (offset) ++state.statistics.duplicate_segments;
		if (!AppendReceive(input.payload + offset, length)) return false;
		control_.remote_next_sequence += uint32(length);
		return DrainReceive();
	}

	TCPObject::TCPObject(NetworkInterface* network, void* packet_buffer, stduint packet_capacity) :
		network_(network),
		packet_buffer_(reinterpret_cast<uint8*>(packet_buffer)),
		packet_capacity_(packet_capacity),
		accept_pending_(nullptr),
		accept_capacity_(0),
		accept_head_(0),
		accept_tail_(0),
		accept_count_(0),
		control_(),
		backlog_(0),
		identification_(1),
		window_(0),
		bound_(false),
		connected_(false),
		listening_(false) {}

	NetworkInterface* TCPObject::getNetwork() const {
		return network_;
	}

	void TCPObject::Reset(NetworkInterface* network, void* packet_buffer, stduint packet_capacity) {
		auto* accept_pending = accept_pending_;
		const stduint accept_capacity = accept_capacity_;
		network_ = network;
		packet_buffer_ = reinterpret_cast<uint8*>(packet_buffer);
		packet_capacity_ = packet_capacity;
		accept_pending_ = accept_pending;
		accept_capacity_ = accept_capacity;
		accept_head_ = 0;
		accept_tail_ = 0;
		accept_count_ = 0;
		ReleaseRuntime();
		ResetReceive();
		ResetTransmit();
		control_ = {};
		backlog_ = 0;
		identification_ = 1;
		window_ = 0;
		bound_ = false;
		connected_ = false;
		listening_ = false;
	}

	void TCPObject::setNetwork(NetworkInterface* network) {
		network_ = network;
	}

	void TCPObject::setPacketBuffer(void* packet_buffer, stduint packet_capacity) {
		packet_buffer_ = reinterpret_cast<uint8*>(packet_buffer);
		packet_capacity_ = packet_capacity;
	}

	void TCPObject::setAcceptQueue(TCPConnectionContext* pending, stduint capacity) {
		accept_pending_ = pending;
		accept_capacity_ = capacity;
		accept_head_ = 0;
		accept_tail_ = 0;
		accept_count_ = 0;
	}

	void TCPObject::setIdentification(uint16 identification) {
		identification_ = identification;
	}

	void TCPObject::setWindow(uint16 window) {
		window_ = window;
	}

	TCPConnectionControlBlock& TCPObject::getControl() {
		return control_;
	}

	const TCPConnectionControlBlock& TCPObject::getControl() const {
		return control_;
	}

	stduint TCPObject::getPendingAcceptCount() const {
		return accept_count_;
	}

	bool TCPObject::isBound() const {
		return bound_;
	}

	bool TCPObject::isConnected() const {
		return connected_;
	}

	bool TCPObject::isListening() const {
		return listening_;
	}

	stdsint TCPObject::Bind(const TransportEndpoint& local) {
		if (!local.port || local.address.isZero()) return -1;
		IPv4Address address{};
		if (!NetworkReadIPv4Address(local.address, address)) return -1;
		control_.context.local = { address, local.port };
		bound_ = true;
		return 0;
	}

	stdsint TCPObject::Connect(const TransportEndpoint& remote) {
		if (runtime_) {
			if (!bound_ || control_.state != TCPConnectionState::Closed || !remote.port ||
				!NetworkReadIPv4Address(remote.address, control_.context.remote.address) || control_.context.remote.address.isZero())
				return stdsint(TransportError::InvalidArgument);
			control_.context.remote.port = remote.port;
			auto& run = *runtime_;
			run.started_ms = run.progress_ms = run.ipv4->handler_milliseconds();
			run.control_sequence = run.config.initial_sequence;
			control_.local_next_sequence = run.control_sequence + 1;
			control_.state = TCPConnectionState::SynSent; run.control_flags = TCPFlagSYN;
			connected_ = false; return 0;
		}
		if (!remote.port || remote.address.isZero()) return -1;
		IPv4Address address{};
		if (!NetworkReadIPv4Address(remote.address, address)) return -1;
		control_.context.remote = { address, remote.port };
		connected_ = true;
		return 0;
	}

	stdsint TCPObject::Listen(stduint backlog) {
		if (runtime_ && !bound_) return stdsint(TransportError::InvalidArgument);
		backlog_ = backlog;
		if (runtime_) control_.state = TCPConnectionState::Listen;
		listening_ = true;
		return 0;
	}

	stdsint TCPObject::Accept(TransportConnectionContext& connection) {
		TCPConnectionContext tcp_connection{};
		const stdsint accepted = Accept(tcp_connection);
		if (accepted <= 0) return accepted;
		connection.local = {
			NetworkAddressIPv4(tcp_connection.local.address),
			tcp_connection.local.port,
		};
		connection.remote = {
			NetworkAddressIPv4(tcp_connection.remote.address),
			tcp_connection.remote.port,
		};
		return accepted;
	}

	stdsint TCPObject::Send(const TransportPayloadContext& payload) {
		if (runtime_) {
			if (!connected_ || runtime_->closing) return stdsint(TransportError::NotReady);
			if (!payload.payload && payload.payload_length) return stdsint(TransportError::InvalidArgument);
			stduint accepted = 0;
			const stduint mss = minof(stduint(runtime_->peer_mss),
				minof(stduint(NETWORK_TCP_TRANSMIT_PAYLOAD), runtime_->packet_capacity - TCPMinHeaderLength));
			while (accepted < payload.payload_length) {
				const stduint length = minof(mss, payload.payload_length - accepted);
				if (!QueueTransmit(control_.local_next_sequence, (const uint8*)payload.payload + accepted, length,
					runtime_->ipv4->handler_milliseconds())) break;
				control_.local_next_sequence += uint32(length); accepted += length;
			}
			if (accepted) runtime_->progress_ms = runtime_->ipv4->handler_milliseconds();
			return accepted || !payload.payload_length ? stdsint(accepted) : stdsint(TransportError::WouldBlock);
		}
		if (!network_ || !packet_buffer_ || !connected_) return -1;
		if (!payload.payload && payload.payload_length) return -1;
		auto local = control_.context.local;
		auto remote = control_.context.remote;
		if (payload.connection.local.port) {
			IPv4Address address{};
			if (!NetworkReadIPv4Address(payload.connection.local.address, address)) return -1;
			local = { address, payload.connection.local.port };
		}
		if (payload.connection.remote.port) {
			IPv4Address address{};
			if (!NetworkReadIPv4Address(payload.connection.remote.address, address)) return -1;
			remote = { address, payload.connection.remote.port };
		}
		if (!local.port || !remote.port || local.address.isZero() || remote.address.isZero()) return -1;

		const uint8 flags = uint8(TCPFlagACK | (payload.payload_length ? TCPFlagPSH : 0));
		if (TCPMinHeaderLength > packet_capacity_ || payload.payload_length > packet_capacity_ - TCPMinHeaderLength ||
			TCPMinHeaderLength > network_->getPayloadMtu() || payload.payload_length > network_->getPayloadMtu() - TCPMinHeaderLength) return -1;
		const stdsint sent = SubmitSegment(local, remote, flags, control_.local_next_sequence,
			control_.remote_next_sequence, window_, 0, payload.payload, payload.payload_length, 0);
		if (sent <= 0) return sent;
		control_.local_next_sequence += uint32(payload.payload_length);
		return stdsint(payload.payload_length);
	}

	stdsint TCPObject::Receive(TransportMutablePayloadContext& payload) {
		payload.payload_length = 0;
		if (!receive_) return stdsint(TransportError::NotReady);
		if (!payload.capacity) return 0;
		if (!payload.payload) return stdsint(TransportError::InvalidArgument);
		auto& state = *receive_;
		payload.connection = {{NetworkAddressIPv4(control_.context.local.address), control_.context.local.port},
			{NetworkAddressIPv4(control_.context.remote.address), control_.context.remote.port}};
		if (!state.count) {
			if (stdsint(state.error) < 0) return stdsint(state.error);
			return state.closed || state.shutdown ? 0 : stdsint(TransportError::WouldBlock);
		}
		const stduint copied = minof(payload.capacity, state.count);
		auto* output = (uint8*)payload.payload;
		for0(i, copied) { output[i] = state.bytes[state.head]; state.head = (state.head + 1) % state.capacity; }
		state.count -= copied;
		payload.payload_length = copied;
		(void)DrainReceive();
		if (runtime_) runtime_->acknowledgment = true;
		return stdsint(copied);
	}

	stdsint TCPObject::Control(stduint command, void* args) {
		(void)command;
		(void)args;
		return -1;
	}

	stdsint TCPObject::Close() {
		if (runtime_) {
			if (control_.state == TCPConnectionState::Closed) return 0;
			if (control_.state == TCPConnectionState::Listen) { control_.state = TCPConnectionState::Closed; listening_ = false; return 0; }
			if (!connected_) { RuntimeFail(TransportError::Failure); return 0; }
			if (!runtime_->closing) {
				runtime_->closing = true;
				runtime_->finish_ms = runtime_->ipv4->handler_milliseconds() + runtime_->config.close_timeout_ms;
			}
			return 0;
		}
		if (!network_ || !packet_buffer_ || !connected_) return -1;
		const auto& local = control_.context.local;
		const auto& remote = control_.context.remote;
		if (!local.port || !remote.port || local.address.isZero() || remote.address.isZero()) return -1;
		if (TCPMinHeaderLength > packet_capacity_ || TCPMinHeaderLength > network_->getPayloadMtu()) return -1;

		const stdsint sent = SendSegment(uint8(TCPFlagFIN | TCPFlagACK),
			control_.local_next_sequence, control_.remote_next_sequence, window_);
		if (sent <= 0) return sent;
		control_.local_next_sequence++;
		control_.state = TCPConnectionState::LastAck;
		connected_ = false;
		return 1;
	}

	void TCPObject::BeginPassiveConnection(const IPv4Address& local_ip, uint16 local_port,
		const IPv4Address& remote_ip, uint16 remote_port,
		const TCPSegmentView& segment, uint32 initial_sequence) {
		TCPBeginPassiveConnection(control_, local_ip, local_port, remote_ip, remote_port,
			segment, initial_sequence);
		bound_ = true;
		connected_ = false;
		if (runtime_) {
			runtime_->peer_window = segment.window;
			const auto* options = (const uint8*)segment.header;
			stduint offset = TCPMinHeaderLength;
			while (offset < segment.header_length) {
				const uint8 kind = options[offset++];
				if (!kind) break;
				if (kind == 1) continue;
				if (offset >= segment.header_length) { RuntimeFail(TransportError::InvalidPacket); return; }
				const uint8 size = options[offset++];
				if (size < 2 || size - 2U > segment.header_length - offset) { RuntimeFail(TransportError::InvalidPacket); return; }
				if (kind == 2 && size == 4) { const uint16 mss = EthernetRead16(options + offset); if (mss) runtime_->peer_mss = mss; }
				offset += size - 2;
			}
			runtime_->control_sequence = initial_sequence;
			runtime_->control_flags = TCPFlagSYN | TCPFlagACK;
			runtime_->started_ms = runtime_->progress_ms = runtime_->ipv4->handler_milliseconds();
		}
	}

	bool TCPObject::AcceptHandshakeAck(const TCPSegmentView& segment) {
		const bool accepted = TCPAcceptHandshakeAck(control_, segment);
		if (accepted) connected_ = true;
		return accepted;
	}

	bool TCPObject::AcceptCloseAck(const TCPSegmentView& segment) {
		if (control_.state != TCPConnectionState::LastAck) return false;
		if (!(segment.flags & TCPFlagACK)) return false;
		return segment.acknowledgment == control_.local_next_sequence;
	}

	bool TCPObject::EnqueueAccept(const TCPConnectionContext& connection) {
		if (!accept_pending_ || !accept_capacity_) return false;
		const stduint backlog = backlog_ ? backlog_ : 1;
		if (accept_count_ >= backlog || accept_count_ >= accept_capacity_) return false;
		accept_pending_[accept_tail_] = connection;
		accept_tail_ = (accept_tail_ + 1) % accept_capacity_;
		accept_count_++;
		return true;
	}

	bool TCPObject::Accept(TCPConnectionContext& connection) {
		if (!accept_count_) return false;
		connection = accept_pending_[accept_head_];
		accept_pending_[accept_head_] = {};
		accept_head_ = (accept_head_ + 1) % accept_capacity_;
		accept_count_--;
		return true;
	}

	bool TCPObject::isExpectedSegment(const TCPSegmentView& segment) const {
		return TCPIsExpectedSegment(control_, segment);
	}

	bool TCPObject::ConsumeExpectedSegment(const TCPSegmentView& segment) {
		return TCPConsumeExpectedSegment(control_, segment);
	}

	uint32 TCPSequenceLength(const TCPSegmentView& segment) {
		uint32 length = uint32(segment.payload_length);
		if (segment.flags & TCPFlagSYN) length++;
		if (segment.flags & TCPFlagFIN) length++;
		return length;
	}

	void TCPBeginPassiveConnection(TCPConnectionControlBlock& connection,
		const IPv4Address& local_ip, uint16 local_port,
		const IPv4Address& remote_ip, uint16 remote_port,
		const TCPSegmentView& segment, uint32 initial_sequence) {
		connection.context.local = { local_ip, local_port };
		connection.context.remote = { remote_ip, remote_port };
		connection.local_next_sequence = initial_sequence + 1;
		connection.remote_next_sequence = segment.sequence + 1;
		connection.state = TCPConnectionState::SynReceived;
	}

	bool TCPAcceptHandshakeAck(TCPConnectionControlBlock& connection, const TCPSegmentView& segment) {
		if (connection.state != TCPConnectionState::SynReceived) return false;
		if (!(segment.flags & TCPFlagACK)) return false;
		if (segment.acknowledgment != connection.local_next_sequence) return false;
		connection.state = TCPConnectionState::Established;
		return true;
	}

	bool TCPIsExpectedSegment(const TCPConnectionControlBlock& connection, const TCPSegmentView& segment) {
		return segment.sequence == connection.remote_next_sequence;
	}

	uint32 TCPExpectedAcknowledge(const TCPConnectionControlBlock& connection, const TCPSegmentView& segment) {
		return TCPIsExpectedSegment(connection, segment) ?
			connection.remote_next_sequence + TCPSequenceLength(segment) :
			connection.remote_next_sequence;
	}

	bool TCPConsumeExpectedSegment(TCPConnectionControlBlock& connection, const TCPSegmentView& segment) {
		if (!TCPIsExpectedSegment(connection, segment)) return false;
		connection.remote_next_sequence += TCPSequenceLength(segment);
		if ((segment.flags & TCPFlagFIN) && connection.state != TCPConnectionState::LastAck) {
			connection.state = TCPConnectionState::CloseWait;
		}
		return true;
	}

}
}
