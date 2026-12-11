// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Write
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"

#if _FILESYS_EXFAT_WRITE
namespace uni {

	void FilesysExFAT::Write16(byte* destination, uint16 value) {
		destination[0] = byte(value);
		destination[1] = byte(value >> 8);
	}

	void FilesysExFAT::Write32(byte* destination, uint32 value) {
		Write16(destination, uint16(value));
		Write16(destination + 2, uint16(value >> 16));
	}

	void FilesysExFAT::Write64(byte* destination, uint64 value) {
		Write32(destination, uint32(value));
		Write32(destination + 4, uint32(value >> 32));
	}

	uint16 FilesysExFAT::EntryChecksum(const byte* entries, stduint length) {
		uint16 checksum = 0;
		for (stduint i = 0; i < length; ++i) {
			if (i == 2 || i == 3) continue;
			checksum = uint16((checksum >> 1 | checksum << 15) + entries[i]);
		}
		return checksum;
	}

	bool FilesysExFAT::CheckWritable() {
		if (!loaded || !write_enabled) return Fail(FilesysError::ReadOnly);
		if (getFaultState() != FilesysFaultState::Healthy || ((boot.flags & 2) && !dirty_owned)) return Fail();
		return true;
	}

	bool FilesysExFAT::SetVolumeDirty(bool dirty) {
		BlockChangeSet changes(*storage);
		byte* image = nullptr;
		if (!changes.Edit(0, image)) return Fail(changes.error);
		const uint16 flags = dirty ? Read16(image + 106) | 2 : Read16(image + 106) & ~uint16(2);
		Write16(image + 106, flags);
		if (!dirty) image[112] = 0xFF;
		const auto result = changes.Commit();
		if (result != BlockCommitResult::Success) {
			if (result == BlockCommitResult::FailedUncertain) MarkWriteFault();
			return Fail(changes.error);
		}
		boot.flags = flags;
		if (!dirty) boot.percent_in_use = 0xFF;
		return true;
	}

	FilesysExFAT::Mutation::Mutation(FilesysExFAT& filesystem) : fs(filesystem) {
		if (!fs.CheckWritable()) return;
		if (fs.mutation) { fs.Fail(FilesysError::InvalidArgument); return; }
		changes = make_unique<BlockChangeSet>(*fs.storage);
		if (!changes) { fs.Fail(FilesysError::NoMemory); return; }
		if (!(fs.boot.flags & 2)) {
			if (!fs.SetVolumeDirty(true)) return;
			fs.dirty_owned = true;
		}
		fs.InvalidateBuffers();
		fs.mutation = this;
		active = true;
	}

	FilesysExFAT::Mutation::~Mutation() {
		if (active) Finish(false);
	}

	bool FilesysExFAT::Mutation::Read(uint64 sector, byte* destination) {
		for (stduint i = 0; i < bitmaps.Count(); ++i) {
			if (bitmaps[i]->sector != sector) continue;
			MemCopyN(destination, bitmaps[i]->image.get(), fs.storage->Block_Size);
			return true;
		}
		return changes->Read(stduint(sector), destination) ? true : fs.Fail(changes->error);
	}

	bool FilesysExFAT::Mutation::Edit(uint64 sector, byte*& image) {
		if (sector >= fs.boot.volume_length) return fs.Fail();
		fs.InvalidateBuffers();
		return changes->Edit(stduint(sector), image) ? true : fs.Fail(changes->error);
	}

	bool FilesysExFAT::Mutation::SetAllocation(uint32 cluster, bool allocated) {
		if (allocations_staged || cluster < 2 || cluster > fs.boot.cluster_count + 1) return fs.Fail(FilesysError::InvalidArgument);
		const uint64 offset = (cluster - 2) / 8;
		uint64 sector;
		if (!fs.LocateSector(fs.bitmap, offset, sector)) return false;
		SharedPtr<BitmapChange> change;
		for (stduint i = 0; i < bitmaps.Count(); ++i)
			if (bitmaps[i]->sector == sector) { change = bitmaps[i]; break; }
		if (!change) {
			change = make_shared<BitmapChange>();
			if (!change) return fs.Fail(FilesysError::NoMemory);
			change->image = make_unique<byte[]>(fs.storage->Block_Size);
			if (!change->image) return fs.Fail(FilesysError::NoMemory);
			if (!changes->Read(stduint(sector), change->image.get())) return fs.Fail(changes->error);
			change->sector = sector;
			if (!bitmaps.Append(change)) return fs.Fail(FilesysError::NoMemory);
		}
		byte& value = change->image[stduint(offset % fs.storage->Block_Size)];
		const byte mask = byte(1u << ((cluster - 2) % 8));
		value = allocated ? value | mask : value & ~mask;
		fs.InvalidateBuffers();
		return true;
	}

