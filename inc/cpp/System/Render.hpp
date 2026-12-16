// ASCII C/C++ TAB4 LF
// Docutitle: [System] Render
// Codifiers: @ArinaMgk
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

#ifndef _INC_RENDER
#define _INC_RENDER

#include "../../c/graphic.h"

// - `Graphic User Interface/Engine`: Memory, Mecocoa, (WinNT ...)
// #include "../Witch/Witch.hpp"

// - `Graphic Specification`: like OpenGL, DirectX, Vulkan. etc.

// - `Graphic Processing Engine` [JPEG](./inc/cpp/Device/Graphic/GPE-JPEG.hpp)... HardwareImageCodec

// - `Graphic Processing Unit`: [DMA2D](./inc/cpp/Device/GPU)...

namespace uni {

	// ---- Graphic Processing Unit ----

	class GraphicProcessInterface;

	enum class GraphicProcessOperation : uint8 {
		Fill,
		Blit,
		Blend,
	};

	enum class GraphicProcessStatus : uint8 {
		Success,
		Pending,
		Busy,
		Unsupported,
		InvalidArgument,
		AccessDenied,
		OutOfMemory,
		Failed,
		Timeout,
		Cancelled,
		InvalidTicket,
	};

	enum class GraphicProcessCapability : uint32 {
		None = 0,
		Fill = 1u << 0,
		Blit = 1u << 1,
		Blend = 1u << 2,
		FormatConvert = 1u << 3,
		// Submit may return before completion; without Async an accepted job is terminal before Submit returns.
		Async = 1u << 4,
		ConstantInput = 1u << 5,
		GlobalAlpha = 1u << 6,
		PremultipliedAlpha = 1u << 7,
		YCbCrInput = 1u << 8,
		PaletteInput = 1u << 9,
		Dependencies = 1u << 10,
	};

	enum class GraphicAlphaMode : byte {
		None,
		Straight,
		Premultiplied,
	};

	enum class GraphicAlphaOperation : byte {
		Keep,
		Replace,
		Multiply,
	};

	enum class GraphicBufferType : byte {
		HostMemory,
		DeviceResource,
	};

	enum class GraphicBufferAccess : byte {
		ReadOnly,
		ReadWrite,
	};

	enum class GraphicImageLayout : byte {
		Linear,
		// One YCbCr plane of padded raster-ordered MCUs; each MCU holds 8x8 byte blocks, Y then Cb then Cr.
		JpegMcu,
		// The DeviceResource owner resolves this layout; plane_count must be zero.
		DeviceNative,
	};

	enum class GraphicColorSpace : byte {
		Unknown,
		SRGB,
		// Same RGB primaries and white point as SRGB, with linear component values.
		LinearRGB,
	};

	enum class GraphicChromaSampling : byte {
		None,
		Sampling444,
		Sampling422,
		Sampling420,
	};

	enum class GraphicBlendInputType : byte {
		Image,
		ConstantColor,
	};

	inline GraphicProcessCapability operator | (GraphicProcessCapability a, GraphicProcessCapability b) {
		return static_cast<GraphicProcessCapability>(static_cast<uint32>(a) | static_cast<uint32>(b));
	}

	inline GraphicProcessCapability operator & (GraphicProcessCapability a, GraphicProcessCapability b) {
		return static_cast<GraphicProcessCapability>(static_cast<uint32>(a) & static_cast<uint32>(b));
	}

	inline bool GraphicProcessHasCapability(GraphicProcessCapability capabilities,
		GraphicProcessCapability capability) {
		return capability != GraphicProcessCapability::None &&
			(static_cast<uint32>(capabilities) & static_cast<uint32>(capability)) == static_cast<uint32>(capability);
	}

	// Descriptors borrow storage; HostMemory addresses are CPU virtual addresses, never DMA addresses.
	struct GraphicBuffer {
		GraphicBufferType type = GraphicBufferType::HostMemory;
		GraphicBufferAccess access = GraphicBufferAccess::ReadOnly;
		// HostMemory requires a non-null address, zero handle and null owner; ReadWrite asserts writable backing storage.
		const void* address = nullptr;
		stduint size = 0;
		// DeviceResource requires an owner-issued nonzero handle; address must be null and foreign resources need explicit import.
		stduint handle = 0;
		const GraphicProcessInterface* owner = nullptr;
	};

