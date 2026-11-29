// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Transport] TCP
// Codifiers: @AringMgk
// Attribute: <ArnCovenant> Any-Architect <Environment> <Reference/Dependence>
// Copyright: UNISYM, under Apache License 2.0
/*
	Copyright 2023 ArinaMgk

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

#ifndef _INCPP_System_NETWORK_LAYER_TRANSPORT_TCP
#define _INCPP_System_NETWORK_LAYER_TRANSPORT_TCP

#include "../Transport.hpp"
#include "../Network/IPv4.hpp"

#ifndef NETWORK_TCP_RECEIVE_CAPACITY
#define NETWORK_TCP_RECEIVE_CAPACITY 2048U
#endif
#ifndef NETWORK_TCP_OUT_OF_ORDER_CAPACITY
#define NETWORK_TCP_OUT_OF_ORDER_CAPACITY 4U
#endif
#ifndef NETWORK_TCP_OUT_OF_ORDER_PAYLOAD
#define NETWORK_TCP_OUT_OF_ORDER_PAYLOAD 1460U
#endif
#ifndef NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT
#define NETWORK_TCP_BUFFER_ALIGNMENT_SHIFT 5U
#endif

#ifndef NETWORK_TCP_TRANSMIT_CAPACITY
#define NETWORK_TCP_TRANSMIT_CAPACITY 8U
#endif
#ifndef NETWORK_TCP_TRANSMIT_PAYLOAD
#define NETWORK_TCP_TRANSMIT_PAYLOAD 1460U
#endif

#ifndef NETWORK_TCP_INITIAL_RTO_MS
#define NETWORK_TCP_INITIAL_RTO_MS 1000ULL
#endif
#ifndef NETWORK_TCP_MAX_RTO_MS
#define NETWORK_TCP_MAX_RTO_MS 60000ULL
#endif
#ifndef NETWORK_TCP_RETRY_LIMIT
#define NETWORK_TCP_RETRY_LIMIT 3U
#endif
#ifndef NETWORK_TCP_CONNECT_TIMEOUT_MS
#define NETWORK_TCP_CONNECT_TIMEOUT_MS 10000ULL
#endif
#ifndef NETWORK_TCP_CLOSE_TIMEOUT_MS
#define NETWORK_TCP_CLOSE_TIMEOUT_MS 30000ULL
#endif
#ifndef NETWORK_TCP_MSL_MS
#define NETWORK_TCP_MSL_MS 30000ULL
#endif
#ifndef NETWORK_TCP_WINDOW_PROBE_MS
#define NETWORK_TCP_WINDOW_PROBE_MS 1000ULL
#endif
#ifndef NETWORK_TCP_STALL_TIMEOUT_MS
#define NETWORK_TCP_STALL_TIMEOUT_MS 30000ULL
#endif
#ifndef NETWORK_TCP_DEFAULT_PEER_MSS
#define NETWORK_TCP_DEFAULT_PEER_MSS 536U
#endif

namespace uni {
namespace Network {

	constexpr stduint TCPMinHeaderLength = 20;

	enum TCPFlag : uint8 {
		TCPFlagFIN = 0x01u,
		TCPFlagSYN = 0x02u,
		TCPFlagRST = 0x04u,
		TCPFlagPSH = 0x08u,
		TCPFlagACK = 0x10u,
		TCPFlagURG = 0x20u,
		TCPFlagECE = 0x40u,
		TCPFlagCWR = 0x80u,
	};

	_PACKED(struct) TCPHeader {
		uint8 source_port[2];
		uint8 destination_port[2];
		uint8 sequence[4];
		uint8 acknowledgment[4];
		uint8 data_offset_reserved;
		uint8 flags;
		uint8 window[2];
		uint8 checksum[2];
		uint8 urgent_pointer[2];
	};

	struct TCPSegmentView {
		const TCPHeader* header;
		uint16 source_port;
		uint16 destination_port;
		uint32 sequence;
		uint32 acknowledgment;
		uint8 header_length;
		uint8 flags;
		uint16 window;
		uint16 checksum;
		uint16 urgent_pointer;
		const uint8* payload;
		stduint payload_length;
	};

	struct TCPEndpoint {
		IPv4Address address;
		uint16 port;
	};

	struct TCPConnectionContext {
		TCPEndpoint local;
		TCPEndpoint remote;
	};

	enum class TCPConnectionState : uint8 {
		SynReceived,
		Established,
		CloseWait,
		LastAck,
		Closed,
		Listen,
		SynSent,
		FinWait1,
		FinWait2,
		Closing,
		TimeWait,
	};

	struct TCPConnectionControlBlock {
		TCPConnectionContext context;
		uint32 local_next_sequence;
		uint32 remote_next_sequence;
		TCPConnectionState state;
	};

	class TCPInterface : public TransportInterface {
	public:
		TransportProtocol getProtocol() const override {
			return TransportProtocol::TCP;
		}
	};

	struct TCPConfig_t {
		uint64 initial_rto_ms = NETWORK_TCP_INITIAL_RTO_MS;
		uint64 maximum_rto_ms = NETWORK_TCP_MAX_RTO_MS;
		uint64 connect_timeout_ms = NETWORK_TCP_CONNECT_TIMEOUT_MS;
		uint64 close_timeout_ms = NETWORK_TCP_CLOSE_TIMEOUT_MS;
		uint64 time_wait_ms = 2 * NETWORK_TCP_MSL_MS;
		uint64 window_probe_ms = NETWORK_TCP_WINDOW_PROBE_MS;
		uint64 stall_timeout_ms = NETWORK_TCP_STALL_TIMEOUT_MS;
		stduint retry_limit = NETWORK_TCP_RETRY_LIMIT;
		uint32 initial_sequence = 0;
	};

	struct TCPTransmitRecord {
		uint32 sequence;
		stduint length, request_id, retry_count, submitted_length, transmitted_length;
		uint64 first_ms, last_ms;
		bool transmitted, retransmitted, rtt_sampled, valid;
	};

	struct TCPReceiveStatistics {
		uint64 duplicate_segments;
		uint64 out_of_order_segments;
		uint64 window_full;
	};

	class TCPObject : public TCPInterface {
	public:
		// Construct an endpoint with borrowed network and packet storage; no payload allocation occurs here.
		explicit TCPObject(NetworkInterface* network = nullptr,
			void* packet_buffer = nullptr, stduint packet_capacity = 0);

		// Release owned receive storage; allocator lifetime must exceed this object.
		~TCPObject() override;
		TCPObject(const TCPObject&) = delete;
		TCPObject& operator=(const TCPObject&) = delete;
		// Submit one segment using borrowed scratch storage; returns network acceptance without advancing sequence/state or owning retries.
		stdsint SendSegment(
			uint8 flags, uint32 sequence, uint32 acknowledgment, uint16 window, uint16 mss = 0, const void* payload = nullptr, stduint length = 0, stduint request_id = 0
		);
		// Enable the basic connection runtime; device, IPv4, and allocator must outlive this externally serialized object.
		bool Initialize(IPv4Object& ipv4, trait::Malloc& allocator, const TCPConfig_t& config);
		// Call after IPv4 reception and endpoint lookup; validates checksum/state and copies accepted data before returning.
		stdsint Input(const IPv4PacketView& packet);
		// Call from a bare-metal loop or an OS timer event; advances protocol work without reading the device or blocking.
		void Poll();
		// Return the next absolute deadline in the IPv4 clock's milliseconds, where one unit is exactly 1 ms.
		bool getNextDeadline(uint64& deadline_ms) const;
		// Forward IPv4 failures by request ID; false means the request does not belong to this connection.
		bool NotifyError(stduint request_id, NetworkError error);
		// Return the last connection failure; zero means no recorded error.
		TransportError getError() const;
		// Allocate bounded transmit records; payload storage is allocated lazily on the first queue operation, aligned to at least 32 bytes.
		bool InitializeTransmit(trait::Malloc& allocator, stduint capacity = NETWORK_TCP_TRANSMIT_CAPACITY,
			stduint payload_capacity = NETWORK_TCP_TRANSMIT_PAYLOAD);
		// Copy one sequence range into the tail slot; false leaves the queue unchanged.
		bool QueueTransmit(uint32 sequence, const void* payload, stduint length, uint64 now_ms);
		// Remove the newest reservation; caller must cancel its outstanding IPv4 request first.
		void CancelNewestTransmit();
		// Apply a validated cumulative ACK, trim partial ranges, and optionally return a fresh RTT sample in milliseconds.
		stduint AcknowledgeTransmit(uint32 acknowledgment, uint64 now_ms, uint64* sample_ms = nullptr);
		// Reject cumulative ACKs beyond bytes actually handed to the link, including unsent reserved sequence space.
		bool isTransmitAcknowledgmentValid(uint32 acknowledgment) const;
		// Mark the matching request as accepted by the link at an absolute monotonic millisecond timestamp.
		bool NotifyTransmit(stduint request_id, uint64 accepted_ms);
		// Clear all records, retaining storage; cancel associated IPv4 requests before calling.
		void ResetTransmit();
		// Inspect queue geometry; slot indices remain stable until their records are acknowledged or reset.
		stduint getTransmitCount() const;
		stduint getTransmitCapacity() const;
		stduint getTransmitHead() const;
		// Return a slot record for serialized protocol updates; null means an invalid slot index.
		TCPTransmitRecord* getTransmitRecord(stduint index);
		const TCPTransmitRecord* getTransmitRecord(stduint index) const;
		// Borrow stored bytes until the slot is acknowledged, reset, or reused; never retain across those operations.
		uint8* getTransmitPayload(stduint index);
		// Allocate bounded, 32-byte-aligned receive storage; repeated identical initialization preserves data.
		bool InitializeReceive(trait::Malloc& allocator, stduint capacity = NETWORK_TCP_RECEIVE_CAPACITY,
			stduint out_of_order = NETWORK_TCP_OUT_OF_ORDER_CAPACITY,
			stduint segment_capacity = NETWORK_TCP_OUT_OF_ORDER_PAYLOAD);
		// Process validated, demultiplexed payload; false means storage/window refusal, and acknowledgment must use the current receive sequence.
		bool ConsumePayload(const TCPSegmentView& segment);
		// Remember FIN's sequence and consume it only after all preceding bytes; true means a newly consumed FIN.
		bool ConsumeReceiveFin(const TCPSegmentView& segment);
		// Merge cached segments after reads; never performs device polling or OS scheduling.
		bool DrainReceive();
		// Clear receive data, EOF, errors and statistics, retaining allocated storage for endpoint reuse.
		void ResetReceive();
		// Discard queued data and disable application reception while permitting protocol acknowledgments.
		void ShutdownReceive();
		// Record a transport error without discarding bytes already readable by the application.
		void NotifyReceiveError(TransportError error);
		// Return buffered readable bytes; serialize all receive methods with packet input.
		stduint getReceiveSize() const;
		// Return the unscaled advertised window, bounded by actual receive capacity.
		uint16 getReceiveWindow() const;
		// Report consumed peer FIN; EOF is returned only after buffered bytes have been read.
		bool isReceiveClosed() const;
		// Copy cumulative receive counters without transferring ownership of receive storage.
		void getReceiveStatistics(TCPReceiveStatistics& statistics) const;
		// Return the lower network interface; no ownership is transferred.
		NetworkInterface* getNetwork() const override;
		// Clear legacy connection state while retaining the externally supplied accept queue.
		void Reset(NetworkInterface* network = nullptr,
			void* packet_buffer = nullptr, stduint packet_capacity = 0);
		// Bind a borrowed network interface whose lifetime exceeds this object.
		void setNetwork(NetworkInterface* network);
		// Bind borrowed packet scratch storage; serialize use with packet processing.
		void setPacketBuffer(void* packet_buffer, stduint packet_capacity);
		// Bind borrowed accept records and clear queue indices; do not replace a live queue.
		void setAcceptQueue(TCPConnectionContext* pending, stduint capacity);
		// Set the next IPv4 identification used when building packets.
		void setIdentification(uint16 identification);
		// Set the receive window advertised by packet builders.
		void setWindow(uint16 window);
		// Access the current control block; mutations require external serialization.
		TCPConnectionControlBlock& getControl();
		// Inspect the current control block without changing it.
		const TCPConnectionControlBlock& getControl() const;
		// Return the number of queued accepted connection contexts.
		stduint getPendingAcceptCount() const;
		// Report whether a local endpoint has been assigned.
		bool isBound() const;
		// Read the protocol connection state; this is independent of the device link state.
		TCPConnectionState getConnectionState() const;
		// Report the object connection flag; protocol state is available separately.
		bool isConnected() const;
		// Report whether this object accepts passive connections.
		bool isListening() const;
		// Assign the local IPv4 endpoint and validate its address and port.
		stdsint Bind(const TransportEndpoint& local) override;
		// Start an asynchronous handshake in runtime mode; zero means initiated, and isConnected becomes true only after the handshake.
		stdsint Connect(const TransportEndpoint& remote) override;
		// Enable passive listening with an externally supplied accept queue.
		stdsint Listen(stduint backlog) override;
		// Remove one queued connection context without waiting for network input.
		stdsint Accept(TransportConnectionContext& connection) override;
		// Runtime mode copies a possibly partial byte stream into the transmit queue; acceptance does not mean a peer ACK.
		stdsint Send(const TransportPayloadContext& payload) override;
		// Read a byte stream without waiting: positive bytes, WouldBlock, zero for EOF/zero capacity, or an error.
		stdsint Receive(TransportMutablePayloadContext& payload) override;
		// Unsupported commands return failure without changing connection state.
		stdsint Control(stduint command, void* args) override;
		// Request an orderly write close after queued bytes are acknowledged; Poll drives FIN and TIME-WAIT.
		stdsint Close();
		// Initialize passive-handshake sequence state; packet delivery remains externally serialized.
		void BeginPassiveConnection(const IPv4Address& local_ip, uint16 local_port,
			const IPv4Address& remote_ip, uint16 remote_port,
			const TCPSegmentView& segment, uint32 initial_sequence);
		// Validate the final passive-handshake ACK and update connection state.
		bool AcceptHandshakeAck(const TCPSegmentView& segment);
		// Check whether the ACK covers the locally submitted FIN.
		bool AcceptCloseAck(const TCPSegmentView& segment);
		// Copy a completed connection context into the bounded accept queue.
		bool EnqueueAccept(const TCPConnectionContext& connection);
		// Pop a TCP connection context; false means no context is queued.
		bool Accept(TCPConnectionContext& connection);
		// Check whether the segment begins at the next expected receive sequence.
		bool isExpectedSegment(const TCPSegmentView& segment) const;
		// Advance receive sequence for an already accepted in-order segment.
		bool ConsumeExpectedSegment(const TCPSegmentView& segment);

	private:
		// Preserve per-send endpoint overrides while sharing wire construction with the basic runtime and OS paths.
		stdsint SubmitSegment(const TCPEndpoint& local, const TCPEndpoint& remote, uint8 flags,
			uint32 sequence, uint32 acknowledgment, uint16 window, uint16 mss, const void* payload, stduint length, stduint request_id);
		struct ReceiveState;
		ReceiveState* receive_ = nullptr;
		bool AppendReceive(const uint8* payload, stduint length);
		bool StoreReceive(const TCPSegmentView& segment);
		bool ConsumePendingReceiveFin();
		void ReleaseReceive();
		struct TransmitState;
		TransmitState* transmit_ = nullptr;
		void ReleaseTransmit();
		struct Runtime;
		Runtime* runtime_ = nullptr;
		void ReleaseRuntime();
		bool RuntimeSend(uint8 flags, uint32 sequence, const uint8* data, stduint length, TCPTransmitRecord* record = nullptr);
		void RuntimePeerFin();
		void RuntimeFail(TransportError error);
	protected:
		NetworkInterface* network_;
		uint8* packet_buffer_;
		stduint packet_capacity_;
		TCPConnectionContext* accept_pending_;
		stduint accept_capacity_;
		stduint accept_head_;
		stduint accept_tail_;
		stduint accept_count_;
		TCPConnectionControlBlock control_;
		stduint backlog_;
		uint16 identification_;
		uint16 window_;
		bool bound_;
		bool connected_;
		bool listening_;
	};

	// Compare sequence numbers modulo 2^32; callers keep spans below half the sequence space.
	bool TCPSequenceBefore(uint32 lhs, uint32 rhs);
	bool TCPSequenceAfter(uint32 lhs, uint32 rhs);
	bool TCPSequenceInWindow(uint32 sequence, uint32 first, uint16 window);

	// Read a valid MSS option; zero means absent or malformed. The caller chooses the default policy.
	uint16 TCPReadMSS(const TCPSegmentView& segment);
	// Share segment-window validation while leaving endpoint lookup and state-dependent exceptions to the caller.
	bool TCPSequenceAcceptable(uint32 expected, uint16 window, const TCPSegmentView& segment);
	uint32 TCPSequenceLength(const TCPSegmentView& segment);
	void TCPBeginPassiveConnection(TCPConnectionControlBlock& connection,
		const IPv4Address& local_ip, uint16 local_port,
		const IPv4Address& remote_ip, uint16 remote_port,
		const TCPSegmentView& segment, uint32 initial_sequence);
	bool TCPAcceptHandshakeAck(TCPConnectionControlBlock& connection, const TCPSegmentView& segment);
	bool TCPIsExpectedSegment(const TCPConnectionControlBlock& connection, const TCPSegmentView& segment);
	uint32 TCPExpectedAcknowledge(const TCPConnectionControlBlock& connection, const TCPSegmentView& segment);
	bool TCPConsumeExpectedSegment(TCPConnectionControlBlock& connection, const TCPSegmentView& segment);

	// Ethernet/IPv4 payloads can put TCP fields at halfword offsets in SDRAM; prevent merged unaligned word loads.
	inline uint32 TCPRead32(const uint8* data) {
		const volatile uint8* bytes = data;
		return (uint32(bytes[0]) << 24) | (uint32(bytes[1]) << 16) |
			(uint32(bytes[2]) << 8) | uint32(bytes[3]);
	}

	// Keep the inverse transfer byte-wise for headers whose placement is not word-aligned.
	inline void TCPWrite32(uint8* data, uint32 value) {
		volatile uint8* bytes = data;
		bytes[0] = uint8(value >> 24);
		bytes[1] = uint8(value >> 16);
		bytes[2] = uint8(value >> 8);
		bytes[3] = uint8(value);
	}

	inline bool ParseTCPSegment(const IPv4PacketView& ipv4, TCPSegmentView& segment) {
		if (ipv4.protocol != uint8(IPv4Protocol::TCP)) return false;
		if (!ipv4.payload || ipv4.payload_length < TCPMinHeaderLength) return false;
		const auto* header = reinterpret_cast<const TCPHeader*>(ipv4.payload);
		const uint8 header_length = uint8((header->data_offset_reserved >> 4) * 4);
		if (header_length < TCPMinHeaderLength || ipv4.payload_length < header_length) return false;
		segment.header = header;
		segment.source_port = EthernetRead16(header->source_port);
		segment.destination_port = EthernetRead16(header->destination_port);
		segment.sequence = TCPRead32(header->sequence);
		segment.acknowledgment = TCPRead32(header->acknowledgment);
		segment.header_length = header_length;
		segment.flags = header->flags;
		segment.window = EthernetRead16(header->window);
		segment.checksum = EthernetRead16(header->checksum);
		segment.urgent_pointer = EthernetRead16(header->urgent_pointer);
		segment.payload = ipv4.payload + header_length;
		segment.payload_length = ipv4.payload_length - header_length;
		return true;
	}

	inline void BuildTCPHeader(TCPHeader& header, uint16 source_port, uint16 destination_port,
		uint32 sequence, uint32 acknowledgment, uint8 flags, uint16 window,
		uint16 urgent_pointer = 0, uint16 checksum = 0, uint8 header_length = TCPMinHeaderLength) {
		EthernetWrite16(header.source_port, source_port);
		EthernetWrite16(header.destination_port, destination_port);
		TCPWrite32(header.sequence, sequence);
		TCPWrite32(header.acknowledgment, acknowledgment);
		header.data_offset_reserved = uint8((header_length / 4) << 4);
		header.flags = flags;
		EthernetWrite16(header.window, window);
		EthernetWrite16(header.checksum, checksum);
		EthernetWrite16(header.urgent_pointer, urgent_pointer);
	}

	inline void TCPChecksumAddBytes(uint32& sum, const uint8* bytes, stduint length) {
		for (; length > 1; length -= 2, bytes += 2) {
			sum += (uint16(bytes[0]) << 8) | uint16(bytes[1]);
		}
		if (length) sum += uint16(bytes[0]) << 8;
	}

	inline uint16 TCPChecksumFold(uint32 sum) {
		while (sum >> 16) sum = (sum & 0xFFFFu) + (sum >> 16);
		return uint16(~sum);
	}

	inline uint16 TCPIPv4Checksum(const IPv4Address& source, const IPv4Address& destination,
		const void* tcp_packet, stduint tcp_length) {
		uint32 sum = 0;
		TCPChecksumAddBytes(sum, source.octet, IPv4AddressLength);
		TCPChecksumAddBytes(sum, destination.octet, IPv4AddressLength);
		sum += uint16(IPv4Protocol::TCP);
		sum += uint16(tcp_length);
		TCPChecksumAddBytes(sum, reinterpret_cast<const uint8*>(tcp_packet), tcp_length);
		return TCPChecksumFold(sum);
	}

	inline bool ValidateTCPIPv4Checksum(const IPv4PacketView& ipv4, const TCPSegmentView& segment) {
		return TCPIPv4Checksum(ipv4.source, ipv4.destination, segment.header, ipv4.payload_length) == 0;
	}

	inline stduint BuildTCPIPv4Reset(uint8* buffer, stduint capacity,
		const MacAddress& local_mac, const MacAddress& target_mac,
		const IPv4Address& local_ip, const IPv4PacketView& request,
		const TCPSegmentView& segment, uint16 identification) {
		constexpr stduint tcp_length = TCPMinHeaderLength;
		constexpr stduint ipv4_length = IPv4MinHeaderLength + tcp_length;
		constexpr stduint frame_length = EthernetHeaderLength + ipv4_length;
		if (!buffer || capacity < frame_length) return 0;

		auto* ethernet = reinterpret_cast<EthernetHeader*>(buffer);
		EthernetWriteAddress(ethernet->destination, target_mac);
		EthernetWriteAddress(ethernet->source, local_mac);
		EthernetWrite16(ethernet->type, uint16(EthernetType::IPv4));

		auto* ipv4 = reinterpret_cast<IPv4Header*>(buffer + EthernetHeaderLength);
		BuildIPv4Header(*ipv4, local_ip, request.source, uint8(IPv4Protocol::TCP),
			uint16(ipv4_length), identification);

		uint32 sequence = 0;
		uint32 acknowledgment = 0;
		uint8 flags = TCPFlagRST;
		if (segment.flags & TCPFlagACK) {
			sequence = segment.acknowledgment;
		}
		else {
			flags = TCPFlagRST | TCPFlagACK;
			acknowledgment = segment.sequence + uint32(segment.payload_length);
			if (segment.flags & TCPFlagSYN) acknowledgment++;
			if (segment.flags & TCPFlagFIN) acknowledgment++;
		}

		auto* tcp = reinterpret_cast<TCPHeader*>(
			buffer + EthernetHeaderLength + IPv4MinHeaderLength);
		BuildTCPHeader(*tcp, segment.destination_port, segment.source_port,
			sequence, acknowledgment, flags, 0);
		const uint16 checksum = TCPIPv4Checksum(local_ip, request.source, tcp, tcp_length);
		EthernetWrite16(tcp->checksum, checksum);
		return frame_length;
	}

	inline stduint BuildTCPIPv4SynAck(uint8* buffer, stduint capacity,
		const MacAddress& local_mac, const MacAddress& target_mac,
		const IPv4Address& local_ip, const IPv4PacketView& request,
		const TCPSegmentView& segment, uint32 sequence, uint16 window, uint16 identification) {
		constexpr stduint tcp_length = TCPMinHeaderLength;
		constexpr stduint ipv4_length = IPv4MinHeaderLength + tcp_length;
		constexpr stduint frame_length = EthernetHeaderLength + ipv4_length;
		if (!buffer || capacity < frame_length) return 0;

		auto* ethernet = reinterpret_cast<EthernetHeader*>(buffer);
		EthernetWriteAddress(ethernet->destination, target_mac);
		EthernetWriteAddress(ethernet->source, local_mac);
		EthernetWrite16(ethernet->type, uint16(EthernetType::IPv4));

		auto* ipv4 = reinterpret_cast<IPv4Header*>(buffer + EthernetHeaderLength);
		BuildIPv4Header(*ipv4, local_ip, request.source, uint8(IPv4Protocol::TCP),
			uint16(ipv4_length), identification);

		auto* tcp = reinterpret_cast<TCPHeader*>(
			buffer + EthernetHeaderLength + IPv4MinHeaderLength);
		BuildTCPHeader(*tcp, segment.destination_port, segment.source_port,
			sequence, segment.sequence + 1, TCPFlagSYN | TCPFlagACK, window);
		const uint16 checksum = TCPIPv4Checksum(local_ip, request.source, tcp, tcp_length);
		EthernetWrite16(tcp->checksum, checksum);
		return frame_length;
	}

	inline stduint BuildTCPIPv4Ack(uint8* buffer, stduint capacity,
		const MacAddress& local_mac, const MacAddress& target_mac,
		const IPv4Address& local_ip, const IPv4PacketView& request,
		const TCPSegmentView& segment, uint32 sequence, uint32 acknowledgment,
		uint16 window, uint16 identification) {
		constexpr stduint tcp_length = TCPMinHeaderLength;
		constexpr stduint ipv4_length = IPv4MinHeaderLength + tcp_length;
		constexpr stduint frame_length = EthernetHeaderLength + ipv4_length;
		if (!buffer || capacity < frame_length) return 0;

		auto* ethernet = reinterpret_cast<EthernetHeader*>(buffer);
		EthernetWriteAddress(ethernet->destination, target_mac);
		EthernetWriteAddress(ethernet->source, local_mac);
		EthernetWrite16(ethernet->type, uint16(EthernetType::IPv4));

		auto* ipv4 = reinterpret_cast<IPv4Header*>(buffer + EthernetHeaderLength);
		BuildIPv4Header(*ipv4, local_ip, request.source, uint8(IPv4Protocol::TCP),
			uint16(ipv4_length), identification);

		auto* tcp = reinterpret_cast<TCPHeader*>(
			buffer + EthernetHeaderLength + IPv4MinHeaderLength);
		BuildTCPHeader(*tcp, segment.destination_port, segment.source_port,
			sequence, acknowledgment, TCPFlagACK, window);
		const uint16 checksum = TCPIPv4Checksum(local_ip, request.source, tcp, tcp_length);
		EthernetWrite16(tcp->checksum, checksum);
		return frame_length;
	}

}
}

#endif
