// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Operational Amplifier
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#include "../../../../inc/cpp/Device/Circuit/OPAMP.hpp"
#if defined(_MCU_STM32H7x)
#include "../../../../inc/cpp/Device/RCC/RCC"
#include "../../../../inc/cpp/Device/SysTick"
extern "C" char _IDN_BOARD[16];
extern volatile uint32 uwTickStep;
namespace uni {
	namespace {
		class RegisterGuard {
			stduint mask;
		public:
			RegisterGuard() { _ASM volatile("mrs %0, primask\n\tcpsid i" : "=r"(mask) : : "memory"); }
			~RegisterGuard() { if (!mask) _ASM volatile("cpsie i" : : : "memory"); }
		};
		bool CalibrationClockReady() {
			stduint exception, mask, priority_mask, fault_mask;
			_ASM volatile("mrs %0, ipsr" : "=r"(exception));
			_ASM volatile("mrs %0, primask" : "=r"(mask));
			_ASM volatile("mrs %0, basepri" : "=r"(priority_mask));
			_ASM volatile("mrs %0, faultmask" : "=r"(fault_mask));
			const uint32 required = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
			const uint64 periods = (uint64(_OPAMP_TRIMMING_DELAY_MS) * SysTick::getFreq() +
				_OPAMP_MILLISECONDS_PER_SECOND - 1U) / _OPAMP_MILLISECONDS_PER_SECOND + 1U;
			return !exception && !mask && !priority_mask && !fault_mask && SysTick::getFreq() &&
				uwTickStep && periods * uwTickStep <= 0xFFFFFFFFU &&
				(SysTick::ref().CTRL & required) == required;
		}
		uint32 ReadTick() {
			RegisterGuard guard;
			return uint32(SysTick::getTick());
		}
		void WaitTrimming() {
			// RM0433/RM0455 OPAMP offset trimming: wait at least tOFFTRIM; the extra tick covers the initial partial period.
			const uint64 periods = (uint64(_OPAMP_TRIMMING_DELAY_MS) * SysTick::getFreq() +
				_OPAMP_MILLISECONDS_PER_SECOND - 1U) / _OPAMP_MILLISECONDS_PER_SECOND + 1U;
			// H7 getTick() is a wrapping 32-bit accumulator, incremented by uwTickStep per interrupt, not by one.
			const uint64 duration = periods * uwTickStep;
			const uint32 started = ReadTick();
			while (uint32(ReadTick() - started) < duration) {}
		}
	}
	OPAMP_t OPAMP1(1), OPAMP2(2);
	bool OPAMP_t::Available() const {
		if (id != 1 && id != 2) return false;
		if (_IDN_BOARD[0] != 'S' || _IDN_BOARD[5] != 'H' || _IDN_BOARD[6] != '7') return false;
		const char a = _IDN_BOARD[7], b = _IDN_BOARD[8];
		return ((a == '2' && (b == '3' || b == '5')) ||
			(a == '3' && (b == '0' || b == '3' || b == '5')) ||
			(a == '4' && (b == '2' || b == '3' || b == '5' || b == '7')) ||
			(a == '5' && (b == '0' || b == '3' || b == '5' || b == '7')) ||
			(a == 'A' && b == '3') || (a == 'B' && (b == '0' || b == '3')));
	}
	bool OPAMP_t::HasDAC2Input() const {
		return id == 2 && (_IDN_BOARD[7] == 'A' || _IDN_BOARD[7] == 'B');
	}
	Reference OPAMP_t::Control() const {
		return Reference(_OPAMP_BASE + (id - 1U) * _OPAMP_INSTANCE_STRIDE + _OPAMP_CSR_OFFSET);
	}
	Reference OPAMP_t::Trimming() const {
		return Reference(_OPAMP_BASE + (id - 1U) * _OPAMP_INSTANCE_STRIDE +
			(config.power_mode == OPAMPPowerMode::Normal ? _OPAMP_OTR_OFFSET : _OPAMP_HSOTR_OFFSET));
	}
	void OPAMP_t::enClock(bool enable) {
		if (!Available()) return;
		RegisterGuard guard;
		RCC[RCCReg::APB1HENR].setof(_OPAMP_RCC_POSITION, enable);
		(void)RCC[RCCReg::APB1HENR].bitof(_OPAMP_RCC_POSITION);
	}
	bool OPAMP_t::setMode(const OPAMPConfig_t& value) {
		if (!Available() || byte(value.mode) > byte(OPAMPMode::PGA) ||
			byte(value.power_mode) > byte(OPAMPPowerMode::HighSpeed) ||
			byte(value.input_plus) > byte(OPAMPInputPlus::DAC2Channel1) ||
			(value.input_plus == OPAMPInputPlus::DAC2Channel1 && !HasDAC2Input()) ||
			byte(value.trimming_mode) > byte(OPAMPTrimmingMode::User)) return false;
		if (value.mode == OPAMPMode::Standalone && byte(value.input_minus) > byte(OPAMPInputMinus::IO1)) return false;
		if (value.mode == OPAMPMode::PGA && (byte(value.pga_gain) > byte(OPAMPPGAGain::Gain16OrMinus15) ||
			byte(value.pga_connection) > byte(OPAMPPGAConnection::IO0IO1Bias))) return false;
		if (value.trimming_mode == OPAMPTrimmingMode::User &&
			(value.power_mode == OPAMPPowerMode::Normal ?
			(value.trimming_n > _OPAMP_TRIMMING_MAX || value.trimming_p > _OPAMP_TRIMMING_MAX) :
			(value.trimming_n_high_speed > _OPAMP_TRIMMING_MAX || value.trimming_p_high_speed > _OPAMP_TRIMMING_MAX))) return false;
		RegisterGuard guard;
		if (state == OPAMPState::Calibrating || state == OPAMPState::BusyLocked ||
			(state == OPAMPState::Busy && value.power_mode != config.power_mode)) return false;
		enClock();
		Reference control = Control();
		control.setof(_OPAMP_POS_CALIBRATION, false);
		control.setof(_OPAMP_POS_HIGH_SPEED, value.power_mode == OPAMPPowerMode::HighSpeed);
		control.maset(_OPAMP_POS_PLUS, 2, byte(value.input_plus));
		const byte minus = value.mode == OPAMPMode::Standalone ? byte(value.input_minus) :
			(value.mode == OPAMPMode::PGA ? _OPAMP_MINUS_PGA : _OPAMP_MINUS_FOLLOWER);
		control.maset(_OPAMP_POS_MINUS, 2, minus);
		if (value.mode == OPAMPMode::PGA) {
			control.maset(_OPAMP_POS_GAIN, 2, byte(value.pga_gain));
			control.maset(_OPAMP_POS_CONNECTION, 2, byte(value.pga_connection));
		}
		control.setof(_OPAMP_POS_USER_TRIMMING, value.trimming_mode == OPAMPTrimmingMode::User);
		config = value;
		if (value.trimming_mode == OPAMPTrimmingMode::User) {
			const bool normal = value.power_mode == OPAMPPowerMode::Normal;
			Trimming().maset(_OPAMP_POS_TRIMMING_N, _OPAMP_TRIMMING_WIDTH,
				normal ? value.trimming_n : value.trimming_n_high_speed);
			Trimming().maset(_OPAMP_POS_TRIMMING_P, _OPAMP_TRIMMING_WIDTH,
				normal ? value.trimming_p : value.trimming_p_high_speed);
			factory_available = false;
		}
		if (state == OPAMPState::Reset) state = OPAMPState::Ready;
		return true;
	}
	bool OPAMP_t::canMode() {
		if (!Available()) return false;
		RegisterGuard guard;
		if (state == OPAMPState::Calibrating) return false;
		enClock();
		Control().setof(_OPAMP_POS_ENABLE, false);
		Control() = 0U;
		config = OPAMPConfig_t();
		state = OPAMPState::Reset;
		return true;
	}
	bool OPAMP_t::Start() {
		if (!Available()) return false;
		RegisterGuard guard;
		if (state != OPAMPState::Ready) return false;
		Control().setof(_OPAMP_POS_ENABLE);
		state = OPAMPState::Busy;
		return true;
	}
	bool OPAMP_t::Stop() {
		if (!Available()) return false;
		RegisterGuard guard;
		if (state != OPAMPState::Ready && state != OPAMPState::Busy) return false;
		Control().setof(_OPAMP_POS_ENABLE, false);
		state = OPAMPState::Ready;
		return true;
	}
	bool OPAMP_t::Lock() {
		RegisterGuard guard;
		if (!Available() || state != OPAMPState::Busy) return false;
		state = OPAMPState::BusyLocked;
		return true;
	}
	bool OPAMP_t::Unlock() {
		RegisterGuard guard;
		if (!Available() || state != OPAMPState::BusyLocked) return false;
		state = OPAMPState::Busy;
		return true;
	}
	bool OPAMP_t::getTrimOffset(OPAMPTrimmingPair pair, byte& value) const {
		RegisterGuard guard;
		if (!Available() || state != OPAMPState::Ready || !factory_available ||
			config.trimming_mode != OPAMPTrimmingMode::Factory || Control().bitof(_OPAMP_POS_USER_TRIMMING) ||
			byte(pair) > byte(OPAMPTrimmingPair::P)) return false;
		value = byte(Trimming().masof(pair == OPAMPTrimmingPair::N ?
			_OPAMP_POS_TRIMMING_N : _OPAMP_POS_TRIMMING_P, _OPAMP_TRIMMING_WIDTH));
		return true;
	}
	bool OPAMP_t::SelfCalibrate() { return Calibrate(*this, nullptr); }
	bool OPAMP_t::SelfCalibrateAll() { return Calibrate(OPAMP1, &OPAMP2); }
	bool OPAMP_t::Calibrate(OPAMP_t& first, OPAMP_t* second) {
		if (!first.Available() || (second && !second->Available()) || !CalibrationClockReady()) return false;
		OPAMP_t* instances[2] = { &first, second };
		const byte count = second ? 2 : 1;
		uint32 saved_control[2], saved_trim[2];
		byte result_n[2], result_p[2];
		{
			RegisterGuard guard;
			if (first.state != OPAMPState::Ready || (second && second->state != OPAMPState::Ready)) return false;
			for (byte i = 0; i < count; ++i) {
				OPAMP_t& instance = *instances[i];
				saved_control[i] = uint32(instance.Control());
				saved_trim[i] = uint32(instance.Trimming());
				instance.state = OPAMPState::Calibrating;
				instance.factory_available = false;
				instance.Control().maset(_OPAMP_POS_MINUS, 2, 0);
				instance.Control().setof(_OPAMP_POS_USER_TRIMMING);
				instance.Control().setof(_OPAMP_POS_FORCE_REFERENCE);
				instance.Control().setof(_OPAMP_POS_CALIBRATION);
			}
		}
		bool success = true;
		for (byte pair = 0; pair < 2; ++pair) {
			const byte position = pair ? _OPAMP_POS_TRIMMING_P : _OPAMP_POS_TRIMMING_N;
			byte candidate[2] = { _OPAMP_TRIMMING_MIDPOINT, _OPAMP_TRIMMING_MIDPOINT };
			for (byte i = 0; i < count; ++i) {
				instances[i]->Control().maset(_OPAMP_POS_REFERENCE, 2,
					pair ? _OPAMP_REFERENCE_10_PERCENT : _OPAMP_REFERENCE_90_PERCENT);
				instances[i]->Control().setof(_OPAMP_POS_ENABLE);
			}
			// Both instances settle during the same wait; each comparator result advances its own binary search.
			for (byte delta = _OPAMP_TRIMMING_FIRST_STEP; delta; delta >>= 1) {
				for (byte i = 0; i < count; ++i)
					instances[i]->Trimming().maset(position, _OPAMP_TRIMMING_WIDTH, candidate[i]);
				WaitTrimming();
				for (byte i = 0; i < count; ++i) {
					if (instances[i]->Control().bitof(_OPAMP_POS_CALIBRATION_OUTPUT)) candidate[i] += delta;
					else candidate[i] -= delta;
				}
			}
			for (byte i = 0; i < count; ++i)
				instances[i]->Trimming().maset(position, _OPAMP_TRIMMING_WIDTH, candidate[i]);
			WaitTrimming();
			for (byte i = 0; i < count; ++i) {
				if (instances[i]->Control().bitof(_OPAMP_POS_CALIBRATION_OUTPUT)) ++candidate[i];
				// A value of 32 cannot be encoded in the five-bit field; roll back instead of wrapping to zero.
				if (candidate[i] > _OPAMP_TRIMMING_MAX) success = false;
				else instances[i]->Trimming().maset(position, _OPAMP_TRIMMING_WIDTH, candidate[i]);
				if (pair) result_p[i] = candidate[i];
				else result_n[i] = candidate[i];
			}
			if (!success) break;
		}
		{
			RegisterGuard guard;
			for (byte i = 0; i < count; ++i) {
				OPAMP_t& instance = *instances[i];
				instance.Control().setof(_OPAMP_POS_ENABLE, false);
				if (success) {
					instance.config.trimming_mode = OPAMPTrimmingMode::User;
					if (instance.config.power_mode == OPAMPPowerMode::Normal) {
						instance.config.trimming_n = result_n[i];
						instance.config.trimming_p = result_p[i];
					}
					else {
						instance.config.trimming_n_high_speed = result_n[i];
						instance.config.trimming_p_high_speed = result_p[i];
					}
					instance.Control() = saved_control[i] | (1U << _OPAMP_POS_USER_TRIMMING);
				}
				else {
					instance.Trimming() = saved_trim[i];
					instance.Control() = saved_control[i];
				}
				instance.state = OPAMPState::Ready;
			}
		}
		return success;
	}
}
#endif