	bool FilesysExFAT::Mutation::StageAllocation() {
		if (allocations_staged) return fs.Fail(FilesysError::InvalidArgument);
		if (!NextPhase()) return false;
		for (stduint i = 0; i < bitmaps.Count(); ++i) {
			byte* image = nullptr;
			if (!Edit(bitmaps[i]->sector, image)) return false;
			MemCopyN(image, bitmaps[i]->image.get(), fs.storage->Block_Size);
		}
		allocations_staged = true;
		return NextPhase();
	}

	bool FilesysExFAT::Mutation::DiscardAllocation() {
		if (allocations_staged) return fs.Fail(FilesysError::InvalidArgument);
		if (bitmaps.Count()) bitmaps.Remove(0, bitmaps.Count());
		fs.InvalidateBuffers();
		return true;
	}

	bool FilesysExFAT::Mutation::NextPhase() {
		return changes->NextPhase() ? true : fs.Fail(changes->error);
	}

	bool FilesysExFAT::Mutation::Finish(bool prepared) {
		if (!active) return false;
		bool committed = false;
		if (prepared) {
			const auto result = changes->Commit();
			committed = result == BlockCommitResult::Success;
			if (!committed) fs.error = changes->error;
			if (result == BlockCommitResult::FailedUncertain) { fs.MarkWriteFault(); ++fs.generation; }
		}
		else if (fs.error == FilesysError::Success) fs.error = FilesysError::IoError;
		fs.mutation = nullptr;
		fs.InvalidateBuffers();
		active = false;
		if (committed) {
			if (retained) retained->active = !release_retained;
			++fs.generation;
		}
		if (fs.dirty_owned && !fs.HasRetainedFiles() && fs.getFaultState() == FilesysFaultState::Healthy) {
			const auto saved_error = fs.error;
			if (fs.SetVolumeDirty(false)) { fs.dirty_owned = false; fs.error = saved_error; }
			else { fs.MarkWriteFault(); ++fs.generation; }
		}
		// A failed clean-flag write cannot undo an already committed namespace or size change.
		return committed;
	}

	bool FilesysExFAT::SetFatEntry(uint32 cluster, uint32 value) {
		if (!mutation || cluster < 2 || cluster > boot.cluster_count + 1) return Fail(FilesysError::InvalidArgument);
		const uint64 offset = uint64(cluster) * 4;
		byte* image = nullptr;
		if (!mutation->Edit(boot.fat_offset + offset / storage->Block_Size, image)) return false;
		Write32(image + stduint(offset % storage->Block_Size), value);
		return true;
	}

	bool FilesysExFAT::AllocateCluster(uint32 preferred, uint32& cluster) {
		bool allocated;
		if (preferred >= 2 && preferred <= boot.cluster_count + 1) {
			if (!ReadAllocation(preferred, allocated)) return false;
			if (!allocated) {
				cluster = preferred;
				return mutation->SetAllocation(cluster, true);
			}
		}
		for (uint64 i = 0; i < boot.cluster_count; ++i) {
			const uint32 candidate = uint32(2 + (uint64(allocation_hint - 2) + i) % boot.cluster_count);
			if (!ReadAllocation(candidate, allocated)) return false;
			if (allocated) continue;
			cluster = candidate;
			allocation_hint = candidate == boot.cluster_count + 1 ? 2 : candidate + 1;
			return mutation->SetAllocation(cluster, true);
		}
		return Fail(FilesysError::NoSpace);
	}

