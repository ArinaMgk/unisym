// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Operational Amplifier
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_PREDEF_OPAMP
#define _INC_PREDEF_OPAMP
#include "../../stdinc.h"
#if defined(_MCU_STM32H7x)
#define _OPAMP_BASE 0x40009000U
#define _OPAMP_INSTANCE_STRIDE 0x10U
#define _OPAMP_CSR_OFFSET 0x00U
#define _OPAMP_OTR_OFFSET 0x04U
#define _OPAMP_HSOTR_OFFSET 0x08U
#define _OPAMP_RCC_POSITION 4U
#define _OPAMP_POS_ENABLE 0U
#define _OPAMP_POS_FORCE_REFERENCE 1U
#define _OPAMP_POS_PLUS 2U
#define _OPAMP_POS_MINUS 5U
#define _OPAMP_POS_HIGH_SPEED 8U
#define _OPAMP_POS_CALIBRATION 11U
#define _OPAMP_POS_REFERENCE 12U
#define _OPAMP_POS_GAIN 14U
#define _OPAMP_POS_CONNECTION 16U
#define _OPAMP_POS_USER_TRIMMING 18U
#define _OPAMP_POS_CALIBRATION_OUTPUT 30U
#define _OPAMP_POS_TRIMMING_N 0U
#define _OPAMP_POS_TRIMMING_P 8U
#define _OPAMP_TRIMMING_WIDTH 5U
#define _OPAMP_TRIMMING_MAX 31U
#define _OPAMP_TRIMMING_MIDPOINT 16U
#define _OPAMP_TRIMMING_FIRST_STEP 8U
#define _OPAMP_REFERENCE_10_PERCENT 1U
#define _OPAMP_REFERENCE_90_PERCENT 3U
#define _OPAMP_MINUS_PGA 2U
#define _OPAMP_MINUS_FOLLOWER 3U
#define _OPAMP_MILLISECONDS_PER_SECOND 1000U
#ifndef _OPAMP_TRIMMING_DELAY_MS
#define _OPAMP_TRIMMING_DELAY_MS 2U
#endif
#if _OPAMP_TRIMMING_DELAY_MS < 2
#error OPAMP trimming requires at least 2 milliseconds per step
#endif
#endif
#endif
