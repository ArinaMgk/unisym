// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Truncate
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"

#if _FILESYS_EXFAT_WRITE
namespace uni {

	bool FilesysExFAT::truncate(void* handler, uint64 size) {
		error = FilesysError::Success;
		if (!CheckWritable()) return false;
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (!file || file->filesystem != this) return Fail(FilesysError::InvalidArgument);
		if (!RefreshHandle(*file)) return false;
		if (file->attributes & 0x10) return Fail(FilesysError::IsDirectory);
		if (size == file->size) return true;
		auto pending = make_unique<ExFAT_FileHandle>(*file);
		DirectoryWork work;
		if (!pending || !work.Initialize()) return Fail(FilesysError::NoMemory);
		Mutation transaction(*this);
		if (!transaction.IsReady()) return false;
		if (size > file->size) {
			if (!EnsureCapacity(*pending, size)) return false;
			pending->size = size;
			UpdateNativeTime(*pending);
			if (!transaction.StageAllocation() || !UpdateEntrySet(*pending, work)) return false;
		}
		else {
			const uint64 keep = size / ClusterBytes() + !!(size % ClusterBytes());
			Allocation allocation;
			allocation.first_cluster = file->first_cluster;
			allocation.bytes = file->allocated_bytes;
			allocation.flags = file->flags;
			uint32 tail = 0;
			if (!ReleaseAllocation(allocation, keep, &tail) || !CheckSystemAllocation()) return false;
			pending->size = size;
			pending->valid_size = minof(file->valid_size, size);
			pending->allocated_bytes = keep * ClusterBytes();
			if (!size) { pending->first_cluster = 0; pending->flags &= ~byte(2); }
			pending->cached_cluster = pending->first_cluster;
			pending->cached_index = 0;
			UpdateNativeTime(*pending);
			// Publish the smaller stream before detaching its chain and freeing bitmap bits.
			if (!UpdateEntrySet(*pending, work) || !transaction.NextPhase()) return false;
			if (tail && !(file->flags & 2) && !SetFatEntry(tail, UINT32_MAX)) return false;
			if (!transaction.StageAllocation()) return false;
		}
		if (!transaction.Finish(true)) return false;
		pending->generation = generation;
		*file = *pending;
		return true;
	}
}
#endif
