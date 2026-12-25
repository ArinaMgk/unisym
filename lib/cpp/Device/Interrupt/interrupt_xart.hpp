#define _MCU_XART_TEMP
#include "../../../../inc/cpp/Device/UART"

using namespace uni;

#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
void _HandlerIRQ_XART(byte art_id);
#endif

_ESYM_C{
#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
	Handler_t FUNC_XART[16] = { 0 };


	void USART1_IRQHandler(void) { _HandlerIRQ_XART(1); }
	void USART2_IRQHandler(void) { _HandlerIRQ_XART(2); }
	void USART3_IRQHandler(void) { _HandlerIRQ_XART(3); }
	void UART4_IRQHandler(void) { _HandlerIRQ_XART(4); }
	void UART5_IRQHandler(void) { _HandlerIRQ_XART(5); }
	#if defined(_MCU_STM32F4x) || defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
	void USART6_IRQHandler(void) { _HandlerIRQ_XART(6); }
	#if defined(_MCU_STM32H7x)
	void UART9_IRQHandler(void) { _HandlerIRQ_XART(9); }
	void USART10_IRQHandler(void) { _HandlerIRQ_XART(10); }
	#endif
	#endif
	#if defined(_MCU_STM32H7x) || defined(_MPU_STM32MP13)
	void UART7_IRQHandler(void) { _HandlerIRQ_XART(7); }
	void UART8_IRQHandler(void) { _HandlerIRQ_XART(8); }
	#endif
	
#endif
}

