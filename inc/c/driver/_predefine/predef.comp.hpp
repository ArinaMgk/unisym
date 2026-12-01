// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Analog Comparator
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_PREDEF_COMP
#define _INC_PREDEF_COMP
#include "../../stdinc.h"
#if defined(_MCU_STM32H7x)
#define _COMP_BASE 0x58003800U
#define _COMP_EXTI_BASE 0x58000000U
#define _COMP_STARTUP_US 80U
#define _COMP_SCALER_STABILIZATION_US 200U
#define _COMP_RCC_POSITION 14U
#define _COMP_CONFIG1_OFFSET 0x0CU
#define _COMP_CONFIG2_OFFSET 0x10U
#define _COMP_STATUS_OFFSET 0x00U
#define _COMP_CLEAR_OFFSET 0x04U
#define _COMP_EXTI_RISING_OFFSET 0x00U
#define _COMP_EXTI_FALLING_OFFSET 0x04U
#if defined(CORE_CM4)
#define _COMP_EXTI_CPU_OFFSET 0xC0U
#else
#define _COMP_EXTI_CPU_OFFSET 0x80U
#endif
#define _COMP_EXTI_EVENT_OFFSET (_COMP_EXTI_CPU_OFFSET + 4U)
#define _COMP_EXTI_PENDING_OFFSET (_COMP_EXTI_CPU_OFFSET + 8U)
#define _COMP_POS_ENABLE 0U
#define _COMP_POS_BRIDGE 1U
#define _COMP_POS_SCALER 2U
#define _COMP_POS_POLARITY 3U
#define _COMP_POS_WINDOW 4U
#define _COMP_POS_RUPT 6U
#define _COMP_POS_HYSTERESIS 8U
#define _COMP_POS_POWER 12U
#define _COMP_POS_MINUS 16U
#define _COMP_POS_PLUS 20U
#define _COMP_POS_PLUS_DAC2 22U
#define _COMP_POS_BLANKING 24U
#define _COMP_POS_LOCK 31U
#define _COMP_EXTI_LINE1 20U
#define _COMP_EXTI_LINE2 21U
#define _COMP_STATUS_FLAG1 16U
#define _COMP_STATUS_FLAG2 17U
#endif
#endif
