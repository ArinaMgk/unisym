// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [System.Network.Layer.Application] HTTP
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

#include "../../../../../../inc/cpp/System/Network/Layer/Application/HTTP.hpp"


namespace uni {
namespace Network {
namespace {
	bool Token(char c) {
		return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			c == '!' || c == '#' || c == '$' || c == '%' || c == '&' || c == 39 || c == '*' ||
			c == '+' || c == '-' || c == '.' || c == '^' || c == '_' || c == 96 || c == '|' || c == '~';
	}
	bool Equal(const char* a, stduint length, const char* b) {
		if (length != HTTPStringLength(b)) return false;
		for0(i, length) if (a[i] != b[i]) return false;
		return true;
	}
}

	struct HTTPObject::State {
		TransportInterface* transport;
		trait::Malloc* allocator;
		HTTPConfig_t config;
		HTTPRequestView request;
		HTTPResponseConfig_t response;
		HTTPResponseView client_response;
		char* raw;
		stduint raw_begin, raw_end, tail_begin, tail_end, remaining, line_length, trailer_bytes, interim;
		uint8 framing, chunk_phase;
		bool response_ready, body_done;
		char* input;
		char* header;
		char* output;
		stduint received, header_length, header_sent, output_length, output_sent, accepted_body;
		uint64 last_ms, started_ms, response_ms;
		HTTPState phase;
		TransportError error;
		bool clock_started, request_ready, head, sealed;
	};

