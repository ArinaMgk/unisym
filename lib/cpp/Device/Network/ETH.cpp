// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Ethernet
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#include "../../../../inc/cpp/Device/Network/ETH.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/NVIC"
#include "../../../../inc/cpp/Device/SysTick"
#include "../../../../inc/cpp/Device/Cache"
#include "../../../../inc/c/prochip/CortexM7.h"
extern "C" char _IDN_BOARD[16];
namespace uni {
	ETH_t ETH1;
	ETH_t* volatile ETH_t::active_device = nullptr;
	namespace {
		class InterruptGuard {
			stduint mask;
		public:
			InterruptGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~InterruptGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		const auto device_present = []() {
			return _IDN_BOARD[0] == 'S' && _IDN_BOARD[5] == 'H' && _IDN_BOARD[6] == '7' &&
			(_IDN_BOARD[7] == '2' || _IDN_BOARD[7] == '3' || _IDN_BOARD[7] == '4' || _IDN_BOARD[7] == '5');
		};
		const auto modify_bits = [](Reference_T<uint32> reg, uint32 clear, uint32 set) {
			uint32 value = reg;
			Reference_T<uint32> bits((pureptr_t)&value);
			for (byte bit = 0; bit < 32; ++bit) {
				const uint32 mask = uint32(1) << bit;
				if ((clear | set) & mask) bits.setof(bit, (set & mask) != 0);
			}
			reg = value;
		};
	}
	bool ETH_t::setMode(const ETHConfig_t& config) {
		if (!device_present()) { error_code = _ETH_ERROR_PARAM; return false; }
		if (!config.mac_addr || !config.tx_desc || !config.rx_desc || !config.rx_buff_len || config.rx_buff_len > 0x3FFCU || (config.rx_buff_len & 3U) ||
		((stduint)config.tx_desc & 3U) || ((stduint)config.rx_desc & 3U) ||
		(config.media_interface != ETHInterface::MII && config.media_interface != ETHInterface::RMII)) {
			error_code = _ETH_ERROR_PARAM; return false;
		}
		if (active_device && active_device != this && active_device->state != ETHState::Reset) return false;
		active_device = this;
		configuration = config;
		uint64 tickstart;
		if(state == ETHState::Reset)
		{
			enClock();
		}
		state = ETHState::Busy;
		setLinkState(Network::LinkState::Unknown);
		RCC[RCCReg::APB4ENR].setof(_ETH_RCC_SYSCFG_POS);
		(void)uint32(RCC[RCCReg::APB4ENR]);
		__DSB();
		if(configuration.media_interface == ETHInterface::MII)
		{
			SYSCFG->setETHInterface(ETHInterface::MII);
		}
		else
		{
			SYSCFG->setETHInterface(ETHInterface::RMII);
		}
		// Complete the APB4 interface selection before resetting the MAC clock domains.
		__DSB();
		(void)uint32(Reference_T<uint32>((pureptr_t)&SYSCFG->PMCR));
		__DSB();
		modify_bits(self[ETHReg::DMAMR], 0U, _ETH_DMAMR_SWR);
		tickstart = SysTick::getTick();
		while ((uint32(self[ETHReg::DMAMR]) & (_ETH_DMAMR_SWR)))
		{
			if(((SysTick::getTick() - tickstart ) > _ETH_SWRESET_TIMEOUT))
			{
				error_code = _ETH_ERROR_TIMEOUT;
				state = ETHState::Error;
				return false;
			}
		}
		ConfigureMDIOClock();
		(self[ETHReg::MAC1USTCR] = ((RCC.getFrequencyHCLK() / _ETH_MAC_US_TICK) - 1));
		ConfigureMACDMA();
		modify_bits(self[ETHReg::DMACCR], _ETH_DMACCR_DSL, _ETH_DMACCR_DSL_64BIT);
		if ((configuration.rx_buff_len % 4) != 0)
		{
			error_code = _ETH_ERROR_PARAM;
			state = ETHState::Error;
			return false;
		}
		else
		{
			modify_bits(self[ETHReg::DMACRCR], _ETH_DMACRCR_RBSZ, ((configuration.rx_buff_len) << 1));
		}
		InitializeTransmitDescriptors();
		InitializeReceiveDescriptors();
		self[ETHReg::MACA0HR] = ((configuration.mac_addr[5] << 8) | configuration.mac_addr[4]);
		self[ETHReg::MACA0LR] = ((uint32(configuration.mac_addr[3]) << 24) | (configuration.mac_addr[2] << 16) | (configuration.mac_addr[1] << 8) | configuration.mac_addr[0]);
		error_code = _ETH_ERROR_NONE;
		state = ETHState::Ready;
		receive_state = ETHState::Ready;
		return true;
	}

	bool ETH_t::canMode() {
		state = ETHState::Busy;
		enInterrupt(false);
		enClock(false);
		setLinkState(Network::LinkState::Down);
		state= ETHState::Reset;
		receive_state = ETHState::Reset;
		if (active_device == this) active_device = nullptr;
		return true;
	}