	bool FilesysExFAT::EnsureCapacity(ExFAT_FileHandle& file, uint64 size) {
		const uint64 needed = size / ClusterBytes() + !!(size % ClusterBytes());
		if (needed > boot.cluster_count) return Fail(FilesysError::NoSpace);
		uint64 count = file.allocated_bytes / ClusterBytes();
		while (count < needed) {
			uint32 next;
			const uint32 preferred = (file.flags & 2) && count ? uint32(file.first_cluster + count) : 0;
			if (!AllocateCluster(preferred, next)) return false;
			if (!count) { file.first_cluster = next; file.flags |= 3; }
			else if (file.flags & 2) {
				if (next != uint64(file.first_cluster) + count) {
					for (uint64 i = 0; i < count; ++i)
						if (!SetFatEntry(uint32(file.first_cluster + i), i + 1 == count ? next : uint32(file.first_cluster + i + 1))) return false;
					file.flags &= ~byte(2);
				}
			}
			else {
				uint32 tail;
				if (!MapCluster(file, count - 1, tail) || !SetFatEntry(tail, next)) return false;
			}
			if (!(file.flags & 2) && !SetFatEntry(next, UINT32_MAX)) return false;
			file.allocated_bytes = ++count * ClusterBytes();
			file.cached_cluster = file.first_cluster;
			file.cached_index = 0;
		}
		return true;
	}

	bool FilesysExFAT::ZeroCluster(uint32 cluster) {
		auto zero = make_unique<byte[]>(storage->Block_Size);
		if (!zero) return Fail(FilesysError::NoMemory);
		const uint64 first = uint64(boot.heap_offset) + (uint64(cluster - 2) << boot.cluster_shift);
		for (uint64 i = 0; i < (uint64(1) << boot.cluster_shift); ++i) {
			if (storage->Write(stduint(first + i), zero.get())) continue;
			MarkWriteFault();
			return Fail();
		}
		InvalidateBuffers();
		return true;
	}

	bool FilesysExFAT::ZeroUninitialized(const ExFAT_FileHandle& file, uint64 begin, uint64 end) {
		if (begin >= end) return true;
		auto zero = make_unique<byte[]>(storage->Block_Size);
		if (!zero) return Fail(FilesysError::NoMemory);
		while (begin < end) {
			uint64 sector;
			if (!LocateSector(file, begin, sector)) return false;
			const stduint within = stduint(begin % storage->Block_Size);
			const stduint count = stduint(minof(end - begin, uint64(storage->Block_Size - within)));
			if (begin - within < file.valid_size) {
				byte* image = nullptr;
				if (!mutation->Edit(sector, image)) return false;
				MemSet(image + within, 0, count);
			}
			else if (!storage->Write(stduint(sector), zero.get())) { MarkWriteFault(); return Fail(); }
			begin += count;
		}
		InvalidateBuffers();
		return true;
	}

	stduint FilesysExFAT::writfl(void* handler, Slice64 range, const byte* source) {
		error = FilesysError::Success;
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (!CheckWritable()) return 0;
		if (!file || file->filesystem != this || (!source && range.length)) { Fail(FilesysError::InvalidArgument); return 0; }
		if (!RefreshHandle(*file)) return 0;
		if (file->attributes & 0x10) { Fail(FilesysError::IsDirectory); return 0; }
		const stduint length = stduint(minof(range.length, uint64(_IMMNOT)));
		if (uint64(length) > UINT64_MAX - range.address) { Fail(FilesysError::Overflow); return 0; }
		if (!length) return 0;
		DirectoryWork work;
		auto pending = make_unique<ExFAT_FileHandle>();
		if (!pending || !work.Initialize()) { Fail(FilesysError::NoMemory); return 0; }
		stduint total = 0;
		while (total < length) {
			*pending = *file;
			const uint64 position = range.address + total;
			const stduint within = stduint(position % storage->Block_Size);
			const stduint count = minof(length - total, storage->Block_Size - within);
			Mutation transaction(*this);
			if (!transaction.IsReady()) break;
			if (!EnsureCapacity(*pending, maxof(pending->size, position + count)) ||
				!ZeroUninitialized(*pending, pending->valid_size, position)) break;
			uint64 sector;
			byte* image = nullptr;
			if (!LocateSector(*pending, position, sector) || !transaction.Edit(sector, image)) break;
			MemCopyN(image + within, source + total, count);
			pending->size = maxof(pending->size, position + count);
			pending->valid_size = maxof(pending->valid_size, position + count);
			pending->attributes |= 0x20;
			UpdateNativeTime(*pending);
			if (!transaction.StageAllocation() || !UpdateEntrySet(*pending, work) || !transaction.Finish(true)) break;
			pending->generation = generation;
			*file = *pending;
			total += count;
			if (getFaultState() != FilesysFaultState::Healthy) break;
		}
		return total;
	}
}
#endif
