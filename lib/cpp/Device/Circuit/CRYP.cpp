// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Cryptographic Processor
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/Circuit/CRYP.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/NVIC"
#include "../../../../inc/cpp/Device/SysTick"
extern "C" char _IDN_BOARD[16];
namespace uni {
	namespace {
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		void Modify(Reference reg, uint32 mask, uint32 value) {
			uint32 next = reg;
			Reference_T<uint32> bits(&next);
			for (byte bit = 0; bit < 32; ++bit)
				if (mask & (1U << bit)) bits.setof(bit, (value & (1U << bit)) != 0);
			reg = next;
		}
		uint32 Milliseconds() { return uint32(SysTick::getTick()); }
		uint32 ReverseBytes(uint32 value) {
			return (value >> 24) | ((value >> 8) & 0xFF00U) | ((value << 8) & 0xFF0000U) | (value << 24);
		}
		uint32 RotateRight(uint32 value, byte bits) { return (value >> bits) | (value << (32 - bits)); }
		uint32 ReverseBits(uint32 value) {
			uint32 result = 0;
			for (byte bit = 0; bit < 32; ++bit) { result = (result << 1) | (value & 1); value >>= 1; }
			return result;
		}
		bool InException() { stduint exception; _ASM volatile("mrs %0, ipsr" : "=r"(exception)); return exception != 0; }
		bool Aligned(const void* address) { return address && (_IMM(address) & 3U) == 0; }
		bool ValidStream(const DMAStream* stream) {
			const stduint address = _IMM(stream);
			return stream && (address & 15U) == 0 && (address >> 8) >= 1 && (address >> 8) <= 2 && ((address >> 4) & 15U) < 8;
		}
	}
	CRYP_t CRYP1;
	CRYP_t* CRYP_t::owner = nullptr;
	bool CRYP_t::Available() const {
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return (a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) || (a == 'B' && (b == '0' || b == '3'));
	}
	void CRYP_t::enClock(bool enable) {
		if (!Available() || (owner && owner != this)) return;
		if (!enable && (state == _CRYP_STATE_BUSY || dma_owned)) { error_code |= _CRYP_ERROR_BUSY; return; }
		RegisterGuard guard;
		RCC[RCCReg::AHB2ENR].setof(_CRYP_RCC_POSITION, enable);
		(void)RCC[RCCReg::AHB2ENR].bitof(_CRYP_RCC_POSITION);
	}
	void CRYP_t::Enable(bool enable) { self[CRYPReg::CR].setof(_CRYP_CR_CRYPEN_Pos, enable); }
	bool CRYP_t::ReadFlag(uint32 flag) const {
		const uint32 value = self[(flag >> 24) ? CRYPReg::RISR : CRYPReg::SR];
		return (value & (flag & _CRYP_FLAG_MASK)) == (flag & _CRYP_FLAG_MASK);
	}
	bool CRYP_t::Configure(const CRYPConfig_t& config) {
		const uint32 algorithm = uint32(config.algorithm), key_size = uint32(config.key_size), data_type = uint32(config.data_type);
		if (!Aligned(config.key) || (key_size != _CRYP_KEYSIZE_128B && key_size != _CRYP_KEYSIZE_192B && key_size != _CRYP_KEYSIZE_256B) ||
			(data_type != _CRYP_DATATYPE_32B && data_type != _CRYP_DATATYPE_16B && data_type != _CRYP_DATATYPE_8B && data_type != _CRYP_DATATYPE_1B)) return false;
		bool vector = true, authenticated = false;
		switch (config.algorithm) {
		case CRYPAlgorithm::DESECB: case CRYPAlgorithm::TDESECB: case CRYPAlgorithm::AESECB: vector = false; break;
		case CRYPAlgorithm::DESCBC: case CRYPAlgorithm::TDESCBC: case CRYPAlgorithm::AESCBC: case CRYPAlgorithm::AESCTR: break;
		case CRYPAlgorithm::AESGCM: case CRYPAlgorithm::AESCCM: authenticated = true; break;
		default: return false;
		}
		if ((vector && !Aligned(config.initial_vector)) || config.header_word_count > _CRYP_MAX_WORD_COUNT ||
			(authenticated && config.header_word_count && !Aligned(config.header)) ||
			(config.algorithm == CRYPAlgorithm::AESCCM && !Aligned(config.ccm_first_block))) return false;
		Enable(false);
		self[CRYPReg::IMSCR] = 0;
		self[CRYPReg::DMACR] = 0;
		settings.data_type = data_type; settings.key_size = key_size; settings.algorithm = algorithm;
		settings.key = config.key; settings.initial_vector = config.initial_vector;
		settings.header = config.header; settings.header_word_count = config.header_word_count; settings.ccm_first_block = config.ccm_first_block;
		Modify(self[CRYPReg::CR], _CRYP_CR_DATATYPE | _CRYP_CR_KEYSIZE | _CRYP_CR_ALGOMODE, data_type | key_size | algorithm);
		self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
		phase = _CRYP_PHASE_READY;
		error_code = 0;
		return true;
	}
	bool CRYP_t::setMode(const CRYPConfig_t& config) {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		bool result = false, claimed = false;
		{
			RegisterGuard guard;
			if (owner && owner != this) { error_code |= _CRYP_ERROR_BUSY; api_lock.store(false); return false; }
			if (!owner) { owner = this; claimed = true; }
		}
		if (state != _CRYP_STATE_BUSY && !dma_owned && !locked.load()) {
			enClock();
			result = Configure(config);
			if (result) state = _CRYP_STATE_READY;
			else error_code |= _CRYP_ERROR_NOT_SUPPORTED;
		} else error_code |= _CRYP_ERROR_BUSY;
		if (!result && claimed) { if (state == _CRYP_STATE_RESET) enClock(false); RegisterGuard guard; owner = nullptr; }
		api_lock.store(false);
		return result;
	}
	bool CRYP_t::setConfig(const CRYPConfig_t& config) {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		const bool idle = state == _CRYP_STATE_READY && !dma_owned && !locked.load();
		const bool result = idle && Configure(config);
		if (!result) error_code |= idle ? _CRYP_ERROR_NOT_SUPPORTED : _CRYP_ERROR_BUSY;
		api_lock.store(false);
		return result;
	}
	bool CRYP_t::getConfig(CRYPConfig_t& config) const {
		if (!Available()) return false;
		RegisterGuard guard;
		if (state == _CRYP_STATE_RESET) return false;
		config.algorithm = CRYPAlgorithm(settings.algorithm); config.key_size = CRYPKeySize(settings.key_size); config.data_type = CRYPDataType(settings.data_type);
		config.key = settings.key; config.initial_vector = settings.initial_vector;
		config.header = settings.header; config.header_word_count = settings.header_word_count; config.ccm_first_block = settings.ccm_first_block;
		return true;
	}
	bool CRYP_t::canMode() {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		if (state == _CRYP_STATE_RESET && !owner) { api_lock.store(false); return true; }
		if ((owner && owner != this) || !ReleaseDMA()) { error_code |= _CRYP_ERROR_BUSY; api_lock.store(false); return false; }
		enInterrupt(false);
		Enable(false);
		self[CRYPReg::IMSCR] = self[CRYPReg::DMACR] = 0;
		RCC[RCCReg::AHB2RSTR].setof(_CRYP_RCC_POSITION);
		RCC[RCCReg::AHB2RSTR].setof(_CRYP_RCC_POSITION, false);
		state = _CRYP_STATE_RESET; phase = _CRYP_PHASE_READY; error_code = 0;
		settings = {}; input_buffer = nullptr; output_buffer = nullptr;
		input_count = output_count = header_count = word_count = 0;
		locked.store(false); notifications = 0;
		enClock(false);
		{ RegisterGuard guard; if (owner == this) owner = nullptr; }
		api_lock.store(false);
		return true;
	}
	bool CRYP_t::setDMA(const DMAStream* input, const DMAStream* output) {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		bool valid = (!owner || owner == this) && state != _CRYP_STATE_BUSY && !dma_owned && !locked.load();
		valid = valid && ((!input && !output) || (ValidStream(input) && ValidStream(output) && input != output));
		if (valid) { dma_input = input; dma_output = output; }
		else error_code |= _CRYP_ERROR_BUSY;
		api_lock.store(false);
		return valid;
	}
	void CRYP_t::setInterrupt(Handler_t handler) const { const_cast<CRYP_t*>(this)->handler_output_complete = handler; }
	void CRYP_t::setInterruptPriority(byte preempt, byte sub_priority) const { if (Available()) NVIC.setPriority(Request_t(_CRYP_IRQ), preempt, sub_priority); }
	void CRYP_t::enInterrupt(bool enable) const { if (Available()) NVIC.setAble(Request_t(_CRYP_IRQ), enable); }
	bool CRYP_t::Encrypt(const uint32* input, stduint count, uint32* output, IOMethod method, uint32 timeout_ms) { return Execute(false, input, count, output, method, timeout_ms); }
	bool CRYP_t::Decrypt(const uint32* input, stduint count, uint32* output, IOMethod method, uint32 timeout_ms) { return Execute(true, input, count, output, method, timeout_ms); }
	void CRYP_t::Fail(uint32 error) {
		error_code |= error;
		self[CRYPReg::DMACR] = 0; self[CRYPReg::IMSCR] = 0; Enable(false);
		phase = _CRYP_PHASE_READY;
		const bool released = ReleaseDMA();
		state = released ? _CRYP_STATE_READY : _CRYP_STATE_BUSY;
		locked.store(!released);
	}
	bool CRYP_t::Execute(bool decrypt, const uint32* input, stduint count, uint32* output, IOMethod method, uint32 timeout_ms) {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		if (state != _CRYP_STATE_READY || locked.load() || dma_owned) { error_code |= _CRYP_ERROR_BUSY; api_lock.store(false); return false; }
		const bool authenticated = settings.algorithm == _CRYP_AES_GCM || settings.algorithm == _CRYP_AES_CCM;
		const bool des = settings.algorithm == _CRYP_DES_ECB || settings.algorithm == _CRYP_DES_CBC || settings.algorithm == _CRYP_TDES_ECB || settings.algorithm == _CRYP_TDES_CBC;
		const stduint capacity = authenticated ? (count + 3U) / 4U * 4U : count;
		bool valid = !(method == IOMethod::Loop && InException()) && count <= _CRYP_MAX_WORD_COUNT && (method == IOMethod::Loop || method == IOMethod::Rupt || method == IOMethod::DMA);
		valid = valid && (!count || (Aligned(input) && Aligned(output)));
		valid = valid && (authenticated || count % (des ? 2U : 4U) == 0);
		if (method == IOMethod::DMA && (!ValidStream(dma_input) || !ValidStream(dma_output))) valid = false;
		if (count && (_IMM(input) > ~stduint(0) - count * 4U || _IMM(output) > ~stduint(0) - capacity * 4U ||
			!(_IMM(input) + count * 4U <= _IMM(output) || _IMM(output) + capacity * 4U <= _IMM(input)))) valid = false;
		if (!valid) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; api_lock.store(false); return false; }
		error_code = 0; dma_failed = false; dma_tail = false; notifications = 0;
		operation_timeout_ms = timeout_ms;
		input_notified = output_notified = error_notified = false;
		in_call = true;
		Result result;
		if (!count && !authenticated) { input_count = output_count = word_count = 0; input_buffer = input; output_buffer = output; phase = _CRYP_PHASE_PROCESS; result = Result::Success; }
		else if (method == IOMethod::Loop) result = decrypt ? DecryptLoop(input, uint16(count), output, timeout_ms) : EncryptLoop(input, uint16(count), output, timeout_ms);
		else if (method == IOMethod::Rupt) result = decrypt ? DecryptRupt(input, uint16(count), output) : EncryptRupt(input, uint16(count), output);
		else result = decrypt ? DecryptDMA(input, uint16(count), output) : EncryptDMA(input, uint16(count), output);
		if (result != Result::Success || HasTransferError() || dma_failed) { Fail(error_code ? error_code : _CRYP_ERROR_DMA); NotifyError(); result = Result::Error; }
		else if (state == _CRYP_STATE_READY && method != IOMethod::Loop) { NotifyInput(); NotifyOutput(); }
		in_call = false;
		api_lock.store(false);
		DispatchNotifications();
		return result == Result::Success;
	}
	bool CRYP_t::GenerateAuthTag(uint32* tag, uint32 timeout_ms) {
		if (!Available()) { error_code |= _CRYP_ERROR_NOT_SUPPORTED; return false; }
		if (api_lock.exchange(true)) { error_code |= _CRYP_ERROR_BUSY; return false; }
		if (state != _CRYP_STATE_READY || dma_owned || locked.load()) {
			error_code |= _CRYP_ERROR_BUSY; api_lock.store(false); return false;
		}
		if (InException() || !Aligned(tag) || (settings.algorithm != _CRYP_AES_GCM && settings.algorithm != _CRYP_AES_CCM)) {
			error_code |= _CRYP_ERROR_NOT_SUPPORTED; api_lock.store(false); return false;
		}
		in_call = true;
		const Result result = settings.algorithm == _CRYP_AES_GCM ? GenerateGCMTag(tag, timeout_ms) : GenerateCCMTag(tag, timeout_ms);
		if (result != Result::Success) { Fail(error_code ? error_code : _CRYP_ERROR_AUTH_TAG_SEQUENCE); NotifyError(); }
		in_call = false; api_lock.store(false); DispatchNotifications();
		return result == Result::Success;
	}
	void CRYP_t::StartDMA(uint32 input, uint32 count, uint32 output) {
		if (!count || !ValidStream(dma_input) || !ValidStream(dma_output)) { dma_failed = true; return; }
		dma_tail = (settings.algorithm == _CRYP_AES_GCM || settings.algorithm == _CRYP_AES_CCM) && word_count % 4U;
		if (dma_tail) {
			dma_prefix_words = word_count / 4U * 4U;
			count = dma_prefix_words;
			if (!count) {
				Enable();
				input_count = output_count = 0;
				if (ProcessTail(operation_timeout_ms) != Result::Success) { dma_failed = true; return; }
				state = _CRYP_STATE_READY; locked.store(false);
				NotifyInput(); NotifyOutput(); return;
			}
		}
		RegisterGuard guard;
		if (dma_owned || dma_input->getState() == _DMA_STATE_BUSY || dma_output->getState() == _DMA_STATE_BUSY ||
			dma_input->getParent()[DMAReg::CR[dma_input->getID()]].bitof(_DMA_SxCR_POS_EN) ||
			dma_output->getParent()[DMAReg::CR[dma_output->getID()]].bitof(_DMA_SxCR_POS_EN) ||
			dma_input->getParent().streamCallbacks[dma_input->getID()].HasHandler() ||
			dma_output->getParent().streamCallbacks[dma_output->getID()].HasHandler()) { dma_failed = true; return; }
		dma_input->getParent().enClock(); dma_output->getParent().enClock();
		saved_input = dma_input->getParent().streamCallbacks[dma_input->getID()];
		saved_output = dma_output->getParent().streamCallbacks[dma_output->getID()];
		dma_owned = true;
		if (!(*dma_input)[0].setMode(false, true, false, true, false, DMADataWidth::Word, DMADataWidth::Word, 2) ||
			!(*dma_output)[0].setMode(true, false, false, true, false, DMADataWidth::Word, DMADataWidth::Word, 2)) { dma_failed = true; return; }
		dma_input->setRequest(_CRYP_DMA_INPUT_REQUEST); dma_output->setRequest(_CRYP_DMA_OUTPUT_REQUEST);
		DMAStreamCallbacks callbacks{};
		callbacks.Complete = DMAInputComplete; callbacks.Error = DMAError; callbacks.Context = this;
		dma_input->setCallbacks(callbacks);
		callbacks.Complete = DMAOutputComplete;
		dma_output->setCallbacks(callbacks);
		Enable();
		// Arm both streams before exposing either peripheral DMA request.
		if (!dma_output->Transfer((pureptr_t)output, (pureptr_t)(_CRYP_BASE + uint32(CRYPReg::DOUT)), count, IOMethod::Rupt) ||
			!dma_input->Transfer((pureptr_t)(_CRYP_BASE + uint32(CRYPReg::DIN)), (pureptr_t)input, count, IOMethod::Rupt)) {
			dma_failed = true; self[CRYPReg::DMACR] = 0; return;
		}
		self[CRYPReg::DMACR] = _CRYP_DMACR_DIEN | _CRYP_DMACR_DOEN;
	}
	bool CRYP_t::ReleaseDMA() {
		if (!dma_owned) return true;
		RegisterGuard guard;
		self[CRYPReg::DMACR] = 0;
		// Hardware stop is bounded even when invoked above the SysTick IRQ priority.
		const DMAStream* streams[2] = { dma_input, dma_output };
		for (const auto* stream : streams) {
			stream->setInterruptSub(false);
			Reference control = stream->getParent()[DMAReg::CR[stream->getID()]];
			control.setof(_DMA_SxCR_POS_EN, false);
			uint32 polls = _CRYP_DMA_STOP_POLL_LIMIT;
			while (control.bitof(_DMA_SxCR_POS_EN)) {
				if (!polls--) { error_code |= _CRYP_ERROR_DMA; dma_failed = true; return false; }
			}
			stream->ClearInterruptFlags();
			stream->getParent().streamStates[stream->getID()] = _DMA_STATE_READY;
		}
		dma_input->setCallbacks(saved_input); dma_output->setCallbacks(saved_output);
		dma_owned = false;
		return true;
	}

	void CRYP_t::NotifyInput() {
		RegisterGuard guard;
		if (!input_notified) { input_notified = true; notifications |= 1; }
	}
	void CRYP_t::NotifyOutput() {
		RegisterGuard guard;
		if (!output_notified) { output_notified = true; notifications |= 2; }
	}
	void CRYP_t::NotifyError() {
		RegisterGuard guard;
		if (!error_notified) { error_notified = true; notifications |= 4; }
	}
	void CRYP_t::DispatchNotifications() {
		byte pending;
		{
			RegisterGuard guard;
			if (in_call || api_lock.load()) return;
			pending = notifications; notifications = 0;
		}
		const Handler_t input_handler = handler_input_complete, output_handler = handler_output_complete, error_handler = handler_error;
		if (pending & 4) { if (error_handler) error_handler(); return; }
		if ((pending & 1) && input_handler) input_handler();
		if ((pending & 2) && output_handler) output_handler();
	}
	void CRYP_t::DMAInputComplete(pureptr_t context) {
		auto* device = static_cast<CRYP_t*>(context);
		if (!device || !device->dma_owned) return;
		(*device)[CRYPReg::DMACR].setof(_CRYP_DMACR_DIEN_Pos, false);
		if (!device->dma_tail) device->NotifyInput();
		device->DispatchNotifications();
	}
	void CRYP_t::DMAOutputComplete(pureptr_t context) {
		auto* device = static_cast<CRYP_t*>(context);
		if (!device || !device->dma_owned) return;
		(*device)[CRYPReg::DMACR].setof(_CRYP_DMACR_DOEN_Pos, false);
		(*device)[CRYPReg::DMACR] = 0;
		if (device->dma_tail) {
			device->input_count = device->output_count = device->dma_prefix_words;
			if (device->ProcessTail(device->operation_timeout_ms) != Result::Success) {
				device->Fail(device->error_code ? device->error_code : _CRYP_ERROR_TIMEOUT);
				device->NotifyError(); device->DispatchNotifications(); return;
			}
			device->dma_tail = false;
		}
		if ((device->settings.algorithm & _CRYP_AES_GCM) != _CRYP_AES_GCM) device->Enable(false);
		if (!device->ReleaseDMA()) { device->Fail(_CRYP_ERROR_DMA); device->NotifyError(); }
		else {
			device->state = _CRYP_STATE_READY; device->locked.store(false);
			// Output completion proves all input was consumed even if its IRQ was delayed.
			device->NotifyInput(); device->NotifyOutput();
		}
		device->DispatchNotifications();
	}
	void CRYP_t::DMAError(pureptr_t context) {
		auto* device = static_cast<CRYP_t*>(context);
		if (!device || !device->dma_owned) return;
		device->Fail(_CRYP_ERROR_DMA); device->NotifyError(); device->DispatchNotifications();
	}
	void CRYP_t::ServiceRupt() {
		if (!Available() || state != _CRYP_STATE_BUSY) return;
		const bool outer_call = in_call;
		in_call = true;
		HandleRupt();
		if (HasTransferError()) { Fail(error_code); NotifyError(); }
		else if (state == _CRYP_STATE_READY) { NotifyInput(); NotifyOutput(); }
		in_call = outer_call;
		DispatchNotifications();
	}

