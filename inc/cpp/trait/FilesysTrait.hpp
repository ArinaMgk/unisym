// ASCII CPP-ISO11 TAB4 CRLF
// Docutitle: (Trait) File System
// Codifiers: @ArinaMgk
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
#include "../unisym"
#include "../string"
//{TODO} ! Below are included by HEREPIC ! //

#include "../trait/BlockTrait.hpp"
#include "../trait/StorageTrait.hpp"
#include "../atomic"
#include "../ISO_IEC_STD/memory"


#ifndef _FILESYS_DATETIME
#define _FILESYS_DATETIME 1
#endif
// Define _FILESYS_DATETIME for the whole filesystem build to enable timestamps.
#ifdef _FILESYS_DATETIME
#include "../../c/datime.h"
#endif

#ifndef _INCPP_TRAIT_FILESYSTEM
#define _INCPP_TRAIT_FILESYSTEM

// 20251121 Phina: /http -> /lnk/http, use /http/phina.net for http(s)://phina.net


namespace uni {

/*
20251121 PhinaThink:
fileman --- FilesysT(in: StorageT<Partition>)
		--- StorageT<Device>
(v)disk[BUSLINES/HOSTFILE]   drive   {
	partitions[] each device {
		interf fs {
			makefs();
			create();
			delete();
			search();// get proper
			proper();// set proper
			enumer();
			readfl();
			writfl();
		}
	}
	prim[4]// h1~h4 h6~h9 ...
	subp[16 * 4]// h16...
}
Harddisk_PATA IDE0_0(0x00),// h0
Harddisk_PATA IDE0_1(0x01),// h5
Harddisk_PATA IDE1_0(0x10),// ... CD-ROM
Harddisk_PATA IDE1_1(0x11);// ... XXX
* MBR */


	enum class FilesysCmd {
		FS_CMD_GET_SIZE = 0x01,  // moreinfo points to stduint for output
		FS_CMD_GET_ISDIR = 0x02, // moreinfo points to bool for output
#ifdef _FILESYS_DATETIME
		FS_CMD_GET_INFO = 0x03,  // moreinfo points to FilesysFileInfo for output
#endif
		FS_CMD_INSPECT_DIRECTORY = 0x04, // moreinfo points to FilesysDirectoryState; true means a result was supplied.
		FS_CMD_COMPARE_HANDLE = 0x05, // moreinfo points to FilesysHandleComparison; true means a comparison was supplied.
		FS_CMD_GET_METADATA, // moreinfo points to FilesysMetadataRequest; status distinguishes unsupported fields from errors.
		FS_CMD_SET_TIMES, // moreinfo points to FilesysMetadataRequest; applied contains committed time fields.
		FS_CMD_GET_HANDLE_SIZE, // moreinfo points to stduint for output; handler may be null.
	};

