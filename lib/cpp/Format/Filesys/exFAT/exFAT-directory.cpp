// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Directory
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"
#include "../../../../../inc/cpp/System/Filesys.hpp"

namespace uni {

	void FilesysExFAT::MakeParent(const ExFAT_FileHandle& file, ExFAT_FileHandle& parent) const {
		parent = {};
		parent.filesystem = this;
		parent.first_cluster = file.directory_cluster;
		parent.size = parent.valid_size = parent.allocated_bytes = file.directory_size;
		parent.attributes = 0x10;
		parent.flags = file.directory_flags;
	}

	bool FilesysExFAT::RefreshHandle(ExFAT_FileHandle& file) {
		if (file.reclaimed) return Fail(FilesysError::InvalidArgument);
		if (file.retained_id) {
#if _FILESYS_EXFAT_WRITE
			auto record = FindRetained(file.retained_id);
			if (!record || !record->active) return Fail(FilesysError::InvalidArgument);
			file.generation = generation;
			return true;
#else
			return Fail(FilesysError::InvalidArgument);
#endif
		}
		if (file.generation == generation) return true;
		if (file.is_root) {
			uint64 count;
			if (!CountChain(file.first_cluster, count)) return false;
			file.size = file.valid_size = file.allocated_bytes = count * ClusterBytes();
			file.cached_cluster = file.first_cluster;
			file.cached_index = 0;
			file.generation = generation;
			return file.size <= 0x10000000u ? true : Fail();
		}
		auto parent = make_unique<ExFAT_FileHandle>();
		auto current = make_unique<ExFAT_FileHandle>();
		DirectoryWork work;
		if (!parent || !current || !work.Initialize()) return Fail(FilesysError::NoMemory);
		MakeParent(file, *parent);
		if (!ReadEntry(*parent, file.entry_offset, work.entries.get()) || work.entries[0] != 0x85) return Fail();
		if (!ParseFile(*parent, file.entry_offset, *current, work)) return false;
		file = *current;
		return true;
	}

	bool FilesysExFAT::DirectoryWork::Initialize() {
		entries = make_unique<byte[]>(256 * 32);
		name = make_unique<uint16[]>(256);
		text = make_unique<char[]>(766);
		return entries && name && text;
	}

	bool FilesysExFAT::ValidNameCharacter(uint32 value) {
		return value >= 0x20 && value != '"' && value != '*' && value != '/' && value != ':' &&
			value != '<' && value != '>' && value != '?' && value != '\\' && value != '|';
	}

