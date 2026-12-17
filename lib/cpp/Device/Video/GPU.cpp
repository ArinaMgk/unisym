// UTF-8 CPP-ISO11 TAB4 CRLF
// Docutitle: (Device) Graphic Processing Unit (DMA2D, ...)
// Codifiers: @dosconio: 20241201 ~
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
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

#include "../../../../inc/cpp/Device/GPU"
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/NVIC"
#include "../../../../inc/cpp/Device/SysTick"
#include "../../../../inc/cpp/Device/Cache"

#if defined(_MCU_STM32H7x)

namespace uni {

	DMA2D_t DMA2D;

	static DMA2D_LAYER_t layers[2] = { DMA2D_LAYER_t(0), DMA2D_LAYER_t(1) };

	// AKA DMA2D_INPUT_* — unisym PixelFormat → DMA2D FGPFCCR/BGPFCCR.CM[3:0]
	// Returns 0xFF when the format has no DMA2D input equivalent (L4/A8/A4 not exposed).
	static byte _DMA2D_InputFormat(PixelFormat pf) {
		switch (pf) {
		case PixelFormat::ARGB8888: return 0;
		case PixelFormat::RGB888:   return 1;
		case PixelFormat::RGB565:   return 2;
		case PixelFormat::ARGB1555: return 3;
		case PixelFormat::ARGB4444: return 4;
		case PixelFormat::L8:       return 5;
		case PixelFormat::AL44:     return 6;
		case PixelFormat::AL88:     return 7;
		case PixelFormat::YCbCr:    return 0xB;// DMA2D YCbCr interleaved input
		default: return 0xFF;
		}
	}

	// AKA DMA2D_OUTPUT_* — unisym PixelFormat → DMA2D OPFCCR.CM[2:0]
	static byte _DMA2D_OutputFormat(PixelFormat pf) {
		switch (pf) {
		case PixelFormat::ARGB8888: return 0;
		case PixelFormat::RGB888:   return 1;
		case PixelFormat::RGB565:   return 2;
		case PixelFormat::ARGB1555: return 3;
		case PixelFormat::ARGB4444: return 4;
		default: return 0xFF;
		}
	}

	// Return the byte width supported by the current linear RGB DMA2D path.
	static byte _GraphicBytesPerPixel(PixelFormat pf) {
		switch (pf) {
		case PixelFormat::ARGB8888: return 4;
		case PixelFormat::RGB888:   return 3;
		case PixelFormat::RGB565:
		case PixelFormat::ARGB1555:
		case PixelFormat::ARGB4444: return 2;
		default: return 0;
		}
	}

	// Validate a borrowed host-memory range before converting it to a DMA2D address.
	static bool _GraphicRangeValid(const GraphicBuffer& buffer, stduint offset, stduint length) {
		if (buffer.type != GraphicBufferType::HostMemory || !buffer.address || buffer.handle || buffer.owner) return false;
		if (stduint(buffer.address) > ~stduint(0) - offset) return false;
		if (stduint(buffer.address) + offset > ~stduint(0) - length) return false;
		if (offset > buffer.size || length > buffer.size - offset) return false;
		return true;
	}

	// Restrict the initial driver path to one-plane, linear RGB images and validate pitch/size arithmetic.
	static bool _GraphicImageValid(const GraphicImageView& image, GraphicBufferAccess access) {
		const byte bytes = _GraphicBytesPerPixel(image.format);
		if (!bytes || image.layout != GraphicImageLayout::Linear || image.plane_count != 1 ||
			!image.size.x || !image.size.y || image.color_space != GraphicColorSpace::SRGB) return false;
		if (image.size.x > ~stduint(0) / bytes) return false;
		if (image.buffer.access != access && access == GraphicBufferAccess::ReadWrite) return false;
		const auto& plane = image.planes[0];
		if (!plane.pitch || plane.pitch < image.size.x * bytes || plane.pitch % bytes) return false;
		if (image.size.y > (~stduint(0) / plane.pitch)) return false;
		if (plane.length < plane.pitch * image.size.y) return false;
		if (!_GraphicRangeValid(image.buffer, plane.offset, plane.length)) return false;
		if ((stduint(image.buffer.address) + plane.offset) % bytes) return false;
		return true;
	}

	// Reject empty or out-of-bounds rectangles; this driver does not silently clip requests.
	static bool _GraphicRectangleInside(const Rectangle& rect, const Size2& size) {
		return rect.width && rect.height && rect.x <= size.x && rect.y <= size.y &&
			rect.width <= size.x - rect.x && rect.height <= size.y - rect.y;
	}

	// Resolve a validated pixel coordinate to the CPU-visible DMA2D address.
	static stduint _GraphicPixelAddress(const GraphicImageView& image, Point point) {
		return stduint(image.buffer.address) + image.planes[0].offset +
			point.y * image.planes[0].pitch + point.x * _GraphicBytesPerPixel(image.format);
	}

