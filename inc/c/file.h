// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: File
// Codifiers: @dosconio: 20240422 ~ <Last-check> 
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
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

#ifndef _INC_File
#define _INC_File

#include "stdinc.h"

#if defined(_INC_CPP)
extern "C" {
#endif



#if defined(_INC_CPP)
} //: C++ Area
#include "../cpp/string"
#include "../cpp/trait/XstreamTrait.hpp"
#include "../cpp/trait/BlockTrait.hpp"
namespace uni {

	// depend { String }
	enum class FileOpenType {
		Read, Write, Append,
		ReadText, WriteText, AppendText
	};
	enum class FileSeekOrigin {
		Begin, Current, End
	};
	class HostFile : public OstreamTrait, public IstreamTrait, public BlockTrait
	// not inherited from File(FileSystem(BlockTraitObject))
	{
	public:
		void* fptr;
	public:
		~HostFile() override;
		HostFile();
		HostFile(const HostFile&) = delete;
		HostFile& operator=(const HostFile&) = delete;
		HostFile(rostr filepath, FileOpenType fopen_type = FileOpenType::Read);
		HostFile(void* native_handle, FileOpenType fopen_type);
		HostFile(rostr filepath, rostr mode);
		explicit operator bool() const { return nullptr != fptr; }
		//
		virtual int inn() override;
		virtual int out(const char* str, stduint len) override;
		//
		bool operator>> (byte& B);
		// will check available zone of String.
		bool operator>> (String& str);
		//
		bool operator<< (byte B);
		//
		bool operator<< (const String& str);
		//
		// ---
		//
		bool FetchLine(char* buf, stduint len);

		// ISO C 7.21.9 positioning rules apply to text streams.
		bool Seek(int64_t offset, FileSeekOrigin origin = FileSeekOrigin::Begin);
		bool getPosition(uint64_t& position) const;
		// Binary size queries preserve position; output parameters change only on success.
		bool getSize(uint64_t& size) const;
		bool Flush();

		using BlockTrait::Read;
		using BlockTrait::Write;
		// Byte-addressed binary access preserves the sequential file position.
		bool Read(stduint offset, void* destination, stduint count = 1) override;
		bool Write(stduint offset, const void* source, stduint count = 1) override;
		// Zero also indicates failure or a size that cannot fit in stduint.
		stduint getUnits() override;

	private:
		bool OwnHandle = false;
		bool BinaryMode = false;
		bool AppendMode = false;
		mutable bool LastRead = false;
		mutable bool LastWrite = false;
		bool PrepareRead();
		bool PrepareWrite();
	};

	
} //END C++ Area
#else//: C Area

#endif
#endif
