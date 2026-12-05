// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: File
// Codifiers: @dosconio: 20240422 ~ <Last-check> 
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Dependens: stdc(++)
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

#define _CRT_SECURE_NO_WARNINGS


#include "../../inc/c/stdinc.h"

#include <stdio.h>
#include <stdlib.h>

//{TEMP} avoid conflict with stdlib.h
#define _INC_STDLIB

#include "../../inc/c/file.h"

#if defined(_Linux)
#include <sys/types.h>
#endif

namespace uni {
#if 1 || defined(_WinNT) || defined(_Linux)
	HostFile::~HostFile() {
		if (!fptr) return;
		if (OwnHandle) fclose(static_cast<FILE*>(fptr));
		fptr = nullptr;
	}

	HostFile::HostFile() : fptr(nullptr) {
		Block_Size = 1;
		readable = false;
		writable = false;
	}

	HostFile::HostFile(rostr filepath, FileOpenType fopen_type) : HostFile() {
		static rostr fop_iden[]{
			"rb", "wb", "ab",
			"rt", "wt", "at" // t
		};
		unsigned index = static_cast<unsigned>(fopen_type);
		if (!filepath || index >= sizeof(fop_iden) / sizeof(fop_iden[0])) return;
		rostr mode = fop_iden[index];
		fptr = fopen(filepath, mode);
		if (!fptr) return;
		OwnHandle = true;
		BinaryMode = index < 3;
		AppendMode = mode[0] == 'a';
		readable = mode[0] == 'r';
		writable = !readable;
	}

	HostFile::HostFile(void* native_handle, FileOpenType fopen_type) : HostFile() {
		if (!native_handle) return;
		switch (fopen_type) {
		case FileOpenType::Read:
			BinaryMode = true;
			readable = true;
			break;
		case FileOpenType::Write:
			BinaryMode = true;
			writable = true;
			break;
		case FileOpenType::Append:
			BinaryMode = true;
			AppendMode = true;
			writable = true;
			break;
		case FileOpenType::ReadText:
			readable = true;
			break;
		case FileOpenType::WriteText:
			writable = true;
			break;
		case FileOpenType::AppendText:
			AppendMode = true;
			writable = true;
			break;
		default:
			return;
		}
		fptr = native_handle;
	}

	HostFile::HostFile(rostr filepath, rostr mode) : HostFile() {
		if (!filepath || !mode || !*mode) return;
		fptr = fopen(filepath, mode);
		if (!fptr) return;
		OwnHandle = true;
		AppendMode = mode[0] == 'a';
		readable = mode[0] == 'r';
		writable = mode[0] == 'w' || AppendMode;
		for (const char* cursor = mode; *cursor; ++cursor) {
			if (*cursor == 'b') BinaryMode = true;
			if (*cursor == '+') readable = writable = true;
		}
	}

	bool HostFile::Seek(int64_t offset, FileSeekOrigin origin) {
		if (!fptr) return false;
		int native_origin;
		switch (origin) {
		case FileSeekOrigin::Begin: native_origin = SEEK_SET; break;
		case FileSeekOrigin::Current: native_origin = SEEK_CUR; break;
		case FileSeekOrigin::End: native_origin = SEEK_END; break;
		default: return false;
		}
		if (origin == FileSeekOrigin::Begin && offset < 0) return false;
		// ISO C 7.21.9; POSIX fseeko; Microsoft CRT _fseeki64.
		#if defined(_WinNT)
		int result = _fseeki64(static_cast<FILE*>(fptr), offset, native_origin);
		#elif defined(_Linux)
		if (static_cast<int64_t>(static_cast<off_t>(offset)) != offset) return false;
		int result = fseeko(static_cast<FILE*>(fptr), static_cast<off_t>(offset), native_origin);
		#else
		if (static_cast<int64_t>(static_cast<long>(offset)) != offset) return false;
		int result = fseek(static_cast<FILE*>(fptr), static_cast<long>(offset), native_origin);
		#endif
		if (result != 0) return false;
		LastRead = LastWrite = false;
		return true;
	}

	bool HostFile::getPosition(uint64_t& position) const {
		if (!fptr) return false;
		#if defined(_WinNT)
		auto result = _ftelli64(static_cast<FILE*>(fptr));
		#elif defined(_Linux)
		auto result = ftello(static_cast<FILE*>(fptr));
		#else
		auto result = ftell(static_cast<FILE*>(fptr));
		#endif
		if (result < 0) return false;
		position = static_cast<uint64_t>(result);
		return true;
	}

