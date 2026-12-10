// ASCII C/C++ TAB4 CRLF
// Docutitle: (Format: File-System) File Allocation Table
// Codifiers: @dosconio: 20240426 ~ <Last-check> 
// Attribute: <ArnCovenant> Any-Architect <Environment> <Reference/Dependence>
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

#ifndef _INC_FAT
#define _INC_FAT

// FAT12 FAT16 FAT32 exFAT

#include "../../../cpp/trait/StorageTrait.hpp"
#include "../../../cpp/trait/FilesysTrait.hpp"
#include "../../../cpp/endian"

// file:///E:/book/STANDARD/FAT32.pdf

// 40 bytes
#define FAT_BootSectorHead \
	uint8_t  jmpBoot[3]; \
	char     OEM[8]; \
	LitEndian<uint16_t, true> bytes_per_sector; \
	uint8_t  sectors_per_cluster; \
	uint16_t reserved_sectors; \
	uint8_t  fat_count; \
	LitEndian<uint16_t, true> root_entries; \
	LitEndian<uint16_t, true> total_sectors_16; \
	uint8_t  media_type; \
	uint16_t sectors_per_fat_16; \
	uint16_t sectors_per_track; \
	uint16_t head_count; \
	uint32_t hidden_sectors; \
	uint32_t total_sectors_32

#define FAT_BootSectorTail \
	uint8_t  drive_number; \
	uint8_t  reserved1; \
	uint8_t  boot_signature; \
	LitEndian<uint32_t, true> volume_id; \
	char     volume_label[11]; \
	char     fs_type[8]

_PACKED(struct) FAT_BootSector12 { // for FAT12/16
	FAT_BootSectorHead;
	FAT_BootSectorTail;
};
_PACKED(struct) FAT_BootSector32 {
	FAT_BootSectorHead;
	uint32_t sectors_per_fat_32;
	uint16_t flags;
	uint16_t fat_version;
	uint32_t root_cluster;
	uint16_t fs_info_sector;
	uint16_t backup_boot_sector;
	uint8_t  reserved[12];
	FAT_BootSectorTail;
	// uint8_t  boot_code[420];
	// uint16_t boot_signature_55aa;
};

_PACKED(union) FAT_Attributes {
	_PACKED(struct) {
		byte read_only    : 1;
		byte hidden       : 1;
		byte system_file  : 1;
		byte volume_id    : 1;
		byte directory    : 1;
		byte archive      : 1;
		byte reserved1    : 1;
		byte reserved2    : 1;
	};
	byte attr;
	#ifdef _INC_CPP
	bool isLongName() const { return attr == 0x0F; }
	#endif
};

_PACKED(struct) FAT_DirEntry {
	// name
	// - 0x00: available entry and no following entries
	// - 0xE5: available entry but has following entries
	// - 0x05: the first char is actually 0xE5, this may be used in Japanese Shift-JIS encoding
	char     name[8];
	char     ext[3];
	FAT_Attributes attribute;
	uint8_t  nt_reserved;
	uint8_t  create_time_tenth;
	uint16_t create_time;
	uint16_t create_date;
	uint16_t access_date;
	uint16_t cluster_high;
	uint16_t write_time;
	uint16_t write_date;
	uint16_t cluster_low;
	uint32_t file_size;
	#ifdef _INC_CPP
	uint32 getFirstClusterNumber() const { return ((uint32)cluster_high << 16) | cluster_low; }
	#endif
};

_PACKED(struct) FAT_LongDirEntry {
	uint8_t  order;
	LitEndian<uint16_t, true> name1[5];
	uint8_t  attr;
	uint8_t  type;
	uint8_t  checksum;
	LitEndian<uint16_t, true> name2[6];
	uint16_t cluster;
	LitEndian<uint16_t, true> name3[2];
};


#ifdef _INC_CPP

#include "../../../cpp/ISO_IEC_STD/memory"

namespace uni {

	class BlockChangeSet;

	struct FAT_FileHandle {
		uint32_t start_cluster;
		uint32_t current_cluster;
		uint32_t current_offset;
		uint32_t size;
		bool     is_dir;
		bool     is_unlinked;
		uint32_t dir_sector;
		uint32_t dir_index;
	};

