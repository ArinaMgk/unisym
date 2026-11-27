// ASCII CPP-ISO11 TAB4 LF
// Docutitle: Audio capture buffer management
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../../inc/cpp/System/Audiosys/AudioCapture.hpp"
#include "../../../../inc/c/ustring.h"
#include "../../../../inc/c/system/memory.h"

namespace uni {
	void AudioDMACapture::FreeBuffers() {
		if (raw) allocator.deallocate(raw, stduint(half_bytes) * 2);
		if (states) allocator.deallocate(states, stduint(count) * sizeof(Atomic<byte>));
		raw = nullptr;
		states = nullptr;
		buffers = nullptr;
		count = half_bytes = 0;
	}
	AudioDMACapture::~AudioDMACapture() {
		// A failed hardware stop must leave the DMA staging allocation pinned.
		if (!running) FreeBuffers();
	}
	AudioResult AudioDMACapture::Start(AudioCaptureMode requested_mode, AudioBuffer* output, uint32 size) {
		if (running) return AudioResult::Busy;
		for (uint32 i = 0; i < count; ++i)
			if (states[i].load(MemoryOrder_Acquire)) return AudioResult::Busy;
		if (!output || !size || (requested_mode != AudioCaptureMode::Once &&
			requested_mode != AudioCaptureMode::Continuous) ||
			(requested_mode == AudioCaptureMode::Continuous && size < 2) ||
			(_IMM(output) & 31U) || size > (stduint)-1 / sizeof(AudioBuffer) ||
			size > (stduint)-1 / sizeof(Atomic<byte>) ||
			_IMM(output) > (stduint)-1 - stduint(size) * sizeof(AudioBuffer))
			return AudioResult::InvalidArgument;
		const AudioFormat& format = output[0].format;
		if (format.sample_format != AudioSampleFormat::S16LE || format.channels != 2 ||
			!format.sample_rate) return AudioResult::Unsupported;
		uint32 bytes = output[0].capacity;
		// Both 16-bit SAI and 32-bit SPDIF DMA counts must fit NDTR.
		if (!bytes || (bytes & 31U) || bytes > 0xFFFFU) return AudioResult::InvalidArgument;
		for (uint32 i = 0; i < size; ++i) {
			const AudioBuffer& buffer = output[i];
			if (!buffer.data || (_IMM(buffer.data) & 31U) || buffer.capacity != bytes ||
				buffer.format.sample_format != format.sample_format ||
				buffer.format.channels != format.channels || buffer.format.sample_rate != format.sample_rate ||
				_IMM(buffer.data) > (stduint)-1 - bytes) return AudioResult::InvalidArgument;
			if (_IMM(buffer.data) < _IMM(output) + stduint(size) * sizeof(AudioBuffer) &&
				_IMM(output) < _IMM(buffer.data) + bytes) return AudioResult::InvalidArgument;
			for (uint32 j = 0; j < i; ++j)
				if (_IMM(buffer.data) < _IMM(output[j].data) + bytes &&
					_IMM(output[j].data) < _IMM(buffer.data) + bytes) return AudioResult::InvalidArgument;
		}
		FreeBuffers();
		half_bytes = bytes;
		count = size;
		states = (Atomic<byte>*)allocator.allocate(stduint(count) * sizeof(Atomic<byte>));
		raw = (byte*)allocator.allocate(stduint(bytes) * 2, 5);
		if (!states || !raw || (_IMM(raw) & 31U)) {
			FreeBuffers();
			return AudioResult::OutOfMemory;
		}
		buffers = output;
		for (uint32 i = 0; i < count; ++i) {
			new (&states[i]) Atomic<byte>(0);
			buffers[i].byte_count = 0;
		}
		read_index = write_index = consumed = 0;
		produced.store(0, MemoryOrder_Release);
		source_error.store(false, MemoryOrder_Release);
		source_overrun.store(false, MemoryOrder_Release);
		finishing = false;
		mode = requested_mode;
		result = AudioResult::OK;
		running = true;
		accepting.store(true, MemoryOrder_Release);
		AudioResult started = BeginSource();
		if (started != AudioResult::OK) {
			accepting.store(false, MemoryOrder_Release);
			result = started;
			// BeginSource must remain safely stoppable even after partial initialization.
			if (EndSource() == AudioResult::OK) {
				running = false;
				FreeBuffers();
			}
			return started;
		}
		return AudioResult::OK;
	}
	void AudioDMACapture::NotifyHalf(bool second) {
		if (!accepting.load(MemoryOrder_Acquire)) return;
		if (source_error.load(MemoryOrder_Acquire) || SourceFailed()) {
			NotifyError();
			return;
		}
		uint32 sequence = produced.load(MemoryOrder_Relaxed);
		if (bool(sequence & 1U) != second || states[write_index].load(MemoryOrder_Acquire) ||
			!IsHalfReadable(second)) {
			source_overrun.store(true, MemoryOrder_Release);
			accepting.store(false, MemoryOrder_Release);
			return;
		}
		AudioBuffer& buffer = buffers[write_index];
		ConvertSamples(raw + (second ? half_bytes : 0), (byte*)buffer.data, half_bytes);
		if (source_error.load(MemoryOrder_Acquire) || SourceFailed()) {
			NotifyError();
			return;
		}
		// Pending DMA boundaries detect source reuse even while this IRQ is copying.
		if (!IsHalfReadable(second)) {
			source_overrun.store(true, MemoryOrder_Release);
			accepting.store(false, MemoryOrder_Release);
			return;
		}
		if (!accepting.load(MemoryOrder_Acquire)) return;
		buffer.byte_count = half_bytes;
		states[write_index].store(1, MemoryOrder_Release);
		write_index = (write_index + 1) % count;
		produced.fetch_add(1, MemoryOrder_Release);
		if (mode == AudioCaptureMode::Once) accepting.store(false, MemoryOrder_Release);
	}
	AudioResult AudioDMACapture::ServiceCapture() {
		if (!running) return result;
		if (source_error.load(MemoryOrder_Acquire) || SourceFailed()) result = AudioResult::Failed;
		else if (source_overrun.load(MemoryOrder_Acquire)) result = AudioResult::Overrun;
		if (finishing || !accepting.load(MemoryOrder_Acquire) || result != AudioResult::OK) {
			AudioResult stopped = Stop();
			if (stopped != AudioResult::OK) return stopped;
			uint32 ready = produced.load(MemoryOrder_Acquire);
			bool delivered = ready != consumed;
			consumed = ready;
			return result == AudioResult::EndOfStream && delivered ? AudioResult::OK : result;
		}
		uint32 ready = produced.load(MemoryOrder_Acquire);
		if (ready == consumed) return AudioResult::WouldBlock;
		consumed = ready;
		return AudioResult::OK;
	}
	AudioResult AudioDMACapture::AcquireBuffer(const AudioBuffer*& buffer) {
		buffer = nullptr;
		if (count && states[read_index].load(MemoryOrder_Acquire) == 1) {
			states[read_index].store(2, MemoryOrder_Release);
			buffer = &buffers[read_index];
			read_index = (read_index + 1) % count;
			return AudioResult::OK;
		}
		if (source_error.load(MemoryOrder_Acquire)) return AudioResult::Failed;
		if (source_overrun.load(MemoryOrder_Acquire)) return AudioResult::Overrun;
		if (result != AudioResult::OK && result != AudioResult::EndOfStream) return result;
		return running ? AudioResult::WouldBlock : AudioResult::EndOfStream;
	}
	AudioResult AudioDMACapture::ReturnBuffer(const AudioBuffer& buffer) {
		for (uint32 i = 0; i < count; ++i) {
			if (&buffers[i] != &buffer) continue;
			if (states[i].load(MemoryOrder_Acquire) != 2) return AudioResult::InvalidArgument;
			buffers[i].byte_count = 0;
			states[i].store(0, MemoryOrder_Release);
			return AudioResult::OK;
		}
		return AudioResult::InvalidArgument;
	}
	AudioResult AudioDMACapture::Stop() {
		if (!running) return AudioResult::OK;
		accepting.store(false, MemoryOrder_Release);
		finishing = true;
		// Latch errors before source cleanup restores handlers and clears DMA status.
		if (SourceFailed()) NotifyError();
		AudioResult stopped = EndSource();
		if (stopped != AudioResult::OK) return stopped;
		running = false;
		if (source_error.load(MemoryOrder_Acquire)) result = AudioResult::Failed;
		else if (source_overrun.load(MemoryOrder_Acquire)) result = AudioResult::Overrun;
		else if (result == AudioResult::OK) result = AudioResult::EndOfStream;
		return AudioResult::OK;
	}
}
