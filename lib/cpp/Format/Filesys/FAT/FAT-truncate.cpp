// ASCII C TAB4 CRLF
// Docutitle: (Format/FileSystem) FAT Truncate
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Bit-32mode Non-Dependence
// Copyright: UNISYM, under Apache License 2.0; Dosconio Mecocoa, BSD 3-Clause License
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

#include "../../../../../inc/c/format/filesys/FAT.h"
#include "../../../../../inc/c/proctrl/x86/inst_x86_64.h"

namespace uni {

	bool FilesysFAT::truncate(void* fil_handler, stduint size) {
		error = FilesysError::Success;
		if (uint64(uint32_t(size)) != uint64(size)) { error = FilesysError::Overflow; return false; }
		FAT_FileHandle* fh = (FAT_FileHandle*)fil_handler;
		if (!fs_loaded || !fh || !storage || getFaultState() != FilesysFaultState::Healthy) { if (error == FilesysError::Success) error = FilesysError::IoError; return false; }
		bool metadata_changed = false;
		const FAT_FileHandle original = *fh;
		if (fh->is_dir) { if (error == FilesysError::Success) error = FilesysError::IoError; return false; }

		stduint bytes_per_sector = storage->Block_Size;
		uint32_t cluster_size = sectors_per_cluster * bytes_per_sector;
		if (size == fh->size) return true;
		if (size > uint64(total_clusters) * cluster_size) { error = FilesysError::NoSpace; return false; }
		const uint32_t clusters_needed = uint32_t(vaultAlign(uint64(cluster_size), uint64(size)) / cluster_size);
		FAT_TableScratch fat_table_cache = {};
		FAT_TableScratch* fat_cache = nullptr;
		FATBlockBuffer fat_owner(allow_allocate ? bytes_per_sector : 0);
		FATBlockBuffer dir_owner(fh->is_unlinked ? 0 : bytes_per_sector);
		FATBlockBuffer data_owner(allow_allocate && size > fh->size ? bytes_per_sector : 0);
		byte* data_buffer = allow_allocate ? data_owner.Data() : buffer_sector;
		if ((!fh->is_unlinked && !dir_owner) || (size > fh->size && !data_buffer)) {
			error = FilesysError::NoMemory;
			return false;
		}
		if (allow_allocate) {
			if (!fat_owner) { error = FilesysError::NoMemory; return false; }
			fat_table_cache.buffer = fat_owner.Data();
			fat_table_cache.current_sector = 0xFFFFFFFF;
			fat_cache = &fat_table_cache;
		}
		// Read the directory sector before changing any cluster allocation.
		byte* dir_buf = dir_owner.Data();
		if (!fh->is_unlinked) {
			if (fh->dir_index >= bytes_per_sector / sizeof(FAT_DirEntry)) { error = FilesysError::IoError; return false; }
			if (!ReadBlock(fh->dir_sector, dir_buf)) return false;
		}

		// Count the existing chain with a volume-sized traversal bound to reject cycles.
		uint32_t current_cluster_count = 0;
		{
			uint32_t cluster = fh->start_cluster;
			while (cluster) {
				if (!IsDataCluster(cluster) || current_cluster_count == total_clusters) { error = FilesysError::IoError; return false; }
				++current_cluster_count;
				uint32_t next;
				if (!ReadFatEntry(cluster, next, fat_cache)) { error = FilesysError::IoError; return false; }
				if (next >= 0xFFFFFFF8u) break;
				if (!IsDataCluster(next)) { error = FilesysError::IoError; return false; }
				cluster = next;
			}
		}
		if (uint64(current_cluster_count) * cluster_size < fh->size) { error = FilesysError::IoError; return false; }

		// Check free space without retaining cluster numbers; the caller serializes allocation.
		if (clusters_needed > current_cluster_count) {
			uint32_t available = 0;
			for (uint32_t cluster = 2; IsDataCluster(cluster); ++cluster) {
				uint32_t value;
				if (!ReadFatEntry(cluster, value, fat_cache)) { error = FilesysError::IoError; return false; }
				if (!value && ++available == clusters_needed - current_cluster_count) break;
			}
			if (available < clusters_needed - current_cluster_count) { error = FilesysError::NoSpace; return false; }
		}

		auto finish_truncate = [&](bool ret) -> bool {
			if (!ret && metadata_changed) MarkWriteFault();
			ret = ret && getFaultState() == FilesysFaultState::Healthy;
			if (!ret) *fh = original;
			return ret;
		};

		// Dynamically determine EOC threshold and mark based on FAT version
		uint32_t eoc_threshold = 0x0FFFFFF8;
		uint32_t eoc_mark = 0x0FFFFFFF;
		if (this->fat_type == 12) {
			eoc_threshold = 0x0FF8;
			eoc_mark = 0x0FFF;
		}
		else if (this->fat_type == 16) {
			eoc_threshold = 0xFFF8;
			eoc_mark = 0xFFFF;
		}

		auto is_eof = [&](uint32_t c) {
			return c == 0 || c >= eoc_threshold;
		};

		if (size < fh->size) {
			// Shrink/Truncate file
			if (size == 0) {
				// Free entire cluster chain
				uint32_t cluster = fh->start_cluster;
				while (cluster >= 2 && !is_eof(cluster)) {
					uint32_t next = get_fat_entry(cluster, fat_cache);
					if (next == 0xFFFFFFFFu) return finish_truncate(false);
					if (!set_fat_entry(cluster, 0, fat_cache)) return finish_truncate(false); // Mark cluster as free
					metadata_changed = true;
					cluster = next;
				}
				fh->start_cluster = 0;
				fh->current_cluster = 0;
			}
			else {
				uint32_t last = fh->start_cluster;
				for (uint32_t i = 1; i < clusters_needed; i++) {
					last = get_fat_entry(last, fat_cache);
					if (last == 0xFFFFFFFFu) return finish_truncate(false);
					if (is_eof(last)) break;
				}

				if (!is_eof(last)) {
					uint32_t to_free = get_fat_entry(last, fat_cache);
					if (to_free == 0xFFFFFFFFu) return finish_truncate(false);
					if (!set_fat_entry(last, eoc_mark, fat_cache)) return finish_truncate(false); // Mark new end of file
					metadata_changed = true;

					// Free remaining clusters
					while (to_free >= 2 && !is_eof(to_free)) {
						uint32_t next = get_fat_entry(to_free, fat_cache);
						if (next == 0xFFFFFFFFu) return finish_truncate(false);
						if (!set_fat_entry(to_free, 0, fat_cache)) return finish_truncate(false);
						metadata_changed = true;
						to_free = next;
					}
				}
			}

			fh->size = (uint32_t)size;

			// Write updated size to directory entry
			if (!fh->is_unlinked) {
				{
					FAT_DirEntry* entry = (FAT_DirEntry*)&dir_buf[fh->dir_index * 32];
					entry->file_size = fh->size;
					entry->cluster_low = (uint16_t)(fh->start_cluster & 0xFFFF);
					entry->cluster_high = (uint16_t)(fh->start_cluster >> 16);
#ifdef _FILESYS_DATETIME
					uint16_t fat_date = 0;
					uint16_t fat_time = 0;
					uint8_t fat_hundredths = 0;
					if (getFatDateTime(fat_date, fat_time, fat_hundredths))
						setFatWriteTime(*entry, fat_date, fat_time);
#endif
					if (!WriteBlock(fh->dir_sector, dir_buf)) return finish_truncate(false);
				}
			}
		}
		else {
			// Expand file

			uint32_t cluster = fh->start_cluster;

			// If empty, allocate first cluster
			if (is_eof(cluster)) {
				cluster = find_free_cluster(fat_cache);
				if (cluster == 0) return finish_truncate(false);
				if (!set_fat_entry(cluster, eoc_mark, fat_cache)) return finish_truncate(false);
				metadata_changed = true;
				fh->start_cluster = cluster;
				fh->current_cluster = cluster;
				current_cluster_count = 1;

				if (!fh->is_unlinked) {
					{
						FAT_DirEntry* entry = (FAT_DirEntry*)&dir_buf[fh->dir_index * 32];
						entry->cluster_low = (uint16_t)(cluster & 0xFFFF);
						entry->cluster_high = (uint16_t)(cluster >> 16);
						if (!WriteBlock(fh->dir_sector, dir_buf)) return finish_truncate(false);
					}
				}
			}

			if (clusters_needed > current_cluster_count) {
				// Find last cluster
				uint32_t last = fh->start_cluster;
				while (true) {
					uint32_t next = get_fat_entry(last, fat_cache);
					if (next == 0xFFFFFFFFu) return finish_truncate(false);
					if (is_eof(next)) break;
					last = next;
				}

				// Allocate more clusters
				for (uint32_t i = current_cluster_count; i < clusters_needed; i++) {
					uint32_t next = find_free_cluster(fat_cache);
					if (next == 0) return finish_truncate(false); // Disk full
					if (!set_fat_entry(last, next, fat_cache)) return finish_truncate(false);
					metadata_changed = true;
					if (!set_fat_entry(next, eoc_mark, fat_cache)) return finish_truncate(false);
					metadata_changed = true;
					last = next;
				}
			}

			// POSIX ftruncate: initialize the extension before publishing its new size.
			cluster = fh->start_cluster;
			for (uint32_t i = 0; i < original.size / cluster_size; ++i) {
				uint32_t next;
				if (!ReadFatEntry(cluster, next, fat_cache) || !IsDataCluster(next)) {
					error = FilesysError::IoError;
					return finish_truncate(false);
				}
				cluster = next;
			}
			stduint position = original.size;
			while (position < size) {
				if (!IsDataCluster(cluster)) { error = FilesysError::IoError; return finish_truncate(false); }
				const stduint sector = getSector_foCluster(cluster) + (position % cluster_size) / bytes_per_sector;
				const stduint offset = position % bytes_per_sector;
				const stduint amount = minof(bytes_per_sector - offset, size - position);
				if ((offset || amount != bytes_per_sector) && !ReadBlock(sector, data_buffer))
					return finish_truncate(false);
				MemSet(data_buffer + offset, 0, amount);
				if (!WriteBlock(sector, data_buffer)) return finish_truncate(false);
				position += amount;
				if (position < size && !(position % cluster_size)) {
					uint32_t next;
					if (!ReadFatEntry(cluster, next, fat_cache) || !IsDataCluster(next)) {
						error = FilesysError::IoError;
						return finish_truncate(false);
					}
					cluster = next;
				}
			}

			fh->size = (uint32_t)size;

			if (!fh->is_unlinked) {
				{
					FAT_DirEntry* entry = (FAT_DirEntry*)&dir_buf[fh->dir_index * 32];
					entry->file_size = fh->size;
#ifdef _FILESYS_DATETIME
					uint16_t fat_date = 0;
					uint16_t fat_time = 0;
					uint8_t fat_hundredths = 0;
					if (getFatDateTime(fat_date, fat_time, fat_hundredths))
						setFatWriteTime(*entry, fat_date, fat_time);
#endif
					if (!WriteBlock(fh->dir_sector, dir_buf)) return finish_truncate(false);
				}
			}
		}

		return finish_truncate(true);
	}

}