#define _CRYP_ACQUIRE() do { if (locked.exchange(true)) return Result::Busy; } while (0)
	CRYP_t::Result CRYP_t::EncryptLoop(const uint32* Input, uint16 Size, uint32 *Output, uint32 Timeout) {
		uint32 algo = 0U;
		Result processing_result;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_ENCRYPT);
			algo = self[CRYPReg::CR] & _CRYP_CR_ALGOMODE;
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				processing_result = ProcessTDES(Timeout);
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				processing_result = EncryptAES(Timeout);
				break;
			case _CRYP_AES_GCM:
				processing_result = ProcessGCM(Timeout);
				break;
			case _CRYP_AES_CCM:
				processing_result = ProcessCCM(Timeout);
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
			if (processing_result == Result::Success)
			{
				state = _CRYP_STATE_READY;
				locked.store(false);
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptLoop(const uint32* Input, uint16 Size, uint32 *Output, uint32 Timeout) {
		Result processing_result;
		uint32 algo = 0U;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_DECRYPT);
			algo = self[CRYPReg::CR] & _CRYP_CR_ALGOMODE;
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				processing_result = ProcessTDES(Timeout);
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				processing_result = DecryptAES(Timeout);
				break;
			case _CRYP_AES_GCM:
				processing_result = ProcessGCM(Timeout) ;
				break;
			case _CRYP_AES_CCM:
				processing_result = ProcessCCM(Timeout);
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
			if (processing_result == Result::Success)
			{
				state = _CRYP_STATE_READY;
				locked.store(false);
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::EncryptRupt(const uint32* Input, uint16 Size, uint32 *Output) {
		uint32 algo = 0U;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_ENCRYPT);
			algo = (self[CRYPReg::CR] & _CRYP_CR_ALGOMODE);
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI | _CRYP_IT_OUTI, _CRYP_IT_INI | _CRYP_IT_OUTI);
				Enable();
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				if (EncryptAESRupt() != Result::Success) return Result::Error;
				break;
			case _CRYP_AES_GCM:
				ProcessGCMRupt() ;
				break;
			case _CRYP_AES_CCM:
				if (ProcessCCMRupt() != Result::Success) return Result::Error;
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptRupt(const uint32* Input, uint16 Size, uint32 *Output) {
		uint32 algo = 0U;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_DECRYPT);
			algo = self[CRYPReg::CR] & _CRYP_CR_ALGOMODE;
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI | _CRYP_IT_OUTI, _CRYP_IT_INI | _CRYP_IT_OUTI);
				Enable();
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				if (DecryptAESRupt() != Result::Success) return Result::Error;
				break;
			case _CRYP_AES_GCM:
				ProcessGCMRupt() ;
				break;
			case _CRYP_AES_CCM:
				if (ProcessCCMRupt() != Result::Success) return Result::Error;
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::EncryptDMA(const uint32* Input, uint16 Size, uint32 *Output) {
		uint32 algo = 0U;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_ENCRYPT);
			algo = self[CRYPReg::CR] & _CRYP_CR_ALGOMODE;
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				StartDMA((uint32)( input_buffer), (word_count), (uint32)(output_buffer));
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				LoadKey(settings.key, settings.key_size);
				if (settings.algorithm != _CRYP_AES_ECB)
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
					self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
					self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
				}
				phase = _CRYP_PHASE_PROCESS;
				StartDMA((uint32)( input_buffer), Size, (uint32)(output_buffer));
				break;
			case _CRYP_AES_GCM:
				ProcessGCMDMA() ;
				break;
			case _CRYP_AES_CCM:
				if (ProcessCCMDMA() != Result::Success) return Result::Error;
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptDMA(const uint32* Input, uint16 Size, uint32 *Output) {
		uint32 algo = 0U;
		if(state == _CRYP_STATE_READY)
		{
			state = _CRYP_STATE_BUSY;
			_CRYP_ACQUIRE();
			input_count = 0U;
			output_count = 0U;
			input_buffer = Input;
			output_buffer = Output;
			word_count = Size;
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGODIR, _CRYP_OPERATINGMODE_DECRYPT);
			algo = self[CRYPReg::CR] & _CRYP_CR_ALGOMODE;
			switch(algo)
			{
			case _CRYP_DES_ECB:
			case _CRYP_DES_CBC:
			case _CRYP_TDES_ECB:
			case _CRYP_TDES_CBC:
				self[CRYPReg::K1LR] = *(uint32*)(settings.key);
				self[CRYPReg::K1RR] = *(uint32*)(settings.key+1);
				if ((settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::K2LR] = *(uint32*)(settings.key+2);
					self[CRYPReg::K2RR] = *(uint32*)(settings.key+3);
					self[CRYPReg::K3LR] = *(uint32*)(settings.key+4);
					self[CRYPReg::K3RR] = *(uint32*)(settings.key+5);
				}
				if ((settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_CBC))
				{
					self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
					self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
				}
				self[CRYPReg::CR].setof(_CRYP_CR_FFLUSH_Pos);
				phase = _CRYP_PHASE_PROCESS;
				StartDMA((uint32)( input_buffer), (word_count), (uint32)(output_buffer));
				break;
			case _CRYP_AES_ECB:
			case _CRYP_AES_CBC:
			case _CRYP_AES_CTR:
				if (DecryptAESDMA() != Result::Success) return Result::Error;
				break;
			case _CRYP_AES_GCM:
				ProcessGCMDMA() ;
				break;
			case _CRYP_AES_CCM:
				if (ProcessCCMDMA() != Result::Success) return Result::Error;
				break;
			default:
				error_code |= _CRYP_ERROR_NOT_SUPPORTED;
				return Result::Error;
			}
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	void CRYP_t::HandleRupt() {
		uint32 CurrentMode  = 0U;
		CurrentMode  = ((uint32(self[CRYPReg::MISR]) & (_CRYP_IT_OUTI)) == (_CRYP_IT_OUTI));
		if((((uint32(self[CRYPReg::MISR]) & (_CRYP_IT_INI)) == (_CRYP_IT_INI)) != 0)| (CurrentMode != 0))
		{
			if ((settings.algorithm == _CRYP_DES_ECB)|| (settings.algorithm == _CRYP_DES_CBC) || (settings.algorithm == _CRYP_TDES_ECB) || (settings.algorithm == _CRYP_TDES_CBC))
			{
				if (ProcessTDESRupt() != Result::Success) return;
			}
			else if((settings.algorithm == _CRYP_AES_ECB) || (settings.algorithm == _CRYP_AES_CBC) || (settings.algorithm == _CRYP_AES_CTR))
			{
				if (ProcessAESRupt() != Result::Success) return;
			}
			else if((settings.algorithm == _CRYP_AES_GCM) ||(settings.algorithm == _CRYP_CR_ALGOMODE_AES_CCM) )
			{
				if ((self[CRYPReg::CR] & _CRYP_PHASE_HEADER) == _CRYP_PHASE_HEADER )
				{
					if (ProcessHeaderRupt() != Result::Success) return;
				}
				else
				{
					if (ProcessPayloadRupt() != Result::Success) return;
				}
			}
		}
	}

	CRYP_t::Result CRYP_t::GenerateGCMTag(uint32 *AuthTag, uint32 Timeout) {
		uint32 tickstart = 0U;
		uint64 headerlength = settings.header_word_count * 32U;
		uint64 inputlength = (word_count) * 32U;
		uint32 tagaddr = (uint32)AuthTag;
		if(state == _CRYP_STATE_READY)
		{
			_CRYP_ACQUIRE();
			state = _CRYP_STATE_BUSY;
			if(phase == _CRYP_PHASE_PROCESS)
			{
				phase = _CRYP_SOFTWARE_PHASE_FINAL;
			}
			else
			{
				Enable(false);
				error_code |= _CRYP_ERROR_AUTH_TAG_SEQUENCE;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
			Enable(false);
			Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_FINAL);
			Modify(self[CRYPReg::CR], uint32(~(~_CRYP_CR_ALGODIR)), 0);
			Enable();
			if(settings.data_type == _CRYP_DATATYPE_1B)
			{
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = ReverseBits((uint32)(headerlength));
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = ReverseBits((uint32)(inputlength));
			}
			else if(settings.data_type == _CRYP_DATATYPE_8B)
			{
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = ReverseBytes((uint32)(headerlength));
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = ReverseBytes((uint32)(inputlength));
			}
			else if(settings.data_type == _CRYP_DATATYPE_16B)
			{
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = RotateRight((uint32)headerlength, 16U);
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = RotateRight((uint32)inputlength, 16U);
			}
			else if(settings.data_type == _CRYP_DATATYPE_32B)
			{
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = (uint32)(headerlength);
				self[CRYPReg::DIN] = 0U;
				self[CRYPReg::DIN] = (uint32)(inputlength);
			}
			tickstart = Milliseconds();
			while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_OFNE)) == 0))
			{
				if(Timeout != _CRYP_WAIT_FOREVER)
				{
					if((Timeout == 0U)||((Milliseconds() - tickstart ) > Timeout))
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			Enable(false);
			state = _CRYP_STATE_READY;
			locked.store(false);
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::GenerateCCMTag(uint32 *AuthTag, uint32 Timeout) {
		uint32 tagaddr = (uint32)AuthTag;
		uint32 ctr0 [4]={0};
		uint32 ctr0addr = (uint32)ctr0;
		uint32 tickstart = 0U;
		if(state == _CRYP_STATE_READY)
		{
			_CRYP_ACQUIRE();
			state = _CRYP_STATE_BUSY;
			if(phase == _CRYP_PHASE_PROCESS)
			{
				phase = _CRYP_SOFTWARE_PHASE_FINAL;
			}
			else
			{
				Enable(false);
			error_code |= _CRYP_ERROR_AUTH_TAG_SEQUENCE;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
			Enable(false);
			Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH|_CRYP_CR_ALGODIR, _CRYP_PHASE_FINAL|_CRYP_OPERATINGMODE_ENCRYPT);
			Enable();
			ctr0[0]=(settings.ccm_first_block[0]) & _CRYP_CCM_CTR0_0;
			ctr0[1]=settings.ccm_first_block[1];
			ctr0[2]=settings.ccm_first_block[2];
			ctr0[3]=settings.ccm_first_block[3] &  _CRYP_CCM_CTR0_3;
			if(settings.data_type == _CRYP_DATATYPE_8B)
			{
				self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(ctr0addr));
			}
			else if(settings.data_type == _CRYP_DATATYPE_16B)
			{
				self[CRYPReg::DIN] = RotateRight(*(uint32*)(ctr0addr), 16U);
				ctr0addr+=4;
				self[CRYPReg::DIN] = RotateRight(*(uint32*)(ctr0addr), 16U);
				ctr0addr+=4;
				self[CRYPReg::DIN] = RotateRight(*(uint32*)(ctr0addr), 16U);
				ctr0addr+=4;
				self[CRYPReg::DIN] = RotateRight(*(uint32*)(ctr0addr), 16U);
			}
			else if(settings.data_type == _CRYP_DATATYPE_1B)
			{
				self[CRYPReg::DIN] = ReverseBits(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBits(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBits(*(uint32*)(ctr0addr));
				ctr0addr+=4;
				self[CRYPReg::DIN] = ReverseBits(*(uint32*)(ctr0addr));
			}
			else
			{
				self[CRYPReg::DIN] = *(uint32*)(ctr0addr);
				ctr0addr+=4;
				self[CRYPReg::DIN] = *(uint32*)(ctr0addr);
				ctr0addr+=4;
				self[CRYPReg::DIN] = *(uint32*)(ctr0addr);
				ctr0addr+=4;
				self[CRYPReg::DIN] = *(uint32*)(ctr0addr);;
			}
			tickstart = Milliseconds();
			while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_OFNE)) == 0))
			{
				if(Timeout != _CRYP_WAIT_FOREVER)
				{
					if((Timeout == 0U)||((Milliseconds() - tickstart ) > Timeout))
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			tagaddr+=4U;
			*(uint32*)(tagaddr) = self[CRYPReg::DOUT];
			state = _CRYP_STATE_READY;
			locked.store(false);
			Enable(false);
		}
		else
		{
			error_code = _CRYP_ERROR_BUSY;
			return Result::Error;
		}
		return Result::Success;
	}

	void CRYP_t::LoadKey(const uint32 *Key, uint32 KeySize) {
		switch(KeySize)
		{
		case _CRYP_KEYSIZE_256B:
			self[CRYPReg::K0LR] = *(uint32*)(Key);
			self[CRYPReg::K0RR] = *(uint32*)(Key+1);
			self[CRYPReg::K1LR] = *(uint32*)(Key+2);
			self[CRYPReg::K1RR] = *(uint32*)(Key+3);
			self[CRYPReg::K2LR] = *(uint32*)(Key+4);
			self[CRYPReg::K2RR] = *(uint32*)(Key+5);
			self[CRYPReg::K3LR] = *(uint32*)(Key+6);
			self[CRYPReg::K3RR] = *(uint32*)(Key+7);
			break;
		case _CRYP_KEYSIZE_192B:
			self[CRYPReg::K1LR] = *(uint32*)(Key);
			self[CRYPReg::K1RR] = *(uint32*)(Key+1);
			self[CRYPReg::K2LR] = *(uint32*)(Key+2);
			self[CRYPReg::K2RR] = *(uint32*)(Key+3);
			self[CRYPReg::K3LR] = *(uint32*)(Key+4);
			self[CRYPReg::K3RR] = *(uint32*)(Key+5);
			break;
		case _CRYP_KEYSIZE_128B:
			self[CRYPReg::K2LR] = *(uint32*)(Key);
			self[CRYPReg::K2RR] = *(uint32*)(Key+1);
			self[CRYPReg::K3LR] = *(uint32*)(Key+2);
			self[CRYPReg::K3RR] = *(uint32*)(Key+3);
			break;
		default:
			break;
		}
	}

	CRYP_t::Result CRYP_t::ProcessTDES(uint32 Timeout) {
		uint32 temp = 0U;
		Enable();
		while((input_count < word_count) && (output_count < word_count))
		{
			if(((self[CRYPReg::SR] & _CRYP_FLAG_IFNF ) != 0) && (input_count < word_count))
			{
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
			}
			if(WaitOutputReady(Timeout) != Result::Success)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				NotifyError(); return Result::Error;
			}
			if(((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0) && (output_count < word_count))
			{
				temp = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + (output_count)) = temp;
				output_count++;
				temp = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + (output_count)) = temp;
				output_count++;
			}
		}
		Enable(false);
		state = _CRYP_STATE_READY;
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessTDESRupt() {
		uint32 temp = 0U;
		if(state == _CRYP_STATE_BUSY)
		{
			if((((uint32(self[CRYPReg::MISR]) & (_CRYP_IT_INI)) == (_CRYP_IT_INI)) != 0) && (ReadFlag(_CRYP_FLAG_INRIS) != 0))
			{
				self[CRYPReg::DIN] = *(uint32 *)(input_buffer + input_count );
				input_count++;
				self[CRYPReg::DIN] = *(uint32 *)(input_buffer + input_count );
				input_count++;
				if(input_count ==  word_count)
				{
					Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, 0);
					NotifyInput();
				}
			}
			if((((uint32(self[CRYPReg::MISR]) & (_CRYP_IT_OUTI)) == (_CRYP_IT_OUTI)) != 0)&& (ReadFlag(_CRYP_FLAG_OUTRIS) != 0))
			{
				temp = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + (output_count)) = temp;
				output_count++;
				temp = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + (output_count)) = temp;
				output_count++;
				if(output_count ==  word_count)
				{
					Modify(self[CRYPReg::IMSCR], _CRYP_IT_OUTI, 0);
					Enable(false);
					locked.store(false);
					state = _CRYP_STATE_READY;
					NotifyOutput();
				}
			}
			return Result::Success;
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
	}

	CRYP_t::Result CRYP_t::ProcessAESData(uint32 Timeout) {
		uint32 temp = 0U;
		if(((self[CRYPReg::SR] & _CRYP_FLAG_IFNF ) != 0) && (input_count < word_count))
		{
			self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
			input_count++;
			self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
			input_count++;
			self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
			input_count++;
			self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
			input_count++;
		}
		if(WaitOutputReady(Timeout) != Result::Success)
		{
			Enable(false);
			error_code |= _CRYP_ERROR_TIMEOUT;
			state = _CRYP_STATE_READY;
			locked.store(false);
			NotifyError(); return Result::Error;
		}
		if(((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0) && (output_count < word_count))
		{
			temp  = self[CRYPReg::DOUT];
			*(uint32 *)(output_buffer + output_count) = temp;
			output_count++;
			temp  = self[CRYPReg::DOUT];
			*(uint32 *)(output_buffer + output_count) = temp;
			output_count++;
			temp  = self[CRYPReg::DOUT];
			*(uint32 *)(output_buffer + output_count) = temp;
			output_count++;
			temp  = self[CRYPReg::DOUT];
			*(uint32 *)(output_buffer + output_count) = temp;
			output_count++;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessAESRupt() {
		uint32 temp = 0U;
		if(state == _CRYP_STATE_BUSY)
		{
			if(((self[CRYPReg::SR] & _CRYP_FLAG_IFNF ) != 0) && (input_count < word_count))
			{
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
				if(input_count ==  word_count)
				{
					Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, 0);
					NotifyInput();
				}
			}
			if(((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0) && (output_count < word_count))
			{
				temp  = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + output_count) = temp;
				output_count++;
				temp  = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + output_count) = temp;
				output_count++;
				temp  = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + output_count) = temp;
				output_count++;
				temp  = self[CRYPReg::DOUT];
				*(uint32 *)(output_buffer + output_count) = temp;
				output_count++;
				if(output_count ==  word_count)
				{
					Modify(self[CRYPReg::IMSCR], _CRYP_IT_OUTI, 0);
					state = _CRYP_STATE_READY;
					Enable(false);
					locked.store(false);
					NotifyOutput();
				}
			}
			return Result::Success;
		}
		else
		{
			error_code |= _CRYP_ERROR_BUSY;
			return Result::Error;
		}
	}

	CRYP_t::Result CRYP_t::EncryptAES(uint32 Timeout) {
		LoadKey(settings.key, settings.key_size);
		if (settings.algorithm != _CRYP_AES_ECB)
		{
			self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
			self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
			self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
			self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable();
		while((input_count < word_count) && (output_count < word_count))
		{
			if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
		}
		Enable(false);
		state = _CRYP_STATE_READY;
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptAES(uint32 Timeout ) {
		if (settings.algorithm != _CRYP_AES_CTR)
		{
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_CR_ALGOMODE_AES_KEY);
			LoadKey(settings.key, settings.key_size);
			Enable();
			if(WaitNotBusy(Timeout) != Result::Success)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, settings.algorithm);
		}
		else
		{
			LoadKey(settings.key, settings.key_size);
		}
		if (settings.algorithm != _CRYP_AES_ECB)
		{
			self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
			self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
			self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
			self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable();
		while((input_count < word_count) && (output_count < word_count))
		{
			if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
		}
		Enable(false);
		state = _CRYP_STATE_READY;
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::EncryptAESRupt() {
		LoadKey(settings.key, settings.key_size);
		if (settings.algorithm != _CRYP_AES_ECB)
		{
			self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
			self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
			self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
			self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		}
		phase = _CRYP_PHASE_PROCESS;
		if(word_count != 0U)
		{
			Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI | _CRYP_IT_OUTI, _CRYP_IT_INI | _CRYP_IT_OUTI);
			Enable();
		}
		else
		{
			state = _CRYP_STATE_READY;
			locked.store(false);
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptAESRupt() {
		volatile uint32 count = 0U;
		if (settings.algorithm != _CRYP_AES_CTR)
		{
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_CR_ALGOMODE_AES_KEY);
			LoadKey(settings.key, settings.key_size);
			Enable();
			count = _CRYP_TIMEOUT_KEYPREPARATION;
			do
			{
				if(count-- == 0U)
				{
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
			while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_BUSY)) != 0));
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, settings.algorithm);
		}
		else
		{
			LoadKey(settings.key, settings.key_size);
		}
		if (settings.algorithm != _CRYP_AES_ECB)
		{
			self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
			self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
			self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
			self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		}
		phase = _CRYP_PHASE_PROCESS;
		if(word_count != 0)
		{
			Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI | _CRYP_IT_OUTI, _CRYP_IT_INI | _CRYP_IT_OUTI);
			Enable();
		}
		else
		{
			locked.store(false);
			state = _CRYP_STATE_READY;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::DecryptAESDMA() {
		volatile uint32 count = 0U;
		if (settings.algorithm != _CRYP_AES_CTR)
		{
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_CR_ALGOMODE_AES_KEY);
			LoadKey(settings.key, settings.key_size);
			Enable();
			count = _CRYP_TIMEOUT_KEYPREPARATION;
			do
			{
				if(count-- == 0U)
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
			while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_BUSY)) != 0));
			Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, settings.algorithm);
		}
		else
		{
			LoadKey(settings.key, settings.key_size);
		}
		if (settings.algorithm != _CRYP_AES_ECB)
		{
			self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
			self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
			self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
			self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		}
		phase = _CRYP_PHASE_PROCESS;
		if(word_count != 0)
		{
			StartDMA((uint32)( input_buffer), word_count, (uint32)(output_buffer));
		}
		else
		{
			locked.store(false);
			state = _CRYP_STATE_READY;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessGCM(uint32 Timeout) {
		uint32 tickstart = 0U;
		uint32 payloadlength = 0U;
		header_count = 0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
		self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
		self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
		self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		Enable();
		tickstart = Milliseconds();
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN)
		{
			if(Timeout != _CRYP_WAIT_FOREVER)
			{
				if((Timeout == 0U)||((Milliseconds() - tickstart ) > Timeout))
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
		}
		if(ProcessHeader(Timeout) != Result::Success)
		{
			return Result::Error;
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable(false);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_PAYLOAD);
		Enable();
		tickstart = Milliseconds();
		if ((word_count % 4U) == 0U)
		{
			while((input_count < word_count) && (output_count < word_count))
			{
				if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
				if(Timeout != _CRYP_WAIT_FOREVER)
				{
					if((Timeout == 0U)||((Milliseconds() - tickstart ) > Timeout))
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
		}
		else
		{
			payloadlength =  (((word_count)/4U)*4U) ;
			while((input_count < payloadlength) && (output_count < payloadlength))
			{
				if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
				if(Timeout != _CRYP_WAIT_FOREVER)
				{
					if((Timeout == 0U)||((Milliseconds() - tickstart ) > Timeout))
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
			ProcessPartialBlock(Timeout); if (HasTransferError()) return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessGCMRupt() {
		volatile uint32 count = 0U;
		header_count =0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
		self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
		self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
		self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		Enable();
		count = _CRYP_TIMEOUT_GCMCCMINITPHASE;
		do
		{
			if(count-- == 0U)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
		}
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_HEADER);
		Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, _CRYP_IT_INI);
		Enable();
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessGCMDMA() {
		volatile uint32 count = 0U;
		uint32 payloadlength = 0U;
		header_count = 0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = *(uint32*)(settings.initial_vector);
		self[CRYPReg::IV0RR] = *(uint32*)(settings.initial_vector+1);
		self[CRYPReg::IV1LR] = *(uint32*)(settings.initial_vector+2);
		self[CRYPReg::IV1RR] = *(uint32*)(settings.initial_vector+3);
		Enable();
		count = _CRYP_TIMEOUT_GCMCCMINITPHASE;
		do
		{
			if(count-- == 0U)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
		}
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN);
		if(ProcessHeaderDMA() != Result::Success)
		{
			return Result::Error;
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable(false);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_PAYLOAD);
		if(word_count != 0U)
		{
			if ((word_count % 4U) == 0U)
			{
				StartDMA((uint32)( input_buffer), word_count, (uint32)(output_buffer));
			}
			else
			{
				payloadlength =  (word_count)+(4-(word_count)%4U) ;
				StartDMA((uint32)( input_buffer), payloadlength, (uint32)(output_buffer));
			}
		}
		else
		{
			locked.store(false);
			state = _CRYP_STATE_READY;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessCCM(uint32 Timeout) {
		uint32 tickstart = 0U;
		uint32 payloadlength =0U;
		header_count = 0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = (settings.ccm_first_block[0]) & _CRYP_CCM_CTR1_0;
		self[CRYPReg::IV0RR] = settings.ccm_first_block[1];
		self[CRYPReg::IV1LR] = settings.ccm_first_block[2];
		self[CRYPReg::IV1RR] = (settings.ccm_first_block[3] & _CRYP_CCM_CTR1_1)|  _CRYP_CCM_CTR1_2;
		Enable();
		if(settings.data_type == _CRYP_DATATYPE_8B)
		{
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBytes( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+3));
		}
		else if(settings.data_type == _CRYP_DATATYPE_16B)
		{
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block), 16);
			self[CRYPReg::DIN] = RotateRight( *(uint32*)(settings.ccm_first_block+1), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+2), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+3), 16);
		}
		else if(settings.data_type == _CRYP_DATATYPE_1B)
		{
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBits( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+3));
		}
		else
		{
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+1);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+2);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+3);
		}
		tickstart = Milliseconds();
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN)
		{
			if(Timeout != _CRYP_WAIT_FOREVER)
			{
				if((Timeout == 0)||((Milliseconds() - tickstart ) > Timeout))
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
		}
		if(ProcessHeader(Timeout) != Result::Success)
		{
			return Result::Error;
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable(false);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_PAYLOAD);
		Enable();
		tickstart = Milliseconds();
		if((word_count % 4U) == 0U)
		{
			while((input_count < word_count) && (output_count < word_count))
			{
				if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
				if(Timeout != _CRYP_WAIT_FOREVER)
				{
					if((Timeout == 0)||((Milliseconds() - tickstart ) > Timeout))
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
		}
		else
		{
			if(word_count > 4U)
			{
				payloadlength =  (((word_count)/4)*4) ;
				while((input_count < payloadlength) && (output_count < payloadlength))
				{
					if (ProcessAESData(Timeout) != Result::Success) return Result::Error;
					if(Timeout != _CRYP_WAIT_FOREVER)
					{
						if((Timeout == 0)||((Milliseconds() - tickstart ) > Timeout))
						{
							Enable(false);
							error_code |= _CRYP_ERROR_TIMEOUT;
							state = _CRYP_STATE_READY;
							locked.store(false);
							return Result::Error;
						}
					}
				}
			}
			ProcessPartialBlock(Timeout); if (HasTransferError()) return Result::Error;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessCCMRupt() {
		volatile uint32 count = 0U;
		header_count = 0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = (settings.ccm_first_block[0]) & _CRYP_CCM_CTR1_0;
		self[CRYPReg::IV0RR] = settings.ccm_first_block[1];
		self[CRYPReg::IV1LR] = settings.ccm_first_block[2];
		self[CRYPReg::IV1RR] = (settings.ccm_first_block[3] & _CRYP_CCM_CTR1_1)|  _CRYP_CCM_CTR1_2;
		Enable();
		if(settings.data_type == _CRYP_DATATYPE_8B)
		{
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBytes( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+3));
		}
		else if(settings.data_type == _CRYP_DATATYPE_16B)
		{
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block), 16);
			self[CRYPReg::DIN] = RotateRight( *(uint32*)(settings.ccm_first_block+1), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+2), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+3), 16);
		}
		else if(settings.data_type == _CRYP_DATATYPE_1B)
		{
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBits( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+3));
		}
		else
		{
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+1);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+2);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+3);
		}
		count = _CRYP_TIMEOUT_GCMCCMINITPHASE;
		do
		{
			if(count-- == 0U)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
		}
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_HEADER);
		Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, _CRYP_IT_INI);
		Enable();
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessCCMDMA() {
		uint32 payloadlength = 0U;
		volatile uint32 count    = 0U;
		header_count = 0U;
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_INIT);
		LoadKey(settings.key, settings.key_size);
		self[CRYPReg::IV0LR] = (settings.ccm_first_block[0]) & _CRYP_CCM_CTR1_0;
		self[CRYPReg::IV0RR] = settings.ccm_first_block[1];
		self[CRYPReg::IV1LR] = settings.ccm_first_block[2];
		self[CRYPReg::IV1RR] = (settings.ccm_first_block[3] & _CRYP_CCM_CTR1_1)|  _CRYP_CCM_CTR1_2;
		Enable();
		if(settings.data_type == _CRYP_DATATYPE_8B)
		{
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBytes( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBytes(*(uint32*)(settings.ccm_first_block+3));
		}
		else if(settings.data_type == _CRYP_DATATYPE_16B)
		{
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block), 16);
			self[CRYPReg::DIN] = RotateRight( *(uint32*)(settings.ccm_first_block+1), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+2), 16);
			self[CRYPReg::DIN] = RotateRight(*(uint32*)(settings.ccm_first_block+3), 16);
		}
		else if(settings.data_type == _CRYP_DATATYPE_1B)
		{
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block));
			self[CRYPReg::DIN] = ReverseBits( *(uint32*)(settings.ccm_first_block+1));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+2));
			self[CRYPReg::DIN] = ReverseBits(*(uint32*)(settings.ccm_first_block+3));
		}
		else
		{
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+1);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+2);
			self[CRYPReg::DIN] = *(uint32*)(settings.ccm_first_block+3);
		}
		count = _CRYP_TIMEOUT_GCMCCMINITPHASE;
		do
		{
			if(count-- == 0U)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
		}
		while((self[CRYPReg::CR] & _CRYP_CR_CRYPEN) == _CRYP_CR_CRYPEN);
		if(ProcessHeaderDMA() != Result::Success)
		{
			return Result::Error;
		}
		phase = _CRYP_PHASE_PROCESS;
		Enable(false);
		Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_PAYLOAD);
		if(word_count != 0U)
		{
			if ((word_count % 4U) == 0U)
			{
				StartDMA((uint32)( input_buffer), word_count, (uint32)(output_buffer));
			}
			else
			{
				payloadlength =  (word_count)+(4-(word_count %4)) ;
				StartDMA((uint32)( input_buffer), payloadlength, (uint32)(output_buffer));
			}
		}
		else
		{
			locked.store(false);
			state = _CRYP_STATE_READY;
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessHeader(uint32 Timeout) {
		uint32 loopcounter = 0U;
		if((settings.header_word_count != 0U))
		{
			Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_HEADER);
			Enable();
			if ((settings.header_word_count %4U )== 0U)
			{
				for(loopcounter = 0U; (loopcounter < settings.header_word_count); loopcounter+=4)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					if(WaitInputEmpty(Timeout) != Result::Success)
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
			}
			else
			{
				for(loopcounter = 0U; (loopcounter < ((settings.header_word_count)-(settings.header_word_count %4U ))); loopcounter+= 4U)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					if(WaitInputEmpty(Timeout) != Result::Success)
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
				for(loopcounter = 0U; (loopcounter < (settings.header_word_count %4U )); loopcounter++)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
				}
				while(loopcounter <4U )
				{
					self[CRYPReg::DIN] = 0x0U;
					loopcounter++;
				}
				if(WaitInputEmpty(Timeout) != Result::Success)
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
			if(WaitNotBusy(Timeout) != Result::Success)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				return Result::Error;
			}
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessHeaderRupt() {
		uint32 loopcounter = 0U;
		if(settings.header_word_count ==  header_count)
		{
			Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, 0);
			Enable(false);
			phase = _CRYP_PHASE_PROCESS;
			Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_PAYLOAD);
			Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI | _CRYP_IT_OUTI, _CRYP_IT_INI | _CRYP_IT_OUTI);
			Enable();
		}
		else if ((settings.header_word_count) - (header_count) >= 4U)
		{
			self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count );
			header_count++ ;
			self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
			header_count++  ;
			self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
			header_count++ ;
			self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
			header_count++ ;
		}
		else
		{
			for(loopcounter = 0U; loopcounter < (settings.header_word_count %4U ); loopcounter++)
			{
				self[CRYPReg::DIN] = *(uint32*)(settings.header+ header_count);
				header_count++ ;
			}
			while(loopcounter <4U )
			{
				self[CRYPReg::DIN] = 0x0U;
				loopcounter++;
			}
		}
		return Result::Success;
	}

	CRYP_t::Result CRYP_t::ProcessHeaderDMA() {
		volatile uint32 count  = 0U;
		uint32 loopcounter = 0U;
		if((settings.header_word_count != 0U))
		{
			Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_HEADER);
			Enable();
			if ((settings.header_word_count %4U )== 0U)
			{
				for(loopcounter = 0U; (loopcounter < settings.header_word_count); loopcounter+=4)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					count = _CRYP_TIMEOUT_GCMCCMHEADERPHASE;
					do
					{
						if(count-- == 0U)
						{
							Enable(false);
							error_code |= _CRYP_ERROR_TIMEOUT;
							state = _CRYP_STATE_READY;
							locked.store(false);
							return Result::Error;
						}
					}
					while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_IFEM)) == 0));
				}
			}
			else
			{
				for(loopcounter = 0U; (loopcounter < ((settings.header_word_count)-(settings.header_word_count %4 ))); loopcounter+=4)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
					count = _CRYP_TIMEOUT_GCMCCMHEADERPHASE;
					do
					{
						if(count-- == 0U)
						{
							Enable(false);
							error_code |= _CRYP_ERROR_TIMEOUT;
							state = _CRYP_STATE_READY;
							locked.store(false);
							return Result::Error;
						}
					}
					while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_IFEM)) == 0));
				}
				for(loopcounter = 0U; (loopcounter < (settings.header_word_count %4U )); loopcounter++)
				{
					self[CRYPReg::DIN] = *(uint32*)(settings.header + header_count);
					header_count++ ;
				}
				while(loopcounter < 4U )
				{
					self[CRYPReg::DIN] = 0x0U;
					loopcounter++;
				}
				count = _CRYP_TIMEOUT_GCMCCMHEADERPHASE;
				do
				{
					if(count-- == 0U)
					{
						Enable(false);
						error_code |= _CRYP_ERROR_TIMEOUT;
						state = _CRYP_STATE_READY;
						locked.store(false);
						return Result::Error;
					}
				}
				while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_IFEM)) == 0));
			}
			count = _CRYP_TIMEOUT_GCMCCMHEADERPHASE;
			do
			{
				if(count-- == 0U)
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					return Result::Error;
				}
			}
			while(((uint32(self[CRYPReg::SR]) & (_CRYP_FLAG_BUSY)) != 0));
		}
		return Result::Success;
	}

	void CRYP_t::ProcessPartialBlock(uint32 Timeout ) {
		uint32  plength = 0U;
		uint32  iv1temp = 0U;
		uint32  temp[4] = {0};
		uint32  temp2[4]= {0};
		uint32 intermediate_data[4]={0};
		uint32 index = 0U;
		if (settings.algorithm == _CRYP_AES_GCM)
		{
			if((self[CRYPReg::CR] & _CRYP_CR_ALGODIR) == _CRYP_OPERATINGMODE_ENCRYPT)
			{
				Enable(false);
				self[CRYPReg::IV1RR] = settings.initial_vector[3] + uint32(input_count / 4U);
				Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_AES_CTR);
				Enable();
			}
			for(index=0; index < (word_count % 4); index ++)
			{
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
			}
			while(index < 4U)
			{
				self[CRYPReg::DIN]  = 0U;
				index++;
			}
			if(WaitOutputReady(Timeout) != Result::Success)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				NotifyError(); return;
			}
			if(((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0) && (output_count < word_count))
			{
				for(index=0U; index< 4U;index++)
				{
					intermediate_data[index] = self[CRYPReg::DOUT];
					*(uint32 *)(output_buffer + (output_count))=intermediate_data[index];
					output_count++;
				}
			}
			if((self[CRYPReg::CR] & _CRYP_CR_ALGODIR) == _CRYP_OPERATINGMODE_ENCRYPT)
			{
				Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_AES_GCM);
				Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_FINAL);
				for (index=0U; index < (word_count % 4U); index ++)
				{
					self[CRYPReg::DIN]=intermediate_data[index];
				}
				while(index < 4U)
				{
					self[CRYPReg::DIN]  = 0x0U;
					index++;
				}
				if(WaitOutputReady(Timeout) != Result::Success)
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					NotifyError(); return;
				}
				if((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0)
				{
					for( index=0U; index< 4U;index++)
					{
						intermediate_data[index]=self[CRYPReg::DOUT];
					}
				}
			}
		}
		else{
			if((self[CRYPReg::CR] & _CRYP_CR_ALGODIR) == _CRYP_OPERATINGMODE_DECRYPT)
			{
				iv1temp = self[CRYPReg::CSGCMCCM7R];
				Enable(false);
				temp[0]=  self[CRYPReg::CSGCMCCM0R];
				temp[1]=  self[CRYPReg::CSGCMCCM1R];
				temp[2]=  self[CRYPReg::CSGCMCCM2R];
				temp[3]=  self[CRYPReg::CSGCMCCM3R];
				self[CRYPReg::IV1RR]= iv1temp;
				Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_AES_CTR);
				Enable();
			}
			for(index=0; index < (word_count % 4); index ++)
			{
				self[CRYPReg::DIN]  = *(uint32 *)(input_buffer + input_count );
				input_count++;
			}
			while(index < 4)
			{
				self[CRYPReg::DIN]  = 0;
				index++;
			}
			if(WaitOutputReady(Timeout) != Result::Success)
			{
				Enable(false);
				error_code |= _CRYP_ERROR_TIMEOUT;
				state = _CRYP_STATE_READY;
				locked.store(false);
				NotifyError(); return;
			}
			if(((self[CRYPReg::SR] & _CRYP_FLAG_OFNE ) != 0) && (output_count < word_count))
			{
				for(index=0U; index< 4U;index++)
				{
					intermediate_data[index] = self[CRYPReg::DOUT];
					*(uint32 *)(output_buffer + (output_count))=intermediate_data[index];
					output_count++;
				}
			}
			if((self[CRYPReg::CR] & _CRYP_CR_ALGODIR) == _CRYP_OPERATINGMODE_DECRYPT)
			{
				temp2[0]=  self[CRYPReg::CSGCMCCM0R];
				temp2[1]=  self[CRYPReg::CSGCMCCM1R];
				temp2[2]=  self[CRYPReg::CSGCMCCM2R];
				temp2[3]=  self[CRYPReg::CSGCMCCM3R];
				Modify(self[CRYPReg::CR], _CRYP_CR_ALGOMODE, _CRYP_AES_CCM);
				Modify(self[CRYPReg::CR], _CRYP_CR_GCM_CCMPH, _CRYP_PHASE_HEADER);
				plength=(settings.ccm_first_block[3] & 0x000000FFU);
				for(index = (word_count % 4U); index<4U; index ++)
				{
					intermediate_data[index] =0U;
				}
				if ((plength %4U)==1U)
				{
					intermediate_data[(word_count % 4U)-1U] = intermediate_data[(word_count % 4U)-1U] & 0xFF000000U;
				}
				if ((plength %4U)==2U)
				{
					intermediate_data[(word_count % 4U)-1U] = intermediate_data[(word_count % 4U)-1U] & 0xFFFF0000U;
				}
				if ((plength %4U)==3U)
				{
					intermediate_data[(word_count % 4U)-1U] = intermediate_data[(word_count % 4U)-1U] & 0xFFFFFF00U;
				}
				;
				for(index=0U; index < 4U ; index ++)
				{
					intermediate_data[index] ^=  temp[index];
					intermediate_data[index] ^=  temp2[index];
				}
				for(index = 0U; index < 4U; index ++)
				{
					self[CRYPReg::DIN]  = intermediate_data[index] ;
				}
				if(WaitNotBusy(Timeout) != Result::Success)
				{
					Enable(false);
					error_code |= _CRYP_ERROR_TIMEOUT;
					state = _CRYP_STATE_READY;
					locked.store(false);
					NotifyError(); return;
				}
			}
		}
		locked.store(false);
	}

	// Complete the final authenticated block after all preceding output has been drained.
	CRYP_t::Result CRYP_t::ProcessTail(uint32 timeout_ms) {
		const bool decrypt = self[CRYPReg::CR].bitof(_CRYP_CR_ALGODIR_Pos);
		if ((!decrypt && settings.algorithm == _CRYP_AES_GCM) || (decrypt && settings.algorithm == _CRYP_AES_CCM)) {
			ProcessPartialBlock(timeout_ms);
			return HasTransferError() ? Result::Error : Result::Success;
		}
		const stduint remaining = word_count - input_count;
		for (stduint index = 0; index < 4; ++index) self[CRYPReg::DIN] = index < remaining ? input_buffer[input_count + index] : 0;
		input_count = word_count;
		if (WaitOutputReady(timeout_ms) != Result::Success) { error_code |= _CRYP_ERROR_TIMEOUT; return Result::Error; }
		for (byte index = 0; index < 4; ++index) output_buffer[output_count++] = self[CRYPReg::DOUT];
		return Result::Success;
	}
	// Service FIFO readiness independently; input-ready never implies output-ready.
	CRYP_t::Result CRYP_t::ProcessPayloadRupt() {
		if (word_count && output_count < word_count && self[CRYPReg::SR].bitof(_CRYP_SR_OFNE_Pos)) {
			for (byte index = 0; index < 4; ++index) output_buffer[output_count++] = self[CRYPReg::DOUT];
		}
		if (input_count < word_count && ReadFlag(_CRYP_FLAG_INRIS)) {
			if (word_count - input_count >= 4) {
				for (byte index = 0; index < 4; ++index) self[CRYPReg::DIN] = input_buffer[input_count++];
			} else if (output_count == input_count) {
				if (ProcessTail(operation_timeout_ms) != Result::Success) return Result::Error;
			}
			if (input_count >= word_count) { Modify(self[CRYPReg::IMSCR], _CRYP_IT_INI, 0); NotifyInput(); }
		}
		if (input_count >= word_count && output_count >= word_count) {
			self[CRYPReg::IMSCR] = 0;
			Enable(false); state = _CRYP_STATE_READY; locked.store(false);
			NotifyInput(); NotifyOutput();
		}
		return Result::Success;
	}

	// Millisecond deadlines apply in thread mode; ISR polling has an additional iteration ceiling.
	CRYP_t::Result CRYP_t::WaitStatus(uint32 mask, uint32 expected, uint32 timeout_ms) {
		const uint32 start = Milliseconds();
		const bool exception = InException();
		uint32 polls = _CRYP_RUPT_POLL_LIMIT;
		while ((uint32(self[CRYPReg::SR]) & mask) != expected) {
			if ((exception && !polls--) || (timeout_ms != _CRYP_WAIT_FOREVER &&
				(!timeout_ms || uint32(Milliseconds() - start) > timeout_ms))) return Result::Error;
		}
		return Result::Success;
	}
	CRYP_t::Result CRYP_t::WaitInputEmpty(uint32 timeout_ms) { return WaitStatus(_CRYP_FLAG_IFEM, _CRYP_FLAG_IFEM, timeout_ms); }
	CRYP_t::Result CRYP_t::WaitOutputReady(uint32 timeout_ms) { return WaitStatus(_CRYP_FLAG_OFNE, _CRYP_FLAG_OFNE, timeout_ms); }
	CRYP_t::Result CRYP_t::WaitNotBusy(uint32 timeout_ms) { return WaitStatus(_CRYP_FLAG_BUSY, 0, timeout_ms); }

#undef _CRYP_ACQUIRE
}
extern "C" void CRYP_IRQHandler() { if (uni::CRYP_t::owner) uni::CRYP_t::owner->ServiceRupt(); }
#endif
