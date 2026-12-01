// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] System Management Bus
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../../inc/cpp/Device/Bus/Serial/IIC-SMBUS.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../../inc/cpp/Device/SysTick"
namespace uni {
	class SMBusRegisterGuard {
		stduint mask;
	public:
		SMBusRegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
		~SMBusRegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
	};
	uint32 SMBUS_t::Initialize() {
		if(state == _SMBUS_STATE_RESET)
		{
			locked = false;
		}
		state = _SMBUS_STATE_BUSY;
		Reg(IICReg::CR1).setof(0, false);
		Reg(IICReg::TIMINGR) = settings.timing & _SMBUS_TIMING_MASK;
		Reg(IICReg::TIMEOUTR) &= ~_SMBUS_REG_TIMEOUTR_TIMOUTEN;
		Reg(IICReg::TIMEOUTR) &= ~_SMBUS_REG_TIMEOUTR_TEXTEN;
		Reg(IICReg::TIMEOUTR) = settings.bus_timeout;
		Reg(IICReg::OAR1) &= ~_SMBUS_REG_OAR1_OA1EN;
		if(settings.own_address1 != 0U)
		{
			if(settings.addressing_mode == _SMBUS_ADDRESSINGMODE_7BIT)
			{
				Reg(IICReg::OAR1) = (_SMBUS_REG_OAR1_OA1EN | settings.own_address1);
			}
			else
			{
				Reg(IICReg::OAR1) = (_SMBUS_REG_OAR1_OA1EN | _SMBUS_REG_OAR1_OA1MODE | settings.own_address1);
			}
		}
		if(settings.addressing_mode == _SMBUS_ADDRESSINGMODE_10BIT)
		{
			Reg(IICReg::CR2) = (_SMBUS_REG_CR2_ADD10);
		}
		Reg(IICReg::CR2) |= (_SMBUS_REG_CR2_AUTOEND | _SMBUS_REG_CR2_NACK);
		Reg(IICReg::OAR2) = (settings.dual_address | settings.own_address2 | (settings.own_address2_mask << 8U));
		Reg(IICReg::CR1) = (settings.general_call | settings.no_stretch | settings.packet_error_check | settings.peripheral_mode | settings.analog_filter);
		if( (settings.packet_error_check == _SMBUS_PEC_ENABLE)
		&& ( (settings.peripheral_mode == _SMBUS_PERIPHERAL_MODE_SMBUS_SLAVE) || (settings.peripheral_mode == _SMBUS_PERIPHERAL_MODE_SMBUS_SLAVE_ARP) ) )
		{
			Reg(IICReg::CR1) |= _SMBUS_REG_CR1_SBC;
		}
		Reg(IICReg::CR1).setof(0, true);
		error_code = _SMBUS_ERROR_NONE;
		previous_state = _SMBUS_STATE_READY;
		state = _SMBUS_STATE_READY;
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::Deinitialize() {
		state = _SMBUS_STATE_BUSY;
		Reg(IICReg::CR1).setof(0, false);
		error_code = _SMBUS_ERROR_NONE;
		previous_state =  _SMBUS_STATE_RESET;
		state = _SMBUS_STATE_RESET;
		locked = false;
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::MasterTransmit(uint16 address, byte *data, uint16 count, uint32 option) {
		if(state == _SMBUS_STATE_READY)
		{
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			state = _SMBUS_STATE_MASTER_BUSY_TX;
			error_code = _SMBUS_ERROR_NONE;
			buffer = data;
			remaining = count;
			frame_option = option;
			if(buffer == nullptr)
			{
				frame_option &= ~_SMBUS_AUTOEND_MODE;
			}
			if(count > _SMBUS_MAX_CHUNK)
			{
				chunk = _SMBUS_MAX_CHUNK;
			}
			else
			{
				chunk = count;
			}
			if( (chunk == _SMBUS_MAX_CHUNK) && (chunk < remaining) )
			{
				TransferConfig(address,chunk, _SMBUS_RELOAD_MODE | (frame_option & _SMBUS_SENDPEC_MODE), _SMBUS_GENERATE_START_WRITE);
			}
			else
			{
				if((previous_state == _SMBUS_STATE_MASTER_BUSY_TX) && (IsOtherFrame(frame_option) == 0))
				{
					TransferConfig(address,chunk, frame_option, _SMBUS_NO_STARTSTOP);
				}
				else
				{
					ConvertFrameOption();
					TransferConfig(address,chunk, frame_option, _SMBUS_GENERATE_START_WRITE);
				}
				if(Reg(IICReg::CR2).mask(26, 1) != 0)
				{
					chunk--;
					remaining--;
				}
			}
			locked = false;
			EnableSources(_SMBUS_IT_TX);
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_BUSY;
		}
	}

	uint32 SMBUS_t::MasterReceive(uint16 address, byte *data, uint16 count, uint32 option) {
		if(state == _SMBUS_STATE_READY)
		{
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			state = _SMBUS_STATE_MASTER_BUSY_RX;
			error_code = _SMBUS_ERROR_NONE;
			buffer = data;
			remaining = count;
			frame_option = option;
			if(buffer == nullptr)
			{
				frame_option &= ~_SMBUS_AUTOEND_MODE;
			}
			if(count > _SMBUS_MAX_CHUNK)
			{
				chunk = _SMBUS_MAX_CHUNK;
			}
			else
			{
				chunk = count;
			}
			if( (chunk == _SMBUS_MAX_CHUNK) && (chunk < remaining) )
			{
				TransferConfig(address,chunk, _SMBUS_RELOAD_MODE  | (frame_option & _SMBUS_SENDPEC_MODE), _SMBUS_GENERATE_START_READ);
			}
			else
			{
				if((previous_state == _SMBUS_STATE_MASTER_BUSY_RX) && (IsOtherFrame(frame_option) == 0))
				{
					TransferConfig(address,chunk, frame_option, _SMBUS_NO_STARTSTOP);
				}
				else
				{
					ConvertFrameOption();
					TransferConfig(address,chunk, frame_option, _SMBUS_GENERATE_START_READ);
				}
			}
			locked = false;
			EnableSources(_SMBUS_IT_RX);
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_BUSY;
		}
	}

	uint32 SMBUS_t::AbortMaster(uint16 address) {
		if(state == _SMBUS_STATE_READY)
		{
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			if(previous_state == _SMBUS_STATE_MASTER_BUSY_TX)
			{
				state = _SMBUS_STATE_MASTER_BUSY_TX;
			}
			else if(previous_state == _SMBUS_STATE_MASTER_BUSY_RX)
			{
				state = _SMBUS_STATE_MASTER_BUSY_RX;
			}
			else
			{
				locked = false;
				return _SMBUS_STATUS_ERROR;
			}
			error_code = _SMBUS_ERROR_NONE;
			TransferConfig(address, 1U, _SMBUS_AUTOEND_MODE, _SMBUS_NO_STARTSTOP);
			locked = false;
			if(state == _SMBUS_STATE_MASTER_BUSY_TX)
			{
				EnableSources(_SMBUS_IT_TX);
			}
			else if(state == _SMBUS_STATE_MASTER_BUSY_RX)
			{
				EnableSources(_SMBUS_IT_RX);
			}
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_BUSY;
		}
	}

	uint32 SMBUS_t::SlaveTransmit(byte *data, uint16 count, uint32 option) {
		if(state == _SMBUS_STATE_LISTEN)
		{
			if((data == nullptr) || (count == 0U))
			{
				return  _SMBUS_STATUS_ERROR;
			}
			DisableSources(_SMBUS_IT_ADDR | _SMBUS_IT_TX);
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			state |= _SMBUS_STATE_SLAVE_BUSY_TX;
			error_code = _SMBUS_ERROR_NONE;
			Reg(IICReg::CR1) |= _SMBUS_REG_CR1_SBC;
			Reg(IICReg::CR2) &= ~_SMBUS_REG_CR2_NACK;
			buffer = data;
			remaining = count;
			frame_option = option;
			ConvertFrameOption();
			if(count > _SMBUS_MAX_CHUNK)
			{
				chunk = _SMBUS_MAX_CHUNK;
			}
			else
			{
				chunk = count;
			}
			if( (chunk == _SMBUS_MAX_CHUNK) && (chunk < remaining) )
			{
				TransferConfig(0U,chunk, _SMBUS_RELOAD_MODE | (frame_option & _SMBUS_SENDPEC_MODE), _SMBUS_NO_STARTSTOP);
			}
			else
			{
				TransferConfig(0U,chunk, frame_option, _SMBUS_NO_STARTSTOP);
				if(Reg(IICReg::CR2).mask(26, 1) != 0)
				{
					chunk--;
					remaining--;
				}
			}
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ADDR);
			locked = false;
			EnableSources(_SMBUS_IT_TX | _SMBUS_IT_ADDR);
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_ERROR;
		}
	}

	uint32 SMBUS_t::SlaveReceive(byte *data, uint16 count, uint32 option) {
		if(state == _SMBUS_STATE_LISTEN)
		{
			if((data == nullptr) || (count == 0U))
			{
				return  _SMBUS_STATUS_ERROR;
			}
			DisableSources(_SMBUS_IT_ADDR | _SMBUS_IT_RX);
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			state |= _SMBUS_STATE_SLAVE_BUSY_RX;
			error_code = _SMBUS_ERROR_NONE;
			Reg(IICReg::CR1) |= _SMBUS_REG_CR1_SBC;
			Reg(IICReg::CR2) &= ~_SMBUS_REG_CR2_NACK;
			buffer = data;
			chunk = count;
			remaining = count;
			frame_option = option;
			ConvertFrameOption();
			if((chunk == 1U) || ((chunk == 2U) && (Reg(IICReg::CR2).mask(26, 1) != 0)))
			{
				TransferConfig(0U, chunk, frame_option, _SMBUS_NO_STARTSTOP);
			}
			else
			{
				TransferConfig(0U, 1U, frame_option | _SMBUS_RELOAD_MODE, _SMBUS_NO_STARTSTOP);
			}
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ADDR);
			locked = false;
			EnableSources(_SMBUS_IT_RX | _SMBUS_IT_ADDR);
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_ERROR;
		}
	}

