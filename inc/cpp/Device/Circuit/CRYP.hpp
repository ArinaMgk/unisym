// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Cryptographic Processor
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_CIRCUIT_CRYP
#define _INC_DEVICE_CIRCUIT_CRYP
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.cryp.hpp"
#include "../../reference"
#include "../../atomic"
#include "../../interrupt"
#include "../DMA"
#undef CRYP
extern "C" void CRYP_IRQHandler();
namespace uni {
	enum class CRYPState : byte { Reset, Ready, Busy };
	enum class CRYPAlgorithm : uint32 {
		DESECB = _CRYP_DES_ECB, DESCBC = _CRYP_DES_CBC,
		TDESECB = _CRYP_TDES_ECB, TDESCBC = _CRYP_TDES_CBC,
		AESECB = _CRYP_AES_ECB, AESCBC = _CRYP_AES_CBC, AESCTR = _CRYP_AES_CTR,
		AESGCM = _CRYP_AES_GCM, AESCCM = _CRYP_AES_CCM
	};
	enum class CRYPKeySize : uint32 { Bits128 = _CRYP_KEYSIZE_128B, Bits192 = _CRYP_KEYSIZE_192B, Bits256 = _CRYP_KEYSIZE_256B };
	enum class CRYPDataType : uint32 {
		Bits32 = _CRYP_DATATYPE_32B, Bits16 = _CRYP_DATATYPE_16B,
		Bits8 = _CRYP_DATATYPE_8B, Bits1 = _CRYP_DATATYPE_1B
	};
	struct CRYPConfig_t {
		CRYPAlgorithm algorithm = CRYPAlgorithm::AESECB;
		CRYPKeySize key_size = CRYPKeySize::Bits128;
		CRYPDataType data_type = CRYPDataType::Bits32;
		const uint32* key = nullptr;
		const uint32* initial_vector = nullptr;
		const uint32* header = nullptr;
		stduint header_word_count = 0;
		const uint32* ccm_first_block = nullptr;
	};
	class CRYP_t : public RuptTrait {
	public:
		Handler_t handler_input_complete = nullptr;
		Handler_t handler_output_complete = nullptr;
		Handler_t handler_error = nullptr;
		using RuptTrait::enInterrupt;
		// Initialize idle hardware; configuration buffers remain borrowed until replaced or deinitialized.
		bool setMode(const CRYPConfig_t& config);
		// Stop asynchronous processing, reset the peripheral and release DMA callback ownership.
		bool canMode();
		// Replace configuration while Ready; key material is referenced, not copied.
		bool setConfig(const CRYPConfig_t& config);
		// Return the saved description and borrowed pointers, without reading hardware keys.
		bool getConfig(CRYPConfig_t& config) const;
		// Length is in 32-bit words; GCM/CCM output capacity rounds up to four words.
		bool Encrypt(const uint32* input, stduint word_count, uint32* output,
			IOMethod method = IOMethod::Loop, uint32 timeout_ms = _CRYP_TIMEOUT_MS);
		// Async buffers remain valid until output completion or completed error cleanup.
		bool Decrypt(const uint32* input, stduint word_count, uint32* output,
			IOMethod method = IOMethod::Loop, uint32 timeout_ms = _CRYP_TIMEOUT_MS);
		// Write four tag words after GCM/CCM payload completion; does not verify a received tag.
		bool GenerateAuthTag(uint32* tag, uint32 timeout_ms = _CRYP_TIMEOUT_MS);
		// Bind distinct idle DMA1/2 streams; directions, word widths and DMAMUX are configured on use.
		bool setDMA(const DMAStream* input, const DMAStream* output);
		CRYPState getState() const { return CRYPState(state); }
		uint32 getError() const { return error_code; }
		// Disabling the clock while active is rejected and recorded as Busy.
		void enClock(bool enable = true);
		// Set the output-complete callback; input completion and errors have separate handlers.
		void setInterrupt(Handler_t handler) const override;
		void setInterruptPriority(byte preempt, byte sub_priority) const override;
		void enInterrupt(bool enable = true) const override;
	private:
		static CRYP_t* owner;
		enum class Result : byte { Success, Error, Busy };
		struct Settings {
			uint32 data_type = 0, key_size = 0, algorithm = 0;
			const uint32* key = nullptr;
			const uint32* initial_vector = nullptr;
			const uint32* header = nullptr;
			stduint header_word_count = 0;
			const uint32* ccm_first_block = nullptr;
		} settings;
		volatile byte state = _CRYP_STATE_RESET;
		volatile uint32 error_code = 0;
		uint32 phase = _CRYP_PHASE_READY;
		Atomic<bool> api_lock{false}, locked{false};
		const uint32* input_buffer = nullptr;
		uint32* output_buffer = nullptr;
		stduint input_count = 0, output_count = 0, header_count = 0, word_count = 0;
		stduint dma_prefix_words = 0;
		uint32 operation_timeout_ms = _CRYP_TIMEOUT_MS;
		bool dma_tail = false;
		const DMAStream* dma_input = nullptr;
		const DMAStream* dma_output = nullptr;
		DMAStreamCallbacks saved_input{}, saved_output{};
		bool dma_owned = false, dma_failed = false;
		volatile bool in_call = false;
		volatile byte notifications = 0;
		bool input_notified = false, output_notified = false, error_notified = false;
		bool Available() const;
		Reference operator[](CRYPReg reg) const { return Reference(_CRYP_BASE + uint32(reg)); }
		void Enable(bool enable = true);
		bool ReadFlag(uint32 flag) const;
		bool Configure(const CRYPConfig_t& config);
		bool Execute(bool decrypt, const uint32* input, stduint count, uint32* output, IOMethod method, uint32 timeout_ms);
		bool ReleaseDMA();
		void Fail(uint32 error);
		bool HasTransferError() const { return (error_code & ~_CRYP_ERROR_BUSY) != 0; }
		void NotifyInput();
		void NotifyOutput();
		void NotifyError();
		void DispatchNotifications();
		void ServiceRupt();
		void StartDMA(uint32 input, uint32 count, uint32 output);
		Result ProcessTail(uint32 timeout_ms);
		Result WaitStatus(uint32 mask, uint32 expected, uint32 timeout_ms);
		static void DMAInputComplete(pureptr_t context);
		static void DMAOutputComplete(pureptr_t context);
		static void DMAError(pureptr_t context);
		Result EncryptLoop(const uint32* Input, uint16 Size, uint32 *Output, uint32 Timeout);
		Result DecryptLoop(const uint32* Input, uint16 Size, uint32 *Output, uint32 Timeout);
		Result EncryptRupt(const uint32* Input, uint16 Size, uint32 *Output);
		Result DecryptRupt(const uint32* Input, uint16 Size, uint32 *Output);
		Result EncryptDMA(const uint32* Input, uint16 Size, uint32 *Output);
		Result DecryptDMA(const uint32* Input, uint16 Size, uint32 *Output);
		void HandleRupt();
		Result GenerateGCMTag(uint32 *AuthTag, uint32 Timeout);
		Result GenerateCCMTag(uint32 *AuthTag, uint32 Timeout);
		void LoadKey(const uint32 *Key, uint32 KeySize);
		Result ProcessTDES(uint32 Timeout);
		Result ProcessTDESRupt();
		Result ProcessAESData(uint32 Timeout);
		Result ProcessAESRupt();
		Result EncryptAES(uint32 Timeout);
		Result DecryptAES(uint32 Timeout );
		Result EncryptAESRupt();
		Result DecryptAESRupt();
		Result DecryptAESDMA();
		Result ProcessGCM(uint32 Timeout);
		Result ProcessGCMRupt();
		Result ProcessGCMDMA();
		Result ProcessCCM(uint32 Timeout);
		Result ProcessCCMRupt();
		Result ProcessCCMDMA();
		Result ProcessHeader(uint32 Timeout);
		Result ProcessHeaderRupt();
		Result ProcessHeaderDMA();
		Result ProcessPayloadRupt();
		void ProcessPartialBlock(uint32 Timeout );
		Result WaitInputEmpty(uint32 Timeout);
		Result WaitNotBusy(uint32 Timeout);
		Result WaitOutputReady(uint32 Timeout);
		friend void ::CRYP_IRQHandler();
	};
	extern CRYP_t CRYP1;
}
#endif
#endif