	bool HostFile::getSize(uint64_t& size) const {
		if (!fptr || !BinaryMode) return false;
		FILE* stream = static_cast<FILE*>(fptr);
		if (LastWrite && fflush(stream) != 0) return false;
		fpos_t saved;
		if (fgetpos(stream, &saved) != 0) return false;
		bool success = fseek(stream, 0, SEEK_END) == 0;
		if (success) LastRead = LastWrite = false;
		uint64_t length = 0;
		if (success) success = getPosition(length);
		bool restored = fsetpos(stream, &saved) == 0;
		if (restored) LastRead = LastWrite = false;
		if (!success || !restored) return false;
		size = length;
		return true;
	}

	bool HostFile::Flush() {
		if (!fptr) return false;
		if (!LastWrite) return true;
		if (fflush(static_cast<FILE*>(fptr)) != 0) return false;
		LastWrite = false;
		return true;
	}

	bool HostFile::PrepareRead() {
		if (!fptr || !readable) return false;
		if (LastWrite && !Flush()) return false;
		LastRead = true;
		return true;
	}

	bool HostFile::PrepareWrite() {
		if (!fptr || !writable) return false;
		if (LastRead && !Seek(0, FileSeekOrigin::Current)) return false;
		LastWrite = true;
		return true;
	}

	bool HostFile::Read(stduint offset, void* destination, stduint count) {
		if (!fptr || !readable || !BinaryMode) return false;
		if (!count) return true;
		if (!destination || count > static_cast<stduint>(-1) - offset ||
			static_cast<uint64_t>(offset + count) > (static_cast<uint64_t>(-1) >> 1)) return false;
		if (LastWrite && !Flush()) return false;
		FILE* stream = static_cast<FILE*>(fptr);
		fpos_t saved;
		if (fgetpos(stream, &saved) != 0) return false;
		bool success = Seek(static_cast<int64_t>(offset));
		if (success) {
			LastRead = true;
			success = fread(destination, 1, count, stream) == count;
		}
		bool restored = fsetpos(stream, &saved) == 0;
		if (restored) LastRead = LastWrite = false;
		return success && restored;
	}

	bool HostFile::Write(stduint offset, const void* source, stduint count) {
		if (!fptr || !writable || !BinaryMode || AppendMode) return false;
		if (!count) return true;
		if (!source || count > static_cast<stduint>(-1) - offset ||
			static_cast<uint64_t>(offset + count) > (static_cast<uint64_t>(-1) >> 1)) return false;
		FILE* stream = static_cast<FILE*>(fptr);
		fpos_t saved;
		if (fgetpos(stream, &saved) != 0) return false;
		bool success = Seek(static_cast<int64_t>(offset));
		if (success) {
			LastWrite = true;
			success = fwrite(source, 1, count, stream) == count;
			if (!Flush()) success = false;
		}
		bool restored = fsetpos(stream, &saved) == 0;
		if (restored) LastRead = LastWrite = false;
		return success && restored;
	}

	stduint HostFile::getUnits() {
		uint64_t size;
		if (!getSize(size) || size > static_cast<stduint>(-1)) return 0;
		return static_cast<stduint>(size);
	}

	//

	int HostFile::inn() {
		return PrepareRead() ? fgetc((FILE*)fptr) : EOF;
	}
	int HostFile::out(const char* str, stduint len) {
		if (len > static_cast<stduint>(static_cast<unsigned int>(-1) >> 1) ||
			(len && !str) || !PrepareWrite()) return -1;
		if (!len) return 0;
		size_t written = fwrite(str, 1, len, (FILE*)fptr);
		return written ? static_cast<int>(written) : -1;
	}

	//

	bool HostFile::operator>> (byte& B) {
		int ch = inn();
		B = (ch != EOF) ? ch : 0;
		return (ch != EOF);
	}

	bool HostFile::operator>> (String& str) {
		byte B;
		bool state;
		while (str.available()) {
			state = self >> B;
			if (B || str.getTermicharCount())
				str << B;
			if (!state) break;
		}
		return true;
	}

	bool HostFile::operator<< (byte B) {
		int ch = PrepareWrite() ? fputc(B, (FILE*)fptr) : EOF;
		return (ch != EOF);
	}

	//

	bool HostFile::FetchLine(char* buf, stduint len) {
		if (!buf || !len || len > static_cast<stduint>(static_cast<unsigned int>(-1) >> 1) ||
			!PrepareRead()) return false;
		bool state = fgets(buf, static_cast<int>(len), (FILE*)fptr) != nullptr;
		if (!state) return false;
		for (stduint i = 0; buf[i]; i++) {
			if (buf[i] == '\n') {
				buf[i + 1] = '\0';
				break;
			}
			if (buf[i] == '\r') {
				buf[i] = '\n';
				buf[i + 1] = '\0';
				break;
			}
		}// \n \r \n\r \r\n -> \n
		return state;
	}



	//

#endif
};
