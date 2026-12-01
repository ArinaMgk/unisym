// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Management Data Input Output Slave Interface
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../inc/cpp/Device/Bus/Serial/MDIO-Slaver.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../../inc/cpp/Device/NVIC"
extern "C" char _IDN_BOARD[16];
namespace uni {
	namespace {
		MDIOS_t* instance_owner = nullptr;
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		Reference Exti(uint32 offset) { return Reference(_MDIOS_EXTI_BASE + offset); }
		bool ValidLine(MDIOSInterrupt line) { return line == MDIOSInterrupt::Global || line == MDIOSInterrupt::WakeUp; }
	}
	MDIOS_t MDIOS;
	Reference MDIOS_t::Reg(uint32 offset) const { return Reference(_MDIOS_BASE + offset); }
	bool MDIOS_t::Available() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		#if defined(CORE_CM4)
		// Only H74/75 dual-core parts provide the CM4/D2 ownership path used below.
		return (a == '4' || a == '5') && (b == '5' || b == '7');
		#else
		return (a == '2' && (b == '3' || b == '5')) || (a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3'));
		#endif
	}
	bool MDIOS_t::Accessible() const { return owned && state == MDIOSState::Ready; }
	bool MDIOS_t::setMode(const MDIOSConfig_t& value) {
		if (!Available() || value.port_address >= _MDIOS_REGISTER_COUNT) return false;
		RegisterGuard guard;
		if (callback_depth || (instance_owner && instance_owner != this)) return false;
		const bool clock_was_enabled = RCC[RCCReg::APB1HENR].bitof(_MDIOS_RCC_POSITION);
		RCC[RCCReg::APB1HENR].setof(_MDIOS_RCC_POSITION);
		if (!RCC[RCCReg::APB1HENR].bitof(_MDIOS_RCC_POSITION)) { state = MDIOSState::Error; return false; }
		const uint32 previous = Reg(_MDIOS_CR);
		// An enabled raw controller is not silently taken over by an unowned wrapper.
		if (!owned && (previous & _MDIOS_CR_EN)) {
			if (!clock_was_enabled) RCC[RCCReg::APB1HENR].setof(_MDIOS_RCC_POSITION, false);
			return false;
		}
		state = MDIOSState::Busy;
		instance_owner = this; owned = true;
		Reg(_MDIOS_CR) = (previous & ~uint32(_MDIOS_CR_EN | _MDIOS_CR_DPC | _MDIOS_CR_PORT_ADDRESS)) |
			(uint32(value.port_address) << _MDIOS_CR_PORT_ADDRESS_Pos) |
			(value.preamble_check ? 0U : _MDIOS_CR_DPC) | _MDIOS_CR_EN;
		config = value; state = MDIOSState::Ready; return true;
	}
	bool MDIOS_t::canMode() {
		RegisterGuard guard;
		if (!owned || callback_depth) return false;
		RCC[RCCReg::APB1HENR].setof(_MDIOS_RCC_POSITION);
		if (!RCC[RCCReg::APB1HENR].bitof(_MDIOS_RCC_POSITION)) { state = MDIOSState::Error; return false; }
		state = MDIOSState::Busy;
		Reg(_MDIOS_CR) &= ~uint32(_MDIOS_INTERRUPT_MASK | _MDIOS_CR_EN);
		Exti(_MDIOS_EXTI_MASK2).setof(_MDIOS_EXTI_BIT, false);
		Exti(_MDIOS_EXTI_PENDING2) = _MDIOS_EXTI_MASK;
		if (wake_configured) {
			Exti(_MDIOS_EXTI_RISING2).setof(_MDIOS_EXTI_BIT, false);
			Exti(_MDIOS_EXTI_FALLING2).setof(_MDIOS_EXTI_BIT, false);
		}
		NVIC.setAble(IRQ_MDIOS, false);
		NVIC.setAble(IRQ_MDIOS_WKUP, false);
		RCC[RCCReg::APB1HRSTR].setof(_MDIOS_RCC_POSITION);
		RCC[RCCReg::APB1HRSTR].setof(_MDIOS_RCC_POSITION, false);
		_ASM volatile("dsb sy" : : : "memory");
		RCC[RCCReg::APB1HENR].setof(_MDIOS_RCC_POSITION, false);
		wake_configured = owned = false; instance_owner = nullptr; state = MDIOSState::Reset; return true;
	}
	bool MDIOS_t::ReadRegister(byte index, uint16& value) {
		RegisterGuard guard;
		if (!Accessible() || index >= _MDIOS_REGISTER_COUNT) return false;
		value = uint16(Reg(_MDIOS_DIN_BASE + uint32(index) * _MDIOS_REGISTER_STRIDE));
		return true;
	}
	bool MDIOS_t::WriteRegister(byte index, uint16 value) {
		RegisterGuard guard;
		if (!Accessible() || index >= _MDIOS_REGISTER_COUNT) return false;
		Reg(_MDIOS_DOUT_BASE + uint32(index) * _MDIOS_REGISTER_STRIDE) = uint32(value);
		return true;
	}
	bool MDIOS_t::enAble(bool enable) {
		RegisterGuard guard;
		if (!Accessible() || callback_depth) return false;
		Reg(_MDIOS_CR).setof(_MDIOS_CR_EN_Pos, enable); return true;
	}
	uint32 MDIOS_t::getWriteFlags() const {
		RegisterGuard guard;
		return Accessible() ? uint32(Reg(_MDIOS_WRFR)) : 0;
	}
	uint32 MDIOS_t::getReadFlags() const {
		RegisterGuard guard;
		return Accessible() ? uint32(Reg(_MDIOS_RDFR)) : 0;
	}
	bool MDIOS_t::ClearWriteFlags(uint32 mask) {
		RegisterGuard guard;
		if (!Accessible()) return false;
		Reg(_MDIOS_CWRFR) = mask; return true;
	}
	bool MDIOS_t::ClearReadFlags(uint32 mask) {
		RegisterGuard guard;
		if (!Accessible()) return false;
		Reg(_MDIOS_CRDFR) = mask; return true;
	}
	bool MDIOS_t::enEvents(bool enable) { return enInterrupts(_MDIOS_INTERRUPT_MASK, enable); }
	uint32 MDIOS_t::getError() const {
		RegisterGuard guard;
		return Accessible() ? uint32(Reg(_MDIOS_SR)) & _MDIOS_ERROR_MASK : 0;
	}
	uint32 MDIOS_t::getInterrupts() const {
		RegisterGuard guard;
		return Accessible() ? uint32(Reg(_MDIOS_CR)) & _MDIOS_INTERRUPT_MASK : 0;
	}
	bool MDIOS_t::enInterrupts(uint32 mask, bool enable) {
		RegisterGuard guard;
		if (!Accessible() || (mask & ~uint32(_MDIOS_INTERRUPT_MASK))) return false;
		if (enable) Reg(_MDIOS_CR) |= mask; else Reg(_MDIOS_CR) &= ~mask;
		return true;
	}
	bool MDIOS_t::setWakeUpEdge(MDIOSWakeUpEdge edge) {
		if (edge != MDIOSWakeUpEdge::Rising && edge != MDIOSWakeUpEdge::Falling && edge != MDIOSWakeUpEdge::Both) return false;
		RegisterGuard guard;
		if (!Accessible() || callback_depth) return false;
		const bool was_enabled = Exti(_MDIOS_EXTI_MASK2).bitof(_MDIOS_EXTI_BIT);
		Exti(_MDIOS_EXTI_MASK2).setof(_MDIOS_EXTI_BIT, false);
		Exti(_MDIOS_EXTI_RISING2).setof(_MDIOS_EXTI_BIT, edge != MDIOSWakeUpEdge::Falling);
		Exti(_MDIOS_EXTI_FALLING2).setof(_MDIOS_EXTI_BIT, edge != MDIOSWakeUpEdge::Rising);
		wake_configured = true;
		Exti(_MDIOS_EXTI_MASK2).setof(_MDIOS_EXTI_BIT, was_enabled);
		return true;
	}
	bool MDIOS_t::enWakeUp(bool enable) {
		RegisterGuard guard;
		if (!Accessible() || callback_depth) return false;
		if (enable && !wake_configured && !setWakeUpEdge(MDIOSWakeUpEdge::Rising)) return false;
		Exti(_MDIOS_EXTI_MASK2).setof(_MDIOS_EXTI_BIT, enable); return true;
	}
	bool MDIOS_t::getWakeUpPending() const {
		RegisterGuard guard;
		return Accessible() && Exti(_MDIOS_EXTI_PENDING2).bitof(_MDIOS_EXTI_BIT);
	}
	bool MDIOS_t::ClearWakeUp() {
		RegisterGuard guard;
		if (!Accessible()) return false;
		Exti(_MDIOS_EXTI_PENDING2) = _MDIOS_EXTI_MASK;
		_ASM volatile("dsb sy" : : : "memory");
		return true;
	}
	bool MDIOS_t::GenerateWakeUp() {
		RegisterGuard guard;
		if (!Accessible()) return false;
		Exti(_MDIOS_EXTI_SOFTWARE2).setof(_MDIOS_EXTI_BIT); return true;
	}
	Request_t MDIOS_t::getRequest(MDIOSInterrupt line) const {
		if (!ValidLine(line)) return Request_None;
		return line == MDIOSInterrupt::Global ? IRQ_MDIOS : IRQ_MDIOS_WKUP;
	}
	void MDIOS_t::setInterruptPriority(byte preempt, byte sub_priority, MDIOSInterrupt line) const {
		RegisterGuard guard;
		if (Available() && ValidLine(line) && (!instance_owner || instance_owner == this)) NVIC.setPriority(getRequest(line), preempt, sub_priority);
	}
	bool MDIOS_t::enInterrupt(bool enable, MDIOSInterrupt line) const {
		RegisterGuard guard;
		if (!Accessible() || !ValidLine(line)) return false;
		NVIC.setAble(getRequest(line), enable); return true;
	}
	void MDIOS_t::Rupt() {
		RegisterGuard guard;
		if (!Accessible() || callback_depth) return;
		const uint32 control = Reg(_MDIOS_CR);
		const uint32 writes = (control & _MDIOS_CR_WRIE) ? uint32(Reg(_MDIOS_WRFR)) : 0;
		const uint32 reads = (control & _MDIOS_CR_RDIE) ? uint32(Reg(_MDIOS_RDFR)) : 0;
		const uint32 errors = (control & _MDIOS_CR_EIE) ? uint32(Reg(_MDIOS_SR)) & _MDIOS_ERROR_MASK : 0;
		// Acknowledge only the captured bits before calling user code; W1C registers must never use read-modify-write.
		if (writes) Reg(_MDIOS_CWRFR) = writes;
		if (reads) Reg(_MDIOS_CRDFR) = reads;
		if (errors) Reg(_MDIOS_CLRFR) = errors;
		_ASM volatile("dsb sy" : : : "memory");
		++callback_depth;
		if (writes && handler_master_write) handler_master_write(*this, writes, handler_context);
		if (reads && handler_master_read) handler_master_read(*this, reads, handler_context);
		if (errors && handler_error) handler_error(*this, errors, handler_context);
		--callback_depth;
	}
	void MDIOS_t::WakeUpRupt() {
		RegisterGuard guard;
		if (!Accessible() || callback_depth || !Exti(_MDIOS_EXTI_PENDING2).bitof(_MDIOS_EXTI_BIT)) return;
		Exti(_MDIOS_EXTI_PENDING2) = _MDIOS_EXTI_MASK;
		_ASM volatile("dsb sy" : : : "memory");
		++callback_depth;
		if (handler_wake_up) handler_wake_up(*this, handler_context);
		--callback_depth;
	}
	void DispatchMDIOSRupt(bool wake_up) {
		if (!instance_owner) return;
		if (wake_up) instance_owner->WakeUpRupt(); else instance_owner->Rupt();
	}
}
#endif
