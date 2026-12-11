// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Create
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"
#include "../../../../../inc/c/API-POSIX/fcntl.h"

#if _FILESYS_EXFAT_WRITE
namespace uni {

	bool FilesysExFAT::create(rostr fullpath, stduint flags, FilesysCreateParameter& parameter) {
		error = FilesysError::Success;
		if (!CheckWritable()) return false;
		if (parameter.linkdest) return Fail(FilesysError::Unsupported);
		FilesysPathParts path;
		if (!SplitParentAndName(fullpath, path) || path.trailing_separator) return Fail(FilesysError::InvalidArgument);
		auto* input_parent = reinterpret_cast<ExFAT_FileHandle*>(parameter.handler.get());
		if (input_parent && input_parent->filesystem != this) return Fail(FilesysError::InvalidArgument);
		auto parent = make_unique<ExFAT_FileHandle>(input_parent ? *input_parent : root);
		auto existing = make_unique<ExFAT_FileHandle>();
		auto created = make_shared<ExFAT_FileHandle>();
		DirectoryWork work;
		if (!parent || !existing || !created || !work.Initialize()) return Fail(FilesysError::NoMemory);
		if (path.parent.length) {
			if (input_parent && !path.absolute) return Fail(FilesysError::InvalidArgument);
			auto pathname = make_unique<char[]>(path.parent.length + 1);
			if (!pathname) return Fail(FilesysError::NoMemory);
			MemCopyN(pathname.get(), path.parent.data, path.parent.length);
			pathname[path.parent.length] = 0;
			FilesysSearchArgs args = { parent.get(), nullptr, nullptr, nullptr };
			if (!search(pathname.get(), &args)) return false;
		}
		if (!RefreshHandle(*parent)) return false;
		if (parent->retained_id) return Fail(FilesysError::NotFound);
		if (!(parent->attributes & 0x10)) return Fail(FilesysError::NotDirectory);
		if (FindFile(*parent, path.name.data, path.name.length, *existing, work)) return Fail(FilesysError::AlreadyExists);
		if (error != FilesysError::NotFound) return false;
		error = FilesysError::Success;
		stduint count = 0;
		if (!DecodeName(path.name.data, path.name.length, work.name.get(), count) ||
			!EncodeName(work.name.get(), count, work.text.get())) return Fail(FilesysError::InvalidArgument);
		const stduint entries = 2 + (count + 14) / 15;
		Mutation transaction(*this);
		if (!transaction.IsReady()) return false;
		uint64 offset = 0;
		bool terminal = false;
		if (!FindEntrySpace(*parent, entries, offset, terminal)) return false;
		created->filesystem = this;
		created->attributes = flags & O_DIRECTORY ? 0x10 : 0x20;
		created->flags = 1;
		created->directory_cluster = parent->first_cluster;
		created->directory_size = parent->size;
		created->directory_flags = parent->flags;
		created->entry_offset = offset;
		if (flags & O_DIRECTORY) {
			if (!EnsureCapacity(*created, ClusterBytes()) || !ZeroCluster(created->first_cluster)) return false;
			created->size = created->valid_size = created->allocated_bytes;
		}
		// exFAT stores DOS attributes; Unix ownership and modes continue to use mount policy.
		(void)parameter.attributes;
		UpdateNativeTime(*created, true);
		UpdateNativeTime(*parent);
		if (!transaction.StageAllocation() || !UpdateEntrySet(*parent, work)) return false;
		if (!DecodeName(path.name.data, path.name.length, work.name.get(), count)) return Fail(FilesysError::InvalidArgument);
		byte* data = work.entries.get();
		MemSet(data, 0, entries * 32);
		data[0] = 0x85;
		data[1] = byte(entries - 1);
		Write16(data + 4, created->attributes);
		Write32(data + 8, created->created);
		Write32(data + 12, created->modified);
		Write32(data + 16, created->accessed);
		data[20] = created->created_increment;
		data[21] = created->modified_increment;
		data[22] = created->created_offset;
		data[23] = created->modified_offset;
		data[24] = created->accessed_offset;
		data[32] = 0xC0;
		data[33] = created->flags;
		data[35] = byte(count);
		uint16 hash = 0;
		for (stduint i = 0; i < count; ++i) {
			const uint16 value = upcase[work.name[i]];
			hash = uint16((hash >> 1 | hash << 15) + (value & 0xFF));
			hash = uint16((hash >> 1 | hash << 15) + (value >> 8));
			const stduint entry = 2 + i / 15;
			data[entry * 32] = 0xC1;
			Write16(data + entry * 32 + 2 + (i % 15) * 2, work.name[i]);
		}
		Write16(data + 36, hash);
		Write64(data + 40, created->valid_size);
		Write32(data + 52, created->first_cluster);
		Write64(data + 56, created->size);
		const uint64 end = offset + entries * 32;
		if (terminal && end < parent->size) {
			byte marker[32] = {};
			if (!WriteDirectoryBytes(*parent, end, marker, sizeof(marker))) return false;
		}
		if (!StoreEntrySet(*parent, offset, work) || !transaction.Finish(true)) return false;
		created->generation = parent->generation = generation;
		if (input_parent && !path.parent.length) *input_parent = *parent;
		if (parent->is_root) root = *parent;
		parameter.handler = SharedPtr<byte>(created, reinterpret_cast<byte*>(created.get()));
		return true;
	}
}
#endif
