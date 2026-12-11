// ASCII C++11 TAB4 LF
// Docutitle: [Format/FileSystem] exFAT Rename and Move
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Non-Dependence

#include "../../../../../inc/c/format/filesys/exFAT.hpp"

#if _FILESYS_EXFAT_WRITE
namespace uni {

	static bool SameRenameEntry(const ExFAT_FileHandle& left, const ExFAT_FileHandle& right) {
		return left.filesystem == right.filesystem && left.is_root == right.is_root &&
			left.directory_cluster == right.directory_cluster && left.entry_offset == right.entry_offset;
	}

	bool FilesysExFAT::FindRenameParent(const FilesysPathComponent& path, ExFAT_FileHandle& parent,
		const ExFAT_FileHandle* source, DirectoryWork& work) {
		auto text = make_unique<char[]>(path.length + 1);
		auto child = make_unique<ExFAT_FileHandle>();
		if (!text || !child) return Fail(FilesysError::NoMemory);
		MemCopyN(text.get(), path.data, path.length);
		text[path.length] = 0;
		parent = root;
		if (!RefreshHandle(parent)) return false;
		Vector<SharedPtr<ExFAT_FileHandle>> ancestors;
		stduint depth = 0;
		rostr cursor = text.get();
		FilesysPathComponent component;
		while (NextPathComponent(cursor, component)) {
			if (!(parent.attributes & 0x10)) return Fail(FilesysError::NotDirectory);
			if (component.length == 1 && component.data[0] == '.') continue;
			if (component.length == 2 && component.data[0] == '.' && component.data[1] == '.') {
				if (depth) parent = *ancestors[--depth];
				continue;
			}
			if (!FindFile(parent, component.data, component.length, *child, work)) return false;
			if (depth < ancestors.Count()) *ancestors[depth] = parent;
			else {
				auto ancestor = make_shared<ExFAT_FileHandle>(parent);
				if (!ancestor || !ancestors.Append(ancestor)) return Fail(FilesysError::NoMemory);
			}
			++depth;
			parent = *child;
		}
		if (!(parent.attributes & 0x10)) return Fail(FilesysError::NotDirectory);
		if (source && (source->attributes & 0x10)) {
			if (SameRenameEntry(parent, *source)) return Fail(FilesysError::InvalidArgument);
			for (stduint i = 0; i < depth; ++i)
				if (SameRenameEntry(*ancestors[i], *source)) return Fail(FilesysError::InvalidArgument);
		}
		return true;
	}

	// Microsoft exFAT specification sections 7.7 and 8.2: replace names, preserving benign extensions verbatim.
	bool FilesysExFAT::BuildRenamedEntrySet(const DirectoryWork& original, rostr name, stduint length, DirectoryWork& result) {
		const byte* source = original.entries.get();
		if (source[0] != 0x85 || source[1] < 2 || source[32] != 0xC0 || !source[35]) return Fail();
		const stduint old_names = (stduint(source[35]) + 14) / 15;
		const stduint old_count = stduint(source[1]) + 1;
		if (2 + old_names > old_count) return Fail();
		for (stduint i = 2; i < 2 + old_names; ++i)
			if (source[i * 32] != 0xC1 || (source[i * 32 + 1] & 3)) return Fail();
		for (stduint i = 2 + old_names; i < old_count; ++i)
			if ((source[i * 32] & 0xE0) != 0xE0) return Fail(FilesysError::Unsupported);
		stduint count = 0;
		if (!DecodeName(name, length, result.name.get(), count)) return Fail(FilesysError::InvalidArgument);
		const stduint names = (count + 14) / 15;
		const stduint extra = old_count - 2 - old_names;
		const stduint entries = 2 + names + extra;
		if (entries > 256) return Fail(FilesysError::Overflow);
		byte* destination = result.entries.get();
		MemSet(destination, 0, entries * 32);
		MemCopyN(destination, source, 64);
		destination[1] = byte(entries - 1);
		destination[35] = byte(count);
		uint16 hash = 0;
		for (stduint i = 0; i < count; ++i) {
			const uint16 value = upcase[result.name[i]];
			hash = uint16((hash >> 1 | hash << 15) + (value & 0xFF));
			hash = uint16((hash >> 1 | hash << 15) + (value >> 8));
			const stduint entry = 2 + i / 15;
			destination[entry * 32] = 0xC1;
			Write16(destination + entry * 32 + 2 + (i % 15) * 2, result.name[i]);
		}
		Write16(destination + 36, hash);
		MemCopyN(destination + (2 + names) * 32, source + (2 + old_names) * 32, extra * 32);
		return true;
	}

