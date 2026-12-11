// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../inc/c/format/filesys/exFAT.hpp"

namespace uni {

	uint16 FilesysExFAT::Read16(const byte* source) {
		return uint16(source[0]) | uint16(source[1]) << 8;
	}

	uint32 FilesysExFAT::Read32(const byte* source) {
		return uint32(source[0]) | uint32(source[1]) << 8 | uint32(source[2]) << 16 | uint32(source[3]) << 24;
	}

	uint64 FilesysExFAT::Read64(const byte* source) {
		return uint64(Read32(source)) | uint64(Read32(source + 4)) << 32;
	}

	bool FilesysExFAT::RejectBoot(stduint first_sector, rostr reason, FilesysError failure) {
		error = failure;
		plogwarn("[exFAT] %s boot rejected: %s", first_sector ? "backup" : "main", reason);
		return false;
	}

	bool FilesysExFAT::ReadBootRegion(stduint first_sector, byte* buffer, BootInfo& result, bool& matched) {
		matched = false;
		error = FilesysError::Success;
		if (!storage->Read(first_sector, buffer)) {
			error = FilesysError::IoError;
			plogwarn("[exFAT] boot read failed sector=%u", first_sector);
			return false;
		}
		if (MemCompare(reinterpret_cast<const char*>(buffer + 3), "EXFAT   ", 8)) { error = FilesysError::NotFound; return false; }
		matched = true;
		ploginfo("[exFAT] %s signature matched", first_sector ? "backup" : "main");
		if (buffer[0] != 0xEB || buffer[1] != 0x76 || buffer[2] != 0x90 || buffer[510] != 0x55 || buffer[511] != 0xAA)
			return RejectBoot(first_sector, "boot signature", FilesysError::InvalidArgument);
		for (stduint i = 11; i < 64; ++i)
			if (buffer[i]) return RejectBoot(first_sector, "MustBeZero field", FilesysError::InvalidArgument);

		result.partition_offset = Read64(buffer + 64);
		result.volume_length = Read64(buffer + 72);
		result.fat_offset = Read32(buffer + 80);
		result.fat_length = Read32(buffer + 84);
		result.heap_offset = Read32(buffer + 88);
		result.cluster_count = Read32(buffer + 92);
		result.root_cluster = Read32(buffer + 96);
		result.serial = Read32(buffer + 100);
		result.revision = uint16(buffer[104]) | uint16(buffer[105]) << 8;
		result.flags = uint16(buffer[106]) | uint16(buffer[107]) << 8;
		result.sector_shift = buffer[108];
		result.cluster_shift = buffer[109];
		result.fat_count = buffer[110];
		result.percent_in_use = buffer[112];
		if (result.sector_shift < 9 || result.sector_shift > 12)
			return RejectBoot(first_sector, "sector size shift", FilesysError::InvalidArgument);
		if ((stduint(1) << result.sector_shift) != storage->Block_Size)
			return RejectBoot(first_sector, "logical sector size differs from storage block size", FilesysError::Unsupported);

		uint32 checksum = 0;
		for (stduint sector = 0; sector < 11; ++sector) {
			if (sector && !storage->Read(first_sector + sector, buffer))
				return RejectBoot(first_sector, "boot region I/O", FilesysError::IoError);
			if (sector >= 1 && sector <= 8 && Read32(buffer + storage->Block_Size - 4) != 0xAA550000u)
				return RejectBoot(first_sector, "extended boot signature", FilesysError::InvalidArgument);
			for (stduint i = 0; i < storage->Block_Size; ++i) {
				if (!sector && (i == 106 || i == 107 || i == 112)) continue;
				checksum = (checksum >> 1 | checksum << 31) + buffer[i];
			}
		}
		if (!storage->Read(first_sector + 11, buffer))
			return RejectBoot(first_sector, "checksum sector I/O", FilesysError::IoError);
		for (stduint i = 0; i < storage->Block_Size; i += 4) {
			const uint32 stored = Read32(buffer + i);
			if (stored != checksum) {
				plogwarn("[exFAT] checksum mismatch sector=%u offset=%u expected=%[32H] stored=%[32H]", first_sector + 11, i, checksum, stored);
				return RejectBoot(first_sector, "boot checksum", FilesysError::InvalidArgument);
			}
		}

		if (result.revision != 0x0100)
			return RejectBoot(first_sector, "only revision 1.00 is supported", FilesysError::Unsupported);
		if (result.cluster_shift > 25 - result.sector_shift || !result.cluster_count || result.cluster_count > 0xFFFFFFF5u)
			return RejectBoot(first_sector, "cluster geometry", FilesysError::InvalidArgument);
		if ((result.fat_count != 1 && result.fat_count != 2) || result.fat_offset < 24 || !result.fat_length)
			return RejectBoot(first_sector, "FAT geometry", FilesysError::InvalidArgument);
		const uint64 fat_end = uint64(result.fat_offset) + uint64(result.fat_length) * result.fat_count;
		const uint64 heap_length = uint64(result.cluster_count) << result.cluster_shift;
		if (result.heap_offset < fat_end || result.volume_length < result.heap_offset ||
			heap_length > result.volume_length - result.heap_offset || result.volume_length > storage->getUnits())
			return RejectBoot(first_sector, "volume or heap exceeds partition", FilesysError::InvalidArgument);
		const uint64 expected_clusters = minof((result.volume_length - result.heap_offset) >> result.cluster_shift, uint64(0xFFFFFFF5u));
		if (result.cluster_count != expected_clusters)
			return RejectBoot(first_sector, "cluster count does not match volume geometry", FilesysError::InvalidArgument);
		if (uint64(result.fat_length) * storage->Block_Size / 4 < uint64(result.cluster_count) + 2 ||
			result.root_cluster < 2 || result.root_cluster > result.cluster_count + 1)
			return RejectBoot(first_sector, "FAT capacity or root cluster", FilesysError::InvalidArgument);
		if ((result.flags & 0xFFF0u) || (result.fat_count == 1 && (result.flags & 1)) ||
			(result.percent_in_use > 100 && result.percent_in_use != 0xFF))
			return RejectBoot(first_sector, "volume flags or allocation percentage", FilesysError::InvalidArgument);
		if (result.fat_count == 2)
			return RejectBoot(first_sector, "TexFAT is not supported", FilesysError::Unsupported);
		ploginfo("[exFAT] %s boot checksum and geometry passed", first_sector ? "backup" : "main");
		return true;
	}