	bool FilesysExFAT::DecodeName(rostr source, stduint length, uint16* result, stduint& count) {
		count = 0;
		for (stduint i = 0; i < length;) {
			const byte first = byte(source[i++]);
			uint32 value = first;
			stduint continuation = 0;
			uint32 minimum = 0;
			if (first >= 0xC2 && first <= 0xDF) { value &= 0x1F; continuation = 1; minimum = 0x80; }
			else if (first >= 0xE0 && first <= 0xEF) { value &= 0x0F; continuation = 2; minimum = 0x800; }
			else if (first >= 0xF0 && first <= 0xF4) { value &= 7; continuation = 3; minimum = 0x10000; }
			else if (first >= 0x80) return false;
			if (continuation > length - i) return false;
			for (stduint j = 0; j < continuation; ++j) {
				const byte next = byte(source[i++]);
				if ((next & 0xC0) != 0x80) return false;
				value = value << 6 | (next & 0x3F);
			}
			if (value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF) || !ValidNameCharacter(value)) return false;
			if (count + (value >= 0x10000 ? 2 : 1) > 255) return false;
			if (value >= 0x10000) {
				value -= 0x10000;
				result[count++] = uint16(0xD800 | value >> 10);
				result[count++] = uint16(0xDC00 | (value & 0x3FF));
			}
			else result[count++] = uint16(value);
		}
		return count != 0;
	}

	bool FilesysExFAT::EncodeName(const uint16* source, stduint count, char* result) {
		stduint written = 0;
		for (stduint i = 0; i < count; ++i) {
			uint32 value = source[i];
			if (value >= 0xD800 && value <= 0xDBFF) {
				if (++i == count || source[i] < 0xDC00 || source[i] > 0xDFFF) return false;
				value = 0x10000 + ((value - 0xD800) << 10) + source[i] - 0xDC00;
			}
			else if (value >= 0xDC00 && value <= 0xDFFF) return false;
			if (!ValidNameCharacter(value)) return false;
			if (value < 0x80) result[written++] = char(value);
			else if (value < 0x800) {
				result[written++] = char(0xC0 | value >> 6);
				result[written++] = char(0x80 | (value & 0x3F));
			}
			else if (value < 0x10000) {
				result[written++] = char(0xE0 | value >> 12);
				result[written++] = char(0x80 | (value >> 6 & 0x3F));
				result[written++] = char(0x80 | (value & 0x3F));
			}
			else {
				result[written++] = char(0xF0 | value >> 18);
				result[written++] = char(0x80 | (value >> 12 & 0x3F));
				result[written++] = char(0x80 | (value >> 6 & 0x3F));
				result[written++] = char(0x80 | (value & 0x3F));
			}
		}
		result[written] = 0;
		return written != 0 && StrCompare(result, ".") && StrCompare(result, "..");
	}

	bool FilesysExFAT::ReadEntry(const ExFAT_FileHandle& directory, uint64 offset, byte* entry) {
		if (!(directory.attributes & 0x10) || offset > directory.size || directory.size - offset < 32) return Fail();
		return ReadStream(directory, offset, entry, 32) == 32;
	}

	bool FilesysExFAT::ParseFile(const ExFAT_FileHandle& directory, uint64 offset, ExFAT_FileHandle& file, DirectoryWork& work) {
		byte* entries = work.entries.get();
		const stduint secondary = entries[1];
		const stduint bytes = (secondary + 1) * 32;
		if (secondary < 2 || bytes > directory.size - offset) return Fail();
		if (ReadStream(directory, offset + 32, entries + 32, bytes - 32) != bytes - 32) return false;
		uint16 checksum = 0;
		for (stduint i = 0; i < bytes; ++i) {
			if (i == 2 || i == 3) continue;
			checksum = uint16((checksum >> 1 | checksum << 15) + entries[i]);
		}
		if (checksum != Read16(entries + 2) || entries[32] != 0xC0 || !(entries[33] & 1)) return Fail();
		const stduint count = entries[35];
		if (!count) return Fail();
		stduint names = 0, copied = 0;
		for (stduint i = 2; i <= secondary; ++i) {
			const byte* entry = entries + i * 32;
			if (entry[0] == 0xC1) {
				++names;
				for (stduint j = 0; j < 15 && copied < count; ++j) work.name[copied++] = Read16(entry + 2 + j * 2);
			}
			else if ((entry[0] & 0xE0) != 0xE0) return Fail(FilesysError::Unsupported);
		}
		if (copied != count || names != (count + 14) / 15 || !EncodeName(work.name.get(), count, work.text.get())) return Fail();
		uint16 hash = 0;
		for (stduint i = 0; i < count; ++i) {
			const uint16 value = upcase[work.name[i]];
			hash = uint16((hash >> 1 | hash << 15) + (value & 0xFF));
			hash = uint16((hash >> 1 | hash << 15) + (value >> 8));
		}
		if (hash != Read16(entries + 36)) return Fail();
		file = {};
		file.filesystem = this;
		file.attributes = Read16(entries + 4);
		file.created = Read32(entries + 8);
		file.modified = Read32(entries + 12);
		file.accessed = Read32(entries + 16);
		file.created_increment = entries[20];
		file.modified_increment = entries[21];
		file.created_offset = entries[22];
		file.modified_offset = entries[23];
		file.accessed_offset = entries[24];
		file.flags = entries[33] & 3;
		file.valid_size = Read64(entries + 40);
		file.first_cluster = Read32(entries + 52);
		file.size = Read64(entries + 56);
		file.directory_cluster = directory.first_cluster;
		file.directory_size = directory.size;
		file.directory_flags = directory.flags;
		file.generation = generation;
		file.entry_offset = offset;
		return ValidateStream(file);
	}

	int FilesysExFAT::NextFile(const ExFAT_FileHandle& directory, uint64& offset, ExFAT_FileHandle& file, DirectoryWork& work) {
		while (offset < directory.size) {
			if (!ReadEntry(directory, offset, work.entries.get())) return -1;
			const byte type = work.entries[0];
			if (!type) return 0;
			if (!(type & 0x80)) { offset += 32; continue; }
			if (type == 0x85) {
				if (!ParseFile(directory, offset, file, work)) return -1;
				offset += (stduint(work.entries[1]) + 1) * 32;
				return 1;
			}
			if (type == 0x81 || type == 0x82 || type == 0x83) {
				if (!directory.is_root) { Fail(); return -1; }
				offset += 32;
				continue;
			}
			if (!(type & 0x20)) { Fail(FilesysError::Unsupported); return -1; }
			const stduint bytes = type & 0x40 ? 32 : (stduint(work.entries[1]) + 1) * 32;
			if (bytes > directory.size - offset) { Fail(); return -1; }
			offset += bytes;
		}
		return 0;
	}

