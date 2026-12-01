#include "../../../../inc/cpp/Device/BDMA"

using namespace uni;

#if defined(_MCU_STM32H7x)
_ESYM_C {
	void BDMA_Channel0_IRQHandler(void) { BDMA.HandleIRQ(0); }
	void BDMA_Channel1_IRQHandler(void) { BDMA.HandleIRQ(1); }
	void BDMA_Channel2_IRQHandler(void) { BDMA.HandleIRQ(2); }
	void BDMA_Channel3_IRQHandler(void) { BDMA.HandleIRQ(3); }
	void BDMA_Channel4_IRQHandler(void) { BDMA.HandleIRQ(4); }
	void BDMA_Channel5_IRQHandler(void) { BDMA.HandleIRQ(5); }
	void BDMA_Channel6_IRQHandler(void) { BDMA.HandleIRQ(6); }
	void BDMA_Channel7_IRQHandler(void) { BDMA.HandleIRQ(7); }
	void BDMA2_Channel0_IRQHandler(void) { BDMA2.HandleIRQ(0); }
	void BDMA2_Channel1_IRQHandler(void) { BDMA2.HandleIRQ(1); }
	void BDMA2_Channel2_IRQHandler(void) { BDMA2.HandleIRQ(2); }
	void BDMA2_Channel3_IRQHandler(void) { BDMA2.HandleIRQ(3); }
	void BDMA2_Channel4_IRQHandler(void) { BDMA2.HandleIRQ(4); }
	void BDMA2_Channel5_IRQHandler(void) { BDMA2.HandleIRQ(5); }
	void BDMA2_Channel6_IRQHandler(void) { BDMA2.HandleIRQ(6); }
	void BDMA2_Channel7_IRQHandler(void) { BDMA2.HandleIRQ(7); }
	// RM0455: BDMA1 channels 0..7 share IRQ 154; each channel checks its own enabled flags.
	void BDMA1_IRQHandler(void) {
		for (byte channel = 0; channel < _BDMA_CHANNEL_COUNT; ++channel) BDMA1.HandleIRQ(channel);
	}
}
#endif