	bool ETH_t::setReceiveBuffer(uint32 index, uint8 *buffer1, uint8 *buffer2) {
		if((buffer1 == nullptr) || (index >= _ETH_RX_DESC_CNT) || ((stduint)buffer1 & 3U) || ((stduint)buffer2 & 3U))
		{
			error_code = _ETH_ERROR_PARAM;
			return false;
		}
		if (state == ETHState::Reset || !receive_descriptors.rx_desc[index]) return false;
		ETHDescriptor *dmarxdesc = (ETHDescriptor *)receive_descriptors.rx_desc[index];
		(dmarxdesc->DESC0 = (uint32)buffer1);
		(dmarxdesc->backup_addr0 = (uint32)buffer1);
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_BUF1V);
		if(buffer2 != nullptr)
		{
			(dmarxdesc->DESC2 = (uint32)buffer2);
			(dmarxdesc->backup_addr1 = (uint32)buffer2);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_BUF2V);
		}
		__DMB();
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_OWN);
		return true;
	}

	uint8 ETH_t::getReceiveReady() {
		if (state == ETHState::Reset) return 0;
		ETHReceiveDescriptorList *dmarxdesclist = &receive_descriptors;
		uint32 descidx = dmarxdesclist->cur_rx_desc;
		ETHDescriptor *dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
		uint32 descscancnt = 0;
		uint32 appdesccnt = 0, firstappdescidx = 0;
		if(dmarxdesclist->app_desc_nbr != 0)
		{
			return 0;
		}
		dmarxdesclist->app_context_desc = 0;
		while(((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_OWN)) == (uint32)0U) && (descscancnt < _ETH_RX_DESC_CNT))
		{
			__DMB();
			descscancnt++;
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_LD)) != (uint32)0U)
			{
				appdesccnt += 1U;
				if(appdesccnt == 1)
				{
					(firstappdescidx = descidx);
				}
				(descidx = (descidx + 1) % _ETH_RX_DESC_CNT);
				dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
				if(((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_OWN))  == (uint32)0U) &&
				((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_CTXT))  != (uint32)0U))
				{
					dmarxdesclist->app_context_desc = 1;
					(descidx = (descidx + 1) % _ETH_RX_DESC_CNT);
				}
				dmarxdesclist->cur_rx_desc = descidx;
				dmarxdesclist->first_app_desc = firstappdescidx;
				dmarxdesclist->app_desc_nbr = appdesccnt;
				return 1;
			}
			else if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_FD)) != (uint32)0U)
			{
				(firstappdescidx = descidx);
				appdesccnt = 1U;
				(descidx = (descidx + 1U) % _ETH_RX_DESC_CNT);
				dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
			}
			else
			{
				appdesccnt += 1U;
				(descidx = (descidx + 1U) % _ETH_RX_DESC_CNT);
				dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
			}
		}
		if(appdesccnt > 0)
		{
			descidx = firstappdescidx;
			dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
			for(descscancnt = 0; descscancnt < appdesccnt; descscancnt++)
			{
				(dmarxdesc->DESC0 = dmarxdesc->backup_addr0);
				(dmarxdesc->DESC3 = _ETH_DMARXNDESCRF_BUF1V);
				if (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->backup_addr1))) != ((uint32)0U))
				{
					(dmarxdesc->DESC2 = dmarxdesc->backup_addr1);
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_BUF2V);
				}
				__DMB();
				if(dmarxdesclist->it_mode != ((uint32)0U))
				{
					__DMB();
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_IOC);
				}
				__DMB();
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_OWN);
				(descidx = (descidx + 1) % _ETH_RX_DESC_CNT);
				dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
			}
		}
		dmarxdesclist->app_desc_nbr = 0U;
		return 0;
	}

	bool ETH_t::getReceiveBuffer(ETHBuffer *buffers) {
		if (!buffers || state == ETHState::Reset) { error_code = _ETH_ERROR_PARAM; return false; }
		ETHReceiveDescriptorList *dmarxdesclist = &receive_descriptors;
		uint32 descidx = dmarxdesclist->first_app_desc;
		uint32 index, accumulatedlen = 0, lastdesclen;
		volatile const ETHDescriptor *dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
		ETHBuffer *rxbuff = buffers;
		if(dmarxdesclist->app_desc_nbr ==0)
		{
			if(getReceiveReady() == 0)
			{
				return false;
			}
		}
		descidx = dmarxdesclist->first_app_desc;
		__DMB();
		dmarxdesc = (ETHDescriptor*)dmarxdesclist->rx_desc[descidx];
		for(index = 0; index < (dmarxdesclist->app_desc_nbr - 1); index++)
		{
			if(dmarxdesc->backup_addr1 != 0)
			{
				if(rxbuff == nullptr)
				{
					return false;
				}
				rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr0;
				rxbuff->len = configuration.rx_buff_len;
				rxbuff = (ETHBuffer *)rxbuff->next;
				if(rxbuff == nullptr)
				{
					return false;
				}
				rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr1;
				rxbuff->len =  configuration.rx_buff_len;
			}
			else
			{
				rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr0;
				rxbuff->len =  configuration.rx_buff_len;
			}
			accumulatedlen = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_PL));
			(descidx = (descidx + 1) % _ETH_RX_DESC_CNT);
			dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
			rxbuff = (ETHBuffer *)rxbuff->next;
		}
		if(rxbuff == nullptr)
		{
			return false;
		}
		lastdesclen = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_PL)) - accumulatedlen;
		if(lastdesclen <= configuration.rx_buff_len)
		{
			rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr0;
			rxbuff->len = lastdesclen;
		}
		else if(dmarxdesc->backup_addr1 != 0)
		{
			rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr0;
			rxbuff->len = configuration.rx_buff_len;
			rxbuff = (ETHBuffer *)rxbuff->next;
			if(rxbuff == nullptr)
			{
				return false;
			}
			rxbuff->buffer = (uint8 *) dmarxdesc->backup_addr1;
			rxbuff->len =  lastdesclen - (configuration.rx_buff_len);
		}
		else
		{
			return false;
		}
		return true;
	}

	bool ETH_t::getReceiveLength(uint32 *length) {
		if (!length || state == ETHState::Reset) { error_code = _ETH_ERROR_PARAM; return false; }
		ETHReceiveDescriptorList *dmarxdesclist = &receive_descriptors;
		uint32 descidx = dmarxdesclist->first_app_desc;
		volatile const ETHDescriptor *dmarxdesc;
		if(dmarxdesclist->app_desc_nbr ==0)
		{
			if(getReceiveReady() == 0)
			{
				return false;
			}
		}
		descidx = dmarxdesclist->first_app_desc;
		__DMB();
		(descidx = (descidx + (dmarxdesclist->app_desc_nbr-1)) % _ETH_RX_DESC_CNT);
		dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
		*length = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_PL));
		return true;
	}

	bool ETH_t::getReceiveInfo(ETHReceiveInfo *info) {
		if (!info || state == ETHState::Reset) { error_code = _ETH_ERROR_PARAM; return false; }
		ETHReceiveDescriptorList *dmarxdesclist = &receive_descriptors;
		uint32 descidx = dmarxdesclist->first_app_desc;
		volatile const ETHDescriptor *dmarxdesc;
		if(dmarxdesclist->app_desc_nbr ==0)
		{
			if(getReceiveReady() == 0)
			{
				return false;
			}
		}
		descidx = dmarxdesclist->first_app_desc;
		__DMB();
		(descidx = (descidx + ((dmarxdesclist->app_desc_nbr) - 1U)) % _ETH_RX_DESC_CNT);
		dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descidx];
		if((dmarxdesc->DESC3 & _ETH_DMARXNDESCWBF_ES) != (uint32)0U)
		{
			info->error_code = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_ERRORS_MASK));
		}
		else
		{
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_RS0V)))
			{
				if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_LT)) == _ETH_DMARXNDESCWBF_LT_DVLAN)
				{
					info->vlan_tag = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC0))) & (_ETH_DMARXNDESCWBF_OVT));
					info->inner_vlan_tag = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC0))) & (_ETH_DMARXNDESCWBF_IVT)) >> 16;
				}
				else
				{
					info->vlan_tag = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC0))) & (_ETH_DMARXNDESCWBF_OVT));
				}
			}
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_RS1V)))
			{
				info->payload_type =(uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC1))) & (_ETH_DMARXNDESCWBF_PT));
				info->header_type = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC1))) & ((_ETH_DMARXNDESCWBF_IPV4 | _ETH_DMARXNDESCWBF_IPV6)));
				info->checksum = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC1))) & ((_ETH_DMARXNDESCWBF_IPCE | _ETH_DMARXNDESCWBF_IPCB | _ETH_DMARXNDESCWBF_IPHE)));
			}
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3))) & (_ETH_DMARXNDESCWBF_RS2V)))
			{
				info->mac_filter_status = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC2))) & ((_ETH_DMARXNDESCWBF_HF | _ETH_DMARXNDESCWBF_DAF | _ETH_DMARXNDESCWBF_SAF | _ETH_DMARXNDESCWBF_VF)));
				info->l3_filter_status = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC2))) & ((_ETH_DMARXNDESCWBF_L3FM | _ETH_DMARXNDESCWBF_L3L4FM)));
				info->l4_filter_status = (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC2))) & ((_ETH_DMARXNDESCWBF_L4FM | _ETH_DMARXNDESCWBF_L3L4FM)));
			}
		}
		(info->segment_cnt = dmarxdesclist->app_desc_nbr);
		return true;
	}

	bool ETH_t::RebuildReceiveDescriptors() {
		if (state == ETHState::Reset) return false;
		ETHReceiveDescriptorList *dmarxdesclist = &receive_descriptors;
		uint32 descindex = dmarxdesclist->first_app_desc;
		volatile ETHDescriptor *dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descindex];
		uint32 totalappdescnbr = dmarxdesclist->app_desc_nbr;
		uint32 descscan;
		if(dmarxdesclist->app_desc_nbr ==0)
		{
			return false;
		}
		if(dmarxdesclist->app_context_desc != 0U)
		{
			totalappdescnbr += 1;
		}
		for(descscan =0; descscan < totalappdescnbr; descscan++)
		{
			(dmarxdesc->DESC0 = dmarxdesc->backup_addr0);
			(dmarxdesc->DESC3 = _ETH_DMARXNDESCRF_BUF1V);
			if (uint32(Reference_T<uint32>((pureptr_t)&(dmarxdesc->backup_addr1))) != 0U)
			{
				(dmarxdesc->DESC2 = dmarxdesc->backup_addr1);
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_BUF2V);
			}
			__DMB();
			if(dmarxdesclist->it_mode != 0U)
			{
				__DMB();
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_IOC);
			}
			__DMB();
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_OWN);
			if(descscan < (totalappdescnbr - 1U))
			{
				(descindex = (descindex + 1) % _ETH_RX_DESC_CNT);
				dmarxdesc = (ETHDescriptor *)dmarxdesclist->rx_desc[descindex];
			}
		}
		__DMB();
		(self[ETHReg::DMACRDTPR] = (uint32)dmarxdesc);
		(dmarxdesclist->app_desc_nbr = 0);
		return true;
	}

	void ETH_t::IRQHandler() {
		if (state == ETHState::Reset) return;
		++link_statistics.interrupts;
		if (((uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_RI)) == (_ETH_DMACSR_RI)))
		{
			if(((uint32(self[ETHReg::DMACIER]) & (_ETH_DMACIER_RIE)) == (_ETH_DMACIER_RIE)))
			{
				if(getReceiveReady() == 1)
				{
					if (handler_receive) handler_receive();
				}
				(self[ETHReg::DMACSR] = _ETH_DMACSR_RI | _ETH_DMACSR_NIS);
			}
		}
		if (((uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_TI)) == (_ETH_DMACSR_TI)))
		{
			if(((uint32(self[ETHReg::DMACIER]) & (_ETH_DMACIER_TIE)) == (_ETH_DMACIER_TIE)))
			{
				if (handler_transmit) handler_transmit();
				(self[ETHReg::DMACSR] = _ETH_DMACSR_TI | _ETH_DMACSR_NIS);
			}
		}
		if(((uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_AIS)) == (_ETH_DMACSR_AIS)))
		{
			if(((uint32(self[ETHReg::DMACIER]) & (_ETH_DMACIER_AIE)) == (_ETH_DMACIER_AIE)))
			{
				error_code |= _ETH_ERROR_DMA;
				if (((uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_FBE)) == (_ETH_DMACSR_FBE)))
				{
					dma_error_code = uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_FBE | _ETH_DMACSR_TPS | _ETH_DMACSR_RPS);
					modify_bits(self[ETHReg::DMACIER], _ETH_DMACIER_NIE | _ETH_DMACIER_AIE, 0U);
					state = ETHState::Error;
				}
				else
				{
					dma_error_code = uint32(self[ETHReg::DMACSR]) & (_ETH_DMACSR_CDE | _ETH_DMACSR_ETI | _ETH_DMACSR_RWT | _ETH_DMACSR_RBU | _ETH_DMACSR_AIS);
					(self[ETHReg::DMACSR] = (_ETH_DMACSR_CDE | _ETH_DMACSR_ETI | _ETH_DMACSR_RWT |
					_ETH_DMACSR_RBU | _ETH_DMACSR_AIS));
				}
				if (handler_dma_error) handler_dma_error();
			}
		}
		if ((uint32(self[ETHReg::MACISR]) & uint32(self[ETHReg::MACIER]) & (_ETH_MACIER_RXSTSIE | _ETH_MACIER_TXSTSIE)) != 0U)
		{
			mac_error_code = uint32(self[ETHReg::MACRXTXSR]);
			state = ETHState::Error;
			if (handler_mac_error) handler_mac_error();
			mac_error_code = (uint32)(0x0U);
		}
		if(((uint32(self[ETHReg::MACISR]) & (_ETH_MAC_PMT_IT)) == (_ETH_MAC_PMT_IT)))
		{
			mac_wakeup_event = (uint32(self[ETHReg::MACPCSR]) & ((_ETH_MACPCSR_RWKPRCVD | _ETH_MACPCSR_MGKPRCVD)));
			if (handler_power_management) handler_power_management();
			mac_wakeup_event = (uint32)(0x0U);
		}
		if(((uint32(self[ETHReg::MACISR]) & (_ETH_MAC_LPI_IT)) == (_ETH_MAC_LPI_IT)))
		{
			mac_low_power_idle_event = self[ETHReg::MACLCSR].mask(0, 4);
			if (handler_low_power_idle) handler_low_power_idle();
			mac_low_power_idle_event = (uint32)(0x0U);
		}
		if(Reference_T<uint32>(_ETH_EXTI_PENDING).mask(22, 1) != 0U)
		{
			(Reference_T<uint32>(_ETH_EXTI_PENDING) = _ETH_WAKEUP_EXTI_LINE);
			if (handler_wakeup) handler_wakeup();
		}
	}

	bool ETH_t::ReadPHYRegister(uint32 phy_address, uint32 phy_register, uint32 *value) {
		if (!value || phy_address > 31U || phy_register > 31U) { error_code = _ETH_ERROR_PARAM; return false; }
		uint32 tmpreg;
		uint64 tickstart;
		if((uint32(self[ETHReg::MACMDIOAR]) & (_ETH_MACMDIOAR_MB)))
		{
			return false;
		}
		(tmpreg = self[ETHReg::MACMDIOAR]);
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_PA, (phy_address <<21));
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_RDA, (phy_register << 16));
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_MOC, _ETH_MACMDIOAR_MOC_RD);
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), 0U, _ETH_MACMDIOAR_MB);
		(self[ETHReg::MACMDIOAR] = tmpreg);
		tickstart = SysTick::getTick();
		while((uint32(self[ETHReg::MACMDIOAR]) & (_ETH_MACMDIOAR_MB)))
		{
			if(((SysTick::getTick() - tickstart ) > _ETH_MDIO_BUS_TIMEOUT))
			{
				return false;
			}
		}
		(*value = (uint16)self[ETHReg::MACMDIODR]);
		return true;
	}

	bool ETH_t::WritePHYRegister(uint32 phy_address, uint32 phy_register, uint32 value) {
		if (phy_address > 31U || phy_register > 31U) { error_code = _ETH_ERROR_PARAM; return false; }
		uint32 tmpreg;
		uint64 tickstart;
		if((uint32(self[ETHReg::MACMDIOAR]) & (_ETH_MACMDIOAR_MB)))
		{
			return false;
		}
		(tmpreg = self[ETHReg::MACMDIOAR]);
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_PA, (phy_address <<21));
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_RDA, (phy_register << 16));
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), _ETH_MACMDIOAR_MOC, _ETH_MACMDIOAR_MOC_WR);
		modify_bits(Reference_T<uint32>((pureptr_t)&(tmpreg)), 0U, _ETH_MACMDIOAR_MB);
		(self[ETHReg::MACMDIODR] = (uint16)value);
		(self[ETHReg::MACMDIOAR] = tmpreg);
		tickstart = SysTick::getTick();
		while((uint32(self[ETHReg::MACMDIOAR]) & (_ETH_MACMDIOAR_MB)))
		{
			if(((SysTick::getTick() - tickstart ) > _ETH_MDIO_BUS_TIMEOUT))
			{
				return false;
			}
		}
		return true;
	}

	bool ETH_t::getMACConfig(ETHMACConfig_t *macconf) {
		if (!macconf) { error_code = _ETH_ERROR_PARAM; return false; }
		if (macconf == nullptr)
		{
			return false;
		}
		macconf->preamble_length = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_PRELEN));
		macconf->deferral_check = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_DC))>> 4);
		macconf->back_off_limit = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_BL));
		macconf->retry_transmission = (bool)(!((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_DR)) >> 8));
		macconf->carrier_sense_during_transmit = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_DCRS)) >> 9);
		macconf->receive_own = (bool)(!((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_DO)) >> 10));
		macconf->carrier_sense_before_transmit = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_ECRSFD)) >> 11);
		macconf->loopback_mode = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_LM)) >> 12);
		macconf->duplex_mode = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_DM));
		macconf->speed = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_FES));
		macconf->jumbo_packet = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_JE)) >> 16);
		macconf->jabber = (bool)(!((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_JD)) >>17));
		macconf->watchdog = (bool)(!((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_WD)) >>19));
		macconf->automatic_pad_crc_strip = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_ACS)) >> 20);
		macconf->crc_strip_type_packet = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_CST)) >> 21);
		macconf->support2_k_packet = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_S2KP)) >> 22);
		macconf->giant_packet_size_limit_control = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_GPSLCE)) >> 23);
		macconf->inter_packet_gap_val = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_IPG));
		macconf->checksum_offload = (bool)((uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_IPC)) >> 27);
		macconf->source_addr_control = (uint32(self[ETHReg::MACCR]) & (_ETH_MACCR_SARC));
		macconf->giant_packet_size_limit = (uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_GPSL));
		macconf->crc_checking_rx_packets = (bool)(!((uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_DCRCC)) >> 16));
		macconf->slow_protocol_detect = (bool)((uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_SPEN)) >> 17);
		macconf->unicast_slow_protocol_packet_detect = (bool)((uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_USP)) >> 18);
		macconf->extended_inter_packet_gap = (bool)((uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_EIPGEN)) >> 24);
		macconf->extended_inter_packet_gap_val = (uint32(self[ETHReg::MACECR]) & (_ETH_MACECR_EIPG)) >> 25;
		macconf->programmable_watchdog = (bool)((uint32(self[ETHReg::MACWTR]) & (_ETH_MACWTR_PWE)) >> 8);
		macconf->watchdog_timeout = (uint32(self[ETHReg::MACWTR]) & (_ETH_MACWTR_WTO));
		macconf->transmit_flow_control = (bool)((uint32(self[ETHReg::MACTFCR]) & (_ETH_MACTFCR_TFE)) >> 1);
		macconf->zero_quanta_pause = (bool)(!((uint32(self[ETHReg::MACTFCR]) & (_ETH_MACTFCR_DZPQ)) >> 7));
		macconf->pause_low_threshold = (uint32(self[ETHReg::MACTFCR]) & (_ETH_MACTFCR_PLT));
		macconf->pause_time = ((uint32(self[ETHReg::MACTFCR]) & (_ETH_MACTFCR_PT)) >> 16);
		macconf->receive_flow_control = (bool)(uint32(self[ETHReg::MACRFCR]) & (_ETH_MACRFCR_RFE));
		macconf->unicast_pause_packet_detect = (bool)((uint32(self[ETHReg::MACRFCR]) & (_ETH_MACRFCR_UP)) >> 1);
		macconf->transmit_queue_mode = (uint32(self[ETHReg::MTLTQOMR]) & ((_ETH_MTLTQOMR_TTC | _ETH_MTLTQOMR_TSF)));
		macconf->receive_queue_mode = (uint32(self[ETHReg::MTLRQOMR]) & ((_ETH_MTLRQOMR_RTC | _ETH_MTLRQOMR_RSF)));
		macconf->forward_rx_undersized_good_packet = (bool)((uint32(self[ETHReg::MTLRQOMR]) & (_ETH_MTLRQOMR_FUP)) >> 3);
		macconf->forward_rx_error_packet = (bool)((uint32(self[ETHReg::MTLRQOMR]) & (_ETH_MTLRQOMR_FEP)) >> 4);
		macconf->drop_tcpip_checksum_error_packet = (bool)(!((uint32(self[ETHReg::MTLRQOMR]) & (_ETH_MTLRQOMR_DISTCPEF)) >> 6));
		return true;
	}

	bool ETH_t::getDMAConfig(ETHDMAConfig_t *dmaconf) {
		if (!dmaconf) { error_code = _ETH_ERROR_PARAM; return false; }
		if (dmaconf == nullptr)
		{
			return false;
		}
		dmaconf->address_aligned_beats = (bool)((uint32(self[ETHReg::DMASBMR]) & (_ETH_DMASBMR_AAL)) >> 12);
		dmaconf->burst_mode = (uint32(self[ETHReg::DMASBMR]) & (_ETH_DMASBMR_FB | _ETH_DMASBMR_MB));
		dmaconf->rebuild_inc_rx_burst = (bool)((uint32(self[ETHReg::DMASBMR]) & (_ETH_DMASBMR_RB))>> 15);
		dmaconf->dma_arbitration = (uint32(self[ETHReg::DMAMR]) & ((_ETH_DMAMR_TXPR |_ETH_DMAMR_PR | _ETH_DMAMR_DA)));
		dmaconf->pb_lx8_mode =  (bool)((uint32(self[ETHReg::DMACCR]) & (_ETH_DMACCR_8PBL))>> 16);
		dmaconf->maximum_segment_size = (uint32(self[ETHReg::DMACCR]) & (_ETH_DMACCR_MSS));
		dmaconf->flush_rx_packet = (bool)((uint32(self[ETHReg::DMACRCR]) & (_ETH_DMACRCR_RPF)) >> 31);
		dmaconf->rx_dma_burst_length = (uint32(self[ETHReg::DMACRCR]) & (_ETH_DMACRCR_RPBL));
		dmaconf->second_packet_operate = (bool)((uint32(self[ETHReg::DMACTCR]) & (_ETH_DMACTCR_OSP)) >> 4);
		dmaconf->tcp_segmentation = (bool)((uint32(self[ETHReg::DMACTCR]) & (_ETH_DMACTCR_TSE)) >> 12);
		dmaconf->tx_dma_burst_length = (uint32(self[ETHReg::DMACTCR]) & (_ETH_DMACTCR_TPBL));
		return true;
	}

	bool ETH_t::setMACConfig(ETHMACConfig_t *macconf) {
		if (!macconf) { error_code = _ETH_ERROR_PARAM; return false; }
		if(macconf == nullptr)
		{
			return false;
		}
		if(receive_state == ETHState::Ready)
		{
			ConfigureMAC(macconf);
			return true;
		}
		else
		{
			return false;
		}
	}

	bool ETH_t::setDMAConfig(ETHDMAConfig_t *dmaconf) {
		if (!dmaconf) { error_code = _ETH_ERROR_PARAM; return false; }
		if(dmaconf == nullptr)
		{
			return false;
		}
		if(receive_state == ETHState::Ready)
		{
			ConfigureDMA(dmaconf);
			return true;
		}
		else
		{
			return false;
		}
	}

	void ETH_t::setMDIOClockRange() {
		uint32 tmpreg, hclk;
		tmpreg = self[ETHReg::MACMDIOAR];
		tmpreg &= ~_ETH_MACMDIOAR_CR;
		hclk = RCC.getFrequencyHCLK();
		if((hclk >= 20000000)&&(hclk < 35000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV16;
		}
		else if((hclk >= 35000000)&&(hclk < 60000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV26;
		}
		else if((hclk >= 60000000)&&(hclk < 100000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV42;
		}
		else if((hclk >= 100000000)&&(hclk < 150000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV62;
		}
		else
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV102;
		}
		self[ETHReg::MACMDIOAR] = (uint32)tmpreg;
	}

	bool ETH_t::setMACFilterConfig(ETHMACFilterConfig_t *filter) {
		uint32 filterconfig;
		if(filter == nullptr)
		{
			return false;
		}
		filterconfig = (filter->promiscuous_mode |
		((uint32)filter->hash_unicast << 1) |
		((uint32)filter->hash_multicast << 2)  |
		((uint32)filter->dest_addr_inverse_filtering << 3) |
		((uint32)filter->pass_all_multicast << 4) |
		((uint32)!filter->broadcast_filter << 5) |
		((uint32)filter->src_addr_inverse_filtering << 8) |
		((uint32)filter->src_addr_filtering << 9) |
		((uint32)filter->hach_or_perfect_filter << 10) |
		((uint32)filter->receive_all_mode << 31) |
		filter->control_packets_filter);
		modify_bits(self[ETHReg::MACPFR], _ETH_MACPFR_MASK, filterconfig);
		return true;
	}

	bool ETH_t::getMACFilterConfig(ETHMACFilterConfig_t *filter) {
		if(filter == nullptr)
		{
			return false;
		}
		filter->promiscuous_mode = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_PR)));
		filter->hash_unicast = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_HUC)) >> 1);
		filter->hash_multicast = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_HMC)) >> 2);
		filter->dest_addr_inverse_filtering = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_DAIF)) >> 3);
		filter->pass_all_multicast = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_PM)) >> 4);
		filter->broadcast_filter = (bool)(!((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_DBF)) >> 5));
		filter->control_packets_filter = (uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_PCF));
		filter->src_addr_inverse_filtering = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_SAIF)) >> 8);
		filter->src_addr_filtering = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_SAF)) >> 9);
		filter->hach_or_perfect_filter = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_HPF)) >> 10);
		filter->receive_all_mode = (bool)((uint32(self[ETHReg::MACPFR]) & (_ETH_MACPFR_RA)) >> 31);
		return true;
	}

	bool ETH_t::setSourceMACAddressMatch(uint32 address_offset, uint8 *mac_address) {
		if (!mac_address || (address_offset != 0U && address_offset != 8U && address_offset != 16U && address_offset != 24U)) { error_code = _ETH_ERROR_PARAM; return false; }
		Reference_T<uint32> mac_high{_ETH_BASE + uint32(ETHReg::MACA0HR) * 4U + address_offset};
		Reference_T<uint32> mac_low{_ETH_BASE + uint32(ETHReg::MACA0LR) * 4U + address_offset};
		mac_high = (uint32(mac_address[5]) << 8) | mac_address[4];
		mac_low = (uint32(mac_address[3]) << 24) | (uint32(mac_address[2]) << 16) |
			(uint32(mac_address[1]) << 8) | mac_address[0];
		modify_bits(mac_high, 0U, _ETH_MACAHR_SA | _ETH_MACAHR_AE);
		return true;
	}

	bool ETH_t::setHashTable(uint32 *hash_table) {
		if(hash_table == nullptr)
		{
			return false;
		}
		self[ETHReg::MACHT0R] = hash_table[0];
		self[ETHReg::MACHT1R] = hash_table[1];
		return true;
	}

	void ETH_t::setReceiveVLANIdentifier(uint32 comparison_bits, uint32 vlan_identifier) {
		if(comparison_bits == _ETH_VLANTAGCOMPARISON_16BIT)
		{
			modify_bits(self[ETHReg::MACVTR], _ETH_MACVTR_VL, vlan_identifier);
			modify_bits(self[ETHReg::MACVTR], _ETH_MACVTR_ETV, 0U);
		}
		else
		{
			modify_bits(self[ETHReg::MACVTR], _ETH_MACVTR_VL_VID, vlan_identifier);
			modify_bits(self[ETHReg::MACVTR], 0U, _ETH_MACVTR_ETV);
		}
	}

	bool ETH_t::setWakeUpFilter(uint32 *filter, uint32 count) {
		uint32 regindex;
		if(filter == nullptr)
		{
			return false;
		}
		modify_bits(self[ETHReg::MACPCSR], 0U, _ETH_MACPCSR_RWKFILTRST);
		for(regindex = 0; regindex < count; regindex++)
		{
			(self[ETHReg::MACRWKPFR] = filter[regindex]);
		}
		return true;
	}

	ETHState ETH_t::getState() {
		uint32 gstate, rxstate;
		gstate = uint32(state);
		rxstate = uint32(receive_state);
		return (ETHState)(gstate | rxstate);
	}

	uint32 ETH_t::getError() {
		return error_code;
	}

	uint32 ETH_t::getDMAError() {
		return dma_error_code;
	}

	uint32 ETH_t::getMACError() {
		return mac_error_code;
	}

	uint32 ETH_t::getMACWakeUpSource() {
		return mac_wakeup_event;
	}

	void ETH_t::ConfigureMAC(ETHMACConfig_t *macconf) {
		uint32 macregval;
		macregval =(macconf->inter_packet_gap_val |
		macconf->source_addr_control |
		(uint32(macconf->checksum_offload) << 27) |
		(uint32(macconf->giant_packet_size_limit_control) << 23) |
		(uint32(macconf->support2_k_packet) << 22) |
		(uint32(macconf->crc_strip_type_packet) << 21) |
		(uint32(macconf->automatic_pad_crc_strip) << 20) |
		(uint32)(!macconf->watchdog << 19) |
		(uint32)(!macconf->jabber << 17) |
		(uint32(macconf->jumbo_packet) << 16) |
		macconf->speed |
		macconf->duplex_mode |
		(uint32(macconf->loopback_mode) << 12) |
		(uint32(macconf->carrier_sense_before_transmit) << 11)|
		(uint32)(!macconf->receive_own << 10)|
		(uint32(macconf->carrier_sense_during_transmit) << 9)|
		(uint32)(!macconf->retry_transmission << 8)|
		macconf->back_off_limit |
		(uint32(macconf->deferral_check) << 4)|
		macconf->preamble_length);
		modify_bits(self[ETHReg::MACCR], _ETH_MACCR_MASK, macregval);
		macregval = ((macconf->extended_inter_packet_gap_val << 25)|
		(uint32(macconf->extended_inter_packet_gap) << 24)|
		(uint32(macconf->unicast_slow_protocol_packet_detect) << 18)|
		(uint32(macconf->slow_protocol_detect) << 17)|
		(uint32)(!macconf->crc_checking_rx_packets << 16) |
		macconf->giant_packet_size_limit);
		modify_bits(self[ETHReg::MACECR], _ETH_MACECR_MASK, macregval);
		macregval = ((uint32(macconf->programmable_watchdog) << 8) |
		macconf->watchdog_timeout);
		modify_bits(self[ETHReg::MACWTR], _ETH_MACWTR_MASK, macregval);
		macregval = ((uint32(macconf->transmit_flow_control) << 1) |
		macconf->pause_low_threshold |
		(uint32)(!macconf->zero_quanta_pause << 7) |
		(macconf->pause_time << 16));
		modify_bits(self[ETHReg::MACTFCR], _ETH_MACTFCR_MASK, macregval);
		macregval = ((uint32)macconf->receive_flow_control |
		(uint32(macconf->unicast_pause_packet_detect) << 1));
		modify_bits(self[ETHReg::MACRFCR], _ETH_MACRFCR_MASK, macregval);
		modify_bits(self[ETHReg::MTLTQOMR], _ETH_MTLTQOMR_MASK, macconf->transmit_queue_mode);
		macregval = (macconf->receive_queue_mode |
		(uint32)(!macconf->drop_tcpip_checksum_error_packet << 6) |
		(uint32(macconf->forward_rx_error_packet) << 4) |
		(uint32(macconf->forward_rx_undersized_good_packet) << 3));
		modify_bits(self[ETHReg::MTLRQOMR], _ETH_MTLRQOMR_MASK, macregval);
	}

	void ETH_t::ConfigureDMA(ETHDMAConfig_t *dmaconf) {
		uint32 dmaregval;
		modify_bits(self[ETHReg::DMAMR], _ETH_DMAMR_MASK, dmaconf->dma_arbitration);
		dmaregval = ((uint32(dmaconf->address_aligned_beats) << 12) |
		dmaconf->burst_mode |
		(uint32(dmaconf->rebuild_inc_rx_burst) << 15));
		modify_bits(self[ETHReg::DMASBMR], _ETH_DMASBMR_MASK, dmaregval);
		dmaregval = ((uint32(dmaconf->pb_lx8_mode) << 16) |
		dmaconf->maximum_segment_size);
		modify_bits(self[ETHReg::DMACCR], _ETH_DMACCR_MASK, dmaregval);
		dmaregval = (dmaconf->tx_dma_burst_length |
		(uint32(dmaconf->second_packet_operate) << 4)|
		(uint32(dmaconf->tcp_segmentation) << 12));
		modify_bits(self[ETHReg::DMACTCR], _ETH_DMACTCR_MASK, dmaregval);
		dmaregval = ((uint32(dmaconf->flush_rx_packet) << 31) |
		dmaconf->rx_dma_burst_length);
		modify_bits(self[ETHReg::DMACRCR], _ETH_DMACRCR_MASK, dmaregval);
	}

	void ETH_t::ConfigureMACDMA() {
		ETHMACConfig_t macDefaultConf;
		ETHDMAConfig_t dmaDefaultConf;
		macDefaultConf.automatic_pad_crc_strip = true;
		macDefaultConf.back_off_limit = _ETH_BACKOFFLIMIT_10;
		macDefaultConf.carrier_sense_before_transmit = false;
		macDefaultConf.carrier_sense_during_transmit = false;
		macDefaultConf.checksum_offload = true;
		macDefaultConf.crc_checking_rx_packets = true;
		macDefaultConf.crc_strip_type_packet = true;
		macDefaultConf.deferral_check = false;
		macDefaultConf.drop_tcpip_checksum_error_packet = true;
		macDefaultConf.duplex_mode = _ETH_FULLDUPLEX_MODE;
		macDefaultConf.extended_inter_packet_gap = false;
		macDefaultConf.extended_inter_packet_gap_val = 0x0;
		macDefaultConf.forward_rx_error_packet = false;
		macDefaultConf.forward_rx_undersized_good_packet = false;
		macDefaultConf.giant_packet_size_limit = 0x618;
		macDefaultConf.giant_packet_size_limit_control = false;
		macDefaultConf.inter_packet_gap_val = _ETH_INTERPACKETGAP_96BIT;
		macDefaultConf.jabber = true;
		macDefaultConf.jumbo_packet = false;
		macDefaultConf.loopback_mode = false;
		macDefaultConf.pause_low_threshold = _ETH_PAUSELOWTHRESHOLD_MINUS_4;
		macDefaultConf.pause_time = 0x0;
		macDefaultConf.preamble_length = _ETH_PREAMBLELENGTH_7;
		macDefaultConf.programmable_watchdog = false;
		macDefaultConf.receive_flow_control = false;
		macDefaultConf.receive_own = true;
		macDefaultConf.receive_queue_mode = _ETH_RECEIVESTOREFORWARD;
		macDefaultConf.retry_transmission = true;
		macDefaultConf.slow_protocol_detect = false;
		macDefaultConf.source_addr_control = _ETH_SOURCEADDRESS_REPLACE_ADDR0;
		macDefaultConf.speed = _ETH_SPEED_100M;
		macDefaultConf.support2_k_packet = false;
		macDefaultConf.transmit_queue_mode = _ETH_TRANSMITSTOREFORWARD;
		macDefaultConf.transmit_flow_control = false;
		macDefaultConf.unicast_pause_packet_detect = false;
		macDefaultConf.unicast_slow_protocol_packet_detect = false;
		macDefaultConf.watchdog = true;
		macDefaultConf.watchdog_timeout =  _ETH_MACWTR_WTO_2KB;
		macDefaultConf.zero_quanta_pause = true;
		ConfigureMAC(&macDefaultConf);
		dmaDefaultConf.address_aligned_beats = true;
		dmaDefaultConf.burst_mode = _ETH_BURSTLENGTH_FIXED;
		dmaDefaultConf.dma_arbitration = _ETH_DMAARBITRATION_RX1_TX1;
		dmaDefaultConf.flush_rx_packet = false;
		dmaDefaultConf.pb_lx8_mode = false;
		dmaDefaultConf.rebuild_inc_rx_burst = false;
		dmaDefaultConf.rx_dma_burst_length = _ETH_RXDMABURSTLENGTH_32BEAT;
		dmaDefaultConf.second_packet_operate = false;
		dmaDefaultConf.tx_dma_burst_length = _ETH_TXDMABURSTLENGTH_32BEAT;
		dmaDefaultConf.tcp_segmentation = false;
		dmaDefaultConf.maximum_segment_size = 536;
		ConfigureDMA(&dmaDefaultConf);
	}

	void ETH_t::ConfigureMDIOClock() {
		uint32 tmpreg, hclk;
		tmpreg = self[ETHReg::MACMDIOAR];
		tmpreg &= ~_ETH_MACMDIOAR_CR;
		hclk = RCC.getFrequencyHCLK();
		if((hclk >= 20000000)&&(hclk < 35000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV16;
		}
		else if((hclk >= 35000000)&&(hclk < 60000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV26;
		}
		else if((hclk >= 60000000)&&(hclk < 100000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV42;
		}
		else if((hclk >= 100000000)&&(hclk < 150000000))
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV62;
		}
		else
		{
			tmpreg |= (uint32)_ETH_MACMDIOAR_CR_DIV102;
		}
		self[ETHReg::MACMDIOAR] = (uint32)tmpreg;
	}

	void ETH_t::InitializeTransmitDescriptors() {
		ETHDescriptor *dmatxdesc;
		uint32 i;
		for(i=0; i < _ETH_TX_DESC_CNT; i++)
		{
			dmatxdesc = configuration.tx_desc + i;
			(dmatxdesc->DESC0 = 0x0);
			(dmatxdesc->DESC1 = 0x0);
			(dmatxdesc->DESC2 = 0x0);
			(dmatxdesc->DESC3 = 0x0);
			(transmit_descriptors.tx_desc[i] = (uint32)dmatxdesc);
		}
		transmit_descriptors.cur_tx_desc = 0;
		(self[ETHReg::DMACTDRLR] = (_ETH_TX_DESC_CNT -1));
		(self[ETHReg::DMACTDLAR] = (uint32) configuration.tx_desc);
		__DMB();
		(self[ETHReg::DMACTDTPR] = (uint32) configuration.tx_desc);
	}

	void ETH_t::InitializeReceiveDescriptors() {
		ETHDescriptor *dmarxdesc;
		uint32 i;
		for(i = 0; i < _ETH_RX_DESC_CNT; i++)
		{
			dmarxdesc =  configuration.rx_desc + i;
			(dmarxdesc->DESC0 = 0x0);
			(dmarxdesc->DESC1 = 0x0);
			(dmarxdesc->DESC2 = 0x0);
			(dmarxdesc->DESC3 = 0x0);
			(dmarxdesc->backup_addr0 = 0x0);
			(dmarxdesc->backup_addr1 = 0x0);
			(receive_descriptors.rx_desc[i] = (uint32)dmarxdesc);
		}
		(receive_descriptors.cur_rx_desc = 0);
		(receive_descriptors.first_app_desc = 0);
		(receive_descriptors.app_desc_nbr = 0);
		(receive_descriptors.it_mode = 0);
		(receive_descriptors.app_context_desc = 0);
		(self[ETHReg::DMACRDRLR] = (_ETH_RX_DESC_CNT - 1));
		(self[ETHReg::DMACRDLAR] = (uint32) configuration.rx_desc);
		__DMB();
		(self[ETHReg::DMACRDTPR] = ((uint32)configuration.rx_desc + ((_ETH_RX_DESC_CNT - 1)*sizeof(ETHDescriptor))));
	}

	uint32 ETH_t::PrepareTransmitDescriptors(ETHTransmitConfig_t *packet, uint32 it_mode) {
		ETHTransmitDescriptorList *dmatxdesclist = &transmit_descriptors;
		uint32 descidx = dmatxdesclist->cur_tx_desc;
		uint32 firstdescidx = dmatxdesclist->cur_tx_desc;
		uint32 descnbr = 0, idx;
		ETHDescriptor *dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[descidx];
		ETHBuffer  *txbuffer = packet->tx_buffer;
		uint32 buffer_count = 0;
		for (ETHBuffer* buffer = txbuffer; buffer; buffer = buffer->next) {
			if (++buffer_count > 2U * _ETH_TX_DESC_CNT || !buffer->buffer || !buffer->len || buffer->len > 0x3FFFU)
				return _ETH_ERROR_PARAM;
		}
		const uint32 context_count = (packet->attributes & (_ETH_TX_PACKETS_FEATURES_VLANTAG | _ETH_TX_PACKETS_FEATURES_TSO)) ? 1U : 0U;
		if (!buffer_count || (buffer_count + 1U) / 2U + context_count > _ETH_TX_DESC_CNT) return _ETH_ERROR_PARAM;

		if (!txbuffer || !txbuffer->buffer || !txbuffer->len) return _ETH_ERROR_PARAM;
		if((uint32(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3))) & (_ETH_DMATXNDESCWBF_OWN)) == _ETH_DMATXNDESCWBF_OWN)
		{
			return _ETH_ERROR_BUSY;
		}
		if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_VLANTAG)))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXCDESC_VT, packet->vlan_tag);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXCDESC_VLTV);
			modify_bits(self[ETHReg::MACVIR], 0U, _ETH_MACVIR_VLTI);
			if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_INNERVLANTAG)))
			{
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXCDESC_IVT, (packet->inner_vlan_tag << 16));
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXCDESC_IVLTV);
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXCDESC_IVTIR, packet->inner_vlan_ctrl);
				modify_bits(self[ETHReg::MACIVIR], 0U, _ETH_MACIVIR_VLTI);
				modify_bits(self[ETHReg::MACVTR], 0U, _ETH_MACVTR_EDVLP);
			}
		}
		if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_TSO)))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXCDESC_MSS, packet->max_segment_size);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXCDESC_TCMSSV);
		}
		if(((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_VLANTAG))) || ((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_TSO))))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXCDESC_CTXT);
			__DMB();
			(descidx = (descidx + 1) % _ETH_TX_DESC_CNT);
			dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[descidx];
			descnbr += 1U;
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3))) & (_ETH_DMATXNDESCWBF_OWN)) == _ETH_DMATXNDESCWBF_OWN)
			{
				dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[firstdescidx];
				__DMB();
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXCDESC_OWN, 0U);
				return _ETH_ERROR_BUSY;
			}
		}
		descnbr += 1U;
		(dmatxdesc->DESC0 = (uint32)txbuffer->buffer);
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B1L, txbuffer->len);
		if(txbuffer->next != nullptr)
		{
			txbuffer = txbuffer->next;
			(dmatxdesc->DESC1 = (uint32)txbuffer->buffer);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B2L, (txbuffer->len << 16));
		}
		else
		{
			(dmatxdesc->DESC1 = 0x0);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B2L, 0x0);
		}
		if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_TSO)))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_THL, (packet->tcp_header_len << 19));
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_TPL, packet->payload_len);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXNDESCRF_TSE);
		}
		else
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_FL, packet->length);
			if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_CSUM)))
			{
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_CIC, packet->checksum_ctrl);
			}
			if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_CRCPAD)))
			{
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_CPC, packet->crc_pad_ctrl);
			}
		}
		if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_VLANTAG)))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_VTIR, packet->vlan_ctrl);
		}
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXNDESCRF_FD);
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_CTXT, 0U);
		__DMB();
		if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_SAIC)))
		{
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_SAIC, packet->src_addr_ctrl);
		}
		while (txbuffer->next != nullptr)
		{
			(descidx = (descidx + 1) % _ETH_TX_DESC_CNT);
			dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[descidx];
			if((uint32(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3))) & (_ETH_DMATXNDESCRF_OWN)) == _ETH_DMATXNDESCRF_OWN)
			{
				descidx = firstdescidx;
				dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[descidx];
				for(idx = 0; idx < descnbr; idx ++)
				{
					__DMB();
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_OWN, 0U);
					(descidx = (descidx + 1) % _ETH_TX_DESC_CNT);
					dmatxdesc = (ETHDescriptor *)dmatxdesclist->tx_desc[descidx];
				}
				return _ETH_ERROR_BUSY;
			}
			descnbr += 1U;
			txbuffer = (ETHBuffer *)txbuffer->next;
			(dmatxdesc->DESC0 = (uint32)txbuffer->buffer);
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B1L, txbuffer->len);
			if (txbuffer->next != nullptr)
			{
				txbuffer = (ETHBuffer *)txbuffer->next;
				(dmatxdesc->DESC1 = (uint32)txbuffer->buffer);
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B2L, (txbuffer->len << 16));
			}
			else
			{
				(dmatxdesc->DESC1 = 0x0);
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_B2L, 0x0);
			}
			if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_TSO)))
			{
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_TPL, packet->payload_len);
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXNDESCRF_TSE);
			}
			else
			{
				modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_FL, packet->length);
				if((uint32(Reference_T<uint32>((pureptr_t)&(packet->attributes))) & (_ETH_TX_PACKETS_FEATURES_CSUM)))
				{
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_CIC, packet->checksum_ctrl);
				}
			}
			__DMB();
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), _ETH_DMATXNDESCRF_CTXT, 0U);
		}
		if(it_mode != ((uint32)0U))
		{
			__DMB();
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), 0U, _ETH_DMATXNDESCRF_IOC);
		}
		else
		{
			__DMB();
			modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC2)), _ETH_DMATXNDESCRF_IOC, 0U);
		}
		modify_bits(Reference_T<uint32>((pureptr_t)&(dmatxdesc->DESC3)), 0U, _ETH_DMATXNDESCRF_LD);
		// Publish the completed chain in reverse order; DMA cannot reach an unfinished successor.
		uint32 publish_count = (descidx + _ETH_TX_DESC_CNT - firstdescidx) % _ETH_TX_DESC_CNT + 1U;
		__DMB();
		for (uint32 n = publish_count; n; --n) {
			uint32 index = (firstdescidx + n - 1U) % _ETH_TX_DESC_CNT;
			ETHDescriptor* descriptor = (ETHDescriptor*)dmatxdesclist->tx_desc[index];
			modify_bits(Reference_T<uint32>((pureptr_t)&descriptor->DESC3), 0U, _ETH_DMATXNDESCRF_OWN);
			__DMB();
		}
		dmatxdesclist->cur_tx_desc = descidx;
		return _ETH_ERROR_NONE;
	}

	void ETH_t::setARPAddressMatch(uint32 ip_address) {
		(self[ETHReg::MACARPAR] = ip_address);
	}

	bool ETH_t::setL4FilterConfig(uint32 filter_index , ETHL4FilterConfig_t *filter) {
		if (filter_index != 0U && filter_index != 12U) { error_code = _ETH_ERROR_PARAM; return false; }
		volatile uint32 *configreg = ((volatile uint32 *)(&(self[ETHReg::MACL3L4C0R]) + filter_index));
		if(filter == nullptr)
		{
			return false;
		}
		modify_bits(Reference_T<uint32>((pureptr_t)&(*configreg)), _ETH_MACL4CR_MASK, (filter->protocol |
		filter->src_port_filter_match |
		filter->dest_port_filter_match));
		configreg = ((volatile uint32 *)(&(self[ETHReg::MACL4A0R]) + filter_index));
		modify_bits(Reference_T<uint32>((pureptr_t)&(*configreg)), (_ETH_MACL4AR_L4DP | _ETH_MACL4AR_L4SP), (filter->source_port |
		(filter->destination_port << 16)));
		modify_bits(self[ETHReg::MACPFR], 0U, _ETH_MACPFR_IPFE);
		return true;
	}

	bool ETH_t::getL4FilterConfig(uint32 filter_index, ETHL4FilterConfig_t *filter) {
		if (filter_index != 0U && filter_index != 12U) { error_code = _ETH_ERROR_PARAM; return false; }
		if(filter == nullptr)
		{
			return false;
		}
		filter->protocol = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & (_ETH_MACL3L4CR_L4PEN));
		filter->dest_port_filter_match = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & ((_ETH_MACL3L4CR_L4DPM | _ETH_MACL3L4CR_L4DPIM)));
		filter->src_port_filter_match = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & ((_ETH_MACL3L4CR_L4SPM | _ETH_MACL3L4CR_L4SPIM)));
		filter->destination_port = ((uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL4A0R] + filter_index))))) & (_ETH_MACL4AR_L4DP)) >> 16);
		filter->source_port = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL4A0R] + filter_index))))) & (_ETH_MACL4AR_L4SP));
		return true;
	}

	bool ETH_t::setL3FilterConfig(uint32 filter_index, ETHL3FilterConfig_t *filter) {
		if (filter_index != 0U && filter_index != 12U) { error_code = _ETH_ERROR_PARAM; return false; }
		volatile uint32 *configreg = ((volatile uint32 *)(&(self[ETHReg::MACL3L4C0R]) + filter_index));
		if(filter == nullptr)
		{
			return false;
		}
		modify_bits(Reference_T<uint32>((pureptr_t)&(*configreg)), _ETH_MACL3CR_MASK, (filter->protocol |
		filter->src_addr_filter_match |
		filter->dest_addr_filter_match |
		(filter->src_addr_higher_bits_match << 6) |
		(filter->dest_addr_higher_bits_match << 11)));
		if(filter->protocol != _ETH_L3_IPV4_MATCH)
		{
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A0R0R] + filter_index)}) = filter->ip6_addr[0];
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A1R0R] + filter_index)}) = filter->ip6_addr[1];
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A2R0R] + filter_index)}) = filter->ip6_addr[2];
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A3R0R] + filter_index)}) = filter->ip6_addr[3];
		}
		else
		{
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A0R0R] + filter_index)}) = filter->ip4_src_addr;
			(Reference_T<uint32>{(pureptr_t)(&self[ETHReg::MACL3A1R0R] + filter_index)}) = filter->ip4_dest_addr;
		}
		return true;
	}

	bool ETH_t::getL3FilterConfig(uint32 filter_index, ETHL3FilterConfig_t *filter) {
		if (filter_index != 0U && filter_index != 12U) { error_code = _ETH_ERROR_PARAM; return false; }
		if(filter == nullptr)
		{
			return false;
		}
		filter->protocol = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & (_ETH_MACL3L4CR_L3PEN));
		filter->src_addr_filter_match = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & ((_ETH_MACL3L4CR_L3SAM | _ETH_MACL3L4CR_L3SAIM)));
		filter->dest_addr_filter_match = (uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & ((_ETH_MACL3L4CR_L3DAM | _ETH_MACL3L4CR_L3DAIM)));
		filter->src_addr_higher_bits_match = ((uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & (_ETH_MACL3L4CR_L3HSBM)) >> 6);
		filter->dest_addr_higher_bits_match = ((uint32(Reference_T<uint32>((pureptr_t)&(Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3L4C0R] + filter_index))))) & (_ETH_MACL3L4CR_L3HDBM)) >> 11);
		if(filter->protocol != _ETH_L3_IPV4_MATCH)
		{
			filter->ip6_addr[0] = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A0R0R] + filter_index));
			filter->ip6_addr[1] = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A1R0R] + filter_index));
			filter->ip6_addr[2] = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A2R0R] + filter_index));
			filter->ip6_addr[3] = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A3R0R] + filter_index));
		}
		else
		{
			filter->ip4_src_addr = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A0R0R] + filter_index));
			filter->ip4_dest_addr = Reference_T<uint32>((pureptr_t)(&self[ETHReg::MACL3A1R0R] + filter_index));
		}
		return true;
	}

	bool ETH_t::getReceiveVLANConfig(ETHReceiveVLANConfig_t *vlan_config) {
		if(vlan_config == nullptr)
		{
			return false;
		}
		vlan_config->inner_vlan_tag_in_status = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_EIVLRXS)) >> 31);
		vlan_config->strip_inner_vlan_tag  = (uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_EIVLS));
		vlan_config->inner_vlan_tag = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_ERIVLT)) >> 27);
		vlan_config->double_vlan_processing = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_EDVLP)) >> 26);
		vlan_config->vlan_tag_hash_table_match = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_VTHM)) >> 25);
		vlan_config->vlan_tag_in_status = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_EVLRXS)) >> 24);
		vlan_config->strip_vlan_tag = (uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_EVLS));
		vlan_config->vlan_type_check = (uint32(self[ETHReg::MACVTR]) & ((_ETH_MACVTR_DOVLTC | _ETH_MACVTR_ERSVLM | _ETH_MACVTR_ESVL)));
		vlan_config->vlan_tag_inverce_match = (bool)((uint32(self[ETHReg::MACVTR]) & (_ETH_MACVTR_VTIM)) >> 17);
		return true;
	}

	bool ETH_t::setReceiveVLANConfig(ETHReceiveVLANConfig_t *vlan_config) {
		if(vlan_config == nullptr)
		{
			return false;
		}
		modify_bits(self[ETHReg::MACVTR], _ETH_MACRXVLAN_MASK, ((uint32(vlan_config->inner_vlan_tag_in_status) << 31) |
		vlan_config->strip_inner_vlan_tag |
		(uint32(vlan_config->inner_vlan_tag) << 27) |
		(uint32(vlan_config->double_vlan_processing) << 26) |
		(uint32(vlan_config->vlan_tag_hash_table_match) << 25) |
		(uint32(vlan_config->vlan_tag_in_status) << 24) |
		vlan_config->strip_vlan_tag |
		vlan_config->vlan_type_check |
		(uint32(vlan_config->vlan_tag_inverce_match) << 17)));
		return true;
	}

	void ETH_t::setVLANHashTable(uint32 hash_table) {
		modify_bits(self[ETHReg::MACVHTR], _ETH_MACVHTR_VLHT, hash_table);
	}

	bool ETH_t::getTransmitVLANConfig(uint32 vlan_tag ,ETHTransmitVLANConfig_t *vlan_config) {
		if (!vlan_config) { error_code = _ETH_ERROR_PARAM; return false; }
		if (vlan_config == nullptr)
		{
			return false;
		}
		if(vlan_tag == _ETH_INNER_TX_VLANTAG)
		{
			vlan_config->source_tx_desc = (bool)((uint32(self[ETHReg::MACIVIR]) & (_ETH_MACVIR_VLTI)) >> 20);
			vlan_config->svlan_type = (bool)((uint32(self[ETHReg::MACIVIR]) & (_ETH_MACVIR_CSVL)) >> 19);
			vlan_config->vlan_tag_control = (uint32(self[ETHReg::MACIVIR]) & ((_ETH_MACVIR_VLP | _ETH_MACVIR_VLC)));
		}
		else
		{
			vlan_config->source_tx_desc = (bool)((uint32(self[ETHReg::MACVIR]) & (_ETH_MACVIR_VLTI)) >> 20);
			vlan_config->svlan_type = (bool)((uint32(self[ETHReg::MACVIR]) & (_ETH_MACVIR_CSVL)) >> 19);
			vlan_config->vlan_tag_control = (uint32(self[ETHReg::MACVIR]) & ((_ETH_MACVIR_VLP | _ETH_MACVIR_VLC)));
		}
		return true;
	}

	bool ETH_t::setTransmitVLANConfig(uint32 vlan_tag ,ETHTransmitVLANConfig_t *vlan_config) {
		if (!vlan_config) { error_code = _ETH_ERROR_PARAM; return false; }
		if(vlan_tag == _ETH_INNER_TX_VLANTAG)
		{
			modify_bits(self[ETHReg::MACIVIR], _ETH_MACTXVLAN_MASK, ((uint32(vlan_config->source_tx_desc) << 20) |
			(uint32(vlan_config->svlan_type) << 19) |
			vlan_config->vlan_tag_control));
			modify_bits(self[ETHReg::MACVTR], 0U, _ETH_MACVTR_EDVLP);
		}
		else
		{
			modify_bits(self[ETHReg::MACVIR], _ETH_MACTXVLAN_MASK, ((uint32(vlan_config->source_tx_desc) << 20) |
			(uint32(vlan_config->svlan_type) << 19) |
			vlan_config->vlan_tag_control));
		}
		return true;
	}

	void ETH_t::setTransmitVLANIdentifier(uint32 vlan_tag ,uint32 vlan_identifier) {
		if(vlan_tag == _ETH_INNER_TX_VLANTAG)
		{
			modify_bits(self[ETHReg::MACIVIR], _ETH_MACVIR_VLT, vlan_identifier);
		}
		else
		{
			modify_bits(self[ETHReg::MACVIR], _ETH_MACVIR_VLT, vlan_identifier);
		}
	}

	uint32 ETH_t::getMACLowPowerIdleEvent() {
		return mac_low_power_idle_event;
	}

	bool ETH_t::Start(IOMethod method) {
		if (method != IOMethod::Loop && method != IOMethod::Rupt) return false;
		if (method == IOMethod::Rupt) {
			uint32 descindex = 0, counter;
			ETHDescriptor *dmarxdesc = (ETHDescriptor *)receive_descriptors.rx_desc[descindex];
			if(state == ETHState::Ready)
			{
				state = ETHState::Busy;
				for(counter= 0; counter < _ETH_RX_DESC_CNT; counter++)
				{
					__DMB();
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), 0U, _ETH_DMARXNDESCRF_IOC);
					(descindex = (descindex + 1) % _ETH_RX_DESC_CNT);
					dmarxdesc = (ETHDescriptor *)receive_descriptors.rx_desc[descindex];
				}
				receive_descriptors.it_mode = 1U;
				modify_bits(self[ETHReg::MACCR], 0U, _ETH_MACCR_TE);
				modify_bits(self[ETHReg::MACCR], 0U, _ETH_MACCR_RE);
				modify_bits(self[ETHReg::MTLTQOMR], 0U, _ETH_MTLTQOMR_FTQ);
				modify_bits(self[ETHReg::DMACTCR], 0U, _ETH_DMACTCR_ST);
				modify_bits(self[ETHReg::DMACRCR], 0U, _ETH_DMACRCR_SR);
				self[ETHReg::DMACSR] = _ETH_DMACSR_TPS | _ETH_DMACSR_RPS;
				state = ETHState::Ready;
				receive_state = ETHState::BusyReceive;
				modify_bits(self[ETHReg::DMACIER], 0U, (_ETH_DMACIER_NIE | _ETH_DMACIER_RIE | _ETH_DMACIER_TIE  |
				_ETH_DMACIER_FBEE | _ETH_DMACIER_AIE));
				return true;
			}
			else
			{
				return false;
			}
		} else {
			if(state == ETHState::Ready)
			{
				state = ETHState::Busy;
				modify_bits(self[ETHReg::MACCR], 0U, _ETH_MACCR_TE);
				modify_bits(self[ETHReg::MACCR], 0U, _ETH_MACCR_RE);
				modify_bits(self[ETHReg::MTLTQOMR], 0U, _ETH_MTLTQOMR_FTQ);
				modify_bits(self[ETHReg::DMACTCR], 0U, _ETH_DMACTCR_ST);
				modify_bits(self[ETHReg::DMACRCR], 0U, _ETH_DMACRCR_SR);
				self[ETHReg::DMACSR] = _ETH_DMACSR_TPS | _ETH_DMACSR_RPS;
				state = ETHState::Ready;
				receive_state = ETHState::BusyReceive;
				return true;
			}
			else
			{
				return false;
			}
		}
	}

	bool ETH_t::Transmit(ETHTransmitConfig_t* packet, IOMethod method, uint32 timeout_ms) {
		if (method != IOMethod::Loop && method != IOMethod::Rupt) return false;
		if (method == IOMethod::Rupt) {
			if(packet == nullptr)
			{
				return false;
			}
			if(state == ETHState::Ready)
			{
				if (PrepareTransmitDescriptors(packet, 1) != _ETH_ERROR_NONE)
				{
					error_code = _ETH_ERROR_BUSY;
					return false;
				}
				(transmit_descriptors.cur_tx_desc = (transmit_descriptors.cur_tx_desc + 1) % _ETH_TX_DESC_CNT);
				__DMB();
				(self[ETHReg::DMACTDTPR] = (uint32)(transmit_descriptors.tx_desc[transmit_descriptors.cur_tx_desc]));
				return true;
			}
			else
			{
				return false;
			}
		} else {
			uint64 tickstart;
			const ETHDescriptor *dmatxdesc;
			if(packet == nullptr)
			{
				error_code |= _ETH_ERROR_PARAM;
				return false;
			}
			if(state == ETHState::Ready)
			{
				if (PrepareTransmitDescriptors(packet, 0) != _ETH_ERROR_NONE)
				{
					error_code |= _ETH_ERROR_BUSY;
					return false;
				}
				dmatxdesc = (ETHDescriptor *)(&transmit_descriptors)->tx_desc[transmit_descriptors.cur_tx_desc];
				(transmit_descriptors.cur_tx_desc = (transmit_descriptors.cur_tx_desc + 1) % _ETH_TX_DESC_CNT);
				__DMB();
				(self[ETHReg::DMACTDTPR] = (uint32)(transmit_descriptors.tx_desc[transmit_descriptors.cur_tx_desc]));
				tickstart = SysTick::getTick();
				while((dmatxdesc->DESC3 & _ETH_DMATXNDESCWBF_OWN) != (uint32)0U)
				{
					if((self[ETHReg::DMACSR] & _ETH_DMACSR_FBE) != (uint32)0U)
					{
						error_code |= _ETH_ERROR_DMA;
						dma_error_code = self[ETHReg::DMACSR];
						state = ETHState::Error;
						return false;
					}
					if(timeout_ms != 0xFFFFFFFFU)
					{
						if(((SysTick::getTick() - tickstart ) > timeout_ms) || (timeout_ms == 0U))
						{
							error_code |= _ETH_ERROR_TIMEOUT;
							state = ETHState::Ready;
							return false;
						}
					}
				}
				state = ETHState::Ready;
				return true;
			}
			else
			{
				return false;
			}
		}
	}

	bool ETH_t::Stop() {
		if (receive_descriptors.it_mode) {
			ETHDescriptor *dmarxdesc = (ETHDescriptor *)receive_descriptors.rx_desc[0];
			uint32 index;
			if(state != ETHState::Reset)
			{
				state = ETHState::Busy;
				modify_bits(self[ETHReg::DMACIER], (_ETH_DMA_NORMAL_IT | _ETH_DMA_RX_IT | _ETH_DMA_TX_IT), 0U);
				modify_bits(self[ETHReg::DMACTCR], _ETH_DMACTCR_ST, 0U);
				modify_bits(self[ETHReg::DMACRCR], _ETH_DMACRCR_SR, 0U);
				modify_bits(self[ETHReg::MACCR], _ETH_MACCR_RE, 0U);
				modify_bits(self[ETHReg::MTLTQOMR], 0U, _ETH_MTLTQOMR_FTQ);
				modify_bits(self[ETHReg::MACCR], _ETH_MACCR_TE, 0U);
				for(index = 0; index < _ETH_RX_DESC_CNT; index++)
				{
					dmarxdesc = (ETHDescriptor*)receive_descriptors.rx_desc[index];
					__DMB();
					modify_bits(Reference_T<uint32>((pureptr_t)&(dmarxdesc->DESC3)), _ETH_DMARXNDESCRF_IOC, 0U);
				}
				receive_descriptors.it_mode = 0U;
				state = ETHState::Ready;
				receive_state = ETHState::Ready;
				return true;
			}
			else
			{
				return false;
			}
		} else {
			if(state != ETHState::Reset)
			{
				state = ETHState::Busy;
				modify_bits(self[ETHReg::DMACTCR], _ETH_DMACTCR_ST, 0U);
				modify_bits(self[ETHReg::DMACRCR], _ETH_DMACRCR_SR, 0U);
				modify_bits(self[ETHReg::MACCR], _ETH_MACCR_RE, 0U);
				modify_bits(self[ETHReg::MTLTQOMR], 0U, _ETH_MTLTQOMR_FTQ);
				modify_bits(self[ETHReg::MACCR], _ETH_MACCR_TE, 0U);
				state = ETHState::Ready;
				receive_state = ETHState::Ready;
				return true;
			}
			else
			{
				return false;
			}
		}
	}

	void ETH_t::enARPOffload(bool ena) {
		if (ena) {
			modify_bits(self[ETHReg::MACCR], 0U, _ETH_MACCR_ARP);
		} else {
			modify_bits(self[ETHReg::MACCR], _ETH_MACCR_ARP, 0U);
		}
	}

	void ETH_t::enL3L4Filtering(bool ena) {
		if (ena) {
			modify_bits(self[ETHReg::MACPFR], 0U, _ETH_MACPFR_IPFE);
		} else {
			modify_bits(self[ETHReg::MACPFR], _ETH_MACPFR_IPFE, 0U);
		}
	}

	void ETH_t::enVLANProcessing(bool ena) {
		if (ena) {
			modify_bits(self[ETHReg::MACPFR], 0U, _ETH_MACPFR_VTFE);
		} else {
			modify_bits(self[ETHReg::MACPFR], _ETH_MACPFR_VTFE, 0U);
		}
	}

	void ETH_t::enLowPowerIdle(bool ena, bool automatic_transmit, bool stop_transmit_clock) {
		if (ena) {
			modify_bits(self[ETHReg::MACIER], 0U, _ETH_MACIER_LPIIE);
			modify_bits(self[ETHReg::MACLCSR], (_ETH_MACLCSR_LPIEN | _ETH_MACLCSR_LPITXA | _ETH_MACLCSR_LPITCSE), (((uint32)automatic_transmit << 19) |
			((uint32)stop_transmit_clock << 21) |
			_ETH_MACLCSR_LPIEN));
		} else {
			modify_bits(self[ETHReg::MACLCSR], (_ETH_MACLCSR_LPIEN | _ETH_MACLCSR_LPITXA | _ETH_MACLCSR_LPITCSE), 0U);
			modify_bits(self[ETHReg::MACIER], _ETH_MACIER_LPIIE, 0U);
		}
	}

	void ETH_t::enPowerDown(bool ena, ETHPowerDownConfig_t* config) {
		if (ena && !config) { error_code = _ETH_ERROR_PARAM; return; }
		if (ena) {
			uint32 powerdownconfig;
			powerdownconfig = (((uint32)config->magic_packet << 1) |
			((uint32)config->wake_up_packet << 2) |
			((uint32)config->global_unicast << 9) |
			((uint32)config->wake_up_forward << 10) |
			_ETH_MACPCSR_PWRDWN);
			modify_bits(self[ETHReg::MACIER], 0U, _ETH_MACIER_PMTIE);
			modify_bits(self[ETHReg::MACPCSR], _ETH_MACPCSR_MASK, powerdownconfig);
		} else {
			modify_bits(self[ETHReg::MACPCSR], _ETH_MACPCSR_RWKPKTEN | _ETH_MACPCSR_MGKPKTEN | _ETH_MACPCSR_GLBLUCAST | _ETH_MACPCSR_RWKPFE, 0U);
			if((uint32(self[ETHReg::MACPCSR]) & (_ETH_MACPCSR_PWRDWN)))
			{
				modify_bits(self[ETHReg::MACPCSR], _ETH_MACPCSR_PWRDWN, 0U);
			}
			modify_bits(self[ETHReg::MACIER], _ETH_MACIER_PMTIE, 0U);
		}
	}
	Network::MacAddress ETH_t::getAddress() const {
		Network::MacAddress address{};
		if (state == ETHState::Reset) return address;
		const uint32 low = self[ETHReg::MACA0LR];
		const uint32 high = self[ETHReg::MACA0HR];
		for (byte i = 0; i < 4; ++i) address.octet[i] = uint8(low >> (i * 8));
		address.octet[4] = uint8(high);
		address.octet[5] = uint8(high >> 8);
		return address;
	}

	Network::LinkState ETH_t::getLinkState() const {
		InterruptGuard guard;
		return state == ETHState::Reset ? Network::LinkState::Down : link_state;
	}

	void ETH_t::setLinkState(Network::LinkState value) {
		if (value != Network::LinkState::Down && value != Network::LinkState::Up &&
			value != Network::LinkState::Unknown) return;
		InterruptGuard guard;
		if (state == ETHState::Reset || link_state == value) return;
		link_state = value;
		++link_statistics.link_changes;
	}

	stdsint ETH_t::Send(const Network::LinkFrameView& frame) {
		if (!frame.data || frame.length < 14 || frame.length > 1518 || state != ETHState::Ready ||
			receive_state != ETHState::BusyReceive || getLinkState() == Network::LinkState::Down) return -1;
		// ETH cannot read ITCM/DTCM; the object-owned staging area must be in DMA-reachable RAM.
		const stduint address = (stduint)link_transmit_buffer;
		if (address < 0x00010000U || (address >= 0x20000000U && address < 0x20100000U)) return -1;
		if (link_operation.exchange(true, MemoryOrder_Acquire)) return 0;
		auto finish = [&](stdsint result) {
			link_operation.store(false, MemoryOrder_Release);
			return result;
		};
		// A timed-out transfer may still own this staging buffer. Do not overwrite it.
		for (uint32 i = 0; i < _ETH_TX_DESC_CNT; ++i) {
			const ETHDescriptor* descriptor = (const ETHDescriptor*)transmit_descriptors.tx_desc[i];
			if (descriptor->DESC3 & _ETH_DMATXNDESCRF_OWN) return finish(0);
		}
		const uint8* source = (const uint8*)frame.data;
		for (stduint i = 0; i < frame.length; ++i) link_transmit_buffer[i] = source[i];
		// Cache maintenance touches only this isolated, cache-line-aligned member.
		L1C.CleanDCacheRange(link_transmit_buffer, sizeof(link_transmit_buffer));
		ETHBuffer buffer{link_transmit_buffer, uint32(frame.length), nullptr};
		ETHTransmitConfig_t packet{};
		packet.attributes = _ETH_TX_PACKETS_FEATURES_CRCPAD;
		packet.length = uint32(frame.length);
		packet.tx_buffer = &buffer;
		packet.crc_pad_ctrl = _ETH_CRC_PAD_INSERT;
		const bool sent = Transmit(&packet, IOMethod::Loop, 1000);
		{
			InterruptGuard guard;
			if (sent) { ++link_statistics.tx_packets; link_statistics.tx_bytes += frame.length; }
			else { ++link_statistics.tx_errors; ++link_statistics.tx_drops; }
		}
		return finish(sent ? stdsint(frame.length) : -1);
	}

	stdsint ETH_t::Receive(Network::LinkMutableFrameView& frame) {
		frame.length = 0;
		if (state != ETHState::Ready || receive_state != ETHState::BusyReceive || !frame.data) return -1;
		// LinkDevice delivers frames without FCS. The default MAC configuration strips both frame types.
		if (!self[ETHReg::MACCR].bitof(20) || !self[ETHReg::MACCR].bitof(21)) return -1;
		if (link_operation.exchange(true, MemoryOrder_Acquire)) return 0;
		auto finish = [&](stdsint result) {
			link_operation.store(false, MemoryOrder_Release);
			return result;
		};
		uint32 length = 0;
		if (!getReceiveLength(&length)) return finish(0);
		ETHReceiveInfo info{};
		bool valid = getReceiveInfo(&info) && !info.error_code && length >= 14 && length <= 1518;
		if (valid && frame.capacity < length) { frame.length = length; return finish(-1); }
		uint32 copied = 0;
		if (valid) {
			for (uint32 n = 0; n < receive_descriptors.app_desc_nbr && copied < length; ++n) {
				const uint32 index = (receive_descriptors.first_app_desc + n) % _ETH_RX_DESC_CNT;
				const ETHDescriptor* descriptor = (const ETHDescriptor*)receive_descriptors.rx_desc[index];
				for (byte slot = 0; slot < 2 && copied < length; ++slot) {
					const uint32 address = slot ? descriptor->backup_addr1 : descriptor->backup_addr0;
					if (!address) { if (!slot) valid = false; break; }
					const uint32 count = minof(configuration.rx_buff_len, length - copied);
					const uint8* source = (const uint8*)address;
					uint8* destination = (uint8*)frame.data + copied;
					for (uint32 i = 0; i < count; ++i) destination[i] = source[i];
					copied += count;
				}
				if (!valid) break;
			}
		}
		valid = valid && copied == length;
		const bool released = RebuildReceiveDescriptors();
		{
			InterruptGuard guard;
			if (valid && released) { ++link_statistics.rx_packets; link_statistics.rx_bytes += length; }
			else { ++link_statistics.rx_errors; ++link_statistics.rx_drops; }
		}
		if (!valid || !released) return finish(-1);
		frame.length = length;
		return finish(stdsint(length));
	}

	stdsint ETH_t::Control(stduint command, void* args) {
		// LinkDevice currently defines no portable control command numbers.
		(void)command;
		(void)args;
		return -1;
	}

	void ETH_t::getStatistics(Network::LinkStatistics& statistics) const {
		InterruptGuard guard;
		statistics = link_statistics;
	}

	void ETH_t::enClock(bool ena) {
		if (!device_present()) return;
		RCC[RCCReg::AHB1ENR].setof(_ETH_RCC_MAC_POS, ena);
		RCC[RCCReg::AHB1ENR].setof(_ETH_RCC_TRANSMIT_POS, ena);
		RCC[RCCReg::AHB1ENR].setof(_ETH_RCC_RECEIVE_POS, ena);
		(void)uint32(RCC[RCCReg::AHB1ENR]);
		__DSB();
	}
	Request_t ETH_t::getRequest() const { return IRQ_ETH; }
	bool ETH_t::isAble() const {
		if (!device_present()) return false;
		const auto ahb1_enable = RCC[RCCReg::AHB1ENR];
		return ahb1_enable.bitof(_ETH_RCC_MAC_POS) &&
			ahb1_enable.bitof(_ETH_RCC_TRANSMIT_POS) &&
			ahb1_enable.bitof(_ETH_RCC_RECEIVE_POS);
	}
	void ETH_t::setInterrupt(Handler_t handler) const { const_cast<ETH_t*>(this)->handler_receive = handler; }
	void ETH_t::setInterruptPriority(byte preempt, byte sub_priority) const {
		NVIC.setPriority(IRQ_ETH, preempt, sub_priority);
		NVIC.setPriority(IRQ_ETH_WKUP, preempt, sub_priority);
	}
	void ETH_t::enInterrupt(bool ena) const {
		NVIC.setAble(IRQ_ETH, ena);
		NVIC.setAble(IRQ_ETH_WKUP, ena);
	}
}
#endif
