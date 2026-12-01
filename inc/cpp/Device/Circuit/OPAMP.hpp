// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Operational Amplifier
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_DEVICE_CIRCUIT_OPAMP
#define _INC_DEVICE_CIRCUIT_OPAMP
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.opamp.hpp"
#include "../../reference"
#undef OPAMP1
#undef OPAMP2
namespace uni {
	enum class OPAMPState : byte { Reset, Ready, Calibrating, Busy, BusyLocked };
	enum class OPAMPMode : byte { Standalone, Follower, PGA };
	enum class OPAMPPowerMode : byte { Normal, HighSpeed };
	enum class OPAMPInputPlus : byte { IO0, DAC1Channel, DAC2Channel1 };
	enum class OPAMPInputMinus : byte { IO0, IO1 };
	enum class OPAMPPGAGain : byte { Gain2OrMinus1, Gain4OrMinus3, Gain8OrMinus7, Gain16OrMinus15 };
	enum class OPAMPPGAConnection : byte { None, IO0, IO0Bias, IO0IO1Bias };
	enum class OPAMPTrimmingMode : byte { Factory, User };
	enum class OPAMPTrimmingPair : byte { N, P };
	struct OPAMPConfig_t {
		OPAMPMode mode = OPAMPMode::Standalone;
		OPAMPPowerMode power_mode = OPAMPPowerMode::Normal;
		// DAC1Channel selects channel 1 for OPAMP1 and channel 2 for OPAMP2; DAC2Channel1 is H7A/B OPAMP2 only.
		OPAMPInputPlus input_plus = OPAMPInputPlus::IO0;
		OPAMPInputMinus input_minus = OPAMPInputMinus::IO0; // Standalone only.
		OPAMPPGAGain pga_gain = OPAMPPGAGain::Gain2OrMinus1; // PGA only; sign depends on the circuit.
		OPAMPPGAConnection pga_connection = OPAMPPGAConnection::None; // PGA only; IO1 adds external filtering.
		OPAMPTrimmingMode trimming_mode = OPAMPTrimmingMode::Factory;
		byte trimming_n = _OPAMP_TRIMMING_MIDPOINT;
		byte trimming_p = _OPAMP_TRIMMING_MIDPOINT;
		byte trimming_n_high_speed = _OPAMP_TRIMMING_MIDPOINT;
		byte trimming_p_high_speed = _OPAMP_TRIMMING_MIDPOINT;
	};
	class OPAMP_t {
		byte id;
		volatile OPAMPState state = OPAMPState::Reset;
		OPAMPConfig_t config;
		bool factory_available = true;
		bool Available() const;
		bool HasDAC2Input() const;
		Reference Control() const;
		Reference Trimming() const;
		static bool Calibrate(OPAMP_t& first, OPAMP_t* second);
	public:
		explicit OPAMP_t(byte instance) : id(instance) {}
		// Configure this instance; GPIO analog mode and connected peripherals remain caller-owned (RM0433/RM0455 OPAMP).
		bool setMode(const OPAMPConfig_t& config);
		// Stop and clear this instance even when software-locked; preserve the shared clock and the other instance.
		bool canMode();
		// Enable a configured, stopped amplifier; no interrupt or DMA path is involved.
		bool Start();
		// Stop an unlocked amplifier and return it to Ready; repeated stops in Ready are accepted.
		bool Stop();
		// Blocking calibration of the current power mode; thread/main context with interrupts and SysTick running only.
		bool SelfCalibrate();
		// Calibrate both Ready instances in parallel, including when their power modes differ; same context as SelfCalibrate.
		static bool SelfCalibrateAll();
		// Protect a running instance in software; this is neither a hardware lock nor a cross-core mutex.
		bool Lock();
		// Remove software protection while keeping the amplifier running.
		bool Unlock();
		// Read factory N/P trim in Ready/Factory before any user-trim write; leave value unchanged on failure.
		bool getTrimOffset(OPAMPTrimmingPair pair, byte& value) const;
		// Includes calibration results for both power modes; do not read concurrently with reconfiguration/calibration.
		const OPAMPConfig_t& getConfig() const { return config; }
		// Report this object's lifecycle state, including software locking and calibration.
		OPAMPState getState() const { return state; }
		// Return the instance number supplied at construction (1 or 2).
		byte getID() const { return id; }
		// Both amplifiers share this gate; disabling it affects both and must be coordinated by the caller.
		void enClock(bool enable = true);
	};
	extern OPAMP_t OPAMP1, OPAMP2;
}
#endif
#endif