	enum FilesysMetadataField : uint32 {
		FILESYS_METADATA_ACCESSED = 1,
		FILESYS_METADATA_MODIFIED = 2,
		FILESYS_METADATA_CHANGED = 4,
		FILESYS_METADATA_BLOCK_SIZE = 8,
		FILESYS_METADATA_ALLOCATION = 16,
	};
	enum class FilesysMetadataStatus { Unsupported, Success, IoError, InvalidData, Overflow };
	struct FilesysTimestamp {
		sint64 seconds = 0;
		uint32 nanoseconds = 0;
	};
	struct FilesysMetadata {
		uint32 valid = 0;
		FilesysTimestamp accessed, modified, changed;
		uint64 allocated_bytes = 0;
		uint64 io_block_size = 0;
	};
	struct FilesysMetadataRequest {
		FilesysMetadata metadata;
		sint32 utc_offset_minutes = 0; // Fixed mount offset, used only by local-calendar backends.
		uint32 fields = 0; // GET selects fields (zero means all); SET selects timestamps to commit.
		uint32 applied = 0;
		FilesysMetadataStatus status = FilesysMetadataStatus::Unsupported;
	};

#ifdef _FILESYS_DATETIME
	// Calendar conversion is independent of host CRT types and preserves output on failure.
	inline bool EncodeFilesysTime(const datime_t& date, sint32 offset, FilesysTimestamp& output) {
		const int year = date.year, month = date.month + 1;
		if (year < 1 || year > 9999 || month < 1 || month > 12 ||
			date.mday < 1 || date.mday > moondays(year, month) || date.hour > 23 ||
			date.minute > 59 || date.second > 59 || offset < -1440 || offset > 1440) return false;
		const sint64 previous = year - 1;
		sint64 days = previous * 365 + previous / 4 - previous / 100 + previous / 400 - 719162;
		for (int m = 1; m < month; ++m) days += moondays(year, m);
		output.seconds = (days + date.mday - 1) * 86400 + date.hour * 3600 + date.minute * 60 + date.second - sint64(offset) * 60;
		output.nanoseconds = 0;
		return true;
	}
	inline bool DecodeFilesysTime(const FilesysTimestamp& input, sint32 offset, datime_t& output) {
		if (input.nanoseconds >= 1000000000 || offset < -1440 || offset > 1440 ||
			input.seconds < -62135596800LL - 86400 || input.seconds > 253402300799LL + 86400) return false;
		const sint64 local = input.seconds + sint64(offset) * 60;
		if (local < -62135596800LL || local > 253402300799LL) return false;
		sint64 days = local / 86400, remainder = local % 86400;
		if (remainder < 0) { remainder += 86400; --days; }
		days += 719162;
		int year = 1;
		while (days >= 365 + (moondays(year, 2) == 29)) { days -= 365 + (moondays(year, 2) == 29); ++year; }
		int month = 1;
		while (days >= moondays(year, month)) { days -= moondays(year, month); ++month; }
		datime_t date = {};
		date.year = year; date.month = month - 1; date.mday = days + 1;
		date.hour = remainder / 3600; date.minute = remainder / 60 % 60; date.second = remainder % 60;
		output = date;
		return true;
	}
	struct FilesysTimeSource {
		bool (*now)(datime_t& result, void* context);
		void* context;
	};

	enum FilesysTimeValid {
		FILESYS_TIME_CREATED = 0x01,
		FILESYS_TIME_ACCESSED = 0x02,
		FILESYS_TIME_MODIFIED = 0x04,
	};

	struct FilesysFileInfo {
		stduint size;
		bool is_dir;
		datime_t created;
		datime_t accessed;
		datime_t modified;
		stduint time_valid;
	};
#endif

	enum class FilesysError {
		Success, NotFound, AlreadyExists, NotDirectory, IsDirectory, DirectoryNotEmpty,
		AccessDenied, OperationNotPermitted, ReadOnly, NoSpace, QuotaExceeded,
		IoError, NoMemory, InvalidArgument, Unsupported, Overflow
	};

	struct FilesysSearchArgs {
		void* handle_buffer;     // formerly moreinfo[0]
		void* dir_info;          // formerly moreinfo[1]
		stduint (*on_segment)(void* handle, const char* name, stduint is_dir, stduint size, void* user_data);
		void* user_data;
	};

	enum class FilesysDirectoryState {
		Empty,
		NotEmpty,
		Unsupported,
		Invalid,
		IoError,
	};

	enum class FilesysDirectoryRemoveResult {
		Success,
		NotEmpty,
		Unsupported,
		Invalid,
		IoError,
	};

	struct FilesysEnumState {
		stduint position = 0;
		stduint current = 0;
		stduint limit = 0;
		stduint emitted = 0;
		stduint finished = 0;
		stduint opaque[8] = {};

		void begin(stduint max_emit) {
			current = 0;
			limit = max_emit;
			emitted = 0;
		}

		bool full() const {
			return limit != 0 && emitted >= limit;
		}

		bool should_emit() const {
			return !finished && !full() && current >= position;
		}

		void skip_one() {
			current++;
		}

		void emit_one() {
			emitted++;
			current++;
			position = current;
		}

		void mark_finished() {
			finished = 1;
		}
	};

	enum class FilesysPermissionStatus {
		Success,
		Unsupported,
		ReadOnly,
		InvalidArgument,
		IoError,
		NoMemory,
	};

	struct FilesysPermissionFields {
		bool uid = false;
		bool gid = false;
		bool mode = false;
	};