#if _FILESYS_EXFAT_WRITE
	bool FilesysExFAT::ReadEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work) {
		byte* entries = work.entries.get();
		if (!ReadEntry(directory, offset, entries)) return false;
		if ((entries[0] & 0xC0) != 0x80 || entries[0] == 0x80) return Fail();
		const stduint length = (stduint(entries[1]) + 1) * 32;
		if (length > directory.size - offset) return Fail();
		if (length > 32 && ReadStream(directory, offset + 32, entries + 32, length - 32) != length - 32) return false;
		if (EntryChecksum(entries, length) != Read16(entries + 2)) return Fail();
		for (stduint i = 1; i <= entries[1]; ++i)
			if ((entries[i * 32] & 0xC0) != 0xC0) return Fail();
		return true;
	}

	// Microsoft exFAT specification sections 6.2.1.4 and 8.1; zero denotes end-of-directory, not deletion.
	bool FilesysExFAT::DeactivateEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work) {
		if (!ReadEntrySet(directory, offset, work)) return false;
		byte* entries = work.entries.get();
		const stduint length = stduint(entries[1]) * 32;
		entries[0] &= 0x7F;
		if (!WriteDirectoryBytes(directory, offset, entries, 32) || !mutation->NextPhase()) return false;
		for (stduint i = 0; i < length; i += 32) entries[32 + i] &= 0x7F;
		return WriteDirectoryBytes(directory, offset + 32, entries + 32, length);
	}

	bool FilesysExFAT::WriteDirectoryBytes(const ExFAT_FileHandle& directory, uint64 offset, const byte* source, stduint length) {
		if (!mutation || offset > directory.size || uint64(length) > directory.size - offset) return Fail(FilesysError::InvalidArgument);
		while (length) {
			uint64 sector;
			byte* image = nullptr;
			if (!LocateSector(directory, offset, sector) || !mutation->Edit(sector, image)) return false;
			const stduint within = stduint(offset % storage->Block_Size);
			const stduint count = minof(length, storage->Block_Size - within);
			MemCopyN(image + within, source, count);
			source += count;
			offset += count;
			length -= count;
		}
		return true;
	}

	bool FilesysExFAT::StoreEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work) {
		byte* entries = work.entries.get();
		const stduint length = (stduint(entries[1]) + 1) * 32;
		Write16(entries + 2, EntryChecksum(entries, length));
		if (!WriteDirectoryBytes(directory, offset + 32, entries + 32, length - 32) || !mutation->NextPhase()) return false;
		return WriteDirectoryBytes(directory, offset, entries, 32);
	}

	bool FilesysExFAT::UpdateEntrySet(const ExFAT_FileHandle& file, DirectoryWork& work) {
		if (file.reclaimed) return Fail(FilesysError::InvalidArgument);
		if (file.is_root || file.retained_id) return true;
		auto parent = make_unique<ExFAT_FileHandle>();
		if (!parent) return Fail(FilesysError::NoMemory);
		MakeParent(file, *parent);
		if (!ReadEntrySet(*parent, file.entry_offset, work)) return false;
		byte* entries = work.entries.get();
		if (entries[0] != 0x85 || entries[1] < 2 || entries[32] != 0xC0) return Fail();
		Write16(entries + 4, file.attributes);
		Write32(entries + 8, file.created);
		Write32(entries + 12, file.modified);
		Write32(entries + 16, file.accessed);
		entries[20] = file.created_increment;
		entries[21] = file.modified_increment;
		entries[22] = file.created_offset;
		entries[23] = file.modified_offset;
		entries[24] = file.accessed_offset;
		entries[33] = (entries[33] & ~byte(3)) | (file.flags & 3);
		Write64(entries + 40, file.valid_size);
		Write32(entries + 52, file.first_cluster);
		Write64(entries + 56, file.size);
		return StoreEntrySet(*parent, file.entry_offset, work);
	}

	bool FilesysExFAT::FindEntrySpace(ExFAT_FileHandle& directory, stduint entries, uint64& offset, bool& terminal) {
		const uint64 length = uint64(entries) * 32;
		uint64 cursor = 0, start = 0, available = 0;
		terminal = false;
		byte entry[32];
		while (true) {
			if (cursor < directory.size) {
				if (!terminal && !ReadEntry(directory, cursor, entry)) return false;
				if (!terminal && !entry[0]) terminal = true;
				if (terminal || !(entry[0] & 0x80)) {
					if (!available) start = cursor;
					available += 32;
					if (available >= length) { offset = start; return true; }
				}
				else available = 0;
				cursor += 32;
				continue;
			}
			if (directory.size > 0x10000000u - ClusterBytes()) return Fail(FilesysError::NoSpace);
			const uint64 old_count = directory.allocated_bytes / ClusterBytes();
			if (!EnsureCapacity(directory, directory.size + ClusterBytes())) return false;
			uint32 cluster;
			if (!MapCluster(directory, old_count, cluster) || !ZeroCluster(cluster)) return false;
			directory.size = directory.valid_size = directory.allocated_bytes;
			terminal = true;
		}
	}