	bool FilesysExFAT::LoadSystemFiles() {
		byte entry[32];
		bool found_bitmap = false, found_upcase = false;
		uint32 checksum = 0;
		for (uint64 offset = 0; offset < root.size;) {
			if (!ReadEntry(root, offset, entry)) return false;
			const byte type = entry[0];
			if (!type) break;
			if (!(type & 0x80)) { offset += 32; continue; }
			if (type == 0x81 || type == 0x82) {
				if (type == 0x81 ? found_bitmap : found_upcase) return Fail();
				auto& file = type == 0x81 ? bitmap : upcase_file;
				file.filesystem = this;
				file.first_cluster = Read32(entry + 20);
				file.size = file.valid_size = Read64(entry + 24);
				if (!file.size || !ValidateStream(file)) return Fail(error == FilesysError::Success ? FilesysError::IoError : error);
				if (type == 0x81) {
					if ((entry[1] & 1) || file.size < (uint64(boot.cluster_count) + 7) / 8) return Fail();
					found_bitmap = true;
				}
				else { checksum = Read32(entry + 4); found_upcase = true; }
				offset += 32;
			}
			else if (type == 0x83) offset += 32;
			else if (type == 0x85 || (type & 0x20)) {
				const stduint bytes = type & 0x40 ? 32 : (stduint(entry[1]) + 1) * 32;
				if (bytes > root.size - offset) return Fail();
				offset += bytes;
			}
			else return Fail(FilesysError::Unsupported);
		}
		if (!found_bitmap || !found_upcase) return Fail();
		ploginfo("[exFAT] bitmap cluster=%u bytes=%[64H] upcase cluster=%u bytes=%[64H] checksum=%[32H]", stduint(bitmap.first_cluster), bitmap.size, stduint(upcase_file.first_cluster), upcase_file.size, checksum);
		bitmap_ready = true;
		if (!ValidateStream(bitmap) || !ValidateStream(upcase_file) || !ValidateStream(root)) return false;
		return LoadUpcase(checksum);
	}