	HTTPParseResult HTTPObject::ParseRequest() {
		const char* data = state_->input;
		const stduint length = state_->received;
		auto& request = state_->request;
		request = {};
		if (!data) return HTTPParseResult::Invalid;
		const stduint end = HTTPHeaderLength(data, length);
		if (!end) return HTTPParseResult::Incomplete;
		stduint line = 0;
		while (line + 1 < end && !(data[line] == '\r' && data[line + 1] == '\n')) ++line;
		stduint method = 0;
		while (method < line && Token(data[method])) ++method;
		if (!method || method >= line || data[method] != ' ') return HTTPParseResult::Invalid;
		const stduint target = method + 1;
		stduint finish = target;
		while (finish < line && data[finish] != ' ') {
			if ((uint8)data[finish] <= 32 || (uint8)data[finish] >= 127 || data[finish] == '#') return HTTPParseResult::Invalid;
			++finish;
		}
		if (finish == target || line - finish != 9) return HTTPParseResult::Invalid;
		if (!Equal(data + finish + 1, 5, "HTTP/")) return HTTPParseResult::Invalid;
		if (data[finish + 6] != '1' || data[finish + 7] != '.' ||
			(data[finish + 8] != '0' && data[finish + 8] != '1')) return HTTPParseResult::UnsupportedVersion;
		request.minor_version = uint8(data[finish + 8] - '0');
		request.method = data; request.method_length = method;
		stduint path = target;
		bool absolute = false;
		if (finish - target >= 7 && Equal(data + target, 7, "http://")) {
			absolute = true;
			path += 7;
			const stduint authority = path;
			while (path < finish && data[path] != '/' && data[path] != '?') ++path;
			if (path == authority) return HTTPParseResult::Invalid;
			for (stduint i = authority; i < path; ++i) if (data[i] == '@') return HTTPParseResult::Invalid;
		}
		if ((!absolute && data[path] != '/') || (path < finish && data[path] != '/' && data[path] != '?')) return HTTPParseResult::Invalid;
		stduint query = path;
		while (query < finish && data[query] != '?') ++query;
		request.path = query == path ? "/" : data + path;
		request.path_length = query == path ? 1 : query - path;
		request.query = query < finish ? data + query + 1 : nullptr;
		request.query_length = query < finish ? finish - query - 1 : 0;
		stduint hosts = 0;
		for (stduint cursor = line + 2; cursor + 2 < end;) {
			stduint stop = cursor;
			while (stop + 1 < end && !(data[stop] == '\r' && data[stop + 1] == '\n')) ++stop;
			stduint colon = cursor;
			while (colon < stop && Token(data[colon])) ++colon;
			if (colon == cursor || colon >= stop || data[colon] != ':') return HTTPParseResult::Invalid;
			stduint first = colon + 1, last = stop;
			for (stduint i = first; i < stop; ++i)
				if (((uint8)data[i] < 32 && data[i] != '\t') || (uint8)data[i] == 127) return HTTPParseResult::Invalid;
			while (first < last && (data[first] == ' ' || data[first] == '\t')) ++first;
			while (last > first && (data[last - 1] == ' ' || data[last - 1] == '\t')) --last;
			if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Host")) {
				if (++hosts != 1 || first == last) return HTTPParseResult::Invalid;
				for (stduint i = first; i < last; ++i)
					if ((uint8)data[i] <= 32 || data[i] == ',' || data[i] == '/' || data[i] == '@') return HTTPParseResult::Invalid;
			} else if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Content-Length")) {
				if (request.has_content_length || first == last) return HTTPParseResult::Invalid;
				request.has_content_length = true;
				for (stduint i = first; i < last; ++i) {
					if (data[i] < '0' || data[i] > '9' || request.content_length > (~stduint(0) - stduint(data[i] - '0')) / 10)
						return HTTPParseResult::Invalid;
					request.content_length = request.content_length * 10 + stduint(data[i] - '0');
				}
			} else if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Transfer-Encoding")) request.transfer_encoding = true;
			else if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Expect")) request.expect = true;
			cursor = stop + 2;
		}
		if ((request.minor_version && hosts != 1) || (request.transfer_encoding && request.has_content_length)) return HTTPParseResult::Invalid;
		request.header_length = end;
		return HTTPParseResult::Complete;
	}

	bool HTTPObject::BuildResponseHeader() {
		char* output = state_->header;
		const stduint capacity = state_->config.header_capacity;
		const auto& config = state_->response;
		if (!output || !config.content_type) return false;
		const char* status = nullptr;
		switch (config.status_code) {
		case 200: status = "200 OK"; break;
		case 400: status = "400 Bad Request"; break;
		case 404: status = "404 Not Found"; break;
		case 405: status = "405 Method Not Allowed"; break;
		case 408: status = "408 Request Timeout"; break;
		case 413: status = "413 Content Too Large"; break;
		case 417: status = "417 Expectation Failed"; break;
		case 431: status = "431 Request Header Fields Too Large"; break;
		case 501: status = "501 Not Implemented"; break;
		case 505: status = "505 HTTP Version Not Supported"; break;
		default: return false;
		}
		for (const char* p = config.content_type; *p; ++p) if ((uint8)*p < 32 || (uint8)*p == 127) return false;
		stduint used = 0;
		auto append = [&](const char* text) {
			while (*text) { if (used == capacity) return false; output[used++] = *text++; }
			return true;
		};
		char digits[3 * sizeof(stduint)]; stduint count = 0, value = config.content_length;
		do { digits[count++] = char('0' + value % 10); value /= 10; } while (value);
		if (!append(config.http10 ? "HTTP/1.0 " : "HTTP/1.1 ") || !append(status) ||
			!append("\r\nContent-Type: ") || !append(config.content_type) || !append("\r\nContent-Length: ")) return false;
		while (count) { if (used == capacity) return false; output[used++] = digits[--count]; }
		if (!append("\r\nConnection: close\r\n") ||
			(config.allow_get_head && !append("Allow: GET, HEAD\r\n")) || !append("\r\n")) return false;
		state_->header_length = used;
		return true;
	}
	HTTPObject::~HTTPObject() {
		if (!state_) return;
		auto* allocator = state_->allocator;
		allocator->deallocate(state_->input); allocator->deallocate(state_->header); allocator->deallocate(state_->output);
		if (state_->raw) allocator->deallocate(state_->raw);
		state_->~State(); allocator->deallocate(state_);
	}
	bool HTTPObject::Initialize(TransportInterface& transport, trait::Malloc& allocator, const HTTPConfig_t& config) {
		static_assert(NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT >= 5 &&
			NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT < sizeof(stduint) * 8, "HTTP alignment must be at least 32 bytes");
		if (state_ || (config.role != HTTPRole::Client && config.role != HTTPRole::Server) ||
			transport.getProtocol() != TransportProtocol::TCP || config.request_capacity < 4 ||
			!config.header_capacity || !config.send_capacity || !config.header_timeout_ms || !config.response_timeout_ms ||
			config.request_capacity > (~stduint(0) >> 1) || config.header_capacity > (~stduint(0) >> 1) ||
			config.send_capacity > (~stduint(0) >> 1)) return false;
		auto* storage = allocator.allocate(sizeof(State), NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT);
		if (!storage) return false;
		auto* state = new (storage) State{};
		state->input = (char*)allocator.allocate(config.request_capacity, NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT);
		state->header = (char*)allocator.allocate(config.header_capacity, NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT);
		state->output = (char*)allocator.allocate(config.send_capacity, NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT);
		if (config.role == HTTPRole::Client) state->raw = (char*)allocator.allocate(config.send_capacity, NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT);
		if (!state->input || !state->header || !state->output || (config.role == HTTPRole::Client && !state->raw)) {
			if (state->input) allocator.deallocate(state->input);
			if (state->header) allocator.deallocate(state->header);
			if (state->output) allocator.deallocate(state->output);
			if (state->raw) allocator.deallocate(state->raw);
			state->~State(); allocator.deallocate(state); return false;
		}
		state->transport = &transport; state->allocator = &allocator; state->config = config;
		state->phase = config.role == HTTPRole::Client ? HTTPState::Idle : HTTPState::ReceivingHeader; state_ = state;
		return true;
	}
	TransportInterface* HTTPObject::getTransport() const { return state_ ? state_->transport : nullptr; }
	HTTPState HTTPObject::getState() const { return state_ ? state_->phase : HTTPState::Uninitialized; }
	TransportError HTTPObject::getError() const { return state_ ? state_->error : TransportError::NotReady; }
	const HTTPRequestView* HTTPObject::getRequest() const { return state_ && state_->request_ready ? &state_->request : nullptr; }
	void HTTPObject::Fail(TransportError error) { state_->error = error; state_->phase = HTTPState::Failed; }
	stdsint HTTPObject::Control(stduint command, void* args) { (void)command; (void)args; return stdsint(TransportError::NotSupported); }

	bool HTTPObject::BeginResponse(const HTTPResponseConfig_t& config) {
		if (!state_ || state_->config.role != HTTPRole::Server || state_->phase != HTTPState::RequestReady) return false;
		state_->response = config;
		state_->response.http10 = state_->request.minor_version == 0 && state_->request.header_length;
		if (!BuildResponseHeader()) { Fail(TransportError::BufferTooSmall); return false; }
		state_->phase = HTTPState::SendingResponse;
		return true;
	}
	stdsint HTTPObject::Send(const ApplicationPayloadContext& payload) {
		if (!state_) return stdsint(TransportError::NotReady);
		auto& state = *state_;
		if (state.phase == HTTPState::Failed) return stdsint(state.error);
		if (state.config.role == HTTPRole::Client) return payload.payload_length ? stdsint(TransportError::NotSupported) : 0;
		if (state.phase != HTTPState::SendingResponse || state.sealed) return stdsint(TransportError::NotReady);
		if (!payload.payload && payload.payload_length) return stdsint(TransportError::InvalidArgument);
		if (!payload.payload_length) return 0;
		if (state.head) return stdsint(TransportError::NotSupported);
		if (payload.payload_length > state.response.content_length - state.accepted_body) return stdsint(TransportError::InvalidArgument);
		if (state.output_sent == state.output_length) state.output_sent = state.output_length = 0;
		const stduint length = minof(payload.payload_length, state.config.send_capacity - state.output_length);
		if (!length) return stdsint(TransportError::WouldBlock);
		const auto* bytes = (const char*)payload.payload;
		for0(i, length) state.output[state.output_length + i] = bytes[i];
		state.output_length += length; state.accepted_body += length;
		return stdsint(length);
	}
	bool HTTPObject::FinishResponse() {
		if (!state_ || state_->phase != HTTPState::SendingResponse) return false;
		if (!state_->head && state_->accepted_body != state_->response.content_length) return false;
		state_->sealed = true; return true;
	}
	stdsint HTTPObject::Receive(ApplicationMutablePayloadContext& payload) {
		payload.payload_length = 0;
		if (!state_) return stdsint(TransportError::NotReady);
		if (!payload.payload && payload.capacity) return stdsint(TransportError::InvalidArgument);
		if (state_->phase == HTTPState::Failed) return stdsint(state_->error);
		if (!payload.capacity) return 0;
		if (state_->config.role == HTTPRole::Client) {
			auto& state = *state_;
			const stduint length = minof(payload.capacity, state.output_length - state.output_sent);
			auto* bytes = (char*)payload.payload;
			for0(i, length) bytes[i] = state.output[state.output_sent + i];
			state.output_sent += length; payload.payload_length = length;
			if (length) return stdsint(length);
			return state.phase == HTTPState::Complete ? 0 : stdsint(TransportError::WouldBlock);
		}
		return state_->request_ready ? 0 : stdsint(TransportError::WouldBlock);
	}
	void HTTPObject::Reject(uint16 status) {
		state_->head = Equal(state_->request.method, state_->request.method_length, "HEAD");
		state_->phase = HTTPState::RequestReady;
		HTTPResponseConfig_t config{};
		config.status_code = status; config.content_length = 0; config.allow_get_head = status == 405;
		if (BeginResponse(config)) (void)FinishResponse();
	}
	void HTTPObject::Poll(uint64 now_ms) {
		if (!state_ || state_->phase == HTTPState::Complete || state_->phase == HTTPState::Failed) return;
		auto& state = *state_;
		if (state.clock_started && now_ms < state.last_ms) { Fail(TransportError::InvalidArgument); return; }
		if (!state.clock_started) { state.clock_started = true; state.started_ms = now_ms; }
		state.last_ms = now_ms;
		if (state.config.role == HTTPRole::Client) { PollClient(now_ms); return; }
		if (state.phase == HTTPState::ReceivingHeader) {
			TransportMutablePayloadContext input{};
			input.payload = state.input + state.received; input.capacity = state.config.request_capacity - state.received;
			const stdsint received = state.transport->Receive(input);
			if (received > 0) {
				if (stduint(received) > input.capacity) { Fail(TransportError::InvalidPacket); return; }
				state.received += stduint(received);
			} else if (!received) { Fail(TransportError::InvalidPacket); return; }
			else if (received != stdsint(TransportError::WouldBlock)) { Fail(TransportError(received)); return; }
			const auto result = ParseRequest();
			if (result == HTTPParseResult::Complete) {
				state.head = Equal(state.request.method, state.request.method_length, "HEAD");
				state.response_ms = now_ms;
				if (!state.head && !Equal(state.request.method, state.request.method_length, "GET")) Reject(405);
				else if (state.request.expect) Reject(417);
				else if (state.request.transfer_encoding) Reject(501);
				else if (state.request.content_length) Reject(413);
				else { state.request_ready = true; state.phase = HTTPState::RequestReady; }
			} else if (result != HTTPParseResult::Incomplete) { state.response_ms = now_ms; Reject(result == HTTPParseResult::UnsupportedVersion ? 505 : 400); }
			else if (state.received == state.config.request_capacity) { state.response_ms = now_ms; Reject(431); }
			else if (now_ms - state.started_ms >= state.config.header_timeout_ms) { state.response_ms = now_ms; Reject(408); }
		}
		if (state.phase == HTTPState::RequestReady || state.phase == HTTPState::SendingResponse) {
			if (now_ms - state.response_ms >= state.config.response_timeout_ms) { Fail(TransportError::TimedOut); return; }
		}
		if (state.phase != HTTPState::SendingResponse) return;
		const bool header = state.header_sent < state.header_length;
		TransportPayloadContext output{};
		if (header) { output.payload = state.header + state.header_sent; output.payload_length = state.header_length - state.header_sent; }
		else { output.payload = state.output + state.output_sent; output.payload_length = state.output_length - state.output_sent; }
		if (output.payload_length) {
			const stdsint sent = state.transport->Send(output);
			if (sent > 0) {
				if (stduint(sent) > output.payload_length) { Fail(TransportError::InvalidPacket); return; }
				if (header) state.header_sent += stduint(sent); else state.output_sent += stduint(sent);
			} else if (sent != 0 && sent != stdsint(TransportError::WouldBlock)) { Fail(TransportError(sent)); return; }
		}
		if (state.sealed && state.header_sent == state.header_length && state.output_sent == state.output_length)
			state.phase = HTTPState::Complete;
	}

	const HTTPResponseView* HTTPObject::getResponse() const {
		return state_ && state_->response_ready ? &state_->client_response : nullptr;
	}
	bool HTTPObject::BeginRequest(const HTTPRequestConfig_t& config) {
		if (!state_ || state_->config.role != HTTPRole::Client || state_->phase != HTTPState::Idle ||
			!config.host || !*config.host || !config.path || *config.path != '/' ||
			(config.method != HTTPMethod::GET && config.method != HTTPMethod::HEAD)) return false;
		for (const char* p = config.host; *p; ++p)
			if ((uint8)*p <= 32 || (uint8)*p >= 127 || *p == '/' || *p == '@' || *p == '#') return false;
		for (const char* p = config.path; *p; ++p) if ((uint8)*p <= 32 || (uint8)*p >= 127 || *p == '#') return false;
		stduint used = 0;
		auto append = [&](const char* p) {
			while (*p) { if (used == state_->config.header_capacity) return false; state_->header[used++] = *p++; }
			return true;
		};
		if (!append(config.method == HTTPMethod::HEAD ? "HEAD " : "GET ") || !append(config.path) ||
			!append(" HTTP/1.1\r\nHost: ") || !append(config.host) || !append("\r\nConnection: close\r\n\r\n")) {
			Fail(TransportError::BufferTooSmall); return false;
		}
		state_->head = config.method == HTTPMethod::HEAD; state_->header_length = used;
		state_->phase = HTTPState::SendingRequest; state_->clock_started = false;
		return true;
	}
	bool HTTPObject::ParseResponse() {
		auto& state = *state_;
		const char* data = state.input;
		const stduint end = HTTPHeaderLength(data, state.received);
		if (!end) return false;
		auto& response = state.client_response; response = {};
		stduint line = 0;
		while (line + 1 < end && !(data[line] == '\r' && data[line + 1] == '\n')) ++line;
		if (line < 13 || !Equal(data, 7, "HTTP/1.") || (data[7] != '0' && data[7] != '1') ||
			data[8] != ' ' || data[12] != ' ') { Fail(TransportError::InvalidPacket); return false; }
		uint16 status = 0;
		for (stduint i = 9; i < 12; ++i) {
			if (data[i] < '0' || data[i] > '9') { Fail(TransportError::InvalidPacket); return false; }
			status = uint16(status * 10 + data[i] - '0');
		}
		if (status < 100 || status > 599) { Fail(TransportError::InvalidPacket); return false; }
		for (stduint i = 13; i < line; ++i)
			if ((uint8)data[i] < 32 || (uint8)data[i] == 127) { Fail(TransportError::InvalidPacket); return false; }
		response.status = {status, data + 13, line > 13 ? line - 13 : 0}; response.has_status = true;
		bool transfer = false;
		for (stduint cursor = line + 2; cursor + 2 < end;) {
			stduint stop = cursor;
			while (stop + 1 < end && !(data[stop] == '\r' && data[stop + 1] == '\n')) ++stop;
			stduint colon = cursor;
			while (colon < stop && Token(data[colon])) ++colon;
			if (colon == cursor || colon >= stop || data[colon] != ':') { Fail(TransportError::InvalidPacket); return false; }
			stduint first = colon + 1, last = stop;
			for (stduint i = first; i < stop; ++i)
				if (((uint8)data[i] < 32 && data[i] != '\t') || (uint8)data[i] == 127) { Fail(TransportError::InvalidPacket); return false; }
			while (first < last && (data[first] == ' ' || data[first] == '\t')) ++first;
			while (last > first && (data[last - 1] == ' ' || data[last - 1] == '\t')) --last;
			if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Content-Length")) {
				if (response.has_content_length || first == last) { Fail(TransportError::InvalidPacket); return false; }
				response.has_content_length = true;
				for (stduint i = first; i < last; ++i) {
					if (data[i] < '0' || data[i] > '9' || response.content_length > (~stduint(0) - stduint(data[i] - '0')) / 10) {
						Fail(TransportError::InvalidPacket); return false;
					}
					response.content_length = response.content_length * 10 + stduint(data[i] - '0');
				}
			} else if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Transfer-Encoding")) {
				if (transfer || last - first != 7) { Fail(TransportError::NotSupported); return false; }
				const char* chunked = "chunked";
				for0(i, 7) if (!HTTPAsciiEqual(data[first + i], chunked[i])) { Fail(TransportError::NotSupported); return false; }
				transfer = true;
			} else if (HTTPHeaderNameMatch(data + cursor, stop - cursor, "Content-Type")) {
				response.has_content_type = true; response.content_type = data + first; response.content_type_length = last - first;
			}
			cursor = stop + 2;
		}
		if (transfer && response.has_content_length) { Fail(TransportError::InvalidPacket); return false; }
		if (status < 200) {
			if (status == 101 || ++state.interim > NETWORK_HTTP_INTERIM_LIMIT) { Fail(TransportError::NotSupported); return false; }
			const stduint tail = state.received - end;
			for0(i, tail) state.input[i] = state.input[end + i];
			state.received = tail; return false;
		}
		response.has_header = true; response.header = {data, end, nullptr, 0};
		state.response_ready = true;
		state.tail_begin = end; state.tail_end = state.received;
		state.framing = transfer ? 2 : (response.has_content_length ? 1 : 0);
		state.remaining = response.content_length;
		state.body_done = state.head || status == 204 || status == 304 || (state.framing == 1 && !state.remaining);
		state.phase = state.body_done ? HTTPState::Complete : HTTPState::ReceivingBody;
		return true;
	}
	void HTTPObject::DecodeBody() {
		auto& state = *state_;
		if (state.output_sent) {
			const stduint left = state.output_length - state.output_sent;
			for0(i, left) state.output[i] = state.output[state.output_sent + i];
			state.output_length = left; state.output_sent = 0;
		}
		while (!state.body_done && state.output_length < state.config.send_capacity) {
			char byte;
			if (state.tail_begin < state.tail_end) byte = state.input[state.tail_begin++];
			else if (state.raw_begin < state.raw_end) byte = state.raw[state.raw_begin++];
			else break;
			if (state.framing != 2) {
				state.output[state.output_length++] = byte;
				if (state.framing == 1 && !--state.remaining) state.body_done = true;
				continue;
			}
			if (state.chunk_phase == 1) {
				state.output[state.output_length++] = byte;
				if (!--state.remaining) state.chunk_phase = 2;
			} else if (state.chunk_phase == 2) {
				if (byte != '\r') { Fail(TransportError::InvalidPacket); return; } state.chunk_phase = 3;
			} else if (state.chunk_phase == 3) {
				if (byte != '\n') { Fail(TransportError::InvalidPacket); return; } state.chunk_phase = 0;
			} else {
				if (state.line_length == state.config.header_capacity) { Fail(TransportError::BufferTooSmall); return; }
				state.header[state.line_length++] = byte;
				if (state.chunk_phase == 4 && ++state.trailer_bytes > state.config.request_capacity) { Fail(TransportError::BufferTooSmall); return; }
				if (byte != '\n') continue;
				if (state.line_length < 2 || state.header[state.line_length - 2] != '\r') { Fail(TransportError::InvalidPacket); return; }
				const stduint length = state.line_length - 2;
				if (state.chunk_phase == 4) {
					if (!length) state.body_done = true;
					else {
						stduint colon = 0; while (colon < length && Token(state.header[colon])) ++colon;
						if (!colon || colon == length || state.header[colon] != ':' ||
							HTTPHeaderNameMatch(state.header, length, "Content-Length") ||
							HTTPHeaderNameMatch(state.header, length, "Transfer-Encoding")) { Fail(TransportError::InvalidPacket); return; }
						for (stduint i = colon + 1; i < length; ++i)
							if (((uint8)state.header[i] < 32 && state.header[i] != '\t') || (uint8)state.header[i] == 127) {
								Fail(TransportError::InvalidPacket); return;
							}
					}
				} else {
					stduint digits = 0; state.remaining = 0;
					for (; digits < length && state.header[digits] != ';'; ++digits) {
						char c = state.header[digits]; unsigned value;
						if (c >= '0' && c <= '9') value = unsigned(c - '0');
						else if (c >= 'a' && c <= 'f') value = unsigned(c - 'a' + 10);
						else if (c >= 'A' && c <= 'F') value = unsigned(c - 'A' + 10);
						else { Fail(TransportError::InvalidPacket); return; }
						if (state.remaining > (~stduint(0) - value) / 16) { Fail(TransportError::InvalidPacket); return; }
						state.remaining = state.remaining * 16 + value;
					}
					if (!digits) { Fail(TransportError::InvalidPacket); return; }
					for (stduint i = digits; i < length; ++i)
						if ((uint8)state.header[i] < 32 || (uint8)state.header[i] == 127) { Fail(TransportError::InvalidPacket); return; }
					state.chunk_phase = state.remaining ? 1 : 4;
				}
				state.line_length = 0;
			}
		}
		if (state.body_done && state.output_sent == state.output_length) state.phase = HTTPState::Complete;
	}
	void HTTPObject::PollClient(uint64 now_ms) {
		auto& state = *state_;
		if (state.phase == HTTPState::Idle) return;
		if (now_ms - state.started_ms >= state.config.response_timeout_ms) { Fail(TransportError::TimedOut); return; }
		if (state.phase == HTTPState::SendingRequest) {
			TransportPayloadContext output{};
			output.payload = state.header + state.header_sent; output.payload_length = state.header_length - state.header_sent;
			const stdsint sent = state.transport->Send(output);
			if (sent < 0 && sent != stdsint(TransportError::WouldBlock)) { Fail(TransportError(sent)); return; }
			if (sent > 0) {
				if (stduint(sent) > output.payload_length) { Fail(TransportError::InvalidPacket); return; }
				state.header_sent += stduint(sent);
			}
			if (state.header_sent == state.header_length) { state.phase = HTTPState::ReceivingResponseHeader; state.response_ms = now_ms; }
			return;
		}
		if (state.phase == HTTPState::ReceivingResponseHeader) {
			// Parse already buffered interim responses before waiting for another transport read.
			for (stduint i = 0; i <= NETWORK_HTTP_INTERIM_LIMIT && HTTPHeaderLength(state.input, state.received); ++i) {
				if (ParseResponse() || state.phase == HTTPState::Failed) break;
			}
			if (state.phase == HTTPState::ReceivingResponseHeader) {
				if (now_ms - state.response_ms >= state.config.header_timeout_ms) { Fail(TransportError::TimedOut); return; }
				if (state.received == state.config.request_capacity) { Fail(TransportError::BufferTooSmall); return; }
				TransportMutablePayloadContext input{};
				input.payload = state.input + state.received; input.capacity = state.config.request_capacity - state.received;
				const stdsint received = state.transport->Receive(input);
				if (!received) { Fail(TransportError::InvalidPacket); return; }
				if (received < 0) { if (received != stdsint(TransportError::WouldBlock)) Fail(TransportError(received)); return; }
				if (stduint(received) > input.capacity) { Fail(TransportError::InvalidPacket); return; }
				state.received += stduint(received);
				return;
			}
		}
		if (state.phase != HTTPState::ReceivingBody) return;
		DecodeBody();
		if (state.phase != HTTPState::ReceivingBody || state.body_done || state.output_length == state.config.send_capacity) return;
		if (state.tail_begin != state.tail_end || state.raw_begin != state.raw_end) return;
		state.raw_begin = state.raw_end = 0;
		TransportMutablePayloadContext input{}; input.payload = state.raw; input.capacity = state.config.send_capacity;
		const stdsint received = state.transport->Receive(input);
		if (!received) {
			if (state.framing != 0) { Fail(TransportError::InvalidPacket); return; }
			state.body_done = true;
			if (state.output_sent == state.output_length) state.phase = HTTPState::Complete;
		} else if (received < 0) { if (received != stdsint(TransportError::WouldBlock)) Fail(TransportError(received)); }
		else {
			if (stduint(received) > input.capacity) { Fail(TransportError::InvalidPacket); return; }
			state.raw_end = stduint(received); DecodeBody();
		}
	}

}
}
