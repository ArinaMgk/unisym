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

#ifndef _INCPP_System_NETWORK_LAYER_APPLICATION_HTTP
#define _INCPP_System_NETWORK_LAYER_APPLICATION_HTTP

#include "../Application.hpp"
#include "../../../../trait/MallocTrait.hpp"


#ifndef NETWORK_HTTP_REQUEST_CAPACITY
#define NETWORK_HTTP_REQUEST_CAPACITY 2048U
#endif
#ifndef NETWORK_HTTP_HEADER_CAPACITY
#define NETWORK_HTTP_HEADER_CAPACITY 512U
#endif
#ifndef NETWORK_HTTP_SEND_CAPACITY
#define NETWORK_HTTP_SEND_CAPACITY 1024U
#endif
#ifndef NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT
#define NETWORK_HTTP_BUFFER_ALIGNMENT_SHIFT 5U
#endif
#ifndef NETWORK_HTTP_HEADER_TIMEOUT_MS
#define NETWORK_HTTP_HEADER_TIMEOUT_MS 5000ULL
#endif
#ifndef NETWORK_HTTP_RESPONSE_TIMEOUT_MS
#define NETWORK_HTTP_RESPONSE_TIMEOUT_MS 15000ULL
#endif

#ifndef NETWORK_HTTP_INTERIM_LIMIT
#define NETWORK_HTTP_INTERIM_LIMIT 16U
#endif

namespace uni {
namespace Network {

	enum class HTTPParseResult : uint8 { Incomplete, Complete, Invalid, UnsupportedVersion };

	struct HTTPRequestView {
		const char* method;
		stduint method_length;
		const char* path;
		stduint path_length;
		const char* query;
		stduint query_length;
		stduint header_length, content_length;
		uint8 minor_version;
		bool has_content_length, transfer_encoding, expect;
	};

	struct HTTPResponseConfig_t {
		uint16 status_code = 200;
		const char* content_type = "text/html; charset=utf-8";
		stduint content_length = 0;
		bool allow_get_head = false;
		bool http10 = false;
	};

	enum class HTTPRole : uint8 { Server, Client };
	enum class HTTPMethod : uint8 { GET, HEAD };
	struct HTTPRequestConfig_t {
		HTTPMethod method = HTTPMethod::GET;
		const char* host = nullptr;
		const char* path = "/";
	};
	struct HTTPResponseView;
	enum class HTTPState : uint8 { Uninitialized, ReceivingHeader, RequestReady, SendingResponse, Complete, Failed,
		Idle, SendingRequest, ReceivingResponseHeader, ReceivingBody };

	struct HTTPConfig_t {
		HTTPRole role = HTTPRole::Server;
		stduint request_capacity = NETWORK_HTTP_REQUEST_CAPACITY;// Input header bound for either role.
		stduint header_capacity = NETWORK_HTTP_HEADER_CAPACITY;
		stduint send_capacity = NETWORK_HTTP_SEND_CAPACITY;
		uint64 header_timeout_ms = NETWORK_HTTP_HEADER_TIMEOUT_MS;
		uint64 response_timeout_ms = NETWORK_HTTP_RESPONSE_TIMEOUT_MS;// Client: whole exchange; server: response phase.
	};