	struct FAT_DirInfo {
		char     name[256];
		uint32_t size;
		uint32_t attr;
		uint32_t create_time;
		uint32_t access_time;
		uint32_t modify_time;
		uint32_t start_cluster;
	};

	struct FAT_TableScratch {
		byte*    buffer;
		uint32_t current_sector;
	};

	class FATBlockBuffer {
		byte* data;
	public:
		explicit FATBlockBuffer(stduint size = 0)
			: data(size ? static_cast<byte*>(::operator new[](size, std::align_val_t(32))) : nullptr) {}
		~FATBlockBuffer() { ::operator delete[](data, std::align_val_t(32)); }
		FATBlockBuffer(const FATBlockBuffer&) = delete;
		FATBlockBuffer& operator=(const FATBlockBuffer&) = delete;
		byte* Data() { return data; }
		const byte* Data() const { return data; }
		explicit operator bool() const { return data != nullptr; }
	};

	enum class FilesysFAT_Error {
		InputNullptr,
		_TODO
	};

	// ----

	class FilesysFAT : public FilesysTrait
	{
	public:
		uint32_t fat_type;  // 12, 16, 32
		// FAT_BootSector bs;
		uint32_t total_sectors;
		uint32_t sectors_per_fat;
		uint32_t root_dir_sectors;
		uint32_t first_data_sector;
		uint32_t first_fat_sector;
		uint32_t data_sectors;
		uint32_t fat_count; // FIX: Added fat_count required for writing
		bool     fs_loaded = false;
		//
		uint32_t root_cluster;
		uint32_t sectors_per_cluster;
		byte* buffer_sector;
		uint32_t current_sector = 0xFFFFFFFF;
		// std::map<void*, FAT_FileHandle> open_files;
		uint32_t next_handle_id = 1;
		uint32_t total_clusters;// = data_sectors / sectors_per_cluster
		byte* buffer_fatable;
		bool allow_allocate = false;
	public:
		FilesysFAT(uint32_t fatype, StorageTrait& s, byte* buffer, byte* fat_buffer)
			: fat_type(fatype), buffer_sector(buffer), buffer_fatable(fat_buffer)
		{
			storage = &s;
			allow_allocate = false;
		}

		//{unchk}
		// [moreinfo]
		// - 0x00 stduint cluster_sz
		virtual bool makefs(rostr vol_label, void* moreinfo = 0) override;

		// []
		// - sectors_per_fat_32 may be 0
		// - root_dir_sectors may be 0
		virtual bool loadfs(void* moreinfo = 0) override;

		//{unchk}
		// create file/folder. usize{isfolder}
		virtual bool create(rostr fullpath, stduint flags, FilesysCreateParameter& parameter) override;

		//{unchk}
		// remove file/folder
		virtual bool remove(rostr pathname) override;

		// return the handler of the path/file (nullptr for failure) , `moreinfo` will get the proper
		virtual void* search(rostr fullpath, FilesysSearchArgs* args) override;

		virtual bool proper(void* handler, stduint cmd, const void* moreinfo = 0) override;// set proper
		virtual bool permit(void* handler, FilesysPermissionResult& result, bool set_or_get = false) override;

		virtual bool enumer(void* dir_handler, _tocall_ft _fn, FilesysEnumState* state = nullptr) override;

		virtual stduint readfl(void* fil_handler, Slice64 file_slice, byte*) override;// read file

		virtual stduint writfl(void* fil_handler, Slice64 file_slice, const byte*) override;// write file
		//
		virtual rostr nextlink(rostr fullpath) override { return NULL; }// if a hard/soft link

		virtual bool truncate(void* fil_handler, uint64 size) override;

		virtual bool rename(rostr src_path, rostr dst_path, FilesysRenameParameter& parameter) override;
		virtual bool unlink(rostr pathname, void* fil_handler) override;
		virtual bool reclaim(void* fil_handler) override;
		virtual FilesysDirectoryRemoveResult rmdir(rostr pathname, void* handler) override;

