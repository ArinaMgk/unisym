// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#ifndef _INCPP_FILESYS_EXFAT
#define _INCPP_FILESYS_EXFAT

#ifndef _FILESYS_EXFAT_WRITE
#define _FILESYS_EXFAT_WRITE 1
#endif

#include "../../../cpp/System/Filesys.hpp"

namespace uni {

	struct ExFAT_LoadOptions {
		bool writable = _FILESYS_EXFAT_WRITE != 0;
		sint32 utc_offset_minutes = 0;
	};

	class FilesysExFAT;
	struct ExFAT_FileHandle {
		const FilesysExFAT* filesystem = nullptr;
		uint64 size = 0, valid_size = 0, allocated_bytes = 0;
		uint64 directory_size = 0; // Parent allocation prefix containing this entry set.
		uint64 generation = 0; // Backend metadata version of this handle snapshot.
		uint64 retained_id = 0; // Backend retention record after namespace removal.
		byte directory_flags = 0;
		uint64 entry_offset = 0; // Byte offset in the parent directory, retained as part of the object identity.
		uint32 first_cluster = 0, directory_cluster = 0;
		uint32 created = 0, modified = 0, accessed = 0;
		uint16 attributes = 0;
		byte flags = 0, created_increment = 0, modified_increment = 0; // Stream flags and native 10ms timestamp increments.
		byte created_offset = 0, modified_offset = 0, accessed_offset = 0;
		mutable uint32 cached_cluster = 0;
		mutable uint64 cached_index = 0;
		bool is_root = false, reclaimed = false;
	};