	// Conservatively reject overlapping backing ranges because DMA2D does not provide memmove semantics.
	static bool _GraphicImagesMayOverlap(const GraphicImageView& source, const GraphicImageView& destination) {
		const stduint source_begin = stduint(source.buffer.address) + source.planes[0].offset;
		const stduint destination_begin = stduint(destination.buffer.address) + destination.planes[0].offset;
		const stduint source_end = source_begin + source.planes[0].length;
		const stduint destination_end = destination_begin + destination.planes[0].length;
		return source_begin < destination_end && destination_begin < source_end;
	}

	DMA2D_LAYER_t& DMA2D_t::operator[](byte layer) const {
		return layers[layer & 1];
	}

	DMA2D_t& DMA2D_LAYER_t::getParent() const { return DMA2D; }

	bool DMA2D_t::enClock(bool ena) {
		RCC[RCCReg::AHB3ENR].setof(4, ena);// DMA2DEN
		return true;
	}

	void DMA2D_t::enAble(bool ena) {
		self[DMA2DReg::CR].setof(_DMA2D_CR_START, ena);
	}

	DMA2D_t::DMA2D_t()
		: state(_DMA2D_STATE_RESET), error_code(_DMA2D_ERROR_NONE),
		mode(DMA2DMode::M2M), output_format(PixelFormat::ARGB8888),
		output_offset(0), alpha_inverted(false), red_blue_swap(false),
		process_phase((uint32)ProcessPhase::Empty), process_generation(0), process_completion{} {}

	// Advertise only operations and formats currently implemented by this synchronous driver path.
	GraphicProcessCapabilities DMA2D_t::GetCapabilities() const {
		GraphicProcessCapabilities result;
		result.features = GraphicProcessCapability::Fill |
			GraphicProcessCapability::Blit | GraphicProcessCapability::FormatConvert;
		result.maximum_width = 0x3FFF;
		result.maximum_height = 0xFFFF;
		result.maximum_jobs = 1;
		return result;
	}

	GraphicProcessStatus DMA2D_t::Check(const GraphicProcessRequest& request) const {
		// Dependencies are structurally validated but are not supported by this single-job driver.
		if (request.dependency_count && !request.dependencies) return GraphicProcessStatus::InvalidArgument;
		if (request.dependency_count) return GraphicProcessStatus::Unsupported;

		switch (request.operation) {
		case GraphicProcessOperation::Fill: {
			// Fill requires a writable destination and a rectangle representable by DMA2D offsets.
			const auto& fill = request.fill;
			if (!fill.destination || !_GraphicImageValid(*fill.destination, GraphicBufferAccess::ReadWrite) ||
				!_GraphicRectangleInside(fill.rectangle, fill.destination->size)) return GraphicProcessStatus::InvalidArgument;
			if (fill.rectangle.width > 0x3FFF || fill.rectangle.height > 0xFFFF)
				return GraphicProcessStatus::Unsupported;
			const byte bytes = _GraphicBytesPerPixel(fill.destination->format);
			if (fill.destination->planes[0].pitch / bytes - fill.rectangle.width > 0x3FFF)
				return GraphicProcessStatus::Unsupported;
			return GraphicProcessStatus::Success;
		}
		case GraphicProcessOperation::Blit: {
			// Blit currently supports distinct, non-overlapping linear RGB source and destination images.
			const auto& blit = request.blit;
			if (!blit.source || !blit.destination ||
				!_GraphicImageValid(*blit.source, GraphicBufferAccess::ReadOnly) ||
				!_GraphicImageValid(*blit.destination, GraphicBufferAccess::ReadWrite) ||
				!_GraphicRectangleInside(blit.source_rectangle, blit.source->size) ||
				blit.destination_point.x > blit.destination->size.x ||
				blit.destination_point.y > blit.destination->size.y ||
				blit.source_rectangle.width > blit.destination->size.x - blit.destination_point.x ||
				blit.source_rectangle.height > blit.destination->size.y - blit.destination_point.y ||
				_GraphicImagesMayOverlap(*blit.source, *blit.destination)) return GraphicProcessStatus::InvalidArgument;
			if (blit.source_rectangle.width > 0x3FFF || blit.source_rectangle.height > 0xFFFF)
				return GraphicProcessStatus::Unsupported;
			const byte source_bytes = _GraphicBytesPerPixel(blit.source->format);
			const byte destination_bytes = _GraphicBytesPerPixel(blit.destination->format);
			if (blit.source->planes[0].pitch / source_bytes - blit.source_rectangle.width > 0x3FFF ||
				blit.destination->planes[0].pitch / destination_bytes - blit.source_rectangle.width > 0x3FFF)
				return GraphicProcessStatus::Unsupported;
			return GraphicProcessStatus::Success;
		}
		case GraphicProcessOperation::Blend:
			// Blend is part of the interface but is not implemented by this initial adapter.
			return GraphicProcessStatus::Unsupported;
		default:
			return GraphicProcessStatus::InvalidArgument;
		}
	}

