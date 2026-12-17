
#include "../../../../inc/cpp/interrupt"
#include "../../../../inc/cpp/Device/SD.hpp"
#include "../../../../inc/cpp/Device/Storage/SD-PARA.h"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/ISO_IEC_STD/type_traits"
#endif

using namespace uni;

#if defined(_MPU_STM32MP13) || defined(_MCU_STM32H7x)

_ESYM_C void SDMMC1_IRQHandler(void) { _HandlerIRQ_SDMMCx(SDCard1); }
_ESYM_C void SDMMC2_IRQHandler(void) { _HandlerIRQ_SDMMCx(SDCard2); }

//{TODO} BUSY BIT

// AKA HAL_SD_IRQHandler / HAL_MMC_IRQHandler
template <typename T>
void uni::_HandlerIRQ_SDMMCx(T& sd)
{
	uint32 errorstate = SDMMC_ERROR_NONE;
	stduint context = _IMM(sd.Context);
#if defined(_MCU_STM32H7x)
	if constexpr (IsSame<T, SecureDigitalCard_t>::value) {
		if ((context & _IMM(SDContext::DMA)) && !sd.dma_completed.load(MemoryOrder_Acquire)) {
			// WaitDMA owns teardown after it masks the transfer interrupts.
			if (!sd[SDReg::MASK].bitof(8)) return;

			// RM0433: IDMATE can accompany DATAEND, and MASK bit 27 is reserved.
			const uint32 status = sd[SDReg::STA];
			if (status & _IMM1S(1)) errorstate |= SDMMC_ERROR_DATA_CRC_FAIL;
			if (status & _IMM1S(3)) errorstate |= SDMMC_ERROR_DATA_TIMEOUT;
			if (status & _IMM1S(4)) errorstate |= SDMMC_ERROR_TX_UNDERRUN;
			if (status & _IMM1S(5)) errorstate |= SDMMC_ERROR_RX_OVERRUN;
			if (status & _IMM1S(27)) errorstate |= SDMMC_ERROR_DMA;
			if (errorstate == SDMMC_ERROR_NONE && !(status & _IMM1S(8))) return;

			sd[SDReg::MASK] &= ~sd.dma_interrupts;
			sd[SDReg::CMD].rstof(6);
			const bool writing = context & (_IMM(SDContext::WRITE_SINGLE_BLOCK) | _IMM(SDContext::WRITE_MULTIPLE_BLOCK));
			const bool multiple = context & (_IMM(SDContext::READ_MULTIPLE_BLOCK) | _IMM(SDContext::WRITE_MULTIPLE_BLOCK));
			const bool failed = errorstate != SDMMC_ERROR_NONE;
			if (multiple || (failed && !(status & _IMM1S(8)))) {
				if (failed) sd[SDReg::DCTRL].setof(13);// Reset the FIFO before aborting.
				uint32 stop_error = SDMMC_ERROR_NONE;
				sd.SDMMC_CmdStopTransfer(&stop_error);
				errorstate |= stop_error;
			}
			sd[SDReg::IDMACTRL] = 0;
			sd[SDReg::DCTRL] = 0;
			sd[SDReg::DLEN] = 0;
			if (sd[SDReg::STA].bitof(27)) errorstate |= SDMMC_ERROR_DMA;
			sd[SDReg::ICR] = sd.dma_data_flags | sd.dma_command_flags;
			sd.Context = SDContext::NONE;
			sd.dma_error = errorstate;
			sd.dma_completed.store(true, MemoryOrder_Release);

			if (errorstate != SDMMC_ERROR_NONE) {
				if (sd.ErrorHandler) sd.ErrorHandler();
			}
			else if (writing) {
				if (sd.TxCpltHandler) sd.TxCpltHandler();
			}
			else if (sd.RxCpltHandler) sd.RxCpltHandler();
			return;
		}
	}
#endif
	/* Check for SDMMC interrupt flags */
	if (sd[SDReg::STA].bitof(15) //SDMMC_FLAG_RXFIFOHF
		&& ((context & _IMM(SDContext::IT))))
		sd.SD_Read_IT();

	else if (sd[SDReg::STA].bitof(8))// SDMMC_FLAG_DATAEND
	{
		sd[SDReg::ICR] = _IMM1S(8); // SDMMC_CLEAR_FLAG_DATAEND

		// __HAL_SD_DISABLE_IT(hsd, SDMMC_IT_DATAEND | SDMMC_IT_DCRCFAIL | SDMMC_IT_DTIMEOUT | SDMMC_IT_TXUNDERR | SDMMC_IT_RXOVERR | SDMMC_IT_TXFIFOHE | SDMMC_IT_RXFIFOHF);
		sd[SDReg::MASK] &= ~(((0x1UL << (8U)) | (0x1UL << (1U)) | (0x1UL << (3U)) | (0x1UL << (4U)) | (0x1UL << (5U)) | (0x1UL << (14U)) | (0x1UL << (15U))));

		// __HAL_SD_DISABLE_IT(hsd, SDMMC_IT_IDMABTC);
		sd[SDReg::MASK] &= ~(((0x1UL << (28U))));

		sd[SDReg::CMD].rstof(6);// __SDMMC_CMDTRANS_DISABLE: SDMMC_CMD_CMDTRANS

		if ((context & _IMM(SDContext::IT)))
		{
			if (((context & _IMM(SDContext::READ_MULTIPLE_BLOCK)) != 0U)
				|| ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)) != 0U))
			{
				if (!sd.SDMMC_CmdStopTransfer(&errorstate))
				{
					if (sd.ErrorHandler) sd.ErrorHandler();
					return;
				}
			}
			// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_STATIC_DATA_FLAGS)
			sd[SDReg::ICR] = (_IMM1S(1U)) | (_IMM1S(3U)) | (_IMM1S(4U)) | (_IMM1S(5U)) | (_IMM1S(8U)) | (_IMM1S(9U)) | (_IMM1S(10U)) | (_IMM1S(11U)) | (_IMM1S(27U)) | (_IMM1S(28U));

			sd.Context = (SDContext::NONE);
			if (((context & _IMM(SDContext::READ_SINGLE_BLOCK)) != 0U) || ((context & _IMM(SDContext::READ_MULTIPLE_BLOCK)) != 0U))
			{
				if (sd.RxCpltHandler) sd.RxCpltHandler();
			}
			else
			{
				if (sd.TxCpltHandler) sd.TxCpltHandler();
			}
		}
		else if ((context & _IMM(SDContext::DMA)) != 0U)
		{
			sd[SDReg::DLEN] = 0;
			sd[SDReg::DCTRL] = 0;
			sd[SDReg::IDMACTRL] = 0; // SDMMC_DISABLE_IDMA;

			/* Stop Transfer for Write Multi blocks or Read Multi blocks */
			if (((context & _IMM(SDContext::READ_MULTIPLE_BLOCK)) != 0U)
				|| ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)) != 0U))
			{
				if (!sd.SDMMC_CmdStopTransfer(&errorstate))
				{
					sd.Context = (SDContext::NONE);
					if (sd.ErrorHandler) sd.ErrorHandler();
					return;
				}
			}
			// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_STATIC_DATA_FLAGS)
			sd[SDReg::ICR] = (_IMM1S(1U)) | (_IMM1S(3U)) | (_IMM1S(4U)) | (_IMM1S(5U)) | (_IMM1S(8U)) | (_IMM1S(9U)) | (_IMM1S(10U)) | (_IMM1S(11U)) | (_IMM1S(27U)) | (_IMM1S(28U));
			sd.Context = (SDContext::NONE);
			if (((context & _IMM(SDContext::WRITE_SINGLE_BLOCK)) != 0U)
				|| ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)) != 0U))
			{
				if (sd.TxCpltHandler) sd.TxCpltHandler();
			}
			if (((context & _IMM(SDContext::READ_SINGLE_BLOCK)) != 0U) || ((context & _IMM(SDContext::READ_MULTIPLE_BLOCK)) != 0U))
			{
				if (sd.RxCpltHandler) sd.RxCpltHandler();
			}
		}
	}
	else if (sd[SDReg::STA].bitof(14) // SDMMC_FLAG_TXFIFOHE
		&& ((context & _IMM(SDContext::IT))))
		sd.SD_Write_IT();

	// else if (__HAL_SD_GET_FLAG(hsd, SDMMC_FLAG_DCRCFAIL | SDMMC_FLAG_DTIMEOUT | SDMMC_FLAG_RXOVERR | SDMMC_FLAG_TXUNDERR) != RESET)
	else if (((sd[SDReg::STA] & (((0x1UL << (1U)) | (0x1UL << (3U)) | (0x1UL << (5U)) | (0x1UL << (4U))))) != 0U))
	{
		/* Set Error code */
		if (sd[SDReg::STA].bitof(1))// DCRCFAIL
		{
			errorstate |= SDMMC_ERROR_DATA_CRC_FAIL;
		}
		if (sd[SDReg::STA].bitof(3))// SDMMC_FLAG_DTIMEOUT
		{
			errorstate |= SDMMC_ERROR_DATA_TIMEOUT;
		}
		if (sd[SDReg::STA].bitof(5))// RXOVERR
		{
			errorstate |= SDMMC_ERROR_RX_OVERRUN;
		}
		if (sd[SDReg::STA].bitof(4))// TXUNDERR
		{
			errorstate |= SDMMC_ERROR_TX_UNDERRUN;
		}
		// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_STATIC_DATA_FLAGS)
		sd[SDReg::ICR] = (_IMM1S(1U)) | (_IMM1S(3U)) | (_IMM1S(4U)) | (_IMM1S(5U)) | (_IMM1S(8U)) | (_IMM1S(9U)) | (_IMM1S(10U)) | (_IMM1S(11U)) | (_IMM1S(27U)) | (_IMM1S(28U));

		/* Disable all interrupts */
		// __HAL_SD_DISABLE_IT(hsd, SDMMC_IT_DATAEND | SDMMC_IT_DCRCFAIL | SDMMC_IT_DTIMEOUT | SDMMC_IT_TXUNDERR | SDMMC_IT_RXOVERR);
		sd[SDReg::MASK] &= ~(((0x1UL << (8U)) | (0x1UL << (1U)) | (0x1UL << (3U)) | (0x1UL << (4U)) | (0x1UL << (5U))));

		sd[SDReg::CMD].rstof(6);// __SDMMC_CMDTRANS_DISABLE(hsd->Instance);
		sd[SDReg::DCTRL] |= _IMM1S(13);// SDMMC_DCTRL_FIFORST;
		sd[SDReg::CMD] |= _IMM1S(7);//SDMMC_CMD_CMDSTOP;
		sd.SDMMC_CmdStopTransfer(&errorstate);
		sd[SDReg::CMD] &= ~_IMM1S(7);//(SDMMC_CMD_CMDSTOP);
		sd[SDReg::ICR] = (((0x1UL << (11U))));// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_FLAG_DABORT);

		if ((context & _IMM(SDContext::IT)) != 0U)
		{
			sd.Context = (SDContext::NONE);
			if (sd.ErrorHandler) sd.ErrorHandler();
			return;
		}
		else if ((context & _IMM(SDContext::DMA)) != 0U)
		{
			if (errorstate != SDMMC_ERROR_NONE)
			{
				// Context stays set so WaitDMA reports the failure instead of a silent success with the wrong data
				/* Disable Internal DMA */
				sd[SDReg::MASK].rstof(28); // __HAL_SD_DISABLE_IT(hsd, SDMMC_IT_IDMABTC);
				sd[SDReg::IDMACTRL] = 0; // SDMMC_DISABLE_IDMA;
				if (sd.ErrorHandler) sd.ErrorHandler();
				return;// WaitDMA ends the abort and clears the flags
			}
			sd.Context = (SDContext::NONE);
		}
	}

	else if (sd[SDReg::STA].bitof(28))
	{
		// __HAL_SD_CLEAR_FLAG(hsd, SDMMC_FLAG_IDMABTC);
		sd[SDReg::ICR] = _IMM1S(28);// SDMMC_FLAG_IDMABTC
#if defined(_MPU_STM32MP13)
		if ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)))
		{
			if (sd.Write_DMALnkLstBufCpltHandler) sd.Write_DMALnkLstBufCpltHandler();
		}
		else /* _IMM(SDContext::READ_MULTIPLE_BLOCK */
		{
			if (sd.Read_DMALnkLstBufCpltHandler) sd.Read_DMALnkLstBufCpltHandler();
		}
#elif defined(_MCU_STM32H7x)
		// IDMABACT: 0 -> buffer0 active (buffer1 done); 1 -> buffer1 active (buffer0 done)
		if (sd[SDReg::IDMACTRL].bitof(2) == 0)
		{
			if ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)) != 0U) {
				if (sd.Write_DMADoubleBuffer1CpltHandler) sd.Write_DMADoubleBuffer1CpltHandler();
			}
			else if (sd.Read_DMADoubleBuffer1CpltHandler) sd.Read_DMADoubleBuffer1CpltHandler();
		}
		else
		{
			if ((context & _IMM(SDContext::WRITE_MULTIPLE_BLOCK)) != 0U) {
				if (sd.Write_DMADoubleBuffer0CpltHandler) sd.Write_DMADoubleBuffer0CpltHandler();
			}
			else if (sd.Read_DMADoubleBuffer0CpltHandler) sd.Read_DMADoubleBuffer0CpltHandler();
		}
#endif
	}
}

// explicit instantiation for the two card device types
template void uni::_HandlerIRQ_SDMMCx(SecureDigitalCard_t&);
template void uni::_HandlerIRQ_SDMMCx(MultiMediaCard_t&);

#endif



