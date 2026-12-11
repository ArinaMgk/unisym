// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Deletion
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"

#if _FILESYS_EXFAT_WRITE
namespace uni {

	SharedPtr<FilesysExFAT::RetainedFile> FilesysExFAT::FindRetained(uint64 id) {
		for (stduint i = 0; i < retained_files.Count(); ++i)
			if (retained_files[i]->id == id) return retained_files[i];
		return {};
	}

	bool FilesysExFAT::HasRetainedFiles() {
		for (stduint i = 0; i < retained_files.Count(); ++i)
			if (retained_files[i]->active) return true;
		return false;
	}

	void FilesysExFAT::DropRetained(uint64 id) {
		for (stduint i = 0; i < retained_files.Count(); ++i) {
			if (retained_files[i]->id != id || retained_files[i]->active) continue;
			retained_files.Remove(i);
			return;
		}
	}

	bool FilesysExFAT::AddAllocation(RetainedFile& record, const byte* entry, bool primary) {
		const byte flags = primary ? byte(Read16(entry + 4)) : entry[1];
		if (!(flags & 1)) return flags & 2 ? Fail() : true;
		auto stream = make_unique<ExFAT_FileHandle>();
		if (!stream) return Fail(FilesysError::NoMemory);
		stream->filesystem = this;
		stream->first_cluster = Read32(entry + 20);
		stream->size = stream->valid_size = Read64(entry + 24);
		stream->flags = flags & 3;
		if (!ValidateStream(*stream)) return false;
		if (!stream->allocated_bytes) return true;
		Allocation allocation;
		allocation.first_cluster = stream->first_cluster;
		allocation.bytes = stream->allocated_bytes;
		allocation.flags = stream->flags;
		return record.extra.Append(allocation) ? true : Fail(FilesysError::NoMemory);
	}

	// Microsoft exFAT specification section 8.2 requires reclamation of allocations owned by benign extensions.
	bool FilesysExFAT::CollectRetained(const ExFAT_FileHandle& file, RetainedFile& record, DirectoryWork& work) {
		auto parent = make_unique<ExFAT_FileHandle>();
		if (!parent) return Fail(FilesysError::NoMemory);
		MakeParent(file, *parent);
		if (!ReadEntrySet(*parent, file.entry_offset, work)) return false;
		const byte* entries = work.entries.get();
		if (entries[0] != 0x85 || entries[1] < 2 || entries[32] != 0xC0) return Fail();
		for (stduint i = 2; i <= entries[1]; ++i) {
			const byte* entry = entries + i * 32;
			if (entry[0] == 0xC1) { if (entry[1] & 3) return Fail(); }
			else if ((entry[0] & 0xE0) != 0xE0) return Fail(FilesysError::Unsupported);
			else if (!AddAllocation(record, entry, false)) return false;
		}
		if (!(file.attributes & 0x10)) return true;
		for (uint64 offset = 0; offset < file.size;) {
			if (!ReadEntry(file, offset, work.entries.get())) return false;
			const byte type = work.entries[0];
			if (!type) return true;
			if (!(type & 0x80)) { offset += 32; continue; }
			if (type == 0x85) return Fail(FilesysError::DirectoryNotEmpty);
			if (type & 0x40) return Fail();
			if (!(type & 0x20)) return Fail(FilesysError::Unsupported);
			if (!ReadEntrySet(file, offset, work) || !AddAllocation(record, work.entries.get(), true)) return false;
			for (stduint i = 1; i <= work.entries[1]; ++i) {
				const byte* entry = work.entries.get() + i * 32;
				if ((entry[0] & 0xE0) != 0xE0) return Fail(FilesysError::Unsupported);
				if (!AddAllocation(record, entry, false)) return false;
			}
			offset += (stduint(work.entries[1]) + 1) * 32;
		}
		return true;
	}