	// Offsets and lengths are bytes within GraphicBuffer; drivers check every addition for overflow.
	struct GraphicImagePlane {
		stduint offset = 0;
		stduint length = 0;
		// Byte stride between raster rows, or between MCU rows for JpegMcu.
		stduint pitch = 0;
	};

	struct GraphicPaletteView {
		GraphicBuffer buffer;
		stduint offset = 0;
		uint32 count = 0;
		PixelFormat format = PixelFormat::ARGB8888;
	};

	struct GraphicImageView {
		GraphicBuffer buffer;
		Size2 size;
		PixelFormat format = PixelFormat::UNKNOWN;
		GraphicImageLayout layout = GraphicImageLayout::Linear;
		// None is opaque; Blend normalizes alpha, applies input alpha operations, then encodes the output representation.
		GraphicAlphaMode alpha_mode = GraphicAlphaMode::None;
		// RGB operations use stored components without implicit gamma conversion; unsupported conversions are rejected.
		GraphicColorSpace color_space = GraphicColorSpace::SRGB;
		// JpegMcu requires Sampling444/422/420 for 1/2/4 Y blocks per MCU, followed by one Cb and one Cr block.
		GraphicChromaSampling sampling = GraphicChromaSampling::None;
		// YCbCr formats use matrix/range for component conversion; color_space describes the resulting RGB values.
		YCbCrMatrix ycbcr_matrix = YCbCrMatrix::BT601;
		YCbCrRange ycbcr_range = YCbCrRange::Full;
		// Linear planes follow PixelFormat component order; unused plane descriptors must be zero.
		byte plane_count = 1;
		GraphicImagePlane planes[3];
		// Optional CLUT for indexed input; its colors use this view's color space and alpha mode.
		const GraphicPaletteView* palette = nullptr;
	};

	// Rectangles below use only x, y, width and height; zero sizes and out-of-bounds regions are rejected without clipping.
	struct GraphicFillRequest {
		const GraphicImageView* destination = nullptr;
		Rectangle rectangle;
		// Straight-alpha color in the destination RGB space; Fill replaces pixels without blending.
		Color color = Color::Black;
	};

	// Blit replaces pixels without blending or scaling; source and destination regions have equal sizes.
	struct GraphicBlitRequest {
		const GraphicImageView* source = nullptr;
		Rectangle source_rectangle;
		const GraphicImageView* destination = nullptr;
		Point destination_point;
	};

	struct GraphicBlendInput {
		GraphicBlendInputType type = GraphicBlendInputType::Image;
		const GraphicImageView* image = nullptr;
		Point origin;
		// ConstantColor ignores image and origin; Color carries straight-alpha components in the destination RGB space.
		Color color = Color::Black;
		GraphicAlphaOperation alpha_operation = GraphicAlphaOperation::Keep;
		// Keep uses pixel alpha, Replace uses alpha, and Multiply uses pixel alpha * alpha / 255, rounded to nearest.
		byte alpha = 255;
	};

	// Foreground-over-background: Ao = Af + Ab*(1-Af), Co*Ao = Cf*Af + Cb*Ab*(1-Af); Co is zero when Ao is zero.
	struct GraphicBlendRequest {
		GraphicBlendInput foreground;
		GraphicBlendInput background;
		const GraphicImageView* destination = nullptr;
		Rectangle rectangle;
	};

	// Tickets are scoped to an interface lifetime; values include a generation so released slots cannot alias old jobs.
	struct GraphicProcessTicket {
		const GraphicProcessInterface* owner = nullptr;
		uint64 value = 0;
	};