	class FilesysExFAT : public FilesysTrait {
		struct BootInfo {
			uint64 partition_offset = 0, volume_length = 0;
			uint32 fat_offset = 0, fat_length = 0, heap_offset = 0;
			uint32 cluster_count = 0, root_cluster = 0, serial = 0;
			uint16 revision = 0, flags = 0;
			byte sector_shift = 0, cluster_shift = 0, fat_count = 0, percent_in_use = 0;
		};
		BootInfo boot;
		ExFAT_FileHandle root, bitmap, upcase_file;
		UniquePtr<byte[]> sector_buffer, fat_buffer;
		UniquePtr<uint16[]> upcase;
		uint64 sector_cached = UINT64_MAX, fat_cached = UINT64_MAX;
		bool loaded = false, bitmap_ready = false, write_enabled = false;
		sint32 utc_offset_minutes = 0;
		uint64 generation = 1;
		uint32 allocation_hint = 2;
		struct DirectoryWork {
			UniquePtr<byte[]> entries;
			UniquePtr<uint16[]> name;
			UniquePtr<char[]> text;
			bool Initialize();
		};
		bool ReadBootRegion(stduint first_sector, byte* buffer, BootInfo& result, bool& matched);
		bool RejectBoot(stduint first_sector, rostr reason, FilesysError failure);
		static bool SameGeometry(const BootInfo& left, const BootInfo& right);
		static uint16 Read16(const byte* source);
		static uint32 Read32(const byte* source);
		static uint64 Read64(const byte* source);
		uint64 ClusterBytes() const { return uint64(storage->Block_Size) << boot.cluster_shift; }
		bool Fail(FilesysError failure = FilesysError::IoError) { error = failure; return false; }
		void InvalidateBuffers() { sector_cached = fat_cached = UINT64_MAX; }
		bool ReadSector(uint64 sector, byte* destination);
		bool LocateSector(const ExFAT_FileHandle& file, uint64 offset, uint64& sector);
		bool ReadAllocation(uint32 cluster, bool& allocated);
		void MakeParent(const ExFAT_FileHandle& file, ExFAT_FileHandle& parent) const;
		bool RefreshHandle(ExFAT_FileHandle& file);
		bool NextCluster(uint32 cluster, uint32& next);
		bool CountChain(uint32 first, uint64& count);
		bool IsAllocated(uint32 cluster);
		bool ValidateStream(ExFAT_FileHandle& file);
		bool MapCluster(const ExFAT_FileHandle& file, uint64 index, uint32& cluster);
		stduint ReadStream(const ExFAT_FileHandle& file, uint64 offset, byte* destination, stduint length);
		bool LoadSystemFiles();
		bool LoadUpcase(uint32 checksum);
		bool ReadEntry(const ExFAT_FileHandle& directory, uint64 offset, byte* entry);
		int NextFile(const ExFAT_FileHandle& directory, uint64& offset, ExFAT_FileHandle& file, DirectoryWork& work);
		bool FindFile(const ExFAT_FileHandle& directory, rostr name, stduint length, ExFAT_FileHandle& file, DirectoryWork& work);
		bool ParseFile(const ExFAT_FileHandle& directory, uint64 offset, ExFAT_FileHandle& file, DirectoryWork& work);
		static bool DecodeName(rostr source, stduint length, uint16* result, stduint& count);
		static bool EncodeName(const uint16* source, stduint count, char* result);
		static bool ValidNameCharacter(uint32 value);
#ifdef _FILESYS_DATETIME
		static bool ReadTime(uint32 value, byte increment, byte utc, sint32 fallback, datime_t& date, FilesysTimestamp& timestamp);
#endif

#if _FILESYS_EXFAT_WRITE
		struct Allocation {
			uint64 bytes = 0;
			uint32 first_cluster = 0;
			byte flags = 0;
		};
		struct RetainedFile {
			uint64 id = 0;
			bool active = false; // Set only after namespace removal commits.
			Vector<Allocation> extra; // Benign metadata allocations; the mutable main stream stays in its handle.
		};
		Vector<SharedPtr<RetainedFile>> retained_files;
		uint64 next_retained_id = 1;
		bool dirty_owned = false; // This backend set VolumeDirty while starting from a clean volume.
		class Mutation {
			struct BitmapChange {
				uint64 sector = 0;
				UniquePtr<byte[]> image;
			};
			FilesysExFAT& fs;
			UniquePtr<BlockChangeSet> changes;
			Vector<SharedPtr<BitmapChange>> bitmaps;
			bool active = false, allocations_staged = false;
			RetainedFile* retained = nullptr; // Borrowed from the caller and retention registry until Finish().
			bool release_retained = false;
		public:
			explicit Mutation(FilesysExFAT& filesystem);
			~Mutation();
			Mutation(const Mutation&) = delete;
			Mutation& operator=(const Mutation&) = delete;
			bool IsReady() const { return active; }
			bool Read(uint64 sector, byte* destination);
			bool Edit(uint64 sector, byte*& image);
			bool SetAllocation(uint32 cluster, bool allocated);
			bool StageAllocation();
			bool DiscardAllocation();
			void RetainOnCommit(const SharedPtr<RetainedFile>& record) { retained = record.get(); release_retained = false; }
			void ReleaseOnCommit(const SharedPtr<RetainedFile>& record) { retained = record.get(); release_retained = true; }
			bool NextPhase();
			bool Finish(bool prepared);
		};
		Mutation* mutation = nullptr;
		static void Write16(byte* destination, uint16 value);
		static void Write32(byte* destination, uint32 value);
		static void Write64(byte* destination, uint64 value);
		static uint16 EntryChecksum(const byte* entries, stduint length);
		SharedPtr<RetainedFile> FindRetained(uint64 id);
		bool HasRetainedFiles();
		void DropRetained(uint64 id);
		bool AddAllocation(RetainedFile& record, const byte* entry, bool primary);
		bool CollectRetained(const ExFAT_FileHandle& file, RetainedFile& record, DirectoryWork& work);
		bool ReleaseAllocation(const Allocation& allocation, uint64 keep = 0, uint32* tail = nullptr);
		bool CheckSystemAllocation();
		bool FindRenameParent(const FilesysPathComponent& path, ExFAT_FileHandle& parent, const ExFAT_FileHandle* source, DirectoryWork& work);
		bool BuildRenamedEntrySet(const DirectoryWork& original, rostr name, stduint length, DirectoryWork& result);
		bool ReadEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work);
		bool DeactivateEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work);
		bool DeleteEntry(rostr pathname, ExFAT_FileHandle* retained, bool allow_file, bool allow_directory);
		bool CheckWritable();
		bool SetVolumeDirty(bool dirty);
		bool SetFatEntry(uint32 cluster, uint32 value);
		bool AllocateCluster(uint32 preferred, uint32& cluster);
		bool EnsureCapacity(ExFAT_FileHandle& file, uint64 size);
		bool ZeroCluster(uint32 cluster);
		bool ZeroUninitialized(const ExFAT_FileHandle& file, uint64 begin, uint64 end);
		bool WriteDirectoryBytes(const ExFAT_FileHandle& directory, uint64 offset, const byte* source, stduint length);
		bool StoreEntrySet(const ExFAT_FileHandle& directory, uint64 offset, DirectoryWork& work);
		bool UpdateEntrySet(const ExFAT_FileHandle& file, DirectoryWork& work);
		bool FindEntrySpace(ExFAT_FileHandle& directory, stduint entries, uint64& offset, bool& terminal);
		void UpdateNativeTime(ExFAT_FileHandle& file, bool creation = false);