	bool FilesysExFAT::ReleaseAllocation(const Allocation& allocation, uint64 keep, uint32* tail) {
		if (tail) *tail = 0;
		if (!mutation || allocation.bytes % ClusterBytes()) return Fail(FilesysError::InvalidArgument);
		const uint64 count = allocation.bytes / ClusterBytes();
		if (keep > count) return Fail(FilesysError::InvalidArgument);
		if (!count) return !allocation.first_cluster && !(allocation.flags & 2) ? true : Fail();
		auto stream = make_unique<ExFAT_FileHandle>();
		if (!stream) return Fail(FilesysError::NoMemory);
		stream->filesystem = this;
		stream->size = stream->valid_size = allocation.bytes;
		stream->first_cluster = allocation.first_cluster;
		stream->flags = allocation.flags;
		if (!ValidateStream(*stream)) return false;
		if (stream->allocated_bytes != allocation.bytes) return Fail();
		uint32 cluster = allocation.first_cluster;
		for (uint64 i = 0; i < count; ++i) {
			uint32 next = UINT32_MAX;
			if (allocation.flags & 2) next = cluster + 1;
			else if (i + 1 < count && !NextCluster(cluster, next)) return false;
			if (tail && i + 1 == keep) *tail = cluster;
			if (i >= keep) {
				bool allocated;
				if (!ReadAllocation(cluster, allocated)) return false;
				if (!allocated) return Fail();
				if (!mutation->SetAllocation(cluster, false)) return false;
			}
			cluster = next;
		}
		return true;
	}

	bool FilesysExFAT::CheckSystemAllocation() {
		auto stream = make_unique<ExFAT_FileHandle>();
		if (!stream) return Fail(FilesysError::NoMemory);
		for (stduint i = 0; i < 3; ++i) {
			*stream = i == 0 ? root : i == 1 ? bitmap : upcase_file;
			if (!ValidateStream(*stream)) return false;
		}
		return true;
	}

	bool FilesysExFAT::DeleteEntry(rostr pathname, ExFAT_FileHandle* retained, bool allow_file, bool allow_directory) {
		error = FilesysError::Success;
		if (!CheckWritable()) return false;
		if (!pathname || !*pathname) return Fail(FilesysError::NotFound);
		const char* first = pathname;
		while (*first == '/') ++first;
		if (!*first) return Fail(FilesysError::OperationNotPermitted);
		if (retained && (retained->filesystem != this || retained->retained_id || retained->reclaimed)) return Fail(FilesysError::InvalidArgument);
		if (retained && retained->is_root) return Fail(FilesysError::OperationNotPermitted);
		FilesysPathParts path;
		if (!SplitParentAndName(pathname, path) ||
			(path.name.length == 1 && path.name.data[0] == '.') ||
			(path.name.length == 2 && path.name.data[0] == '.' && path.name.data[1] == '.')) return Fail(FilesysError::InvalidArgument);
		auto parent = make_unique<ExFAT_FileHandle>();
		auto file = make_unique<ExFAT_FileHandle>();
		auto record = make_shared<RetainedFile>();
		auto parent_path = make_unique<char[]>(path.parent.length + 2);
		DirectoryWork work;
		if (!parent || !file || !record || !parent_path || !work.Initialize()) return Fail(FilesysError::NoMemory);
		if (path.parent.length) {
			MemCopyN(parent_path.get(), path.parent.data, path.parent.length);
			parent_path[path.parent.length] = 0;
		}
		else { parent_path[0] = '/'; parent_path[1] = 0; }
		FilesysSearchArgs args = { parent.get(), nullptr, nullptr, nullptr };
		if (!search(parent_path.get(), &args)) return false;
		if (!(parent->attributes & 0x10)) return Fail(FilesysError::NotDirectory);
		if (!FindFile(*parent, path.name.data, path.name.length, *file, work)) return false;
		const bool directory = !!(file->attributes & 0x10);
		if (path.trailing_separator && !directory) return Fail(FilesysError::NotDirectory);
		if (directory && !allow_directory) return Fail(FilesysError::IsDirectory);
		if (!directory && !allow_file) return Fail(FilesysError::NotDirectory);
		if (retained) {
			if (!RefreshHandle(*retained)) return false;
			if (retained->directory_cluster != file->directory_cluster || retained->entry_offset != file->entry_offset ||
				retained->first_cluster != file->first_cluster || retained->attributes != file->attributes || retained->size != file->size) return Fail(FilesysError::InvalidArgument);
		}
		if (!CollectRetained(*file, *record, work)) return false;
		if (retained) {
			record->id = next_retained_id++;
			if (!retained_files.Append(record)) return Fail(FilesysError::NoMemory);
		}
		Mutation transaction(*this);
		if (!transaction.IsReady()) { if (retained) DropRetained(record->id); return false; }
		auto finish = [&](bool prepared) -> bool {
			const bool committed = transaction.Finish(prepared);
			if (retained && !committed) DropRetained(record->id);
			return committed;
		};
		Allocation main;
		main.first_cluster = file->first_cluster;
		main.bytes = file->allocated_bytes;
		main.flags = file->flags;
		if (!ReleaseAllocation(main)) return finish(false);
		for (stduint i = 0; i < record->extra.Count(); ++i)
			if (!ReleaseAllocation(record->extra[i])) return finish(false);
		if (!CheckSystemAllocation()) return finish(false);
		// Deferred deletion validates ownership using bitmap shadows, then discards all staged frees.
		if (retained && !transaction.DiscardAllocation()) return finish(false);
		if (!DeactivateEntrySet(*parent, file->entry_offset, work)) return finish(false);
		UpdateNativeTime(*parent);
		if (!UpdateEntrySet(*parent, work)) return finish(false);
		if (retained) transaction.RetainOnCommit(record);
		else if (!transaction.StageAllocation()) return finish(false);
		if (!finish(true)) return false;
		parent->generation = generation;
		if (parent->is_root) root = *parent;
		if (retained) {
			file->retained_id = record->id;
			file->generation = generation;
			*retained = *file;
		}
		return true;
	}