	struct GraphicProcessRequest {
		// Construct from the matching request type; changing operation alone does not activate another union member.
		GraphicProcessOperation operation;
		// Submit retains accepted dependencies until consumed; failed dependencies fail this job before buffer access.
		const GraphicProcessTicket* dependencies = nullptr;
		stduint dependency_count = 0;
		union {
			GraphicFillRequest fill;
			GraphicBlitRequest blit;
			GraphicBlendRequest blend;
		};

		GraphicProcessRequest() : operation(GraphicProcessOperation::Fill), fill() {}
		explicit GraphicProcessRequest(const GraphicFillRequest& request)
			: operation(GraphicProcessOperation::Fill), fill(request) {}
		explicit GraphicProcessRequest(const GraphicBlitRequest& request)
			: operation(GraphicProcessOperation::Blit), blit(request) {}
		explicit GraphicProcessRequest(const GraphicBlendRequest& request)
			: operation(GraphicProcessOperation::Blend), blend(request) {}
	};

	// Flags are coarse filters; Check decides support for a particular format, layout and memory combination.
	struct GraphicProcessCapabilities {
		GraphicProcessCapability features = GraphicProcessCapability::None;
		// Dimensions limit the processing rectangle; zero means no positive size is supported.
		uint32 maximum_width = 0;
		uint32 maximum_height = 0;
		// Accepted jobs, including completed results awaiting Release, consume these slots.
		uint32 maximum_jobs = 0;
	};

	// Pending is nonterminal; Success, Failed, Cancelled and execution Timeout are terminal results.
	struct GraphicProcessCompletion {
		GraphicProcessStatus status = GraphicProcessStatus::Pending;
		uint32 device_error = 0;
	};

	constexpr uint32 GraphicProcessWaitForever = ~uint32(0);

	// Implementations serialize hardware configuration; waits must allow completion and cancellation to progress.

	// Backing storage remains alive until terminal completion; callers must not write sources or access targets while active.

	// Terminal completion guarantees stopped buffer access and platform cache handoff; failure may leave partially written output.
	class GraphicProcessInterface {
	public:
		virtual ~GraphicProcessInterface() = default;

		virtual GraphicProcessCapabilities
			GetCapabilities() const = 0;

		// Check validates bounds, overflow, access, formats and dependencies without mutation; source/destination overlap is rejected.
		virtual GraphicProcessStatus
			Check(const GraphicProcessRequest& request) const = 0;

		// Success accepts one job and returns a nonzero ticket; rejection clears ticket and starts no buffer access.

		// Submit repeats validation and copies needed descriptors; request, image, palette and dependency descriptors may then expire.
		virtual GraphicProcessStatus
			Submit(const GraphicProcessRequest& request, GraphicProcessTicket& ticket) = 0;

		// Success returns a completion snapshot, including Pending; invalid or foreign tickets return InvalidTicket.

		// The method returns Success even for a failed job; inspect completion.status, retained until Release.

		// Query never waits for hardware; lookup errors reset completion to Pending.
		virtual GraphicProcessStatus
			Query(const GraphicProcessTicket& ticket, GraphicProcessCompletion& completion) = 0;

		// Milliseconds: zero polls, GraphicProcessWaitForever waits indefinitely; Timeout ends only this wait.

		// Success returns a terminal completion; errors reset completion to Pending so a wait timeout cannot authorize buffer reuse.
		virtual GraphicProcessStatus
			Wait(const GraphicProcessTicket& ticket, uint32 timeout_ms, GraphicProcessCompletion& completion) = 0;

		// Success accepts cancellation; Query or Wait must still observe a terminal result before storage is reclaimed.

		// Completed jobs retain their result; repeated cancellation of an accepted request succeeds without affecting another job.
		virtual GraphicProcessStatus
			Cancel(const GraphicProcessTicket& ticket) = 0;

		// Release frees a terminal result and clears ticket; Busy leaves active jobs intact, and old copies become InvalidTicket.

		// Keep the interface alive through Release; do not race Release against another use of the same ticket.
		virtual GraphicProcessStatus
			Release(GraphicProcessTicket& ticket) = 0;
	};

}

// - `Screen Driver`

// ---

#endif