	struct FilesysPermissionResult {
		uint32 uid = 0;
		uint32 gid = 0;
		stduint mode = 0;
		stduint mode_mask = 07777; // Only these permission bits are available or requested; file type is excluded.
		FilesysPermissionFields fields; // Valid output for get; selected updates for set.
		FilesysPermissionStatus status = FilesysPermissionStatus::Unsupported;
	};

	// Initial metadata is committed by capable backends as part of creation, before namespace publication.
	struct FilesysCreateAttributes {
		uint32 uid = 0;
		uint32 gid = 0;
		stduint mode = 0644;
	};

	struct FilesysHandleComparison {
		void* other = nullptr;
		bool same = false;
	};

	struct FilesysRenameParameter {
		void* handler = nullptr; // Source handle; only its namespace location changes on success.
		void* replaced_handler = nullptr; // Expected target to unlink on success; retain its data until the last reference is released.
	};

	struct FilesysCreateParameter {
		SharedPtr<byte> handler; // Parent owner on input; created owner on success, retaining its backend deleter.
		rostr linkdest = nullptr;
		const FilesysCreateAttributes* attributes = nullptr;
		void* exinfo = nullptr; // Optional backend-specific extension information.
	};

	enum class FilesysFaultState : byte { Healthy, WriteBlocked };

	class FilesysTrait
	{
	public:
		virtual ~FilesysTrait() = default;
		StorageTrait* storage;// Set a partition(device)
		stduint error_number = 0; // Legacy diagnostics; new callers use the per-operation error below.
		FilesysError error = FilesysError::Success; // Caller serializes the operation and captures this before another backend call.

#ifdef _FILESYS_DATETIME
		void setTimeSource(FilesysTimeSource source) { time_source = source; }
#endif

		virtual bool makefs(rostr vol_label, void* moreinfo = 0) = 0;

		virtual bool loadfs(void* moreinfo = 0) { return false; }

		// Create file/folder or symlink; handler changes only on success, linkdest/attributes are borrowed, symlink failures set positive error_number (caller defaults to EOPNOTSUPP), and exinfo is backend-specific.
		virtual bool create(rostr fullpath, stduint flags, FilesysCreateParameter& parameter) = 0;

		// Remove file/folder
		virtual bool remove(rostr pathname) = 0;

		// Return the handler of the path/file (nullptr for failure); args carries results or callbacks.
		virtual void* search(rostr fullpath, FilesysSearchArgs* args) = 0;

		virtual bool proper(void* handler, stduint cmd, const void* moreinfo = 0) = 0;// Set properties

		// False gets native fields, true sets selected fields; callers serialize access and enforce authorization and mount restrictions.
		virtual bool permit(void* handler, FilesysPermissionResult& result, bool set_or_get = false) {
			(void)handler;
			if (!set_or_get) result = {};
			result.status = FilesysPermissionStatus::Unsupported;
			return false;
		}

		// Enumerate entries through _fn(is_folder, flinfo).
		virtual bool enumer(void* dir_handler, _tocall_ft _fn, FilesysEnumState* state = nullptr) = 0;

		// Return bytes read within the slice; symlink handles expose target bytes without following or appending NUL.
		virtual stduint readfl(void* fil_handler, Slice file_slice, byte*) = 0;// Read file

		// Return the bytes written
		virtual stduint writfl(void* fil_handler, Slice file_slice, const byte*) = 0;// Write file
		//
		virtual rostr nextlink(rostr fullpath) { return NULL; }// If a hard/soft link

		virtual bool truncate(void* fil_handler, stduint size) { error = FilesysError::Unsupported; return false; }// Adjust file size

		// Commit replacement before updating either handle; a null replaced_handler requires an absent destination.
		virtual bool rename(rostr src_path, rostr dst_path, FilesysRenameParameter& parameter) { error = FilesysError::Unsupported; return false; }

		// Remove a namespace entry while retaining data referenced by an open handle.
		virtual bool unlink(rostr pathname, void* fil_handler) {
			(void)pathname;
			(void)fil_handler;
			error = FilesysError::Unsupported;
			return false;
		}