	bool FilesysExFAT::remove(rostr pathname) {
		return DeleteEntry(pathname, nullptr, true, true);
	}

	bool FilesysExFAT::unlink(rostr pathname, void* handler) {
		return DeleteEntry(pathname, static_cast<ExFAT_FileHandle*>(handler), true, false);
	}

	FilesysDirectoryRemoveResult FilesysExFAT::rmdir(rostr pathname, void* handler) {
		if (DeleteEntry(pathname, static_cast<ExFAT_FileHandle*>(handler), false, true)) return FilesysDirectoryRemoveResult::Success;
		if (error == FilesysError::DirectoryNotEmpty) return FilesysDirectoryRemoveResult::NotEmpty;
		if (error == FilesysError::Unsupported) return FilesysDirectoryRemoveResult::Unsupported;
		if (error == FilesysError::InvalidArgument || error == FilesysError::NotDirectory || error == FilesysError::OperationNotPermitted) return FilesysDirectoryRemoveResult::Invalid;
		return FilesysDirectoryRemoveResult::IoError;
	}

	bool FilesysExFAT::reclaim(void* handler) {
		error = FilesysError::Success;
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (!file || file->filesystem != this || file->is_root) return Fail(FilesysError::InvalidArgument);
		if (file->reclaimed) return true;
		if (!CheckWritable()) return false;
		auto record = FindRetained(file->retained_id);
		if (!record || !record->active) return Fail(FilesysError::InvalidArgument);
		Mutation transaction(*this);
		if (!transaction.IsReady()) return false;
		Allocation main;
		main.first_cluster = file->first_cluster;
		main.bytes = file->allocated_bytes;
		main.flags = file->flags;
		if (!ReleaseAllocation(main)) return false;
		for (stduint i = 0; i < record->extra.Count(); ++i)
			if (!ReleaseAllocation(record->extra[i])) return false;
		if (!CheckSystemAllocation() || !transaction.StageAllocation()) return false;
		transaction.ReleaseOnCommit(record);
		if (!transaction.Finish(true)) return false;
		file->first_cluster = file->cached_cluster = 0;
		file->size = file->valid_size = file->allocated_bytes = file->cached_index = 0;
		file->flags &= ~byte(2);
		file->retained_id = 0;
		file->reclaimed = true;
		file->generation = generation;
		DropRetained(record->id);
		return true;
	}
}
#endif