#endif

	bool FilesysExFAT::FindFile(const ExFAT_FileHandle& directory, rostr name, stduint length, ExFAT_FileHandle& file, DirectoryWork& work) {
		auto wanted = make_unique<uint16[]>(256);
		if (!wanted) return Fail(FilesysError::NoMemory);
		stduint count = 0;
		if (!DecodeName(name, length, wanted.get(), count)) return Fail(FilesysError::InvalidArgument);
		uint64 offset = 0;
		int found;
		while ((found = NextFile(directory, offset, file, work)) > 0) {
			if (work.entries[35] != count) continue;
			stduint i = 0;
			for (; i < count; ++i) if (upcase[wanted[i]] != upcase[work.name[i]]) break;
			if (i == count) return true;
		}
		return found < 0 ? false : Fail(FilesysError::NotFound);
	}

	void* FilesysExFAT::search(rostr fullpath, FilesysSearchArgs* args) {
		error = FilesysError::Success;
		if (!loaded || !fullpath || !args || !args->handle_buffer) { Fail(FilesysError::InvalidArgument); return nullptr; }
		auto* handle = static_cast<ExFAT_FileHandle*>(args->handle_buffer);
		*handle = root;
		if (!RefreshHandle(*handle)) return nullptr;
		if (!*fullpath || !StrCompare(fullpath, "/")) return handle;
		DirectoryWork work;
		if (!work.Initialize()) { Fail(FilesysError::NoMemory); return nullptr; }
		auto found = make_unique<ExFAT_FileHandle>();
		if (!found) { Fail(FilesysError::NoMemory); return nullptr; }
		Vector<SharedPtr<ExFAT_FileHandle>> parents;
		stduint depth = 0;
		FilesysPathComponent component;
		while (NextPathComponent(fullpath, component)) {
			if (!(handle->attributes & 0x10)) { Fail(FilesysError::NotDirectory); return nullptr; }
			if (component.length == 1 && component.data[0] == '.') continue;
			if (component.length == 2 && component.data[0] == '.' && component.data[1] == '.') {
				if (depth) *handle = *parents[--depth];
				continue;
			}
			if (!FindFile(*handle, component.data, component.length, *found, work)) return nullptr;
			if (depth < parents.Count()) *parents[depth] = *handle;
			else {
				auto parent = make_shared<ExFAT_FileHandle>(*handle);
				if (!parent || !parents.Append(parent)) { Fail(FilesysError::NoMemory); return nullptr; }
			}
			++depth;
			*handle = *found;
			if (args->on_segment && !args->on_segment(handle, work.text.get(), !!(handle->attributes & 0x10), handle->size, args->user_data)) return handle;
		}
		return handle;
	}

	bool FilesysExFAT::enumer(void* handler, _tocall_ft callback, FilesysEnumState* state) {
		error = FilesysError::Success;
		auto* directory = static_cast<ExFAT_FileHandle*>(handler);
		if (!loaded || !directory || directory->filesystem != this || !callback) return Fail(FilesysError::InvalidArgument);
		if (!RefreshHandle(*directory)) return false;
		if (!(directory->attributes & 0x10)) return Fail(FilesysError::NotDirectory);
		if (state && (state->finished || state->full())) return true;
		DirectoryWork work;
		auto file = make_unique<ExFAT_FileHandle>();
		if (!file || !work.Initialize()) return Fail(FilesysError::NoMemory);
		uint64 offset = 0;
		int found;
		while ((found = NextFile(*directory, offset, *file, work)) > 0)
			if (!EmitDirectoryEntry(state, callback, !!(file->attributes & 0x10), work.text.get())) return true;
		if (found < 0) return false;
		if (state) state->mark_finished();
		return true;
	}
}