#if defined(_MCU_STM32F1x) || defined(_MCU_STM32F4x)
void _HandlerIRQ_XART(byte art_id) {
	//{?} Instrument here to support OS ?
	#if defined(_HIS_INT)
	asserv(FUNC_XART[art_id])();
	#elif !defined(_MPU_STM32MP13)
	if (!XART.isSync(art_id)) return;//{TEMP}
	if ((*(USART_t*)XART[art_id])[XARTReg::SR].bitof(5)) { //aka __HAL_UART_GET_FLAG, 5 is USART_SR_RXNE
		asserv(FUNC_XART[art_id])();
	}
	// ... more
	//{?} Instrument here to support OS ?
	#endif
}
#elif defined(_MPU_STM32MP13)
void _HandlerIRQ_XART(byte art_id) {
	auto* xart = XART.isSync(art_id) ? static_cast<UART_t*>(static_cast<USART_t*>(XART[art_id]))
		: static_cast<UART_t*>(XART[art_id]);
	if (!xart || !xart->isAble()) return;
	if (xart->dma_active && xart->HandleDMAInterrupt()) return;

	Reflocal(flags) = (*xart)[XARTReg::ISR];
	Reflocal(cr1) = (*xart)[XARTReg::CR1];
	const bool rx_ready = USART_CR1_RXNEIE_REF(cr1) && (flags & USART_ISR_RXNE);
	const bool rx_active = xart->lock_r && USART_CR3_EIE((*xart));
	bool notify = false;
	if (rx_active && (flags & (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE))) {
		(*xart)[XARTReg::ICR] = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_ORECF;
		if (rx_ready) (void)_IMM((*xart)[XARTReg::RDR]);
		xart->error = "RX";
		xart->abortReceive();
		notify = true;
	}
	else if (rx_ready) {
		if (rx_active) {
			const uint32 data = (*xart)[XARTReg::RDR] & xart->mask;
			auto* buffer = (byte*)xart->rx_buffer.address;
			buffer[xart->rx_pointer++] = byte(data);
			if (xart->mask > 0xFFU)
				buffer[xart->rx_pointer++] = byte(data >> 8);
			if (xart->rx_pointer >= xart->rx_buffer.length) {
				xart->abortReceive();
				notify = true;
			}
		}
		else if (!xart->lock_r) {
			notify = true;
		}
	}

	if (xart->lock_t && (cr1 & USART_CR1_TXEIE) && (flags & USART_ISR_TXE)) {
		auto* buffer = (const byte*)xart->tx_buffer.address;
		uint32 data = buffer[xart->tx_pointer++];
		if (xart->mask > 0xFFU)
			data |= uint32(buffer[xart->tx_pointer++]) << 8;
		(*xart)[XARTReg::TDR] = data & xart->mask;
		if (xart->tx_pointer >= xart->tx_buffer.length) {
			(*xart)[XARTReg::CR1] &= ~USART_CR1_TXEIE;
			(*xart)[XARTReg::CR1] |= USART_CR1_TCIE;
		}
	}
	else if (xart->lock_t && (cr1 & USART_CR1_TCIE) && USART_ISR_TC_REF(flags)) {
		(*xart)[XARTReg::ICR] = USART_ICR_TCCF;
		xart->abortTransmit();
		notify = true;
	}
	if ((flags & USART_ISR_WUF) && ((*xart)[XARTReg::CR3] & USART_CR3_WUFIE)) {
		(*xart)[XARTReg::ICR] = USART_ICR_WUCF;
		notify = true;
	}
	if (notify) asserv(FUNC_XART[art_id])();
}
#elif defined(_MCU_STM32H7x)
template<class XART_T>
// AKA HAL_UART_IRQHandler
static void _HandlerIRQ_XART_H7(byte art_id, XART_T& xart) {
	Reflocal(isrflags) = xart[XARTReg::ISR];
	Reflocal(cr1its) = xart[XARTReg::CR1];
	Reflocal(cr3its) = xart[XARTReg::CR3];
	uint32 errorflags = (isrflags & _IMM(USART_ISR_PE | USART_ISR_FE | USART_ISR_ORE | USART_ISR_NE));
	if (!errorflags) {
		if ((isrflags & USART_ISR_RXNE) && (USART_CR1_RXNEIE_REF(cr1its) || (USART_CR3_RXFTIE_REF(cr3its))))
		{
			xart.innHandlerByInterrupt();
			// Transceive(Rupt) mode: both lock_r and lock_t active;
			// do NOT return yet — continue to TXE handler below
			if (!(xart.lock_r && xart.lock_t)) {
				asserv(FUNC_XART[art_id])(); return;
			}
			// Fall through: TXE may also be pending in Transceive mode
		}
	}
	//
	bool err_ore = false;
	if ((USART_CR3_RXFTIE_REF(cr3its) | USART_CR3_EIE_REF(cr3its))
		|| ( USART_CR1_RXNEIE_REF(cr1its) | USART_CR1_PEIE_REF(cr1its) ) )
	{
		if ((isrflags & USART_ISR_PE) && USART_CR1_PEIE_REF(cr1its))
		{
			xart[XARTReg::ICR] = USART_ICR_PECF;
			xart.error = "PE";
		}
		if ((isrflags & USART_ISR_FE) && USART_CR3_EIE_REF(cr3its))
		{
			xart[XARTReg::ICR] = USART_ICR_FECF;
			xart.error = "FE";
		}
		if ((isrflags & USART_ISR_NE) && USART_CR3_EIE_REF(cr3its))
		{
			xart[XARTReg::ICR] = USART_ICR_NCF;
			xart.error = "NE";
		}
		if ((isrflags & USART_ISR_ORE)
			&& (USART_CR1_RXNEIE_REF(cr1its) ||
				USART_CR3_RXFTIE_REF(cr3its) ||
				USART_CR3_EIE_REF(cr3its)))
		{
			xart[XARTReg::ICR] = USART_ICR_ORECF;
			err_ore = true;
			xart.error = "ORE";
		}
		// call back
		if (xart.error)
		{
			/* UART in mode Receiver */
			if (isrflags & USART_ISR_RXNE
				&& (USART_CR1_RXNEIE_REF(cr1its)
					|| USART_CR3_RXFTIE_REF(cr3its)))
			{
				xart.innHandlerByInterrupt();
			}
			/* If Overrun error occurs, or if any error occurs in DMA mode reception, consider error as blocking */
			if (err_ore || (xart[XARTReg::CR3] & USART_CR3_DMAR))
			{
				/* Blocking error : transfer is aborted
				 Set the UART state ready to be able to start again the process,
				 Disable Rx Interrupts, and disable Rx DMA request, if ongoing */
				// UART_EndRxTransfer
				xart.abortReceive();
#if 0 //{TODO}
				/* Disable the UART DMA Rx request if enabled */
				if (xart[XARTReg::CR3] & USART_CR3_DMAR)
				{
					xart[XARTReg::CR3] &= ~_IMM(USART_CR3_DMAR);
					/* Abort the UART DMA Rx channel */
					if (huart->hdmarx != NULL)
					{
						/* Set the UART DMA Abort callback :
						 will lead to call HAL_UART_ErrorCallback() at end of DMA abort procedure */
						huart->hdmarx->XferAbortCallback = UART_DMAAbortOnError;

						/* Abort DMA RX */
						if (HAL_DMA_Abort_IT(huart->hdmarx) != HAL_OK)
						{
							/* Call Directly huart->hdmarx->XferAbortCallback function in case of error */
							huart->hdmarx->XferAbortCallback(huart->hdmarx);
						}
					}
					else
					{
					  /* Call user error callback */
						HAL_UART_ErrorCallback(huart);
					}
				}
				else {
					HAL_UART_ErrorCallback(huart);
				}
#endif
			}
			else
			{
				/* Non Blocking error : transfer could go on.
				 Error is notified to user through user error callback */
				//{} HAL_UART_ErrorCallback(huart);
				xart.error = NULL;
			}
		}
		asserv(FUNC_XART[art_id])();
		// Transceive mode: do NOT return, fall through to TXE/TC handlers
		if (!(xart.lock_r && xart.lock_t)) return;
	} /* End if some error occurs */
	if ((isrflags & USART_ISR_WUF) && (cr3its & USART_CR3_WUFIE))
	{
		xart[XARTReg::ICR] = USART_ICR_WUCF;
		/* Set the UART state ready to be able to start again the process */
		// huart->gState = HAL_UART_STATE_READY;
		// huart->RxState = HAL_UART_STATE_READY;
		//{} HAL_UARTEx_WakeupCallback(huart);
		asserv(FUNC_XART[art_id])(); return;
	}
	/* UART in mode Transmitter ------------------------------------------------*/
	if ((isrflags & USART_ISR_TXE) && ((cr1its & USART_CR1_TXEIE) || cr3its & USART_CR3_TXFTIE))
	{
		// UART_Transmit_IT(huart)
		xart.outHandlerByInterrupt();
		asserv(FUNC_XART[art_id])(); return;
	}

	/* UART in mode Transmitter (transmission end) -----------------------------*/
	if (USART_ISR_TC_REF(isrflags) && (cr1its & USART_CR1_TCIE))
	{
		// UART_EndTransmit_IT(huart)
		xart.outDoneHandlerByInterrupt();
		asserv(FUNC_XART[art_id])(); return;
	}
	/* UART TX FIFO Empty  -----------------------------------------------------*/
	if ((isrflags & USART_ISR_TXFE) && (cr1its & USART_CR1_TXFEIE))
	{
		xart[XARTReg::CR1] &= ~USART_CR1_TXFEIE;
	}
	asserv(FUNC_XART[art_id])();
}
void _HandlerIRQ_XART(byte art_id) _Comment("AKA HAL_UART_IRQHandler") {
	if (!XART[art_id]) return;
	if (UART_t::DispatchMode(art_id)) return;
	if (XART.isSync(art_id)) {
		_HandlerIRQ_XART_H7(art_id, *(USART_t*)XART[art_id]);
	}
	else {
		_HandlerIRQ_XART_H7(art_id, *(UART_t*)XART[art_id]);
	}
}
#endif

