	GraphicProcessStatus DMA2D_t::Submit(const GraphicProcessRequest& request, GraphicProcessTicket& ticket) {
		ticket = {};
		// Validate before reserving the single Graphic job slot or touching DMA2D registers.
		const auto checked = Check(request);
		if (checked != GraphicProcessStatus::Success) return checked;
		uint32 expected = (uint32)ProcessPhase::Empty;
		if (!process_phase.compare_exchange(expected, (uint32)ProcessPhase::Running,
			MemoryOrder_Acq_Rel, MemoryOrder_Relaxed)) return GraphicProcessStatus::Busy;

		const uint64 generation = process_generation.fetch_add(1, MemoryOrder_Acq_Rel) + 1;
		process_completion = {};
		ticket.owner = static_cast<const GraphicProcessInterface*>(this);
		ticket.value = generation;

		// The shared legacy/Graphic hardware reservation is not implemented in this stage.
		if (state == _DMA2D_STATE_BUSY) {
			process_phase.store((uint32)ProcessPhase::Empty, MemoryOrder_Release);
			ticket = {};
			return GraphicProcessStatus::Busy;
		}
		GraphicProcessStatus result = GraphicProcessStatus::Failed;
		const GraphicImageView* destination_image = nullptr;
		bool destination_cache_prepared = false;
		error_code = _DMA2D_ERROR_NONE;
		if (request.operation == GraphicProcessOperation::Fill) {
			// DMA2D R2M uses the requested color as a register value and writes the selected destination rectangle.
			const auto& fill = request.fill;
			const auto& destination = *fill.destination;
			const byte bytes = _GraphicBytesPerPixel(destination.format);
			const stduint destination_pitch = destination.planes[0].pitch / bytes;
			const stduint destination_address = _GraphicPixelAddress(destination,
				fill.rectangle.getVertex());
			destination_image = &destination;
			if (setMode(DMA2DMode::R2M, destination.format,
				destination_pitch - fill.rectangle.width)) {
				L1C.CleanInvalidateDCacheRange((pureptr_t)(stduint(destination.buffer.address) +
					destination.planes[0].offset), destination.planes[0].length);
				destination_cache_prepared = true;
				if (Transfer((pureptr_t)uint32(fill.color), (pureptr_t)destination_address,
					fill.rectangle.width, fill.rectangle.height, destination_pitch, IOMethod::Loop))
					result = GraphicProcessStatus::Success;
			}
		} else {
			// Configure foreground input conversion, then copy the requested source rectangle.
			const auto& blit = request.blit;
			const auto& source = *blit.source;
			const auto& destination = *blit.destination;
			const byte source_bytes = _GraphicBytesPerPixel(source.format);
			const byte destination_bytes = _GraphicBytesPerPixel(destination.format);
			const stduint source_pitch = source.planes[0].pitch / source_bytes;
			const stduint destination_pitch = destination.planes[0].pitch / destination_bytes;
			DMA2D_LAYER_t::LayerPara layer;
			layer.input_offset = source_pitch - blit.source_rectangle.width;
			layer.pixel_format = source.format;
			destination_image = &destination;
			if (setMode(DMA2DMode::M2MPFC, destination.format,
				destination_pitch - blit.source_rectangle.width) &&
				(*this)[1].setMode(layer)) {
				L1C.CleanDCacheRange((pureptr_t)(stduint(source.buffer.address) +
					source.planes[0].offset), source.planes[0].length);
				L1C.CleanInvalidateDCacheRange((pureptr_t)(stduint(destination.buffer.address) +
					destination.planes[0].offset), destination.planes[0].length);
				destination_cache_prepared = true;
				if (Transfer((pureptr_t)_GraphicPixelAddress(source, blit.source_rectangle.getVertex()),
					(pureptr_t)_GraphicPixelAddress(destination, blit.destination_point),
					blit.source_rectangle.width, blit.source_rectangle.height,
					destination_pitch, IOMethod::Loop)) result = GraphicProcessStatus::Success;
			}
		}

		// Abort only a failed transfer that still has hardware buffer access in progress.
		if (result != GraphicProcessStatus::Success && self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			if (!Abort()) {
				while (self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {}
				state = _DMA2D_STATE_TIMEOUT;
				result = GraphicProcessStatus::Timeout;
			}
		}
		// Preserve the hardware timeout as the terminal ticket result rather than reporting a generic failure.
		if (result == GraphicProcessStatus::Failed && (error_code & _DMA2D_ERROR_TIMEOUT))
			result = GraphicProcessStatus::Timeout;
		if (destination_cache_prepared && destination_image)
			L1C.InvalidateDCacheRange((pureptr_t)(stduint(destination_image->buffer.address) +
				destination_image->planes[0].offset), destination_image->planes[0].length);
		process_completion.status = result;
		process_completion.device_error = error_code;
		process_phase.store((uint32)ProcessPhase::Completed, MemoryOrder_Release);
		return GraphicProcessStatus::Success;
	}

	GraphicProcessStatus DMA2D_t::Query(const GraphicProcessTicket& ticket,
		GraphicProcessCompletion& completion) {
		completion = {};
		// A ticket is valid only for this interface instance and the current generation.
		if (ticket.owner != static_cast<const GraphicProcessInterface*>(this) ||
			ticket.value != process_generation.load(MemoryOrder_Acquire)) return GraphicProcessStatus::InvalidTicket;
		const auto phase = (ProcessPhase)process_phase.load(MemoryOrder_Acquire);
		if (phase == ProcessPhase::Empty) return GraphicProcessStatus::InvalidTicket;
		if (phase != ProcessPhase::Completed) return GraphicProcessStatus::Success;
		completion = process_completion;
		return GraphicProcessStatus::Success;
	}

	GraphicProcessStatus DMA2D_t::Wait(const GraphicProcessTicket& ticket, uint32 timeout_ms,
		GraphicProcessCompletion& completion) {
		const GraphicProcessStatus queried = Query(ticket, completion);
		if (queried != GraphicProcessStatus::Success) return queried;
		if (completion.status != GraphicProcessStatus::Pending) return GraphicProcessStatus::Success;
		if (!timeout_ms) {
			completion = {};
			return GraphicProcessStatus::Timeout;
		}
		if (timeout_ms == GraphicProcessWaitForever) {
			while (completion.status == GraphicProcessStatus::Pending) {
				const GraphicProcessStatus status = Query(ticket, completion);
				if (status != GraphicProcessStatus::Success) return status;
			}
			return GraphicProcessStatus::Success;
		}
		const uint64 frequency = SysTick::getFreq();
		if (!frequency) {
			completion = {};
			return GraphicProcessStatus::Timeout;
		}
		const uint64 fractional_ticks = uint64(timeout_ms) * (frequency % 1000);
		const uint64 timeout_ticks = uint64(timeout_ms) * (frequency / 1000) +
			(fractional_ticks / 1000) + (fractional_ticks % 1000 != 0);
		const uint64 start = SysTick::getTick();
		while (SysTick::getTick() - start < timeout_ticks) {
			const GraphicProcessStatus status = Query(ticket, completion);
			if (status != GraphicProcessStatus::Success) return status;
			if (completion.status != GraphicProcessStatus::Pending) return GraphicProcessStatus::Success;
		}
		completion = {};
		return GraphicProcessStatus::Timeout;
	}

	GraphicProcessStatus DMA2D_t::Cancel(const GraphicProcessTicket& ticket) {
		// Synchronous transfers cannot be cancelled after Submit begins executing them.
		GraphicProcessCompletion completion;
		const auto result = Query(ticket, completion);
		if (result != GraphicProcessStatus::Success) return result;
		if ((ProcessPhase)process_phase.load(MemoryOrder_Acquire) == ProcessPhase::Completed)
			return GraphicProcessStatus::Success;
		return GraphicProcessStatus::Unsupported;
	}

	GraphicProcessStatus DMA2D_t::Release(GraphicProcessTicket& ticket) {
		// Keep the result slot occupied until terminal completion, then invalidate the released ticket.
		GraphicProcessCompletion completion;
		const auto result = Query(ticket, completion);
		if (result != GraphicProcessStatus::Success) return result;
		if ((ProcessPhase)process_phase.load(MemoryOrder_Acquire) != ProcessPhase::Completed)
			return GraphicProcessStatus::Busy;
		process_phase.store((uint32)ProcessPhase::Empty, MemoryOrder_Release);
		ticket = {};
		return GraphicProcessStatus::Success;
	}

	bool DMA2D_t::setMode(DMA2DMode _mode, PixelFormat _output_format, stduint _output_offset, bool _alpha_inverted, bool _red_blue_swap) {
		if (_IMM(_mode) > 3) return false;
		byte outc = _DMA2D_OutputFormat(_output_format);
		if (outc > 4) return false;
		if (_output_offset > 0x3FFF) return false;

		enClock();
		mode = _mode;
		output_format = _output_format;
		output_offset = _output_offset;
		alpha_inverted = _alpha_inverted;
		red_blue_swap = _red_blue_swap;

		// AKA HAL_DMA2D_Init
		self[DMA2DReg::CR].maset(_DMA2D_CR_MODE, 2, _IMM(_mode));
		self[DMA2DReg::OPFCCR].maset(_DMA2D_OPFCCR_CM, 3, outc);
		self[DMA2DReg::OOR].maset(0, 14, _output_offset);
		self[DMA2DReg::OPFCCR].setof(_DMA2D_OPFCCR_AI, _alpha_inverted);
		self[DMA2DReg::OPFCCR].setof(_DMA2D_OPFCCR_RBS, _red_blue_swap);

		error_code = _DMA2D_ERROR_NONE;
		state = _DMA2D_STATE_READY;
		return true;
	}

	bool DMA2D_t::canMode() {
		// AKA HAL_DMA2D_DeInit: abort any transfer or CLUT loading first
		if (self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			if (!Abort()) return false;
		} else if (self[DMA2DReg::BGPFCCR].bitof(_DMA2D_PFCCR_START)) {
			if (!AbortCLUT(0)) return false;
		} else if (self[DMA2DReg::FGPFCCR].bitof(_DMA2D_PFCCR_START)) {
			if (!AbortCLUT(1)) return false;
		}
		// Reset control registers
		self[DMA2DReg::CR] = 0;
		self[DMA2DReg::FGOR] = 0;
		self[DMA2DReg::BGOR] = 0;
		self[DMA2DReg::FGPFCCR] = 0;
		self[DMA2DReg::BGPFCCR] = 0;
		self[DMA2DReg::OPFCCR] = 0;
		error_code = _DMA2D_ERROR_NONE;
		state = _DMA2D_STATE_RESET;
		return true;
	}

	void DMA2D_t::setConfig(pureptr_t pdata, pureptr_t dst, stduint width, stduint height) {
		// AKA DMA2D_SetConfig
		self[DMA2DReg::NLR].maset(_DMA2D_NLR_NL, 16, height);
		self[DMA2DReg::NLR].maset(_DMA2D_NLR_PL, 14, width);
		self[DMA2DReg::OMAR] = _IMM(dst);
		if (mode == DMA2DMode::R2M) {
			uint32 tmp1 = _IMM(pdata) & 0xFF000000U;// alpha
			uint32 tmp2 = _IMM(pdata) & 0x00FF0000U;// red
			uint32 tmp3 = _IMM(pdata) & 0x0000FF00U;// green
			uint32 tmp4 = _IMM(pdata) & 0x000000FFU;// blue
			uint32 tmp = 0;
			switch (output_format) {
			case PixelFormat::ARGB8888: tmp = tmp1 | tmp2 | tmp3 | tmp4; break;
			case PixelFormat::RGB888:   tmp = tmp2 | tmp3 | tmp4; break;
			case PixelFormat::RGB565:
				tmp = ((tmp3 >> 10) << 5) | ((tmp2 >> 19) << 11) | (tmp4 >> 3); break;
			case PixelFormat::ARGB1555:
				tmp = ((tmp3 >> 11) << 5) | ((tmp2 >> 19) << 10) | ((tmp1 >> 31) << 15) | (tmp4 >> 3); break;
			case PixelFormat::ARGB4444:
				tmp = ((tmp3 >> 12) << 4) | ((tmp2 >> 20) << 8) | ((tmp1 >> 28) << 12) | (tmp4 >> 4); break;
			default: tmp = 0; break;
			}
			self[DMA2DReg::OCOLR] = tmp;
		} else {
			self[DMA2DReg::FGMAR] = _IMM(pdata);
			if (mode == DMA2DMode::M2M) {
				// M2M needs the SOURCE color format (FGPFCCR.CM) and line offset (FGOR),
				// otherwise the source is read with a stale/incorrect pixel width and the
				// block copy reads past the source buffer (lower half garbage). M2MPFC sets
				// these via DMA2D_LAYER_t::setMode instead.
				self[DMA2DReg::FGPFCCR].maset(_DMA2D_PFCCR_CM, 4, _DMA2D_InputFormat(output_format));
				self[DMA2DReg::FGOR] = 0;
			}
		}
	}

	bool DMA2D_t::Transfer(pureptr_t pdata, pureptr_t dst, stduint width, stduint height, stduint dst_line_width, IOMethod method) {
		if (height > 0xFFFF) return false;// AKA IS_DMA2D_LINE
		if (width > 0x3FFF) return false; // AKA IS_DMA2D_PIXEL
		if (method != IOMethod::Loop && method != IOMethod::Rupt) return false;

		// Acquire before inspecting mutable transfer state; a rejected call must not release another call's flag.
		bool expected = false;
		if (!transfer_busy.compare_exchange(expected, true,
			MemoryOrder_Acq_Rel, MemoryOrder_Relaxed)) return false;
		if (state != _DMA2D_STATE_READY) {
			transfer_busy.store(false, MemoryOrder_Release);
			return false;
		}

		if (method == IOMethod::Rupt) {
			// AKA HAL_DMA2D_Start_IT
			setConfig(pdata, dst, width, height);
			if (dst_line_width > width) self[DMA2DReg::OOR] = dst_line_width - width;
			self[DMA2DReg::CR].setof(_DMA2D_CR_TCIE, true);
			self[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, true);
			self[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, true);
			error_code = _DMA2D_ERROR_NONE;
			state = _DMA2D_STATE_BUSY;
			enAble(true);
			// Release the call reservation; hardware completion still follows the existing IRQ/state path.
			transfer_busy.store(false, MemoryOrder_Release);
			return true;
		}

		// AKA HAL_DMA2D_Start + HAL_DMA2D_PollForTransfer
		self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TC);// Clear latched TC (write-one-to-clear) to prevent false completion from the previous transfer.
		setConfig(pdata, dst, width, height);
		if (dst_line_width > width) self[DMA2DReg::OOR] = dst_line_width - width;
		error_code = _DMA2D_ERROR_NONE;
		state = _DMA2D_STATE_BUSY;
		enAble(true);

		uint64 tickstart = SysTick::getTick();
		while (!self[DMA2DReg::ISR].bitof(_DMA2D_FLAG_TC)) {
			uint32 isr = uint32(self[DMA2DReg::ISR]);
			if (isr & (_IMM1S(_DMA2D_FLAG_CE) | _IMM1S(_DMA2D_FLAG_TE))) {
				if (isr & _IMM1S(_DMA2D_FLAG_CE)) error_code |= _DMA2D_ERROR_CE;
				if (isr & _IMM1S(_DMA2D_FLAG_TE)) error_code |= _DMA2D_ERROR_TE;
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CE);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TE);
				state = _DMA2D_STATE_ERROR;
				transfer_busy.store(false, MemoryOrder_Release);
				return false;
			}
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				transfer_busy.store(false, MemoryOrder_Release);
				return false;
			}
		}
		self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TC);
		state = _DMA2D_STATE_READY;
		transfer_busy.store(false, MemoryOrder_Release);
		return true;
	}

	bool DMA2D_t::Blend(pureptr_t src1, pureptr_t src2, pureptr_t dst, stduint width, stduint height, IOMethod method) {
		if (state != _DMA2D_STATE_READY) return false;
		if (height > 0xFFFF || width > 0x3FFF) return false;

		// AKA HAL_DMA2D_BlendingStart(_IT): background source first
		self[DMA2DReg::BGMAR] = _IMM(src2);

		if (method == IOMethod::Rupt) {
			setConfig(src1, dst, width, height);
			self[DMA2DReg::CR].setof(_DMA2D_CR_TCIE, true);
			self[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, true);
			self[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, true);
			error_code = _DMA2D_ERROR_NONE;
			state = _DMA2D_STATE_BUSY;
			enAble(true);
			return true;
		}
		if (method != IOMethod::Loop) return false;

		setConfig(src1, dst, width, height);
		error_code = _DMA2D_ERROR_NONE;
		state = _DMA2D_STATE_BUSY;
		enAble(true);

		uint64 tickstart = SysTick::getTick();
		while (!self[DMA2DReg::ISR].bitof(_DMA2D_FLAG_TC)) {
			uint32 isr = uint32(self[DMA2DReg::ISR]);
			if (isr & (_IMM1S(_DMA2D_FLAG_CE) | _IMM1S(_DMA2D_FLAG_TE))) {
				if (isr & _IMM1S(_DMA2D_FLAG_CE)) error_code |= _DMA2D_ERROR_CE;
				if (isr & _IMM1S(_DMA2D_FLAG_TE)) error_code |= _DMA2D_ERROR_TE;
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CE);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TE);
				state = _DMA2D_STATE_ERROR;
				return false;
			}
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				return false;
			}
		}
		self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TC);
		state = _DMA2D_STATE_READY;
		return true;
	}

	bool DMA2D_t::Abort() {
		// AKA HAL_DMA2D_Abort: MODIFY_REG(CR, ABORT|START, ABORT)
		self[DMA2DReg::CR].setof(_DMA2D_CR_START, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_ABORT, true);
		uint64 tickstart = SysTick::getTick();
		while (self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				return false;
			}
		}
		self[DMA2DReg::CR].setof(_DMA2D_CR_TCIE, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, false);
		state = _DMA2D_STATE_READY;
		return true;
	}

	bool DMA2D_t::Suspend() {
		// AKA HAL_DMA2D_Suspend: MODIFY_REG(CR, SUSP|START, SUSP)
		self[DMA2DReg::CR].setof(_DMA2D_CR_START, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, true);
		uint64 tickstart = SysTick::getTick();
		while (!self[DMA2DReg::CR].bitof(_DMA2D_CR_SUSP) && self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				return false;
			}
		}
		if (self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			state = _DMA2D_STATE_SUSPEND;
		} else {
			self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, false);
		}
		return true;
	}

	bool DMA2D_t::Resume() {
		// AKA HAL_DMA2D_Resume
		if (self[DMA2DReg::CR].bitof(_DMA2D_CR_SUSP) && self[DMA2DReg::CR].bitof(_DMA2D_CR_START)) {
			state = _DMA2D_STATE_BUSY;
		}
		self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_START, false);
		return true;
	}

	bool DMA2D_t::AbortCLUT(byte layer) {
		// AKA HAL_DMA2D_CLUTLoading_Abort
		DMA2DReg pfccr = (layer == 1) ? DMA2DReg::FGPFCCR : DMA2DReg::BGPFCCR;
		self[DMA2DReg::CR].setof(_DMA2D_CR_ABORT, true);
		uint64 tickstart = SysTick::getTick();
		while (self[pfccr].bitof(_DMA2D_PFCCR_START)) {
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				return false;
			}
		}
		self[DMA2DReg::CR].setof(_DMA2D_CR_CTCIE, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, false);
		self[DMA2DReg::CR].setof(_DMA2D_CR_CAEIE, false);
		state = _DMA2D_STATE_READY;
		return true;
	}

	bool DMA2D_t::SuspendCLUT(byte layer) {
		// AKA HAL_DMA2D_CLUTLoading_Suspend
		DMA2DReg pfccr = (layer == 1) ? DMA2DReg::FGPFCCR : DMA2DReg::BGPFCCR;
		self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, true);
		uint64 tickstart = SysTick::getTick();
		while (!self[DMA2DReg::CR].bitof(_DMA2D_CR_SUSP) && self[pfccr].bitof(_DMA2D_PFCCR_START)) {
			if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
				error_code |= _DMA2D_ERROR_TIMEOUT;
				state = _DMA2D_STATE_TIMEOUT;
				return false;
			}
		}
		if (self[pfccr].bitof(_DMA2D_PFCCR_START)) {
			state = _DMA2D_STATE_SUSPEND;
		} else {
			self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, false);
		}
		return true;
	}

	bool DMA2D_t::ResumeCLUT(byte layer) {
		// AKA HAL_DMA2D_CLUTLoading_Resume
		DMA2DReg pfccr = (layer == 1) ? DMA2DReg::FGPFCCR : DMA2DReg::BGPFCCR;
		if (self[DMA2DReg::CR].bitof(_DMA2D_CR_SUSP) && self[pfccr].bitof(_DMA2D_PFCCR_START)) {
			state = _DMA2D_STATE_BUSY;
		}
		self[DMA2DReg::CR].setof(_DMA2D_CR_SUSP, false);
		return true;
	}

	void DMA2D_t::setLineEvent(stduint line) {
		// AKA HAL_DMA2D_ProgramLineEvent (enables transfer watermark interrupt)
		self[DMA2DReg::LWR].maset(0, 16, line);
		self[DMA2DReg::CR].setof(_DMA2D_CR_TWIE, true);
	}

	void DMA2D_t::enDeadTime(bool ena, byte dt) {
		// AKA HAL_DMA2D_EnableDeadTime / DisableDeadTime / ConfigDeadTime
		if (ena) {
			self[DMA2DReg::AMTCR].maset(_DMA2D_AMTCR_DT, 8, dt);
			self[DMA2DReg::AMTCR].setof(_DMA2D_AMTCR_EN, true);
		} else {
			self[DMA2DReg::AMTCR].setof(_DMA2D_AMTCR_EN, false);
		}
	}

	void DMA2D_t::HandleIRQ() {
		// AKA HAL_DMA2D_IRQHandler
		uint32 isrflags = uint32(self[DMA2DReg::ISR]);
		uint32 crflags = uint32(self[DMA2DReg::CR]);

		if (isrflags & _IMM1S(_DMA2D_FLAG_TE)) {
			if (crflags & _IMM1S(_DMA2D_CR_TEIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, false);
				error_code |= _DMA2D_ERROR_TE;
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TE);
				state = _DMA2D_STATE_ERROR;
				if (XferErrorCallback) XferErrorCallback();
			}
		}
		if (isrflags & _IMM1S(_DMA2D_FLAG_CE)) {
			if (crflags & _IMM1S(_DMA2D_CR_CEIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, false);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CE);
				error_code |= _DMA2D_ERROR_CE;
				state = _DMA2D_STATE_ERROR;
				if (XferErrorCallback) XferErrorCallback();
			}
		}
		if (isrflags & _IMM1S(_DMA2D_FLAG_CAE)) {
			if (crflags & _IMM1S(_DMA2D_CR_CAEIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_CAEIE, false);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CAE);
				error_code |= _DMA2D_ERROR_CAE;
				state = _DMA2D_STATE_ERROR;
				if (XferErrorCallback) XferErrorCallback();
			}
		}
		if (isrflags & _IMM1S(_DMA2D_FLAG_TW)) {
			if (crflags & _IMM1S(_DMA2D_CR_TWIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_TWIE, false);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TW);
				if (LineEventCallback) LineEventCallback();
			}
		}
		if (isrflags & _IMM1S(_DMA2D_FLAG_TC)) {
			if (crflags & _IMM1S(_DMA2D_CR_TCIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_TCIE, false);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TC);
				state = _DMA2D_STATE_READY;
				if (XferCpltCallback) XferCpltCallback();
			}
		}
		if (isrflags & _IMM1S(_DMA2D_FLAG_CTC)) {
			if (crflags & _IMM1S(_DMA2D_CR_CTCIE)) {
				self[DMA2DReg::CR].setof(_DMA2D_CR_CTCIE, false);
				self[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CTC);
				state = _DMA2D_STATE_READY;
				if (CLUTLoadingCpltCallback) CLUTLoadingCpltCallback();
			}
		}
	}

	// ---- RuptTrait (AKA HAL_DMA2D_MspInit NVIC wiring) ----
	void DMA2D_t::setInterrupt(Handler_t f) const {
		XferCpltCallback = f;
	}
	void DMA2D_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		NVIC.setPriority(IRQ_DMA2D, preempt, sub_priority);
	}
	void DMA2D_t::enInterrupt(bool enable) const {
		NVIC.setAble(IRQ_DMA2D, enable);
	}

	bool DMA2D_LAYER_t::setMode(LayerPara& param) {
		DMA2D_t& dev = getParent();
		byte incm = _DMA2D_InputFormat(param.pixel_format);
		if (incm == 0xFF) return false;// no DMA2D input equivalent
		if (param.input_offset > 0x3FFF) return false;

		bool fg = (id == 1);
		DMA2DReg pfccr = fg ? DMA2DReg::FGPFCCR : DMA2DReg::BGPFCCR;
		DMA2DReg oreg = fg ? DMA2DReg::FGOR : DMA2DReg::BGOR;

		// AKA HAL_DMA2D_ConfigLayer
		dev[pfccr].maset(_DMA2D_PFCCR_CM, 4, incm);
		dev[pfccr].maset(_DMA2D_PFCCR_AM, 2, _IMM(param.alpha_mode));
		dev[pfccr].setof(_DMA2D_PFCCR_AI, param.alpha_inverted);
		dev[pfccr].setof(_DMA2D_PFCCR_RBS, param.red_blue_swap);
		dev[pfccr].maset(_DMA2D_PFCCR_ALPHA, 8, param.input_alpha & 0xFF);
		dev[oreg] = param.input_offset;
		// YCbCr input (foreground only): set chroma sub-sampling (CSS[1:0])
		if (fg && param.pixel_format == PixelFormat::YCbCr)
			dev[pfccr].maset(_DMA2D_PFCCR_CSS, 2, _IMM(param.chroma_sub_sampling));

		layer_param = param;
		return true;
	}

	bool DMA2D_LAYER_t::setCLUT(const uint32* table, stduint size, IOMethod method, bool ena) {
		DMA2D_t& dev = getParent();
		if (size > 0xFF) return false;// AKA IS_DMA2D_CLUT_SIZE
		if (ena && dev.state != _DMA2D_STATE_READY) return false;

		bool fg = (id == 1);
		DMA2DReg cmar = fg ? DMA2DReg::FGCMAR : DMA2DReg::BGCMAR;
		DMA2DReg pfccr = fg ? DMA2DReg::FGPFCCR : DMA2DReg::BGPFCCR;

		// AKA HAL_DMA2D_ConfigCLUT: CLUT memory address + size + color mode
		dev[cmar] = _IMM(table);
		dev[pfccr].maset(_DMA2D_PFCCR_CS, 8, size);
		dev[pfccr].setof(_DMA2D_PFCCR_CCM, false);// CLUT color mode = ARGB8888

		if (!ena) return true;// config only (AKA ConfigCLUT without EnableCLUT)

		// AKA HAL_DMA2D_CLUTLoad / CLUTLoad_IT
		if (method == IOMethod::Rupt) {
			dev[DMA2DReg::CR].setof(_DMA2D_CR_CTCIE, true);
			dev[DMA2DReg::CR].setof(_DMA2D_CR_TEIE, true);
			dev[DMA2DReg::CR].setof(_DMA2D_CR_CEIE, true);
			dev[DMA2DReg::CR].setof(_DMA2D_CR_CAEIE, true);
		}
		dev[pfccr].setof(_DMA2D_PFCCR_START, true);

		if (method == IOMethod::Loop) {
			// AKA PollForTransfer (CLUT branch)
			uint64 tickstart = SysTick::getTick();
			while (!dev[DMA2DReg::ISR].bitof(_DMA2D_FLAG_CTC)) {
				uint32 isr = uint32(dev[DMA2DReg::ISR]);
				if (isr & (_IMM1S(_DMA2D_FLAG_CAE) | _IMM1S(_DMA2D_FLAG_CE) | _IMM1S(_DMA2D_FLAG_TE))) {
					if (isr & _IMM1S(_DMA2D_FLAG_CAE)) dev.error_code |= _DMA2D_ERROR_CAE;
					if (isr & _IMM1S(_DMA2D_FLAG_CE)) dev.error_code |= _DMA2D_ERROR_CE;
					if (isr & _IMM1S(_DMA2D_FLAG_TE)) dev.error_code |= _DMA2D_ERROR_TE;
					dev[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CAE);
					dev[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CE);
					dev[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TE);
					dev.state = _DMA2D_STATE_ERROR;
					return false;
				}
				if ((SysTick::getTick() - tickstart) > DMA2D_TIMEOUT_VALUE) {
					dev.error_code |= _DMA2D_ERROR_TIMEOUT;
					dev.state = _DMA2D_STATE_TIMEOUT;
					return false;
				}
			}
			dev[DMA2DReg::IFCR].setof(_DMA2D_FLAG_CTC);
			dev[DMA2DReg::IFCR].setof(_DMA2D_FLAG_TC);
			dev.state = _DMA2D_STATE_READY;
		} else if (method == IOMethod::Rupt) {
			dev.state = _DMA2D_STATE_BUSY;
		}
		return true;
	}

}

#endif // _MCU_STM32H7x
