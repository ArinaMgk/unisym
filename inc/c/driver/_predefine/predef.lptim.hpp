// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Low Power Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_PREDEF_LPTIM
#define _INC_PREDEF_LPTIM
#if defined(_MCU_STM32H7x)
// Register fields: RM0433, RM0468 and RM0455, low-power timer.
#define _LPTIM_ISR_CMPM_Pos          (0U)
#define _LPTIM_ISR_CMPM_Msk          (0x1UL << _LPTIM_ISR_CMPM_Pos)
#define _LPTIM_ISR_CMPM              _LPTIM_ISR_CMPM_Msk
#define _LPTIM_ISR_ARRM_Pos          (1U)
#define _LPTIM_ISR_ARRM_Msk          (0x1UL << _LPTIM_ISR_ARRM_Pos)
#define _LPTIM_ISR_ARRM              _LPTIM_ISR_ARRM_Msk
#define _LPTIM_ISR_EXTTRIG_Pos       (2U)
#define _LPTIM_ISR_EXTTRIG_Msk       (0x1UL << _LPTIM_ISR_EXTTRIG_Pos)
#define _LPTIM_ISR_EXTTRIG           _LPTIM_ISR_EXTTRIG_Msk
#define _LPTIM_ISR_CMPOK_Pos         (3U)
#define _LPTIM_ISR_CMPOK_Msk         (0x1UL << _LPTIM_ISR_CMPOK_Pos)
#define _LPTIM_ISR_CMPOK             _LPTIM_ISR_CMPOK_Msk
#define _LPTIM_ISR_ARROK_Pos         (4U)
#define _LPTIM_ISR_ARROK_Msk         (0x1UL << _LPTIM_ISR_ARROK_Pos)
#define _LPTIM_ISR_ARROK             _LPTIM_ISR_ARROK_Msk
#define _LPTIM_ISR_UP_Pos            (5U)
#define _LPTIM_ISR_UP_Msk            (0x1UL << _LPTIM_ISR_UP_Pos)
#define _LPTIM_ISR_UP                _LPTIM_ISR_UP_Msk
#define _LPTIM_ISR_DOWN_Pos          (6U)
#define _LPTIM_ISR_DOWN_Msk          (0x1UL << _LPTIM_ISR_DOWN_Pos)
#define _LPTIM_ISR_DOWN              _LPTIM_ISR_DOWN_Msk
#define _LPTIM_ICR_CMPMCF_Pos        (0U)
#define _LPTIM_ICR_CMPMCF_Msk        (0x1UL << _LPTIM_ICR_CMPMCF_Pos)
#define _LPTIM_ICR_CMPMCF            _LPTIM_ICR_CMPMCF_Msk
#define _LPTIM_ICR_ARRMCF_Pos        (1U)
#define _LPTIM_ICR_ARRMCF_Msk        (0x1UL << _LPTIM_ICR_ARRMCF_Pos)
#define _LPTIM_ICR_ARRMCF            _LPTIM_ICR_ARRMCF_Msk
#define _LPTIM_ICR_EXTTRIGCF_Pos     (2U)
#define _LPTIM_ICR_EXTTRIGCF_Msk     (0x1UL << _LPTIM_ICR_EXTTRIGCF_Pos)
#define _LPTIM_ICR_EXTTRIGCF         _LPTIM_ICR_EXTTRIGCF_Msk
#define _LPTIM_ICR_CMPOKCF_Pos       (3U)
#define _LPTIM_ICR_CMPOKCF_Msk       (0x1UL << _LPTIM_ICR_CMPOKCF_Pos)
#define _LPTIM_ICR_CMPOKCF           _LPTIM_ICR_CMPOKCF_Msk
#define _LPTIM_ICR_ARROKCF_Pos       (4U)
#define _LPTIM_ICR_ARROKCF_Msk       (0x1UL << _LPTIM_ICR_ARROKCF_Pos)
#define _LPTIM_ICR_ARROKCF           _LPTIM_ICR_ARROKCF_Msk
#define _LPTIM_ICR_UPCF_Pos          (5U)
#define _LPTIM_ICR_UPCF_Msk          (0x1UL << _LPTIM_ICR_UPCF_Pos)
#define _LPTIM_ICR_UPCF              _LPTIM_ICR_UPCF_Msk
#define _LPTIM_ICR_DOWNCF_Pos        (6U)
#define _LPTIM_ICR_DOWNCF_Msk        (0x1UL << _LPTIM_ICR_DOWNCF_Pos)
#define _LPTIM_ICR_DOWNCF            _LPTIM_ICR_DOWNCF_Msk
#define _LPTIM_IER_CMPMIE_Pos        (0U)
#define _LPTIM_IER_CMPMIE_Msk        (0x1UL << _LPTIM_IER_CMPMIE_Pos)
#define _LPTIM_IER_CMPMIE            _LPTIM_IER_CMPMIE_Msk
#define _LPTIM_IER_ARRMIE_Pos        (1U)
#define _LPTIM_IER_ARRMIE_Msk        (0x1UL << _LPTIM_IER_ARRMIE_Pos)
#define _LPTIM_IER_ARRMIE            _LPTIM_IER_ARRMIE_Msk
#define _LPTIM_IER_EXTTRIGIE_Pos     (2U)
#define _LPTIM_IER_EXTTRIGIE_Msk     (0x1UL << _LPTIM_IER_EXTTRIGIE_Pos)
#define _LPTIM_IER_EXTTRIGIE         _LPTIM_IER_EXTTRIGIE_Msk
#define _LPTIM_IER_CMPOKIE_Pos       (3U)
#define _LPTIM_IER_CMPOKIE_Msk       (0x1UL << _LPTIM_IER_CMPOKIE_Pos)
#define _LPTIM_IER_CMPOKIE           _LPTIM_IER_CMPOKIE_Msk
#define _LPTIM_IER_ARROKIE_Pos       (4U)
#define _LPTIM_IER_ARROKIE_Msk       (0x1UL << _LPTIM_IER_ARROKIE_Pos)
#define _LPTIM_IER_ARROKIE           _LPTIM_IER_ARROKIE_Msk
#define _LPTIM_IER_UPIE_Pos          (5U)
#define _LPTIM_IER_UPIE_Msk          (0x1UL << _LPTIM_IER_UPIE_Pos)
#define _LPTIM_IER_UPIE              _LPTIM_IER_UPIE_Msk
#define _LPTIM_IER_DOWNIE_Pos        (6U)
#define _LPTIM_IER_DOWNIE_Msk        (0x1UL << _LPTIM_IER_DOWNIE_Pos)
#define _LPTIM_IER_DOWNIE            _LPTIM_IER_DOWNIE_Msk
#define _LPTIM_CFGR_CKSEL_Pos        (0U)
#define _LPTIM_CFGR_CKSEL_Msk        (0x1UL << _LPTIM_CFGR_CKSEL_Pos)
#define _LPTIM_CFGR_CKSEL            _LPTIM_CFGR_CKSEL_Msk
#define _LPTIM_CFGR_CKPOL_Pos        (1U)
#define _LPTIM_CFGR_CKPOL_Msk        (0x3UL << _LPTIM_CFGR_CKPOL_Pos)
#define _LPTIM_CFGR_CKPOL            _LPTIM_CFGR_CKPOL_Msk
#define _LPTIM_CFGR_CKPOL_0          (0x1UL << _LPTIM_CFGR_CKPOL_Pos)
#define _LPTIM_CFGR_CKPOL_1          (0x2UL << _LPTIM_CFGR_CKPOL_Pos)
#define _LPTIM_CFGR_CKFLT_Pos        (3U)
#define _LPTIM_CFGR_CKFLT_Msk        (0x3UL << _LPTIM_CFGR_CKFLT_Pos)
#define _LPTIM_CFGR_CKFLT            _LPTIM_CFGR_CKFLT_Msk
#define _LPTIM_CFGR_CKFLT_0          (0x1UL << _LPTIM_CFGR_CKFLT_Pos)
#define _LPTIM_CFGR_CKFLT_1          (0x2UL << _LPTIM_CFGR_CKFLT_Pos)
#define _LPTIM_CFGR_TRGFLT_Pos       (6U)
#define _LPTIM_CFGR_TRGFLT_Msk       (0x3UL << _LPTIM_CFGR_TRGFLT_Pos)
#define _LPTIM_CFGR_TRGFLT           _LPTIM_CFGR_TRGFLT_Msk
#define _LPTIM_CFGR_TRGFLT_0         (0x1UL << _LPTIM_CFGR_TRGFLT_Pos)
#define _LPTIM_CFGR_TRGFLT_1         (0x2UL << _LPTIM_CFGR_TRGFLT_Pos)
#define _LPTIM_CFGR_PRESC_Pos        (9U)
#define _LPTIM_CFGR_PRESC_Msk        (0x7UL << _LPTIM_CFGR_PRESC_Pos)
#define _LPTIM_CFGR_PRESC            _LPTIM_CFGR_PRESC_Msk
#define _LPTIM_CFGR_PRESC_0          (0x1UL << _LPTIM_CFGR_PRESC_Pos)
#define _LPTIM_CFGR_PRESC_1          (0x2UL << _LPTIM_CFGR_PRESC_Pos)
#define _LPTIM_CFGR_PRESC_2          (0x4UL << _LPTIM_CFGR_PRESC_Pos)
#define _LPTIM_CFGR_TRIGSEL_Pos      (13U)
#define _LPTIM_CFGR_TRIGSEL_Msk      (0x7UL << _LPTIM_CFGR_TRIGSEL_Pos)
#define _LPTIM_CFGR_TRIGSEL          _LPTIM_CFGR_TRIGSEL_Msk
#define _LPTIM_CFGR_TRIGSEL_0        (0x1UL << _LPTIM_CFGR_TRIGSEL_Pos)
#define _LPTIM_CFGR_TRIGSEL_1        (0x2UL << _LPTIM_CFGR_TRIGSEL_Pos)
#define _LPTIM_CFGR_TRIGSEL_2        (0x4UL << _LPTIM_CFGR_TRIGSEL_Pos)
#define _LPTIM_CFGR_TRIGEN_Pos       (17U)
#define _LPTIM_CFGR_TRIGEN_Msk       (0x3UL << _LPTIM_CFGR_TRIGEN_Pos)
#define _LPTIM_CFGR_TRIGEN           _LPTIM_CFGR_TRIGEN_Msk
#define _LPTIM_CFGR_TRIGEN_0         (0x1UL << _LPTIM_CFGR_TRIGEN_Pos)
#define _LPTIM_CFGR_TRIGEN_1         (0x2UL << _LPTIM_CFGR_TRIGEN_Pos)
#define _LPTIM_CFGR_TIMOUT_Pos       (19U)
#define _LPTIM_CFGR_TIMOUT_Msk       (0x1UL << _LPTIM_CFGR_TIMOUT_Pos)
#define _LPTIM_CFGR_TIMOUT           _LPTIM_CFGR_TIMOUT_Msk
#define _LPTIM_CFGR_WAVE_Pos         (20U)
#define _LPTIM_CFGR_WAVE_Msk         (0x1UL << _LPTIM_CFGR_WAVE_Pos)
#define _LPTIM_CFGR_WAVE             _LPTIM_CFGR_WAVE_Msk
#define _LPTIM_CFGR_WAVPOL_Pos       (21U)
#define _LPTIM_CFGR_WAVPOL_Msk       (0x1UL << _LPTIM_CFGR_WAVPOL_Pos)
#define _LPTIM_CFGR_WAVPOL           _LPTIM_CFGR_WAVPOL_Msk
#define _LPTIM_CFGR_PRELOAD_Pos      (22U)
#define _LPTIM_CFGR_PRELOAD_Msk      (0x1UL << _LPTIM_CFGR_PRELOAD_Pos)
#define _LPTIM_CFGR_PRELOAD          _LPTIM_CFGR_PRELOAD_Msk
#define _LPTIM_CFGR_COUNTMODE_Pos    (23U)
#define _LPTIM_CFGR_COUNTMODE_Msk    (0x1UL << _LPTIM_CFGR_COUNTMODE_Pos)
#define _LPTIM_CFGR_COUNTMODE        _LPTIM_CFGR_COUNTMODE_Msk
#define _LPTIM_CFGR_ENC_Pos          (24U)
#define _LPTIM_CFGR_ENC_Msk          (0x1UL << _LPTIM_CFGR_ENC_Pos)
#define _LPTIM_CFGR_ENC              _LPTIM_CFGR_ENC_Msk
#define _LPTIM_CR_ENABLE_Pos         (0U)
#define _LPTIM_CR_ENABLE_Msk         (0x1UL << _LPTIM_CR_ENABLE_Pos)
#define _LPTIM_CR_ENABLE             _LPTIM_CR_ENABLE_Msk
#define _LPTIM_CR_SNGSTRT_Pos        (1U)
#define _LPTIM_CR_SNGSTRT_Msk        (0x40001UL << _LPTIM_CR_SNGSTRT_Pos)
#define _LPTIM_CR_SNGSTRT            _LPTIM_CR_SNGSTRT_Msk
#define _LPTIM_CR_CNTSTRT_Pos        (2U)
#define _LPTIM_CR_CNTSTRT_Msk        (0x1UL << _LPTIM_CR_CNTSTRT_Pos)
#define _LPTIM_CR_CNTSTRT            _LPTIM_CR_CNTSTRT_Msk
#define _LPTIM_CR_COUNTRST_Pos       (3U)
#define _LPTIM_CR_COUNTRST_Msk       (0x1UL << _LPTIM_CR_COUNTRST_Pos)
#define _LPTIM_CR_COUNTRST           _LPTIM_CR_COUNTRST_Msk
#define _LPTIM_CR_RSTARE_Pos         (4U)
#define _LPTIM_CR_RSTARE_Msk         (0x1UL << _LPTIM_CR_RSTARE_Pos)
#define _LPTIM_CR_RSTARE             _LPTIM_CR_RSTARE_Msk
#define _LPTIM_CMP_CMP_Pos           (0U)
#define _LPTIM_CMP_CMP_Msk           (0xFFFFUL << _LPTIM_CMP_CMP_Pos)
#define _LPTIM_CMP_CMP               _LPTIM_CMP_CMP_Msk
#define _LPTIM_ARR_ARR_Pos           (0U)
#define _LPTIM_ARR_ARR_Msk           (0xFFFFUL << _LPTIM_ARR_ARR_Pos)
#define _LPTIM_ARR_ARR               _LPTIM_ARR_ARR_Msk
#define _LPTIM_CNT_CNT_Pos           (0U)
#define _LPTIM_CNT_CNT_Msk           (0xFFFFUL << _LPTIM_CNT_CNT_Pos)
#define _LPTIM_CNT_CNT               _LPTIM_CNT_CNT_Msk
#define _LPTIM_CFGR2_IN1SEL_Pos      (0U)
#define _LPTIM_CFGR2_IN1SEL_Msk      (0x3UL << _LPTIM_CFGR2_IN1SEL_Pos)
#define _LPTIM_CFGR2_IN1SEL          _LPTIM_CFGR2_IN1SEL_Msk
#define _LPTIM_CFGR2_IN1SEL_0        (0x1UL << _LPTIM_CFGR2_IN1SEL_Pos)
#define _LPTIM_CFGR2_IN1SEL_1        (0x2UL << _LPTIM_CFGR2_IN1SEL_Pos)
#define _LPTIM_CFGR2_IN2SEL_Pos      (4U)
#define _LPTIM_CFGR2_IN2SEL_Msk      (0x3UL << _LPTIM_CFGR2_IN2SEL_Pos)
#define _LPTIM_CFGR2_IN2SEL          _LPTIM_CFGR2_IN2SEL_Msk
#define _LPTIM_CFGR2_IN2SEL_0        (0x1UL << _LPTIM_CFGR2_IN2SEL_Pos)
#define _LPTIM_CFGR2_IN2SEL_1        (0x2UL << _LPTIM_CFGR2_IN2SEL_Pos)
#define _LPTIM_CLOCKSOURCE_APBCLOCK_LPOSC        ((uint32)0x00U)
#define _LPTIM_CLOCKSOURCE_ULPTIM                _LPTIM_CFGR_CKSEL
#define _LPTIM_PRESCALER_DIV1                    ((uint32)0x000000U)
#define _LPTIM_PRESCALER_DIV2                    _LPTIM_CFGR_PRESC_0
#define _LPTIM_PRESCALER_DIV4                    _LPTIM_CFGR_PRESC_1
#define _LPTIM_PRESCALER_DIV8                    ((uint32)(_LPTIM_CFGR_PRESC_0 | _LPTIM_CFGR_PRESC_1))
#define _LPTIM_PRESCALER_DIV16                   _LPTIM_CFGR_PRESC_2
#define _LPTIM_PRESCALER_DIV32                   ((uint32)(_LPTIM_CFGR_PRESC_0 | _LPTIM_CFGR_PRESC_2))
#define _LPTIM_PRESCALER_DIV64                   ((uint32)(_LPTIM_CFGR_PRESC_1 | _LPTIM_CFGR_PRESC_2))
#define _LPTIM_PRESCALER_DIV128                  ((uint32)_LPTIM_CFGR_PRESC)
#define _LPTIM_OUTPUTPOLARITY_HIGH               ((uint32)0x00000000U)
#define _LPTIM_OUTPUTPOLARITY_LOW                (_LPTIM_CFGR_WAVPOL)
#define _LPTIM_CLOCKSAMPLETIME_DIRECTTRANSITION  ((uint32)0x00000000U)
#define _LPTIM_CLOCKSAMPLETIME_2TRANSITIONS      _LPTIM_CFGR_CKFLT_0
#define _LPTIM_CLOCKSAMPLETIME_4TRANSITIONS      _LPTIM_CFGR_CKFLT_1
#define _LPTIM_CLOCKSAMPLETIME_8TRANSITIONS      _LPTIM_CFGR_CKFLT
#define _LPTIM_CLOCKPOLARITY_RISING              ((uint32)0x00000000U)
#define _LPTIM_CLOCKPOLARITY_FALLING             _LPTIM_CFGR_CKPOL_0
#define _LPTIM_CLOCKPOLARITY_RISING_FALLING      _LPTIM_CFGR_CKPOL_1
#define _LPTIM_TRIGSOURCE_SOFTWARE               ((uint32)0x0000FFFFU)
#define _LPTIM_TRIGSOURCE_0                      ((uint32)0x00000000U)
#define _LPTIM_TRIGSOURCE_1                      ((uint32)_LPTIM_CFGR_TRIGSEL_0)
#define _LPTIM_TRIGSOURCE_2                      _LPTIM_CFGR_TRIGSEL_1
#define _LPTIM_TRIGSOURCE_3                      ((uint32)_LPTIM_CFGR_TRIGSEL_0 | _LPTIM_CFGR_TRIGSEL_1)
#define _LPTIM_TRIGSOURCE_4                      _LPTIM_CFGR_TRIGSEL_2
#define _LPTIM_TRIGSOURCE_5                      ((uint32)_LPTIM_CFGR_TRIGSEL_0 | _LPTIM_CFGR_TRIGSEL_2)
#define _LPTIM_TRIGSOURCE_6                      ((uint32)_LPTIM_CFGR_TRIGSEL_1 | _LPTIM_CFGR_TRIGSEL_2)
#define _LPTIM_TRIGSOURCE_7                      _LPTIM_CFGR_TRIGSEL
#define _LPTIM_ACTIVEEDGE_RISING                _LPTIM_CFGR_TRIGEN_0
#define _LPTIM_ACTIVEEDGE_FALLING               _LPTIM_CFGR_TRIGEN_1
#define _LPTIM_ACTIVEEDGE_RISING_FALLING        _LPTIM_CFGR_TRIGEN
#define _LPTIM_TRIGSAMPLETIME_DIRECTTRANSITION  ((uint32)0x00000000)
#define _LPTIM_TRIGSAMPLETIME_2TRANSITIONS      _LPTIM_CFGR_TRGFLT_0
#define _LPTIM_TRIGSAMPLETIME_4TRANSITIONS      _LPTIM_CFGR_TRGFLT_1
#define _LPTIM_TRIGSAMPLETIME_8TRANSITIONS      _LPTIM_CFGR_TRGFLT
#define _LPTIM_UPDATE_IMMEDIATE                  ((uint32)0x00000000U)
#define _LPTIM_UPDATE_ENDOFPERIOD                _LPTIM_CFGR_PRELOAD
#define _LPTIM_COUNTERSOURCE_INTERNAL            ((uint32)0x00000000U)
#define _LPTIM_COUNTERSOURCE_EXTERNAL            _LPTIM_CFGR_COUNTMODE
#define _LPTIM_INPUT1SOURCE_GPIO         ((uint32)0x00000000U)
#define _LPTIM_INPUT1SOURCE_COMP1        _LPTIM_CFGR2_IN1SEL_0
#define _LPTIM_INPUT1SOURCE_COMP2        _LPTIM_CFGR2_IN1SEL_1
#define _LPTIM_INPUT1SOURCE_COMP1_COMP2  (_LPTIM_CFGR2_IN1SEL_0|_LPTIM_CFGR2_IN1SEL_1)
#define _LPTIM_INPUT1SOURCE_SAI1_FSA     _LPTIM_CFGR2_IN1SEL_0
#define _LPTIM_INPUT1SOURCE_SAI1_FSB     _LPTIM_CFGR2_IN1SEL_1
#define _LPTIM_INPUT2SOURCE_GPIO         ((uint32)0x00000000U)
#define _LPTIM_INPUT2SOURCE_COMP2        _LPTIM_CFGR2_IN2SEL_0
#ifndef _LPTIM_TIMEOUT_MS
#define _LPTIM_TIMEOUT_MS 1000U
#endif
#ifndef _LPTIM_RESTORE_POLL_LIMIT
#define _LPTIM_RESTORE_POLL_LIMIT 65536U
#endif
#define _LPTIM_ERROR_NONE 0U
#define _LPTIM_ERROR_PARAM 1U
#define _LPTIM_ERROR_BUSY 2U
#define _LPTIM_ERROR_CLOCK 4U
#define _LPTIM_ERROR_TIMEOUT 8U
#define _LPTIM_ALL_EVENTS 0x7FU
#define _LPTIM_REGISTER_ISR 0x00U
#define _LPTIM_REGISTER_ICR 0x04U
#define _LPTIM_REGISTER_IER 0x08U
#define _LPTIM_REGISTER_CFGR 0x0CU
#define _LPTIM_REGISTER_CR 0x10U
#define _LPTIM_REGISTER_CMP 0x14U
#define _LPTIM_REGISTER_ARR 0x18U
#define _LPTIM_REGISTER_CNT 0x1CU
#define _LPTIM_REGISTER_CFGR2 0x24U
#endif
#endif