	uint32 SMBUS_t::EnableListen() {
		state = _SMBUS_STATE_LISTEN;
		EnableSources(_SMBUS_IT_ADDR);
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::DisableListen() {
		if(state == _SMBUS_STATE_LISTEN)
		{
			state = _SMBUS_STATE_READY;
			DisableSources(_SMBUS_IT_ADDR);
			return _SMBUS_STATUS_OK;
		}
		else
		{
			return _SMBUS_STATUS_BUSY;
		}
	}

	uint32 SMBUS_t::EnableAlert() {
		Reg(IICReg::CR1) |= _SMBUS_REG_CR1_ALERTEN;
		Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ALERT);
		EnableSources(_SMBUS_IT_ALERT);
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::DisableAlert() {
		Reg(IICReg::CR1) &= ~_SMBUS_REG_CR1_ALERTEN;
		DisableSources(_SMBUS_IT_ALERT);
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::Probe(uint16 address, uint32 trials, uint32 timeout_ms) {
		uint64 started_ms = 0U;
		volatile uint32 attempt = 0U;
		if(state == _SMBUS_STATE_READY)
		{
			if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_BUSY)) == (_SMBUS_FLAG_BUSY)) != 0)
			{
				return _SMBUS_STATUS_BUSY;
			}
			if (locked) return _SMBUS_STATUS_BUSY;
			locked = true;
			state = _SMBUS_STATE_BUSY;
			error_code = _SMBUS_ERROR_NONE;
			do
			{
				Reg(IICReg::CR2) = ((settings.addressing_mode == _SMBUS_ADDRESSINGMODE_7BIT) ? (((address & _SMBUS_REG_CR2_SADD) | _SMBUS_REG_CR2_START | _SMBUS_REG_CR2_AUTOEND) & ~_SMBUS_REG_CR2_RD_WRN) : ((address & _SMBUS_REG_CR2_SADD) | _SMBUS_REG_CR2_ADD10 | _SMBUS_REG_CR2_START));
				started_ms = SysTick::getTick();
				while((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) == 0) && (((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) == 0) && (state != _SMBUS_STATE_TIMEOUT))
				{
					if(timeout_ms != _SMBUS_WAIT_FOREVER_MS)
					{
						if((timeout_ms == 0U) || (uint32(SysTick::getTick() - started_ms) > timeout_ms))
						{
							state = _SMBUS_STATE_READY;
							locked = false;
							return _SMBUS_STATUS_TIMEOUT;
						}
					}
				}
				if (((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) == 0)
				{
					if(WaitFlag(_SMBUS_FLAG_STOPF, 0, timeout_ms) != _SMBUS_STATUS_OK)
					{
						return _SMBUS_STATUS_TIMEOUT;
					}
					Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
					state = _SMBUS_STATE_READY;
					locked = false;
					return _SMBUS_STATUS_OK;
				}
				else
				{
					if(WaitFlag(_SMBUS_FLAG_STOPF, 0, timeout_ms) != _SMBUS_STATUS_OK)
					{
						return _SMBUS_STATUS_TIMEOUT;
					}
					Reg(IICReg::ICR).operator=(_SMBUS_FLAG_AF);
					Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
				}
				if (attempt++ == trials)
				{
					Reg(IICReg::CR2) |= _SMBUS_REG_CR2_STOP;
					if(WaitFlag(_SMBUS_FLAG_STOPF, 0, timeout_ms) != _SMBUS_STATUS_OK)
					{
						return _SMBUS_STATUS_TIMEOUT;
					}
					Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
				}
			}while(attempt < trials);
			state = _SMBUS_STATE_READY;
			locked = false;
			return _SMBUS_STATUS_TIMEOUT;
		}
		else
		{
			return _SMBUS_STATUS_BUSY;
		}
	}

	void SMBUS_t::EventRupt() {
		if (!owned) return;
		uint32 status_flags = 0U;
		status_flags = uint32(Reg(IICReg::ISR));
		if ((((((status_flags) & (_SMBUS_FLAG_TXIS)) == (_SMBUS_FLAG_TXIS)) != 0) || ((((status_flags) & (_SMBUS_FLAG_TCR)) == (_SMBUS_FLAG_TCR)) != 0) || ((((status_flags) & (_SMBUS_FLAG_TC)) == (_SMBUS_FLAG_TC)) != 0) || ((((status_flags) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) != 0) || ((((status_flags) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) != 0)) && (((uint32(Reg(IICReg::CR1)) & ((_SMBUS_IT_TCI| _SMBUS_IT_STOPI| _SMBUS_IT_NACKI | _SMBUS_IT_TXI))) == ((_SMBUS_IT_TCI| _SMBUS_IT_STOPI| _SMBUS_IT_NACKI | _SMBUS_IT_TXI))) != 0))
		{
			if ((state & _SMBUS_STATE_SLAVE_BUSY_TX) == _SMBUS_STATE_SLAVE_BUSY_TX)
			{
				SlaveRupt();
			}
			else if((state & _SMBUS_STATE_MASTER_BUSY_TX) == _SMBUS_STATE_MASTER_BUSY_TX)
			{
				MasterRupt();
			}
		}
		if ((((((status_flags) & (_SMBUS_FLAG_RXNE)) == (_SMBUS_FLAG_RXNE)) != 0) || ((((status_flags) & (_SMBUS_FLAG_TCR)) == (_SMBUS_FLAG_TCR)) != 0) || ((((status_flags) & (_SMBUS_FLAG_TC)) == (_SMBUS_FLAG_TC)) != 0) || ((((status_flags) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) != 0) || ((((status_flags) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) != 0)) && (((uint32(Reg(IICReg::CR1)) & ((_SMBUS_IT_TCI| _SMBUS_IT_STOPI| _SMBUS_IT_NACKI | _SMBUS_IT_RXI))) == ((_SMBUS_IT_TCI| _SMBUS_IT_STOPI| _SMBUS_IT_NACKI | _SMBUS_IT_RXI))) != 0))
		{
			if ((state & _SMBUS_STATE_SLAVE_BUSY_RX) == _SMBUS_STATE_SLAVE_BUSY_RX)
			{
				SlaveRupt();
			}
			else if((state & _SMBUS_STATE_MASTER_BUSY_RX) == _SMBUS_STATE_MASTER_BUSY_RX)
			{
				MasterRupt();
			}
		}
		if ((((((status_flags) & (_SMBUS_FLAG_ADDR)) == (_SMBUS_FLAG_ADDR)) != 0) || ((((status_flags) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) != 0) || ((((status_flags) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) != 0))
		&& ((((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ADDRI)) == (_SMBUS_IT_ADDRI)) != 0) || (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_STOPI)) == (_SMBUS_IT_STOPI)) != 0) || (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_NACKI)) == (_SMBUS_IT_NACKI)) != 0)))
		{
			if (state == _SMBUS_STATE_LISTEN)
			{
				SlaveRupt();
			}
		}
	}

	void SMBUS_t::ErrorRupt() {
		if (!owned) return;
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_BERR)) == (_SMBUS_FLAG_BERR)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_BUS;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_BERR);
		}
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_OVR)) == (_SMBUS_FLAG_OVR)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_OVERRUN;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_OVR);
		}
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_ARLO)) == (_SMBUS_FLAG_ARLO)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_ARBITRATION_LOST;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ARLO);
		}
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TIMEOUT)) == (_SMBUS_FLAG_TIMEOUT)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_BUS_TIMEOUT;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_TIMEOUT);
		}
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_ALERT)) == (_SMBUS_FLAG_ALERT)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_ALERT;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ALERT);
		}
		if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_PECERR)) == (_SMBUS_FLAG_PECERR)) != 0) && (((uint32(Reg(IICReg::CR1)) & (_SMBUS_IT_ERRI)) == (_SMBUS_IT_ERRI)) != 0))
		{
			error_code |= _SMBUS_ERROR_PACKET_CHECK;
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_PECERR);
		}
		if((error_code != _SMBUS_ERROR_NONE)&&(error_code != _SMBUS_ERROR_NO_ACKNOWLEDGE))
		{
			if((error_code & _SMBUS_ERROR_ALERT) != _SMBUS_ERROR_ALERT)
			{
				if(((state & _SMBUS_STATE_SLAVE_BUSY_TX) == _SMBUS_STATE_SLAVE_BUSY_TX)
				|| ((state & _SMBUS_STATE_SLAVE_BUSY_RX) == _SMBUS_STATE_SLAVE_BUSY_RX))
				{
					previous_state = _SMBUS_STATE_READY;
					state = _SMBUS_STATE_LISTEN;
				}
			}
			if (handler_error) handler_error(*this, handler_context);
		}
	}

	uint32 SMBUS_t::MasterRupt() {
		uint16 address;
		if (locked) return _SMBUS_STATUS_BUSY;
		locked = true;
		if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) != 0)
		{
			Reg(IICReg::ICR).operator=(_SMBUS_FLAG_AF);
			error_code |= _SMBUS_ERROR_NO_ACKNOWLEDGE;
			locked = false;
			if (handler_error) handler_error(*this, handler_context);
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) != 0)
		{
			if(state == _SMBUS_STATE_MASTER_BUSY_TX)
			{
				DisableSources(_SMBUS_IT_TX);
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
				Reg(IICReg::CR2).operator&=(~(_SMBUS_REG_CR2_SADD | _SMBUS_REG_CR2_HEAD10R | _SMBUS_REG_CR2_NBYTES | _SMBUS_REG_CR2_RELOAD | _SMBUS_REG_CR2_RD_WRN));
				Reg(IICReg::CR1).setof(0, false);
				previous_state = _SMBUS_STATE_READY;
				state = _SMBUS_STATE_READY;
				locked = false;
				Reg(IICReg::CR1).setof(0, true);
				if (handler_master_transmit_complete) handler_master_transmit_complete(*this, handler_context);
			}
			else if(state == _SMBUS_STATE_MASTER_BUSY_RX)
			{
				if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_RXNE)) == (_SMBUS_FLAG_RXNE)) != 0)
				{
					(*buffer++) = Reg(IICReg::RXDR);
					if((chunk > 0U))
					{
						chunk--;
						remaining--;
					}
				}
				DisableSources(_SMBUS_IT_RX);
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
				Reg(IICReg::CR2).operator&=(~(_SMBUS_REG_CR2_SADD | _SMBUS_REG_CR2_HEAD10R | _SMBUS_REG_CR2_NBYTES | _SMBUS_REG_CR2_RELOAD | _SMBUS_REG_CR2_RD_WRN));
				previous_state = _SMBUS_STATE_READY;
				state = _SMBUS_STATE_READY;
				locked = false;
				if (handler_master_receive_complete) handler_master_receive_complete(*this, handler_context);
			}
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_RXNE)) == (_SMBUS_FLAG_RXNE)) != 0)
		{
			(*buffer++) = Reg(IICReg::RXDR);
			chunk--;
			remaining--;
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TXIS)) == (_SMBUS_FLAG_TXIS)) != 0)
		{
			Reg(IICReg::TXDR) = (*buffer++);
			chunk--;
			remaining--;
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TCR)) == (_SMBUS_FLAG_TCR)) != 0)
		{
			if((chunk == 0U)&&(remaining != 0U))
			{
				address = (Reg(IICReg::CR2) & _SMBUS_REG_CR2_SADD);
				if(remaining > _SMBUS_MAX_CHUNK)
				{
					TransferConfig(address, _SMBUS_MAX_CHUNK, (_SMBUS_RELOAD_MODE | (frame_option & _SMBUS_SENDPEC_MODE)), _SMBUS_NO_STARTSTOP);
					chunk = _SMBUS_MAX_CHUNK;
				}
				else
				{
					chunk = remaining;
					TransferConfig(address,chunk, frame_option, _SMBUS_NO_STARTSTOP);
					if(Reg(IICReg::CR2).mask(26, 1) != 0)
					{
						chunk--;
						remaining--;
					}
				}
			}
			else if((chunk == 0U)&&(remaining == 0U))
			{
				if(Reg(IICReg::CR2).mask(25, 1) != _SMBUS_AUTOEND_MODE)
				{
					if(state == _SMBUS_STATE_MASTER_BUSY_TX)
					{
						DisableSources(_SMBUS_IT_TX);
						previous_state = state;
						state = _SMBUS_STATE_READY;
						locked = false;
						if (handler_master_transmit_complete) handler_master_transmit_complete(*this, handler_context);
					}
					else if(state == _SMBUS_STATE_MASTER_BUSY_RX)
					{
						DisableSources(_SMBUS_IT_RX);
						previous_state = state;
						state = _SMBUS_STATE_READY;
						locked = false;
						if (handler_master_receive_complete) handler_master_receive_complete(*this, handler_context);
					}
				}
			}
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TC)) == (_SMBUS_FLAG_TC)) != 0)
		{
			if(remaining == 0U)
			{
				if(buffer == nullptr)
				{
					Reg(IICReg::CR2) |= _SMBUS_REG_CR2_STOP;
				}
				else if(Reg(IICReg::CR2).mask(25, 1) != _SMBUS_AUTOEND_MODE)
				{
					if(state == _SMBUS_STATE_MASTER_BUSY_TX)
					{
						DisableSources(_SMBUS_IT_TX);
						previous_state = state;
						state = _SMBUS_STATE_READY;
						locked = false;
						if (handler_master_transmit_complete) handler_master_transmit_complete(*this, handler_context);
					}
					else if(state == _SMBUS_STATE_MASTER_BUSY_RX)
					{
						DisableSources(_SMBUS_IT_RX);
						previous_state = state;
						state = _SMBUS_STATE_READY;
						locked = false;
						if (handler_master_receive_complete) handler_master_receive_complete(*this, handler_context);
					}
				}
			}
		}
		locked = false;
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::SlaveRupt() {
		byte direction = 0U;
		uint16 matched_address = 0U;
		if (locked) return _SMBUS_STATUS_BUSY;
		locked = true;
		if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_AF)) == (_SMBUS_FLAG_AF)) != 0)
		{
			if(remaining == 0U)
			{
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_AF);
				locked = false;
			}
			else
			{
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_AF);
				previous_state = state;
				state &= ~((uint32)_SMBUS_STATE_SLAVE_BUSY_TX);
				state &= ~((uint32)_SMBUS_STATE_SLAVE_BUSY_RX);
				DisableSources(_SMBUS_IT_RX | _SMBUS_IT_TX);
				error_code |= _SMBUS_ERROR_NO_ACKNOWLEDGE;
				locked = false;
				if (handler_error) handler_error(*this, handler_context);
			}
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_ADDR)) == (_SMBUS_FLAG_ADDR)) != 0)
		{
			direction = Reg(IICReg::ISR).masof(16, 1);
			matched_address = Reg(IICReg::ISR).masof(17, 7);
			Reg(IICReg::CR1).operator&=(~(_SMBUS_IT_ADDRI));
			locked = false;
			if (handler_address) handler_address(*this, direction ? SMBUSDirection::Transmit : SMBUSDirection::Receive, matched_address, handler_context);
		}
		else if((((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_RXNE)) == (_SMBUS_FLAG_RXNE)) != 0) || (((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TCR)) == (_SMBUS_FLAG_TCR)) != 0))
		{
			if( (state & _SMBUS_STATE_SLAVE_BUSY_RX) == _SMBUS_STATE_SLAVE_BUSY_RX)
			{
				(*buffer++) = Reg(IICReg::RXDR);
				chunk--;
				remaining--;
				if(remaining == 1U)
				{
					frame_option &= ~_SMBUS_RELOAD_MODE;
					TransferConfig(0U ,1U , frame_option, _SMBUS_NO_STARTSTOP);
				}
				else if(remaining == 0U)
				{
					DisableSources(_SMBUS_IT_RX);
					previous_state = state;
					state &= ~((uint32)_SMBUS_STATE_SLAVE_BUSY_RX);
					locked = false;
					if (handler_slave_receive_complete) handler_slave_receive_complete(*this, handler_context);
				}
				else
				{
					TransferConfig(0U, 1U, _SMBUS_RELOAD_MODE  | (frame_option & _SMBUS_SENDPEC_MODE), _SMBUS_NO_STARTSTOP);
					Reg(IICReg::CR2) &= ~_SMBUS_REG_CR2_NACK;
				}
			}
			else if( (state & _SMBUS_STATE_SLAVE_BUSY_TX) == _SMBUS_STATE_SLAVE_BUSY_TX)
			{
				if((chunk == 0U)&&(remaining != 0U))
				{
					if(remaining > _SMBUS_MAX_CHUNK)
					{
						TransferConfig(0U, _SMBUS_MAX_CHUNK, (_SMBUS_RELOAD_MODE | (frame_option & _SMBUS_SENDPEC_MODE)), _SMBUS_NO_STARTSTOP);
						chunk = _SMBUS_MAX_CHUNK;
					}
					else
					{
						chunk = remaining;
						TransferConfig(0U, chunk, frame_option, _SMBUS_NO_STARTSTOP);
						if(Reg(IICReg::CR2).mask(26, 1) != 0)
						{
							chunk--;
							remaining--;
						}
					}
				}
			}
		}
		else if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_TXIS)) == (_SMBUS_FLAG_TXIS)) != 0)
		{
			if(remaining > 0U)
			{
				Reg(IICReg::TXDR) = (*buffer++);
				remaining--;
				chunk--;
			}
			if(remaining == 0U)
			{
				DisableSources(_SMBUS_IT_TX);
				previous_state = state;
				state &= ~((uint32)_SMBUS_STATE_SLAVE_BUSY_TX);
				locked = false;
				if (handler_slave_transmit_complete) handler_slave_transmit_complete(*this, handler_context);
			}
		}
		if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_STOPF)) == (_SMBUS_FLAG_STOPF)) != 0)
		{
			if((state & _SMBUS_STATE_LISTEN) == _SMBUS_STATE_LISTEN)
			{
				if(((uint32(Reg(IICReg::ISR)) & (_SMBUS_FLAG_RXNE)) == (_SMBUS_FLAG_RXNE)) != 0)
				{
					(*buffer++) = Reg(IICReg::RXDR);
					if((chunk > 0U))
					{
						chunk--;
						remaining--;
					}
				}
				DisableSources(_SMBUS_IT_RX | _SMBUS_IT_TX);
				DisableSources(_SMBUS_IT_ADDR);
				Reg(IICReg::CR2) |= _SMBUS_REG_CR2_NACK;
				Reg(IICReg::CR2).operator&=(~(_SMBUS_REG_CR2_SADD | _SMBUS_REG_CR2_HEAD10R | _SMBUS_REG_CR2_NBYTES | _SMBUS_REG_CR2_RELOAD | _SMBUS_REG_CR2_RD_WRN));
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_STOPF);
				Reg(IICReg::ICR).operator=(_SMBUS_FLAG_ADDR);
				frame_option = 0U;
				previous_state = state;
				state = _SMBUS_STATE_READY;
				locked = false;
				if (handler_listen_complete) handler_listen_complete(*this, handler_context);
			}
		}
		locked = false;
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::EnableSources(uint16 requests) {
		uint32 sources = 0U;
		if((requests & _SMBUS_IT_ALERT) == _SMBUS_IT_ALERT)
		{
			sources |= _SMBUS_IT_ERRI;
		}
		if((requests & _SMBUS_IT_ADDR) == _SMBUS_IT_ADDR)
		{
			sources |= _SMBUS_IT_ADDRI | _SMBUS_IT_STOPI | _SMBUS_IT_NACKI | _SMBUS_IT_ERRI;
		}
		if((requests & _SMBUS_IT_TX) == _SMBUS_IT_TX)
		{
			sources |= _SMBUS_IT_ERRI | _SMBUS_IT_TCI | _SMBUS_IT_STOPI | _SMBUS_IT_NACKI | _SMBUS_IT_TXI;
		}
		if((requests & _SMBUS_IT_RX) == _SMBUS_IT_RX)
		{
			sources |= _SMBUS_IT_ERRI | _SMBUS_IT_TCI | _SMBUS_IT_STOPI | _SMBUS_IT_NACKI | _SMBUS_IT_RXI;
		}
		Reg(IICReg::CR1).operator|=(sources);
		return _SMBUS_STATUS_OK;
	}

	uint32 SMBUS_t::DisableSources(uint16 requests) {
		uint32 sources = 0U;
		if( ((requests & _SMBUS_IT_ALERT) == _SMBUS_IT_ALERT) && (state == _SMBUS_STATE_READY) )
		{
			sources |= _SMBUS_IT_ERRI;
		}
		if((requests & _SMBUS_IT_TX) == _SMBUS_IT_TX)
		{
			sources |= _SMBUS_IT_TCI | _SMBUS_IT_TXI;
			if((Reg(IICReg::CR1).mask(22, 1) == 0)
			&& ((state & _SMBUS_STATE_LISTEN) != _SMBUS_STATE_LISTEN))
			{
				sources |= _SMBUS_IT_ERRI;
			}
			if((state & _SMBUS_STATE_LISTEN) != _SMBUS_STATE_LISTEN)
			{
				sources |= _SMBUS_IT_STOPI | _SMBUS_IT_NACKI;
			}
		}
		if((requests & _SMBUS_IT_RX) == _SMBUS_IT_RX)
		{
			sources |= _SMBUS_IT_TCI | _SMBUS_IT_RXI;
			if((Reg(IICReg::CR1).mask(22, 1) == 0)
			&& ((state & _SMBUS_STATE_LISTEN) != _SMBUS_STATE_LISTEN))
			{
				sources |= _SMBUS_IT_ERRI;
			}
			if((state & _SMBUS_STATE_LISTEN) != _SMBUS_STATE_LISTEN)
			{
				sources |= _SMBUS_IT_STOPI | _SMBUS_IT_NACKI;
			}
		}
		if((requests & _SMBUS_IT_ADDR) == _SMBUS_IT_ADDR)
		{
			sources |= _SMBUS_IT_ADDRI | _SMBUS_IT_STOPI | _SMBUS_IT_NACKI;
			if(Reg(IICReg::CR1).mask(22, 1) == 0)
			{
				sources |= _SMBUS_IT_ERRI;
			}
		}
		Reg(IICReg::CR1).operator&=(~(sources));
		return _SMBUS_STATUS_OK;
	}

	// Millisecond subtraction is reduced to the hardware timebase width to preserve wraparound.
	uint32 SMBUS_t::WaitFlag(uint32 flag, bool status, uint32 timeout_ms) {
		uint64 started_ms = SysTick::getTick();
		if(status == 0)
		{
			while(((uint32(Reg(IICReg::ISR)) & (flag)) == (flag)) == 0)
			{
				if(timeout_ms != _SMBUS_WAIT_FOREVER_MS)
				{
					if((timeout_ms == 0U) || (uint32(SysTick::getTick() - started_ms) > timeout_ms))
					{
						previous_state = state;
						state= _SMBUS_STATE_READY;
						locked = false;
						return _SMBUS_STATUS_TIMEOUT;
					}
				}
			}
		}
		else
		{
			while(((uint32(Reg(IICReg::ISR)) & (flag)) == (flag)) != 0)
			{
				if(timeout_ms != _SMBUS_WAIT_FOREVER_MS)
				{
					if((timeout_ms == 0U) || (uint32(SysTick::getTick() - started_ms) > timeout_ms))
					{
						previous_state = state;
						state= _SMBUS_STATE_READY;
						locked = false;
						return _SMBUS_STATUS_TIMEOUT;
					}
				}
			}
		}
		return _SMBUS_STATUS_OK;
	}

	void SMBUS_t::TransferConfig(uint16 address, byte count, uint32 mode, uint32 request) {
		Reg(IICReg::CR2).operator=((Reg(IICReg::CR2) & ~(((_SMBUS_REG_CR2_SADD | _SMBUS_REG_CR2_NBYTES | _SMBUS_REG_CR2_RELOAD | _SMBUS_REG_CR2_AUTOEND | (_SMBUS_REG_CR2_RD_WRN & (uint32)(request >> (31U - _SMBUS_REG_CR2_RD_WRN_Pos))) | _SMBUS_REG_CR2_START | _SMBUS_REG_CR2_STOP  | _SMBUS_REG_CR2_PECBYTE)))) | (
		(uint32)(((uint32)address & _SMBUS_REG_CR2_SADD) | (((uint32)count << _SMBUS_REG_CR2_NBYTES_Pos) & _SMBUS_REG_CR2_NBYTES) | (uint32)mode | (uint32)request)));
	}

	void SMBUS_t::ConvertFrameOption() {
		if(frame_option == _SMBUS_OTHER_FRAME_NO_PEC)
		{
			frame_option = _SMBUS_FIRST_FRAME;
		}
		else if(frame_option == _SMBUS_OTHER_FRAME_WITH_PEC)
		{
			frame_option = _SMBUS_FIRST_FRAME | _SMBUS_SENDPEC_MODE;
		}
		else if(frame_option == _SMBUS_OTHER_AND_LAST_FRAME_NO_PEC)
		{
			frame_option = _SMBUS_FIRST_AND_LAST_FRAME_NO_PEC;
		}
		else if(frame_option == _SMBUS_OTHER_AND_LAST_FRAME_WITH_PEC)
		{
			frame_option = _SMBUS_FIRST_AND_LAST_FRAME_WITH_PEC;
		}
	}

	SMBUS_t::SMBUS_t(IIC_HARD& peripheral) : iic(peripheral) {}
	Reference SMBUS_t::Reg(IICReg reg) const { return iic[reg]; }
	void SMBUS_t::DispatchEvent(pureptr_t context) { ((SMBUS_t*)context)->EventRupt(); }
	void SMBUS_t::DispatchError(pureptr_t context) { ((SMBUS_t*)context)->ErrorRupt(); }
	bool SMBUS_t::IsOtherFrame(uint32 option) {
		return option == _SMBUS_OTHER_FRAME_NO_PEC || option == _SMBUS_OTHER_FRAME_WITH_PEC ||
		option == _SMBUS_OTHER_AND_LAST_FRAME_NO_PEC || option == _SMBUS_OTHER_AND_LAST_FRAME_WITH_PEC;
	}
	bool SMBUS_t::setMode(const SMBUSConfig_t& value) {
		if (owned || value.own_address2_mask > 7 || value.own_address2 > 127 ||
		(value.address_mode != SMBUSAddressMode::Bits7 && value.address_mode != SMBUSAddressMode::Bits10) ||
		(value.address_mode == SMBUSAddressMode::Bits7 ? value.own_address1 > 127 : value.own_address1 > 1023) ||
		(value.peripheral_mode != SMBUSPeripheralMode::Host && value.peripheral_mode != SMBUSPeripheralMode::Device &&
		value.peripheral_mode != SMBUSPeripheralMode::DeviceARP)) return false;
		// RM0433/RM0399/RM0455/RM0468: reserved TIMINGR and TIMEOUTR bits must remain clear.
		if ((value.timing & ~_SMBUS_TIMING_MASK) || (value.bus_timeout & ~_SMBUS_TIMEOUT_MASK)) return false;
		if (!iic.AcquireSMBus(this, DispatchEvent, DispatchError)) return false;
		owned = true;
		config = value;
		settings.timing = value.timing;
		settings.analog_filter = value.analog_filter ? 0 : _SMBUS_REG_CR1_ANFOFF;
		settings.addressing_mode = value.address_mode == SMBUSAddressMode::Bits7 ? _SMBUS_ADDRESSINGMODE_7BIT : _SMBUS_ADDRESSINGMODE_10BIT;
		settings.own_address1 = value.address_mode == SMBUSAddressMode::Bits7 ? value.own_address1 << 1 : value.own_address1;
		settings.own_address2 = uint32(value.own_address2) << 1;
		settings.own_address2_mask = value.own_address2_mask;
		settings.dual_address = value.dual_address ? _SMBUS_REG_OAR2_OA2EN : 0;
		settings.general_call = value.general_call ? _SMBUS_REG_CR1_GCEN : 0;
		settings.no_stretch = value.no_stretch ? _SMBUS_REG_CR1_NOSTRETCH : 0;
		settings.packet_error_check = value.packet_error_check ? _SMBUS_REG_CR1_PECEN : 0;
		settings.peripheral_mode = value.peripheral_mode == SMBUSPeripheralMode::Host ? _SMBUS_REG_CR1_SMBHEN :
		(value.peripheral_mode == SMBUSPeripheralMode::DeviceARP ? _SMBUS_REG_CR1_SMBDEN : 0);
		settings.bus_timeout = value.bus_timeout;
		return Initialize() == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::canMode() {
		SMBusRegisterGuard guard;
		if (!owned || locked || Reg(IICReg::ISR).bitof(15)) return false;
		Reg(IICReg::CR1).maset(1, 7, 0);
		Deinitialize();
		Reg(IICReg::CR1) = 0;
		Reg(IICReg::CR2) = 0;
		Reg(IICReg::OAR1) = 0;
		Reg(IICReg::OAR2) = 0;
		Reg(IICReg::TIMINGR) = 0;
		Reg(IICReg::TIMEOUTR) = 0;
		Reg(IICReg::ICR) = _SMBUS_CLEARABLE_FLAGS;
		buffer = nullptr;
		remaining = chunk = 0;
		if (!iic.ReleaseSMBus(this)) return false;
		owned = false;
		return true;
	}
	bool SMBUS_t::ValidTransfer(const byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address) const {
		if (!owned || locked || !Reg(IICReg::CR1).bitof(0) || count > 65535 ||
		(role != IICRole::Master && role != IICRole::Slave)) return false;
		const uint32 frame = uint32(option);
		if (frame != _SMBUS_FIRST_FRAME && frame != _SMBUS_NEXT_FRAME &&
		frame != _SMBUS_FIRST_AND_LAST_FRAME_NO_PEC && frame != _SMBUS_FIRST_AND_LAST_FRAME_WITH_PEC && !IsOtherFrame(frame)) return false;
		const bool pec = (frame & _SMBUS_SENDPEC_MODE) || frame == _SMBUS_OTHER_FRAME_WITH_PEC || frame == _SMBUS_OTHER_AND_LAST_FRAME_WITH_PEC;
		if (pec && (!config.packet_error_check || !count)) return false;
		if (role == IICRole::Slave) return address == 0 && data && count && (state & _SMBUS_STATE_LISTEN);
		if (config.address_mode == SMBUSAddressMode::Bits7 ? (address > 254 || (address & 1)) : address > 1023) return false;
// Null data is the master address-only sequence; no data byte is dereferenced.
		return state == _SMBUS_STATE_READY && (data || !count);
	}
	bool SMBUS_t::Transmit(const byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address) {
		if (!ValidTransfer(data, count, option, role, address)) return false;
		return (role == IICRole::Master ? MasterTransmit(address, (byte*)data, uint16(count), uint32(option)) :
		SlaveTransmit((byte*)data, uint16(count), uint32(option))) == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::Receive(byte* data, stduint count, SMBUSFrameOption option, IICRole role, uint16 address) {
		if (!data || !count || !ValidTransfer(data, count, option, role, address)) return false;
		return (role == IICRole::Master ? MasterReceive(address, data, uint16(count), uint32(option)) :
		SlaveReceive(data, uint16(count), uint32(option))) == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::MasterAbort(uint16 address) {
		if (!owned || locked || (config.address_mode == SMBUSAddressMode::Bits7 ? (address > 254 || (address & 1)) : address > 1023)) return false;
		return AbortMaster(address) == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::enListen(bool enable) {
		if (!owned || locked || !Reg(IICReg::CR1).bitof(0) ||
		(enable && state != _SMBUS_STATE_READY && state != _SMBUS_STATE_LISTEN)) return false;
		return (enable ? EnableListen() : DisableListen()) == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::enAlert(bool enable) {
		if (!owned || locked) return false;
		return (enable ? EnableAlert() : DisableAlert()) == _SMBUS_STATUS_OK;
	}
	bool SMBUS_t::IsDeviceReady(uint16 address, uint32 trials, uint32 timeout_ms) {
		if (!owned || !trials || locked || !Reg(IICReg::CR1).bitof(0) ||
		(config.address_mode == SMBUSAddressMode::Bits7 ? (address > 254 || (address & 1)) : address > 1023)) return false;
		return Probe(address, trials, timeout_ms) == _SMBUS_STATUS_OK;
	}
	uint32 SMBUS_t::getFlags() const { return owned ? uint32(Reg(IICReg::ISR)) : 0; }
	bool SMBUS_t::ClearFlags(uint32 flags) {
		if (!owned || (flags & ~_SMBUS_CLEARABLE_FLAGS)) return false;
		Reg(IICReg::ICR) = flags;
		return true;
	}
	uint32 SMBUS_t::getInterrupts() const { return owned ? Reg(IICReg::CR1).mask(1, 7) : 0; }
	bool SMBUS_t::enInterrupts(uint32 mask, bool enable) {
		if (!owned || (mask & ~_SMBUS_INTERRUPT_MASK) || (!enable && (locked || (state != _SMBUS_STATE_READY && state != _SMBUS_STATE_RESET)))) return false;
		if (enable) Reg(IICReg::CR1) |= mask;
		else Reg(IICReg::CR1) &= ~mask;
		return true;
	}
	bool SMBUS_t::enAble(bool enable) {
		if (!owned || locked || (state != _SMBUS_STATE_READY && state != _SMBUS_STATE_RESET) ||
		previous_state == _SMBUS_STATE_MASTER_BUSY_TX || previous_state == _SMBUS_STATE_MASTER_BUSY_RX ||
		Reg(IICReg::ISR).bitof(15)) return false;
		Reg(IICReg::CR1).setof(0, enable);
		return true;
	}
	bool SMBUS_t::GenerateNACK() {
		if (!owned || (state & 0xF0U) < 0x30U) return false;
		Reg(IICReg::CR2).setof(15);
		return true;
	}
	byte SMBUS_t::getID() const { return iic.id; }
}
#endif