	class HTTPObject : public ApplicationInterface {
	public:
		HTTPObject() = default;
		// Release only owned HTTP buffers; transport and allocator must outlive this object.
		~HTTPObject() override;
		HTTPObject(const HTTPObject&) = delete;
		HTTPObject& operator=(const HTTPObject&) = delete;
		// Borrow an established, nonblocking TCP stream; Send must consume/copy accepted bytes before returning.
		bool Initialize(TransportInterface& transport, trait::Malloc& allocator, const HTTPConfig_t& config);
		// Return the borrowed stream without transferring ownership.
		TransportInterface* getTransport() const override;
		// Call after transport service; one unit is exactly 1 ms, monotonic, externally serialized, and never blocking.
		void Poll(uint64 now_ms);
		// Return a validated request view, borrowing owned header storage until destruction.
		const HTTPRequestView* getRequest() const;
		// Copy a GET/HEAD request header into owned storage; host/path need not outlive this call.
		bool BeginRequest(const HTTPRequestConfig_t& config);
		// Return final response metadata only; body bytes are streamed by Receive, and views live until destruction.
		const HTTPResponseView* getResponse() const;
		// Select one response; Content-Length describes GET content even for HEAD, which suppresses all body output.
		bool BeginResponse(const HTTPResponseConfig_t& config);
		// Server: copy a partial response body; client GET/HEAD: nonempty input is NotSupported. Acceptance is not a peer ACK.
		stdsint Send(const ApplicationPayloadContext& payload) override;
		// Seal an exactly sized response; Poll sets Complete after all HTTP bytes are accepted by the transport.
		bool FinishResponse();
		// Read decoded response body in client mode, or request body in server mode; zero capacity/clean end return zero, pending data WouldBlock.
		stdsint Receive(ApplicationMutablePayloadContext& payload) override;
		// Unsupported commands never modify the transport or HTTP state.
		stdsint Control(stduint command, void* args) override;
		// Complete means server output accepted or client decoded body fully consumed; transport close/service remains external.
		HTTPState getState() const;
		// Return a transport/session failure; zero means no terminal failure.
		TransportError getError() const;
	private:
		struct State;
		State* state_ = nullptr;
		// RFC 9112: validate the accumulated bounded header without copying request views.
		HTTPParseResult ParseRequest();
		// Build an owned Content-Length and Connection: close response header.
		bool BuildResponseHeader();
		// Client framing never depends on TCP receive boundaries; unread decoded bytes apply bounded backpressure.
		void PollClient(uint64 now_ms);
		bool ParseResponse();
		void DecodeBody();
		void Reject(uint16 status);
		void Fail(TransportError error);
	};

	struct HTTPStatusLine {
		uint16 status_code;
		const char* reason;
		stduint reason_length;
	};

	struct HTTPHeaderView {
		const char* header;
		stduint header_length;
		const char* body;
		stduint body_length;
	};

	struct HTTPHeaderValue {
		const char* value;
		stduint value_length;
		bool present;
	};

	struct HTTPBodyView {
		const char* body;
		stduint body_length;
		bool present;
	};

	struct HTTPResponseView {
		HTTPStatusLine status;
		HTTPHeaderView header;
		stduint content_length;
		const char* content_type;
		stduint content_type_length;
		bool has_status;
		bool has_header;
		bool has_content_length;
		bool has_content_type;
	};

	inline stduint HTTPStringLength(const char* text) {
		stduint length = 0;
		if (text) while (text[length]) length++;
		return length;
	}

	inline bool HTTPAsciiEqual(char lhs, char rhs) {
		if (lhs >= 'A' && lhs <= 'Z') lhs = char(lhs - 'A' + 'a');
		if (rhs >= 'A' && rhs <= 'Z') rhs = char(rhs - 'A' + 'a');
		return lhs == rhs;
	}

	inline bool HTTPHeaderNameMatch(const char* line, stduint line_length, const char* name) {
		stduint i = 0;
		while (name && name[i]) {
			if (i >= line_length || !HTTPAsciiEqual(line[i], name[i])) return false;
			i++;
		}
		return i < line_length && line[i] == ':';
	}

	inline stdsint HTTPBuildGET(char* output, stduint capacity, const char* host, const char* path) {
		if (!output || !capacity || !host || !host[0]) return -1;
		if (!path || !path[0]) path = "/";
		const char* prefix = "GET ";
		const char* middle = " HTTP/1.0\r\nHost: ";
		const char* suffix = "\r\nConnection: close\r\n\r\n";
		const char* parts[] = { prefix, path, middle, host, suffix };
		stduint length = 0;
		for0(i, numsof(parts)) length += HTTPStringLength(parts[i]);
		if (length + 1 > capacity) return -1;
		char* cursor = output;
		for0(i, numsof(parts)) {
			const char* part = parts[i];
			while (*part) *cursor++ = *part++;
		}
		*cursor = 0;
		return stdsint(length);
	}

	inline stduint HTTPHeaderLength(const char* response, stduint length) {
		if (!response || length < 4) return 0;
		for (stduint i = 0; i + 3 < length; i++) {
			if (response[i] == '\r' && response[i + 1] == '\n' &&
				response[i + 2] == '\r' && response[i + 3] == '\n') return i + 4;
		}
		return 0;
	}

	inline bool HTTPParseHeader(const char* response, stduint length, HTTPHeaderView& view) {
		const stduint header_length = HTTPHeaderLength(response, length);
		if (!header_length) return false;
		view.header = response;
		view.header_length = header_length;
		view.body = response + header_length;
		view.body_length = length - header_length;
		return true;
	}