#ifdef _FILESYS_DATETIME
		static bool EncodeTime(const FilesysTimestamp& timestamp, sint32 offset, uint32& value, byte& increment, byte& utc);
		bool WriteTimes(ExFAT_FileHandle& file, FilesysMetadataRequest& request);
#endif
#endif

	public:
		explicit FilesysExFAT(StorageTrait& source) { storage = &source; }
		// Microsoft exFAT specification: https://learn.microsoft.com/windows/win32/fileio/exfat-specification.
		virtual bool loadfs(void* moreinfo = nullptr) override;
		virtual bool makefs(rostr, void* = nullptr) override { return Fail(write_enabled ? FilesysError::Unsupported : FilesysError::ReadOnly); }
#if _FILESYS_EXFAT_WRITE
		virtual bool create(rostr fullpath, stduint flags, FilesysCreateParameter& parameter) override;
#else
		virtual bool create(rostr, stduint, FilesysCreateParameter&) override { return Fail(FilesysError::ReadOnly); }
#endif
#if _FILESYS_EXFAT_WRITE
		virtual bool remove(rostr pathname) override;
#else
		virtual bool remove(rostr) override { return Fail(FilesysError::ReadOnly); }
#endif
		virtual void* search(rostr fullpath, FilesysSearchArgs* args) override;
		virtual bool proper(void* handler, stduint cmd, const void* moreinfo = nullptr) override;
		virtual bool permit(void* handler, FilesysPermissionResult& result, bool set_or_get = false) override;
		virtual bool enumer(void* handler, _tocall_ft callback, FilesysEnumState* state = nullptr) override;
		virtual stduint readfl(void* handler, Slice64 range, byte* destination) override;
#if _FILESYS_EXFAT_WRITE
		virtual stduint writfl(void* handler, Slice64 range, const byte* source) override;
		virtual bool truncate(void* handler, uint64 size) override;
#else
		virtual stduint writfl(void*, Slice64, const byte*) override { error = FilesysError::ReadOnly; return 0; }
		virtual bool truncate(void*, uint64) override { return Fail(FilesysError::ReadOnly); }
#endif
#if _FILESYS_EXFAT_WRITE
		virtual bool rename(rostr source, rostr destination, FilesysRenameParameter& parameter) override;
		virtual bool unlink(rostr pathname, void* handler) override;
		virtual FilesysDirectoryRemoveResult rmdir(rostr pathname, void* handler) override;
		virtual bool reclaim(void* handler) override;
#else
		virtual bool rename(rostr, rostr, FilesysRenameParameter&) override { return Fail(FilesysError::ReadOnly); }
		virtual bool unlink(rostr, void*) override { return Fail(FilesysError::ReadOnly); }
		virtual FilesysDirectoryRemoveResult rmdir(rostr, void*) override { error = FilesysError::ReadOnly; return FilesysDirectoryRemoveResult::IoError; }
		virtual bool reclaim(void*) override { return Fail(FilesysError::ReadOnly); }
#endif
	};
}

#endif