	bool FilesysExFAT::LoadUpcase(uint32 expected) {
		if ((upcase_file.size & 1) || upcase_file.size > uint64(65536) * 4) return Fail();
		upcase = make_unique<uint16[]>(65536);
		if (!upcase) return Fail(FilesysError::NoMemory);
		uint32 position = 0, checksum = 0;
		bool escaped = false;
		byte bytes[2];
		for (uint64 offset = 0; offset < upcase_file.size; offset += 2) {
			if (ReadStream(upcase_file, offset, bytes, 2) != 2) return false;
			for (stduint i = 0; i < 2; ++i) checksum = (checksum >> 1 | checksum << 31) + bytes[i];
			const uint16 value = Read16(bytes);
			if (escaped) {
				if (!value || value > 65536 - position) return Fail();
				const uint32 end = position + value;
				while (position < end) { upcase[position] = uint16(position); ++position; }
				escaped = false;
			}
			else if (position >= 65536) return Fail();
			else if (value == 0xFFFF && position != 65535) escaped = true;
			else upcase[position++] = value;
		}
		if (escaped || position != 65536 || checksum != expected) {
			plogwarn("[exFAT] upcase validation failed checksum=%[32H] expected=%[32H] characters=%u", checksum, expected, stduint(position));
			return Fail();
		}
		for (stduint i = 0; i < 128; ++i)
			if (upcase[i] != (i >= 'a' && i <= 'z' ? i - 'a' + 'A' : i)) return Fail();
		return true;
	}

#ifdef _FILESYS_DATETIME
	bool FilesysExFAT::ReadTime(uint32 value, byte increment, byte utc, sint32 fallback, datime_t& date, FilesysTimestamp& timestamp) {
		if (!value || increment > 199) return false;
		date = {};
		date.year = 1980 + (value >> 25);
		const uint32 month = value >> 21 & 15;
		if (!month || month > 12) return false;
		date.month = month - 1;
		date.mday = value >> 16 & 31;
		date.hour = value >> 11 & 31;
		date.minute = value >> 5 & 63;
		date.second = (value & 31) * 2 + increment / 100;
		const sint32 offset = utc & 0x80 ? ((utc & 0x40) ? sint32(utc & 0x7F) - 128 : sint32(utc & 0x7F)) * 15 : fallback;
		if (!EncodeFilesysTime(date, offset, timestamp)) return false;
		timestamp.nanoseconds = uint32(increment % 100) * 10000000;
		return true;
	}
#endif

#if _FILESYS_EXFAT_WRITE
#ifdef _FILESYS_DATETIME
	bool FilesysExFAT::EncodeTime(const FilesysTimestamp& timestamp, sint32 offset, uint32& value, byte& increment, byte& utc) {
		datime_t date;
		if (timestamp.nanoseconds >= 1000000000) return false;
		if (offset % 15 || offset < -960 || offset > 945) offset = 0;
		if (!DecodeFilesysTime(timestamp, offset, date) || date.year < 1980 || date.year > 2107) return false;
		value = uint32(date.year - 1980) << 25 | uint32(date.month + 1) << 21 | uint32(date.mday) << 16 |
			uint32(date.hour) << 11 | uint32(date.minute) << 5 | uint32(date.second / 2);
		increment = byte((date.second & 1) * 100 + timestamp.nanoseconds / 10000000);
		utc = byte(0x80 | ((offset / 15) & 0x7F));
		return true;
	}

	bool FilesysExFAT::WriteTimes(ExFAT_FileHandle& file, FilesysMetadataRequest& request) {
		request.applied = 0;
		request.status = FilesysMetadataStatus::Unsupported;
		if (!CheckWritable()) { request.status = FilesysMetadataStatus::IoError; return true; }
		if (file.is_root || !(request.fields & (FILESYS_METADATA_ACCESSED | FILESYS_METADATA_MODIFIED))) return true;
		auto pending = make_unique<ExFAT_FileHandle>(file);
		DirectoryWork work;
		if (!pending || !work.Initialize()) { Fail(FilesysError::NoMemory); request.status = FilesysMetadataStatus::IoError; return true; }
		uint32 applied = 0;
		byte increment = 0;
		if (request.fields & FILESYS_METADATA_ACCESSED) {
			if (!(request.metadata.valid & FILESYS_METADATA_ACCESSED) || !EncodeTime(request.metadata.accessed, request.utc_offset_minutes, pending->accessed, increment, pending->accessed_offset)) {
				Fail(FilesysError::Overflow); request.status = FilesysMetadataStatus::Overflow; return true;
			}
			applied |= FILESYS_METADATA_ACCESSED;
		}
		if (request.fields & FILESYS_METADATA_MODIFIED) {
			if (!(request.metadata.valid & FILESYS_METADATA_MODIFIED) || !EncodeTime(request.metadata.modified, request.utc_offset_minutes, pending->modified, pending->modified_increment, pending->modified_offset)) {
				Fail(FilesysError::Overflow); request.status = FilesysMetadataStatus::Overflow; return true;
			}
			applied |= FILESYS_METADATA_MODIFIED;
		}
		if (file.retained_id) {
			file = *pending;
			request.applied = applied;
			request.status = FilesysMetadataStatus::Success;
			return true;
		}
		Mutation transaction(*this);
		if (!transaction.IsReady() || !transaction.StageAllocation() || !UpdateEntrySet(*pending, work) || !transaction.Finish(true)) {
			request.status = FilesysMetadataStatus::IoError;
			return true;
		}
		pending->generation = generation;
		file = *pending;
		request.applied = applied;
		request.status = FilesysMetadataStatus::Success;
		return true;
	}
#endif