	inline int HTTPParseStatusCode(const char* response, stduint length) {
		if (!response || length < 12) return 0;
		if (response[0] != 'H' || response[1] != 'T' || response[2] != 'T' || response[3] != 'P' ||
			response[4] != '/') return 0;
		stduint cursor = 5;
		while (cursor < length && response[cursor] != ' ') cursor++;
		if (cursor + 4 > length || response[cursor] != ' ') return 0;
		cursor++;
		int code = 0;
		for0(i, 3) {
			const char digit = response[cursor + i];
			if (digit < '0' || digit > '9') return 0;
			code = code * 10 + int(digit - '0');
		}
		return code;
	}

	inline bool HTTPParseStatusLine(const char* response, stduint length, HTTPStatusLine& status) {
		const int code = HTTPParseStatusCode(response, length);
		if (!code) return false;
		stduint cursor = 0;
		while (cursor < length && response[cursor] != ' ' && response[cursor] != '\r' && response[cursor] != '\n') {
			cursor++;
		}
		if (cursor < length && response[cursor] == ' ') cursor++;
		while (cursor < length && response[cursor] >= '0' && response[cursor] <= '9') cursor++;
		if (cursor < length && response[cursor] == ' ') cursor++;
		stduint reason_end = cursor;
		while (reason_end < length && response[reason_end] != '\r' && response[reason_end] != '\n') {
			reason_end++;
		}
		status.status_code = uint16(code);
		status.reason = response + cursor;
		status.reason_length = reason_end - cursor;
		return true;
	}

	inline bool HTTPFindHeader(const char* response, stduint length, const char* name,
		const char*& value, stduint& value_length) {
		value = nullptr;
		value_length = 0;
		const stduint header_length = HTTPHeaderLength(response, length);
		if (!header_length || !name || !name[0]) return false;
		stduint line = 0;
		while (line < header_length) {
			stduint end = line;
			while (end < header_length && response[end] != '\r' && response[end] != '\n') end++;
			const stduint line_length = end - line;
			if (HTTPHeaderNameMatch(response + line, line_length, name)) {
				stduint cursor = line + HTTPStringLength(name) + 1;
				while (cursor < end && (response[cursor] == ' ' || response[cursor] == '\t')) cursor++;
				stduint finish = end;
				while (finish > cursor && (response[finish - 1] == ' ' || response[finish - 1] == '\t')) finish--;
				value = response + cursor;
				value_length = finish - cursor;
				return true;
			}
			while (end < header_length && (response[end] == '\r' || response[end] == '\n')) end++;
			line = end;
		}
		return false;
	}

	inline HTTPHeaderValue HTTPHeaderValueOf(const char* response, stduint length, const char* name) {
		HTTPHeaderValue result{};
		result.present = HTTPFindHeader(response, length, name, result.value, result.value_length);
		return result;
	}

	inline HTTPBodyView HTTPBody(const char* response, stduint length) {
		HTTPBodyView result{};
		HTTPHeaderView header{};
		if (!HTTPParseHeader(response, length, header)) return result;
		result.body = header.body;
		result.body_length = header.body_length;
		result.present = true;
		return result;
	}

	inline bool HTTPContentLength(const char* response, stduint length, stduint& output) {
		output = 0;
		const char* value_text = nullptr;
		stduint value_length = 0;
		if (!HTTPFindHeader(response, length, "content-length", value_text, value_length)) return false;
		stduint value = 0;
		bool any = false;
		for0(i, value_length) {
			const char digit = value_text[i];
			if (digit < '0' || digit > '9') return false;
			any = true;
			if (value > (~stduint(0) - stduint(digit - '0')) / 10) return false;
			value = value * 10 + stduint(digit - '0');
		}
		if (!any) return false;
		output = value;
		return true;
	}

	inline bool HTTPParseResponse(const char* response, stduint length, HTTPResponseView& view) {
		view = {};
		view.has_status = HTTPParseStatusLine(response, length, view.status);
		view.has_header = HTTPParseHeader(response, length, view.header);
		view.has_content_length = HTTPContentLength(response, length, view.content_length);
		view.has_content_type = HTTPFindHeader(response, length, "content-type",
			view.content_type, view.content_type_length);
		return view.has_status || view.has_header;
	}

	inline bool HTTPResponseComplete(const char* response, stduint length) {
		HTTPResponseView view{};
		if (!HTTPParseResponse(response, length, view) || !view.has_header) return false;
		if (!view.has_content_length) return false;
		return view.header.body_length >= view.content_length;
	}

	inline bool HTTPCompleteBody(const char* response, stduint length, HTTPBodyView& body) {
		body = {};
		if (!HTTPResponseComplete(response, length)) return false;
		body = HTTPBody(response, length);
		return body.present;
	}

}
}

#endif