	bool FilesysExFAT::rename(rostr source_path, rostr destination_path, FilesysRenameParameter& parameter) {
		error = FilesysError::Success;
		if (!CheckWritable()) return false;
		auto* source = static_cast<ExFAT_FileHandle*>(parameter.handler);
		auto* target = static_cast<ExFAT_FileHandle*>(parameter.replaced_handler);
		auto valid_handle = [&](const ExFAT_FileHandle* file) {
			return file && file->filesystem == this && !file->is_root && !file->retained_id && !file->reclaimed;
		};
		if (!valid_handle(source) || (target && !valid_handle(target))) return Fail(FilesysError::InvalidArgument);
		FilesysPathParts source_parts, destination_parts;
		if (!SplitParentAndName(source_path, source_parts) || !SplitParentAndName(destination_path, destination_parts))
			return Fail(FilesysError::InvalidArgument);
		auto dot_name = [](const FilesysPathComponent& name) {
			return name.data[0] == '.' && (name.length == 1 || (name.length == 2 && name.data[1] == '.'));
		};
		if (dot_name(source_parts.name) || dot_name(destination_parts.name)) return Fail(FilesysError::InvalidArgument);
		struct RenameWork {
			ExFAT_FileHandle source_parent, destination_parent, source, target, expected;
			DirectoryWork original, renamed, scratch;
			RetainedFile source_extra;
		};
		auto work = make_unique<RenameWork>();
		if (!work || !work->original.Initialize() || !work->renamed.Initialize() || !work->scratch.Initialize())
			return Fail(FilesysError::NoMemory);
		if (!FindRenameParent(source_parts.parent, work->source_parent, nullptr, work->scratch) ||
			!FindFile(work->source_parent, source_parts.name.data, source_parts.name.length, work->source, work->scratch)) return false;
		work->expected = *source;
		if (!RefreshHandle(work->expected) || !SameRenameEntry(work->expected, work->source)) return Fail(error == FilesysError::Success ? FilesysError::InvalidArgument : error);
		if (source_parts.trailing_separator && !(work->source.attributes & 0x10)) return Fail(FilesysError::NotDirectory);
		if (!FindRenameParent(destination_parts.parent, work->destination_parent, &work->source, work->scratch)) return false;
		const bool same_parent = SameRenameEntry(work->source_parent, work->destination_parent);
		auto& destination_parent = same_parent ? work->source_parent : work->destination_parent;
		const bool found_target = FindFile(destination_parent, destination_parts.name.data, destination_parts.name.length, work->target, work->scratch);
		if (!found_target && error != FilesysError::NotFound) return false;
		if (destination_parts.trailing_separator && (!found_target || !(work->target.attributes & 0x10)))
			return Fail(found_target ? FilesysError::NotDirectory : FilesysError::NotFound);
		if (found_target && SameRenameEntry(work->source, work->target)) { error = FilesysError::Success; return true; }
		if (found_target != !!target) return Fail(found_target ? FilesysError::AlreadyExists : FilesysError::NotFound);
		error = FilesysError::Success;
		stduint target_entries = 0;
		SharedPtr<RetainedFile> record;
		if (target) {
			work->expected = *target;
			if (!RefreshHandle(work->expected) || !SameRenameEntry(work->expected, work->target)) return Fail(error == FilesysError::Success ? FilesysError::InvalidArgument : error);
			if ((work->source.attributes & 0x10) && !(work->target.attributes & 0x10)) return Fail(FilesysError::NotDirectory);
			if (!(work->source.attributes & 0x10) && (work->target.attributes & 0x10)) return Fail(FilesysError::IsDirectory);
			if (!ReadEntrySet(destination_parent, work->target.entry_offset, work->scratch)) return false;
			target_entries = stduint(work->scratch.entries[1]) + 1;
			record = make_shared<RetainedFile>();
			if (!record) return Fail(FilesysError::NoMemory);
			if (!CollectRetained(work->target, *record, work->scratch)) return false;
		}
		if (!ReadEntrySet(work->source_parent, work->source.entry_offset, work->original) ||
			!BuildRenamedEntrySet(work->original, destination_parts.name.data, destination_parts.name.length, work->renamed)) return false;
		const stduint source_entries = stduint(work->original.entries[1]) + 1;
		const stduint entries = stduint(work->renamed.entries[1]) + 1;
		for (stduint i = 2; i < source_entries; ++i) {
			const byte* entry = work->original.entries.get() + i * 32;
			if (entry[0] != 0xC1 && !AddAllocation(work->source_extra, entry, false)) return false;
		}
		if (record) {
			record->id = next_retained_id++;
			if (!retained_files.Append(record)) return Fail(FilesysError::NoMemory);
		}
		Mutation transaction(*this);
		if (!transaction.IsReady()) { if (record) DropRetained(record->id); return false; }
		auto finish = [&](bool prepared) -> bool {
			const bool committed = transaction.Finish(prepared);
			if (record && !committed) DropRetained(record->id);
			return committed;
		};
		if (record) {
			Allocation allocation;
			allocation.first_cluster = work->target.first_cluster;
			allocation.bytes = work->target.allocated_bytes;
			allocation.flags = work->target.flags;
			if (!ReleaseAllocation(allocation)) return finish(false);
			for (stduint i = 0; i < record->extra.Count(); ++i)
				if (!ReleaseAllocation(record->extra[i])) return finish(false);
			if (!CheckSystemAllocation() || !ValidateStream(work->source) ||
				!ValidateStream(work->source_parent) || !ValidateStream(destination_parent)) return finish(false);
			for (stduint i = 0; i < work->source_extra.extra.Count(); ++i) {
				const auto& extra = work->source_extra.extra[i];
				work->expected = {};
				work->expected.filesystem = this;
				work->expected.first_cluster = extra.first_cluster;
				work->expected.size = work->expected.valid_size = extra.bytes;
				work->expected.flags = extra.flags;
				if (!ValidateStream(work->expected)) return finish(false);
			}
			if (!transaction.DiscardAllocation()) return finish(false);
		}
		const bool reuse_source = !target && same_parent && entries <= source_entries;
		const bool reuse_target = target && entries <= target_entries;
		uint64 offset = reuse_source ? work->source.entry_offset : reuse_target ? work->target.entry_offset : 0;
		bool terminal = false;
		if (!reuse_source && !reuse_target && !FindEntrySpace(destination_parent, entries, offset, terminal)) return finish(false);
		UpdateNativeTime(work->source_parent);
		if (!same_parent) UpdateNativeTime(destination_parent);
		if (!transaction.StageAllocation() || !UpdateEntrySet(work->source_parent, work->scratch) ||
			(!same_parent && !UpdateEntrySet(destination_parent, work->scratch)) || !transaction.NextPhase()) return finish(false);
		if (target && (!DeactivateEntrySet(destination_parent, work->target.entry_offset, work->scratch) || !transaction.NextPhase())) return finish(false);
		if (reuse_source && (!DeactivateEntrySet(work->source_parent, work->source.entry_offset, work->scratch) || !transaction.NextPhase())) return finish(false);
		const uint64 end = offset + entries * 32;
		if (terminal && end < destination_parent.size) {
			byte marker[32] = {};
			if (!WriteDirectoryBytes(destination_parent, end, marker, sizeof(marker))) return finish(false);
		}
		if (!StoreEntrySet(destination_parent, offset, work->renamed) || !transaction.NextPhase()) return finish(false);
		if (!reuse_source && !DeactivateEntrySet(work->source_parent, work->source.entry_offset, work->scratch)) return finish(false);
		if (record) transaction.RetainOnCommit(record);
		if (!finish(true)) return false;
		work->source.directory_cluster = destination_parent.first_cluster;
		work->source.directory_size = destination_parent.size;
		work->source.directory_flags = destination_parent.flags;
		work->source.entry_offset = offset;
		work->source.generation = generation;
		*source = work->source;
		if (target) {
			work->target.retained_id = record->id;
			work->target.generation = generation;
			*target = work->target;
		}
		if (work->source_parent.is_root) { work->source_parent.generation = generation; root = work->source_parent; }
		else if (destination_parent.is_root) { destination_parent.generation = generation; root = destination_parent; }
		return true;
	}
}
#endif