	void FilesysExFAT::UpdateNativeTime(ExFAT_FileHandle& file, bool creation) {
#ifdef _FILESYS_DATETIME
		datime_t date;
		FilesysTimestamp timestamp;
		if (!getCurrentTime(date) || !EncodeFilesysTime(date, utc_offset_minutes, timestamp)) return;
		if (!EncodeTime(timestamp, utc_offset_minutes, file.modified, file.modified_increment, file.modified_offset)) return;
		if (creation) {
			file.created = file.accessed = file.modified;
			file.created_increment = file.modified_increment;
			file.created_offset = file.accessed_offset = file.modified_offset;
		}
#endif
		if (!(file.attributes & 0x10)) file.attributes |= 0x20;
	}
#endif

	bool FilesysExFAT::permit(void* handler, FilesysPermissionResult& result, bool set_or_get) {
		if (!set_or_get) result = {};
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (set_or_get) {
			result.status = write_enabled ? FilesysPermissionStatus::Unsupported : FilesysPermissionStatus::ReadOnly;
			return Fail(write_enabled ? FilesysError::Unsupported : FilesysError::ReadOnly);
		}
		if (!loaded || !file || file->filesystem != this) { result.status = FilesysPermissionStatus::InvalidArgument; return Fail(FilesysError::InvalidArgument); }
		error = FilesysError::Success;
		if (!RefreshHandle(*file)) { result.status = error == FilesysError::NoMemory ? FilesysPermissionStatus::NoMemory : FilesysPermissionStatus::IoError; return false; }
		result.fields.mode = true;
		result.mode_mask = 0222;
		result.mode = file->attributes & 1 ? 0 : 0222;
		result.status = FilesysPermissionStatus::Success;
		return true;
	}