		// Remove an empty directory entry while retaining storage owned by the supplied handle.
		virtual FilesysDirectoryRemoveResult rmdir(rostr pathname, void* handler) { return FilesysDirectoryRemoveResult::Unsupported; }

		// Reclaim data retained for an unlinked open handle.
		virtual bool reclaim(void* fil_handler) {
			(void)fil_handler;
			error = FilesysError::Unsupported;
			return false;
		}

		// End of virtual functions

#ifdef _FILESYS_DATETIME
	protected:
		bool getCurrentTime(datime_t& result) const {
			return time_source.now && time_source.now(result, time_source.context);
		}

	private:
		FilesysTimeSource time_source = {};
#endif

	public: // Fault state
		// The fault latch is independent of mount permissions and never clears during ordinary reloads.
		FilesysFaultState getFaultState() const { return FilesysFaultState(fault_state.load(MemoryOrder_Acquire)); }

	protected:
		// Backends latch uncertain modifications after unsuccessful recovery or unprotected writes.
		void MarkWriteFault() { fault_state.store(byte(FilesysFaultState::WriteBlocked), MemoryOrder_Release); }

	private:
		Atomic<byte> fault_state{byte(FilesysFaultState::Healthy)};

	public: // Queries
		// Caller serializes access; inspection preserves namespace, allocation and the caller's stream position.
		FilesysDirectoryState InspectDirectory(void* handler);

		//{} extfunc()
	};

	// Loopback Device
	class FileBlockBridge : public StorageTrait {
	private:
		FilesysTrait* fs;
		void* file_handle;
		stduint file_size;
		bool allow_growth;

	public:
		FileBlockBridge(FilesysTrait* filesystem, void* handle, stduint f_size, stduint block_size = 512, bool allow_growth = false) {
			this->allow_growth = allow_growth;
			this->Block_buffer = nullptr;
			this->fs = filesystem;
			this->file_handle = handle;
			this->file_size = f_size;
			this->Block_Size = block_size;
			this->readable = true;
			this->writable = true;
		}

		using BlockTrait::Read;
		using BlockTrait::Write;

		virtual int operator[](uint64 offset) override {
			if (!readable || !fs || !file_handle || offset >= file_size || offset > (stduint)-1) return -1;
			byte value;
			return fs->readfl(file_handle, Slice{stduint(offset), 1}, &value) == 1 ? value : -1;
		}

		virtual bool Read(stduint block, void* dest, stduint count = 1) override {
			if (!readable || !fs || !file_handle || !dest || !count || !Block_Size ||
				block > (stduint)-1 / Block_Size || count > (stduint)-1 / Block_Size) return false;
			stduint offset = block * Block_Size, requested = count * Block_Size;
			if (offset >= file_size) return false;
			stduint length = file_size - offset;
			if (length > requested) length = requested;
			stduint received = fs->readfl(file_handle, Slice{offset, length}, (byte*)dest);
			if (received > length) return false;
			// Safety Erase
			// Preserve the block view's zero-filled final partial block.
			if (received < requested) MemSet((byte*)dest + received, 0, requested - received);
			return received == length;
		}

		virtual bool Write(stduint block, const void* source, stduint count = 1) override {
			if (!writable || !fs || !file_handle || !source || !count || !Block_Size ||
				block > (stduint)-1 / Block_Size || count > (stduint)-1 / Block_Size) return false;
			stduint offset = block * Block_Size, length = count * Block_Size;
			// Growing streams use byte units to keep the logical file length exact.
			if (allow_growth && Block_Size != 1) return false;
			if (!allow_growth) {
				if (offset >= file_size) return false;
				if (length > file_size - offset) length = file_size - offset;
			} else if (offset > file_size) return false;
			if (length > (stduint)-1 - offset) return false;
			stduint written = fs->writfl(file_handle, Slice{offset, length}, (const byte*)source);
			if (written > length) return false;
			if (allow_growth && offset + written > file_size) file_size = offset + written;
			return written == length;
		}

		stduint getFileSize() const { return file_size; }
		virtual stduint getUnits() override {
			return Block_Size ? file_size / Block_Size + (file_size % Block_Size != 0) : 0;
		}
	};
}
#endif
