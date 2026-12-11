// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Read
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"

namespace uni {

	bool FilesysExFAT::ReadSector(uint64 sector, byte* destination) {
		if (sector >= boot.volume_length) return Fail();
#if _FILESYS_EXFAT_WRITE
		if (mutation) return mutation->Read(sector, destination);
#endif
		return storage->Read(stduint(sector), destination) ? true : Fail();
	}

	bool FilesysExFAT::LocateSector(const ExFAT_FileHandle& file, uint64 offset, uint64& sector) {
		uint32 cluster;
		if (!MapCluster(file, offset / ClusterBytes(), cluster)) return false;
		sector = uint64(boot.heap_offset) + (uint64(cluster - 2) << boot.cluster_shift) + (offset % ClusterBytes()) / storage->Block_Size;
		return sector < boot.volume_length ? true : Fail();
	}

	bool FilesysExFAT::ReadAllocation(uint32 cluster, bool& allocated) {
		if (cluster < 2 || cluster > boot.cluster_count + 1) return Fail();
		byte value;
		if (ReadStream(bitmap, (cluster - 2) / 8, &value, 1) != 1) return false;
		allocated = !!(value & (1u << ((cluster - 2) % 8)));
		return true;
	}

	bool FilesysExFAT::NextCluster(uint32 cluster, uint32& next) {
		if (cluster < 2 || cluster > boot.cluster_count + 1) return Fail();
		const uint64 address = uint64(cluster) * 4;
		const uint64 sector = boot.fat_offset + address / storage->Block_Size;
		if (fat_cached != sector) {
			fat_cached = UINT64_MAX;
			if (!ReadSector(sector, fat_buffer.get())) return false;
			fat_cached = sector;
		}
		next = Read32(fat_buffer.get() + address % storage->Block_Size);
		if (next != UINT32_MAX && (next < 2 || next > boot.cluster_count + 1)) return Fail();
		return true;
	}

	bool FilesysExFAT::CountChain(uint32 first, uint64& count) {
		count = 0;
		uint32 cluster = first, checkpoint = first;
		uint64 distance = 0, power = 1; // Brent cycle detection bounds malformed FAT walks without a per-cluster allocation.
		while (cluster != UINT32_MAX) {
			if (++count > boot.cluster_count || cluster < 2 || cluster > boot.cluster_count + 1) return Fail();
			if (bitmap_ready && !IsAllocated(cluster)) return false;
			uint32 next;
			if (!NextCluster(cluster, next)) return false;
			if (next == UINT32_MAX) return true;
			if (next == checkpoint) return Fail();
			if (++distance == power) { checkpoint = next; distance = 0; power *= 2; }
			cluster = next;
		}
		return false;
	}

	bool FilesysExFAT::IsAllocated(uint32 cluster) {
		bool allocated;
		if (!ReadAllocation(cluster, allocated)) return false;
		return allocated ? true : Fail();
	}

	bool FilesysExFAT::ValidateStream(ExFAT_FileHandle& file) {
		file.cached_index = 0;
		file.cached_cluster = file.first_cluster;
		if (file.valid_size > file.size) return Fail();
		if (file.attributes & 0x10) {
			if (file.size > 0x10000000u || file.size % ClusterBytes() || file.valid_size != file.size) return Fail();
		}
		if (!file.size) {
			if (file.first_cluster || (file.flags & 2)) return Fail();
			file.allocated_bytes = 0;
			return true;
		}
		if (file.first_cluster < 2 || file.first_cluster > boot.cluster_count + 1) return Fail();
		const uint64 needed = file.size / ClusterBytes() + !!(file.size % ClusterBytes());
		uint64 count = needed;
		if (file.flags & 2) {
			if (needed > uint64(boot.cluster_count) + 2 - file.first_cluster) return Fail();
			if (bitmap_ready)
				for (uint64 i = 0; i < needed; ++i)
					if (!IsAllocated(uint32(file.first_cluster + i))) return false;
		}
		else if (!CountChain(file.first_cluster, count)) return false;
		if (count < needed || ((file.attributes & 0x10) && count != needed)) return Fail();
		file.allocated_bytes = count * ClusterBytes();
		return true;
	}

	bool FilesysExFAT::MapCluster(const ExFAT_FileHandle& file, uint64 index, uint32& cluster) {
		if (index >= file.allocated_bytes / ClusterBytes()) return Fail();
		if (file.flags & 2) {
			cluster = uint32(file.first_cluster + index);
			return true;
		}
		uint64 current = file.cached_cluster && file.cached_index <= index ? file.cached_index : 0;
		cluster = current ? file.cached_cluster : file.first_cluster;
		while (current < index) {
			if (!NextCluster(cluster, cluster) || cluster == UINT32_MAX) return Fail();
			++current;
		}
		file.cached_index = index;
		file.cached_cluster = cluster;
		return true;
	}

	stduint FilesysExFAT::ReadStream(const ExFAT_FileHandle& file, uint64 offset, byte* destination, stduint length) {
		if (offset >= file.size || !length) return 0;
		length = stduint(minof(uint64(length), file.size - offset));
		stduint total = 0;
		while (total < length) {
			if (offset >= file.valid_size) {
				MemSet(destination + total, 0, length - total);
				return length;
			}
			uint32 cluster;
			if (!MapCluster(file, offset / ClusterBytes(), cluster)) break;
			const uint64 sector = uint64(boot.heap_offset) + (uint64(cluster - 2) << boot.cluster_shift) +
				(offset % ClusterBytes()) / storage->Block_Size;
			if (sector_cached != sector) {
				sector_cached = UINT64_MAX;
				if (!ReadSector(sector, sector_buffer.get())) break;
				sector_cached = sector;
			}
			const stduint within = stduint(offset % storage->Block_Size);
			const stduint count = stduint(minof(uint64(minof(length - total, storage->Block_Size - within)), file.valid_size - offset));
			MemCopyN(destination + total, sector_buffer.get() + within, count);
			total += count;
			offset += count;
		}
		return total;
	}

	stduint FilesysExFAT::readfl(void* handler, Slice64 range, byte* destination) {
		error = FilesysError::Success;
		auto* file = static_cast<ExFAT_FileHandle*>(handler);
		if (!loaded || !file || file->filesystem != this || (!destination && range.length)) { Fail(FilesysError::InvalidArgument); return 0; }
		if (!RefreshHandle(*file)) return 0;
		if (file->attributes & 0x10) { Fail(FilesysError::IsDirectory); return 0; }
		const stduint length = stduint(minof(range.length, uint64(_IMMNOT)));
		return ReadStream(*file, range.address, destination, length);
	}
}