	bool FilesysExFAT::proper(void* handler, stduint cmd, const void* moreinfo) {
		error = FilesysError::Success;
		if (!moreinfo) return Fail(FilesysError::InvalidArgument);
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (cmd != stduint(FilesysCmd::FS_CMD_GET_HANDLE_SIZE) && (!loaded || !file || file->filesystem != this)) return Fail(FilesysError::InvalidArgument);
		if (cmd != stduint(FilesysCmd::FS_CMD_GET_HANDLE_SIZE) && cmd != stduint(FilesysCmd::FS_CMD_COMPARE_HANDLE) && !RefreshHandle(*file)) return false;
		switch (FilesysCmd(cmd)) {
		case FilesysCmd::FS_CMD_GET_SIZE:
			*static_cast<uint64*>(const_cast<void*>(moreinfo)) = file->size;
			return true;
		case FilesysCmd::FS_CMD_GET_ISDIR:
			*static_cast<bool*>(const_cast<void*>(moreinfo)) = !!(file->attributes & 0x10);
			return true;
#ifdef _FILESYS_DATETIME
		case FilesysCmd::FS_CMD_GET_INFO: {
			auto& info = *static_cast<FilesysFileInfo*>(const_cast<void*>(moreinfo));
			info = {};
			info.size = file->size;
			info.is_dir = !!(file->attributes & 0x10);
			FilesysTimestamp timestamp;
			if (ReadTime(file->created, file->created_increment, file->created_offset, 0, info.created, timestamp)) info.time_valid |= FILESYS_TIME_CREATED;
			if (ReadTime(file->modified, file->modified_increment, file->modified_offset, 0, info.modified, timestamp)) info.time_valid |= FILESYS_TIME_MODIFIED;
			if (ReadTime(file->accessed, 0, file->accessed_offset, 0, info.accessed, timestamp)) info.time_valid |= FILESYS_TIME_ACCESSED;
			return true;
		}
#endif
		case FilesysCmd::FS_CMD_INSPECT_DIRECTORY: {
			auto& result = *static_cast<FilesysDirectoryState*>(const_cast<void*>(moreinfo));
			if (!(file->attributes & 0x10)) { result = FilesysDirectoryState::Invalid; return true; }
			DirectoryWork work;
			auto child = make_unique<ExFAT_FileHandle>();
			if (!child || !work.Initialize()) { result = FilesysDirectoryState::IoError; return Fail(FilesysError::NoMemory); }
			uint64 offset = 0;
			const int found = NextFile(*file, offset, *child, work);
			result = found < 0 ? FilesysDirectoryState::IoError : found ? FilesysDirectoryState::NotEmpty : FilesysDirectoryState::Empty;
			return true;
		}
		case FilesysCmd::FS_CMD_COMPARE_HANDLE: {
			auto& comparison = *static_cast<FilesysHandleComparison*>(const_cast<void*>(moreinfo));
			const auto* other = static_cast<const ExFAT_FileHandle*>(comparison.other);
			comparison.same = other && other->filesystem == this && !file->reclaimed && !other->reclaimed;
			if (comparison.same && (file->retained_id || other->retained_id))
				comparison.same = file->retained_id && file->retained_id == other->retained_id;
			else if (comparison.same)
				comparison.same = file->is_root == other->is_root && file->directory_cluster == other->directory_cluster && file->entry_offset == other->entry_offset;
			return true;
		}
		case FilesysCmd::FS_CMD_GET_METADATA: {
			auto& request = *static_cast<FilesysMetadataRequest*>(const_cast<void*>(moreinfo));
			request.metadata = {};
			request.applied = 0;
			request.metadata.io_block_size = ClusterBytes();
			request.metadata.allocated_bytes = file->allocated_bytes;
			request.metadata.valid = FILESYS_METADATA_BLOCK_SIZE | FILESYS_METADATA_ALLOCATION;
#ifdef _FILESYS_DATETIME
			datime_t date;
			if (ReadTime(file->accessed, 0, file->accessed_offset, request.utc_offset_minutes, date, request.metadata.accessed)) request.metadata.valid |= FILESYS_METADATA_ACCESSED;
			if (ReadTime(file->modified, file->modified_increment, file->modified_offset, request.utc_offset_minutes, date, request.metadata.modified)) request.metadata.valid |= FILESYS_METADATA_MODIFIED;
#endif
			request.status = FilesysMetadataStatus::Success;
			return true;
		}
		case FilesysCmd::FS_CMD_SET_TIMES: {
			auto& request = *static_cast<FilesysMetadataRequest*>(const_cast<void*>(moreinfo));
#if _FILESYS_EXFAT_WRITE && defined(_FILESYS_DATETIME)
			return WriteTimes(*file, request);
#else
			request.applied = 0;
			request.status = FilesysMetadataStatus::Unsupported;
			error = FilesysError::ReadOnly;
			return true;
#endif
		}
		case FilesysCmd::FS_CMD_GET_HANDLE_SIZE:
			*static_cast<stduint*>(const_cast<void*>(moreinfo)) = sizeof(ExFAT_FileHandle);
			return true;
		default: return Fail(FilesysError::Unsupported);
		}
	}

	bool FilesysExFAT::SameGeometry(const BootInfo& left, const BootInfo& right) {
		return left.partition_offset == right.partition_offset && left.volume_length == right.volume_length &&
			left.fat_offset == right.fat_offset && left.fat_length == right.fat_length && left.heap_offset == right.heap_offset &&
			left.cluster_count == right.cluster_count && left.root_cluster == right.root_cluster && left.serial == right.serial &&
			left.revision == right.revision && left.sector_shift == right.sector_shift && left.cluster_shift == right.cluster_shift &&
			left.fat_count == right.fat_count;
	}