	private:
		BlockChangeSet* mutation = nullptr;
		// A scope owns or borrows preparation state; destruction only discards staged changes.
		class Mutation {
			FilesysFAT& fs;
			UniquePtr<BlockChangeSet> changes;
			bool active = false;
			bool owner = false;
		public:
			explicit Mutation(FilesysFAT& filesystem);
			~Mutation();
			Mutation(const Mutation&) = delete;
			Mutation& operator=(const Mutation&) = delete;
			bool isReady() const { return active; }
			// Only the owning scope commits; borrowed scopes leave publication to their caller.
			bool Finish(bool success);
		};
		// All format helpers observe the same staged blocks while their caller serializes the filesystem.
		bool ReadBlock(stduint block, void* destination);
		bool WriteBlock(stduint block, const void* source);
		// Checked FAT access is required before destructive directory and cluster operations.
		bool ReadFatEntry(uint32_t cluster, uint32_t& value, FAT_TableScratch* cache);
		bool IsDataCluster(uint32_t cluster) const;
		// Optional scratch buffers let rmdir reuse its existing operation workspace.
		FilesysDirectoryState CheckDirectoryContents(void* handler, byte* sector = nullptr, FAT_TableScratch* fat_cache = nullptr);

	public:
		uint32_t getSector_foCluster(uint32_t cluster) {
			if (cluster < 2) return 0;
			return ((cluster - 2) * self.sectors_per_cluster) + self.first_data_sector;
		}
	public:
		uint32_t get_fat_entry(uint32_t cluster, FAT_TableScratch* fat_cache = nullptr);

		// FIX: Remove inline _TODO to allow proper definition
		bool set_fat_entry(uint32_t cluster, uint32_t value, FAT_TableScratch* fat_cache = nullptr);

		stduint find_free_cluster(FAT_TableScratch* fat_cache = nullptr) {
			for (uint32_t i = 2; i < total_clusters + 2; i++) {
				uint32_t value = 0;
				if (!ReadFatEntry(i, value, fat_cache)) { error = FilesysError::IoError; return 0; }
				if (value == 0) return i;
			}
			error = FilesysError::NoSpace;
			return 0; // The partition is full.
		}
	protected:
#ifdef _FILESYS_DATETIME
		bool getFatDateTime(uint16_t& date, uint16_t& time, uint8_t& hundredths) const;
		static void setFatCreationTime(FAT_DirEntry& entry, uint16_t date, uint16_t time, uint8_t hundredths);
		static void setFatWriteTime(FAT_DirEntry& entry, uint16_t date, uint16_t time);
#endif
		// Walk a cluster directory looking for `target_name`; report preceding LFN positions/count and distinguish absence from scan failure through lookup_complete.
		bool find_entry_in_dir(uint32_t dir_cluster, const char* target_name, FAT_DirEntry* out_entry, uint32_t* out_sector, uint32_t* out_index, byte* sector_buffer = nullptr, FAT_TableScratch* fat_cache = nullptr, uint32_t* out_lfn_sector = nullptr, uint32_t* out_lfn_index = nullptr, stduint* out_lfn_count = nullptr, bool* lookup_complete = nullptr);

		// Long file name write support
		bool build_lfn_entries(const char* name, const FAT_DirEntry& short_entry, byte* out_entries, stduint capacity, stduint& out_count);
		bool build_short_entry(const char* name, uint32_t dir_cluster, byte* sector_buffer, FAT_TableScratch* fat_cache, FAT_DirEntry& out_entry, bool& out_needs_lfn);
		bool short_name_exists(uint32_t dir_cluster, const FAT_DirEntry& candidate, byte* sector_buffer, FAT_TableScratch* fat_cache);
		uint32_t dir_next_sector(uint32_t dir_cluster, uint32_t sector, FAT_TableScratch* fat_cache);
		bool dir_grow_chain(uint32_t dir_cluster, FAT_TableScratch* fat_cache);
		bool alloc_dir_run(uint32_t dir_cluster, stduint count, uint32_t& out_sector, uint32_t& out_index, byte* sector_buffer, FAT_TableScratch* fat_cache);
		bool write_dir_run(uint32_t dir_cluster, uint32_t start_sector, uint32_t start_index, const byte* entries, stduint count);
		bool erase_dir_run(uint32_t dir_cluster, uint32_t start_sector, uint32_t start_index, stduint count);
	};


	

}

#endif

#endif
