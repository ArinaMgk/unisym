// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Ethernet
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../../inc/cpp/Device/Network/ETH.hpp"
#if defined(_MCU_STM32H7x)
extern "C" void ETH_IRQHandler() {
	uni::ETH_t* device = uni::ETH_t::active_device;
	if (device) device->IRQHandler();
}
extern "C" void ETH_WKUP_IRQHandler() { ETH_IRQHandler(); }
#endif
