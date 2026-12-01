// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Memory Protection
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../inc/cpp/Device/Memprot"
#if defined(_MCU_STM32H7x)
#include "../../../inc/cpp/reference"
#include "../../../inc/c/prochip/CortexM7.h"
namespace uni {
	namespace {
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		Reference Reg(uint32 offset) { return Reference(_MEMPROT_BASE + offset); }
	}
	Memprot_t Memprot;
	byte Memprot_t::getRegionCount() const {
		return byte(Reg(_MEMPROT_TYPE).masof(_MEMPROT_TYPE_DREGION_POS, _MEMPROT_TYPE_DREGION_WIDTH));
	}
	bool Memprot_t::isAble() const {
		return getRegionCount() && Reg(_MEMPROT_CTRL).bitof(_MEMPROT_CTRL_ENABLE_POS);
	}
	bool Memprot_t::enAble(bool enable, const MemprotConfig_t& config) {
		if (!getRegionCount()) return false;
		RegisterGuard guard;
		__DMB(); __DSB();
		if (enable) {
			Reg(_MEMPROT_CTRL) = (1U << _MEMPROT_CTRL_ENABLE_POS) |
				(uint32(config.privileged_default) << _MEMPROT_CTRL_PRIVDEFENA_POS) |
				(uint32(config.hardfault_nmi) << _MEMPROT_CTRL_HFNMIENA_POS);
			Reference(_MEMPROT_SCB_SHCSR_ADDRESS).setof(_MEMPROT_MEMFAULTENA_POS);
		} else {
			Reference(_MEMPROT_SCB_SHCSR_ADDRESS).rstof(_MEMPROT_MEMFAULTENA_POS);
			Reg(_MEMPROT_CTRL) = 0;
		}
		__DSB(); __ISB(); return true;
	}
	bool Memprot_t::getRegion(byte number, uint32& selected, uint32& base, uint32& attributes) const {
		if (number >= getRegionCount()) return false;
		RegisterGuard guard;
		const uint32 previous_region = Reg(_MEMPROT_RNR);
		Reg(_MEMPROT_RNR) = number;
		__DSB();
		const uint32 region_number = Reg(_MEMPROT_RNR);
		const uint32 region_base = Reg(_MEMPROT_RBAR);
		const uint32 region_attributes = Reg(_MEMPROT_RASR);
		Reg(_MEMPROT_RNR) = previous_region;
		__DSB();
		selected = region_number; base = region_base; attributes = region_attributes;
		return true;
	}
	bool Memprot_t::setRegion(const MemprotRegion_t& region) {
		if (region.number >= getRegionCount()) return false;
		uint32 attributes = 0;
		if (region.enable) {
			const uint64 size = region.size_bytes;
			if (size < _MEMPROT_MIN_REGION_BYTES || size > _MEMPROT_ADDRESS_SPACE_BYTES || (size & (size - 1)) ||
				(uint64(region.base_address) & (size - 1)) || uint64(region.base_address) + size > _MEMPROT_ADDRESS_SPACE_BYTES ||
				(size < _MEMPROT_SUBREGION_MIN_BYTES && region.subregion_disable)) return false;
			uint32 permission;
			switch (region.access) {
			case MemprotAccess::None: permission = 0; break;
			case MemprotAccess::PrivilegedReadWrite: permission = 1; break;
			case MemprotAccess::PrivilegedReadWriteUserReadOnly: permission = 2; break;
			case MemprotAccess::ReadWrite: permission = 3; break;
			case MemprotAccess::PrivilegedReadOnly: permission = 5; break;
			case MemprotAccess::ReadOnly: permission = 6; break;
			default: return false;
			}
			uint32 tex = 0; bool cache = false, buffer = false, share = region.shareable;
			switch (region.memory) {
			case MemprotMemory::StronglyOrdered:
				if (region.executable) return false;
				share = true; break;
			case MemprotMemory::Device:
				if (region.executable) return false;
				if (share) buffer = true; else tex = 2;
				break;
			case MemprotMemory::NormalNonCacheable: tex = 1; break;
			case MemprotMemory::NormalWriteThrough: cache = true; break;
			case MemprotMemory::NormalWriteBack: cache = buffer = true; break;
			case MemprotMemory::NormalWriteBackAllocate: tex = 1; cache = buffer = true; break;
			default: return false;
			}
			uint32 log_size = 0;
			for (uint64 n = size; n > 1; n >>= 1) ++log_size;
			attributes = (1U << _MEMPROT_RASR_ENABLE_POS) | ((log_size - 1) << _MEMPROT_RASR_SIZE_POS) |
				(uint32(region.subregion_disable) << _MEMPROT_RASR_SRD_POS) | (uint32(buffer) << _MEMPROT_RASR_B_POS) |
				(uint32(cache) << _MEMPROT_RASR_C_POS) | (uint32(share) << _MEMPROT_RASR_S_POS) |
				(tex << _MEMPROT_RASR_TEX_POS) | (permission << _MEMPROT_RASR_AP_POS) |
				(uint32(!region.executable) << _MEMPROT_RASR_XN_POS);
		}
		RegisterGuard guard;
		__DSB();
		const uint32 previous_region = Reg(_MEMPROT_RNR);
		Reg(_MEMPROT_RNR) = region.number;
		Reg(_MEMPROT_RASR) = 0;
		__DSB(); __ISB();
		Reg(_MEMPROT_RBAR) = region.enable ? uint32(region.base_address) : 0;
		Reg(_MEMPROT_RASR) = attributes;
		Reg(_MEMPROT_RNR) = previous_region;
		__DSB(); __ISB(); return true;
	}
}
#endif