	bool FilesysExFAT::loadfs(void* moreinfo) {
#if _FILESYS_EXFAT_WRITE
		if (retained_files.Count() || mutation) return Fail(FilesysError::OperationNotPermitted);
		next_retained_id = 1;
		dirty_owned = false;
#endif
		ExFAT_LoadOptions options;
		if (moreinfo) options = *static_cast<const ExFAT_LoadOptions*>(moreinfo);
		error = FilesysError::Success;
		loaded = bitmap_ready = write_enabled = false;
		utc_offset_minutes = options.utc_offset_minutes;
		generation = 1;
		allocation_hint = 2;
		sector_cached = fat_cached = UINT64_MAX;
		upcase.reset();
		root = {};
		bitmap = {};
		upcase_file = {};
		boot = {};
		if (!storage || storage->Block_Size < 512 || storage->Block_Size > 4096 ||
			(storage->Block_Size & (storage->Block_Size - 1)) || storage->getUnits() < 24) {
			error = FilesysError::Unsupported;
			plogtrac("[exFAT] probe skipped: unsupported block size or partition shorter than 24 blocks");
			return false;
		}
		auto buffer = make_unique<byte[]>(storage->Block_Size);
		if (!buffer) { error = FilesysError::NoMemory; plogwarn("[exFAT] probe cannot allocate sector buffer"); return false; }
		BootInfo main{}, backup{};
		bool main_matched = false, backup_matched = false;
		const bool main_valid = ReadBootRegion(0, buffer.get(), main, main_matched);
		const FilesysError main_error = error;
		const bool backup_valid = ReadBootRegion(12, buffer.get(), backup, backup_matched);
		if (!main_valid && !backup_valid) {
			if (main_matched || (!backup_matched && main_error == FilesysError::IoError)) error = main_error;
			if (!main_matched && !backup_matched && error == FilesysError::NotFound) plogtrac("[exFAT] signature not found");
			return false;
		}
		if (main_valid && backup_valid && !SameGeometry(main, backup))
			return RejectBoot(12, "main and backup geometry differ", FilesysError::InvalidArgument);
		boot = main_valid ? main : backup;
		if (!main_valid) plogwarn("[exFAT] main boot invalid; using validated backup");
		else if (!backup_valid) plogwarn("[exFAT] backup boot invalid; main boot is valid");
		error = FilesysError::Success;
		ploginfo("[exFAT] volume blocks=%[64H] partition-offset=%[64H] sector-bytes=%u cluster-bytes=%u", boot.volume_length, boot.partition_offset, storage->Block_Size, storage->Block_Size << boot.cluster_shift);
		ploginfo("[exFAT] FAT offset=%u length=%u heap=%u clusters=%u root=%u serial=%[32H] flags=%[16H]", stduint(boot.fat_offset), stduint(boot.fat_length), stduint(boot.heap_offset), stduint(boot.cluster_count), stduint(boot.root_cluster), boot.serial, boot.flags);
		if (!main_valid) plogwarn("[exFAT] backup volume flags and allocation percentage are stale");
		if (main_valid && (boot.flags & 6)) plogwarn("[exFAT] volume state: dirty=%u media-failure=%u", stduint(!!(boot.flags & 2)), stduint(!!(boot.flags & 4)));
		sector_buffer = static_cast<UniquePtr<byte[]>&&>(buffer);
		fat_buffer = make_unique<byte[]>(storage->Block_Size);
		if (!fat_buffer) return Fail(FilesysError::NoMemory);
		root.filesystem = this;
		root.first_cluster = boot.root_cluster;
		root.attributes = 0x10;
		root.is_root = true;
		uint64 clusters;
		if (!CountChain(root.first_cluster, clusters)) { plogwarn("[exFAT] root cluster chain rejected"); return false; }
		root.size = root.valid_size = root.allocated_bytes = clusters * ClusterBytes();
		if (root.size > 0x10000000u) return Fail();
		if (!LoadSystemFiles()) { plogwarn("[exFAT] system metadata validation failed"); return false; }
#if _FILESYS_EXFAT_WRITE
		if (options.writable && storage->writable) {
			if (!main_valid || (boot.flags & 6)) { plogwarn("[exFAT] write mode rejected: invalid main boot or unhealthy volume"); return Fail(); }
			write_enabled = true;
		}
#endif
		root.generation = generation;
		loaded = true;
		ploginfo("[exFAT] metadata ready root-bytes=%[64H] bitmap-bytes=%[64H] upcase-bytes=%[64H]", root.size, bitmap.size, upcase_file.size);
		return true;
	}
}
