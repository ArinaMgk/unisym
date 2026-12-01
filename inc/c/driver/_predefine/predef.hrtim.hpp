// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] High Resolution Timer
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
#ifndef _INC_PREDEF_HRTIM
#define _INC_PREDEF_HRTIM
#if defined(_MCU_STM32H7x)
// Register layout and fields: RM0433, high-resolution timer.
#define _HRTIM_MCR_CK_PSC_Pos          (0U)
#define _HRTIM_MCR_CK_PSC_Msk          (0x7UL << _HRTIM_MCR_CK_PSC_Pos)
#define _HRTIM_MCR_CK_PSC              _HRTIM_MCR_CK_PSC_Msk
#define _HRTIM_MCR_CK_PSC_0            (0x1UL << _HRTIM_MCR_CK_PSC_Pos)
#define _HRTIM_MCR_CK_PSC_1            (0x2UL << _HRTIM_MCR_CK_PSC_Pos)
#define _HRTIM_MCR_CK_PSC_2            (0x4UL << _HRTIM_MCR_CK_PSC_Pos)
#define _HRTIM_MCR_CONT_Pos            (3U)
#define _HRTIM_MCR_CONT_Msk            (0x1UL << _HRTIM_MCR_CONT_Pos)
#define _HRTIM_MCR_CONT                _HRTIM_MCR_CONT_Msk
#define _HRTIM_MCR_RETRIG_Pos          (4U)
#define _HRTIM_MCR_RETRIG_Msk          (0x1UL << _HRTIM_MCR_RETRIG_Pos)
#define _HRTIM_MCR_RETRIG              _HRTIM_MCR_RETRIG_Msk
#define _HRTIM_MCR_HALF_Pos            (5U)
#define _HRTIM_MCR_HALF_Msk            (0x1UL << _HRTIM_MCR_HALF_Pos)
#define _HRTIM_MCR_HALF                _HRTIM_MCR_HALF_Msk
#define _HRTIM_MCR_SYNC_IN_Pos         (8U)
#define _HRTIM_MCR_SYNC_IN_Msk         (0x3UL << _HRTIM_MCR_SYNC_IN_Pos)
#define _HRTIM_MCR_SYNC_IN             _HRTIM_MCR_SYNC_IN_Msk
#define _HRTIM_MCR_SYNC_IN_0           (0x1UL << _HRTIM_MCR_SYNC_IN_Pos)
#define _HRTIM_MCR_SYNC_IN_1           (0x2UL << _HRTIM_MCR_SYNC_IN_Pos)
#define _HRTIM_MCR_SYNCRSTM_Pos        (10U)
#define _HRTIM_MCR_SYNCRSTM_Msk        (0x1UL << _HRTIM_MCR_SYNCRSTM_Pos)
#define _HRTIM_MCR_SYNCRSTM            _HRTIM_MCR_SYNCRSTM_Msk
#define _HRTIM_MCR_SYNCSTRTM_Pos       (11U)
#define _HRTIM_MCR_SYNCSTRTM_Msk       (0x1UL << _HRTIM_MCR_SYNCSTRTM_Pos)
#define _HRTIM_MCR_SYNCSTRTM           _HRTIM_MCR_SYNCSTRTM_Msk
#define _HRTIM_MCR_SYNC_OUT_Pos        (12U)
#define _HRTIM_MCR_SYNC_OUT_Msk        (0x3UL << _HRTIM_MCR_SYNC_OUT_Pos)
#define _HRTIM_MCR_SYNC_OUT            _HRTIM_MCR_SYNC_OUT_Msk
#define _HRTIM_MCR_SYNC_OUT_0          (0x1UL << _HRTIM_MCR_SYNC_OUT_Pos)
#define _HRTIM_MCR_SYNC_OUT_1          (0x2UL << _HRTIM_MCR_SYNC_OUT_Pos)
#define _HRTIM_MCR_SYNC_SRC_Pos        (14U)
#define _HRTIM_MCR_SYNC_SRC_Msk        (0x3UL << _HRTIM_MCR_SYNC_SRC_Pos)
#define _HRTIM_MCR_SYNC_SRC            _HRTIM_MCR_SYNC_SRC_Msk
#define _HRTIM_MCR_SYNC_SRC_0          (0x1UL << _HRTIM_MCR_SYNC_SRC_Pos)
#define _HRTIM_MCR_SYNC_SRC_1          (0x2UL << _HRTIM_MCR_SYNC_SRC_Pos)
#define _HRTIM_MCR_MCEN_Pos            (16U)
#define _HRTIM_MCR_MCEN_Msk            (0x1UL << _HRTIM_MCR_MCEN_Pos)
#define _HRTIM_MCR_MCEN                _HRTIM_MCR_MCEN_Msk
#define _HRTIM_MCR_TACEN_Pos           (17U)
#define _HRTIM_MCR_TACEN_Msk           (0x1UL << _HRTIM_MCR_TACEN_Pos)
#define _HRTIM_MCR_TACEN               _HRTIM_MCR_TACEN_Msk
#define _HRTIM_MCR_TBCEN_Pos           (18U)
#define _HRTIM_MCR_TBCEN_Msk           (0x1UL << _HRTIM_MCR_TBCEN_Pos)
#define _HRTIM_MCR_TBCEN               _HRTIM_MCR_TBCEN_Msk
#define _HRTIM_MCR_TCCEN_Pos           (19U)
#define _HRTIM_MCR_TCCEN_Msk           (0x1UL << _HRTIM_MCR_TCCEN_Pos)
#define _HRTIM_MCR_TCCEN               _HRTIM_MCR_TCCEN_Msk
#define _HRTIM_MCR_TDCEN_Pos           (20U)
#define _HRTIM_MCR_TDCEN_Msk           (0x1UL << _HRTIM_MCR_TDCEN_Pos)
#define _HRTIM_MCR_TDCEN               _HRTIM_MCR_TDCEN_Msk
#define _HRTIM_MCR_TECEN_Pos           (21U)
#define _HRTIM_MCR_TECEN_Msk           (0x1UL << _HRTIM_MCR_TECEN_Pos)
#define _HRTIM_MCR_TECEN               _HRTIM_MCR_TECEN_Msk
#define _HRTIM_MCR_DACSYNC_Pos         (25U)
#define _HRTIM_MCR_DACSYNC_Msk         (0x3UL << _HRTIM_MCR_DACSYNC_Pos)
#define _HRTIM_MCR_DACSYNC             _HRTIM_MCR_DACSYNC_Msk
#define _HRTIM_MCR_DACSYNC_0           (0x1UL << _HRTIM_MCR_DACSYNC_Pos)
#define _HRTIM_MCR_DACSYNC_1           (0x2UL << _HRTIM_MCR_DACSYNC_Pos)
#define _HRTIM_MCR_PREEN_Pos           (27U)
#define _HRTIM_MCR_PREEN_Msk           (0x1UL << _HRTIM_MCR_PREEN_Pos)
#define _HRTIM_MCR_PREEN               _HRTIM_MCR_PREEN_Msk
#define _HRTIM_MCR_MREPU_Pos           (29U)
#define _HRTIM_MCR_MREPU_Msk           (0x1UL << _HRTIM_MCR_MREPU_Pos)
#define _HRTIM_MCR_MREPU               _HRTIM_MCR_MREPU_Msk
#define _HRTIM_MCR_BRSTDMA_Pos         (30U)
#define _HRTIM_MCR_BRSTDMA_Msk         (0x3UL << _HRTIM_MCR_BRSTDMA_Pos)
#define _HRTIM_MCR_BRSTDMA             _HRTIM_MCR_BRSTDMA_Msk
#define _HRTIM_MCR_BRSTDMA_0           (0x1UL << _HRTIM_MCR_BRSTDMA_Pos)
#define _HRTIM_MCR_BRSTDMA_1           (0x2UL << _HRTIM_MCR_BRSTDMA_Pos)
#define _HRTIM_MISR_MCMP1_Pos          (0U)
#define _HRTIM_MISR_MCMP1_Msk          (0x1UL << _HRTIM_MISR_MCMP1_Pos)
#define _HRTIM_MISR_MCMP1              _HRTIM_MISR_MCMP1_Msk
#define _HRTIM_MISR_MCMP2_Pos          (1U)
#define _HRTIM_MISR_MCMP2_Msk          (0x1UL << _HRTIM_MISR_MCMP2_Pos)
#define _HRTIM_MISR_MCMP2              _HRTIM_MISR_MCMP2_Msk
#define _HRTIM_MISR_MCMP3_Pos          (2U)
#define _HRTIM_MISR_MCMP3_Msk          (0x1UL << _HRTIM_MISR_MCMP3_Pos)
#define _HRTIM_MISR_MCMP3              _HRTIM_MISR_MCMP3_Msk
#define _HRTIM_MISR_MCMP4_Pos          (3U)
#define _HRTIM_MISR_MCMP4_Msk          (0x1UL << _HRTIM_MISR_MCMP4_Pos)
#define _HRTIM_MISR_MCMP4              _HRTIM_MISR_MCMP4_Msk
#define _HRTIM_MISR_MREP_Pos           (4U)
#define _HRTIM_MISR_MREP_Msk           (0x1UL << _HRTIM_MISR_MREP_Pos)
#define _HRTIM_MISR_MREP               _HRTIM_MISR_MREP_Msk
#define _HRTIM_MISR_SYNC_Pos           (5U)
#define _HRTIM_MISR_SYNC_Msk           (0x1UL << _HRTIM_MISR_SYNC_Pos)
#define _HRTIM_MISR_SYNC               _HRTIM_MISR_SYNC_Msk
#define _HRTIM_MISR_MUPD_Pos           (6U)
#define _HRTIM_MISR_MUPD_Msk           (0x1UL << _HRTIM_MISR_MUPD_Pos)
#define _HRTIM_MISR_MUPD               _HRTIM_MISR_MUPD_Msk
#define _HRTIM_MICR_MCMP1_Pos          (0U)
#define _HRTIM_MICR_MCMP1_Msk          (0x1UL << _HRTIM_MICR_MCMP1_Pos)
#define _HRTIM_MICR_MCMP1              _HRTIM_MICR_MCMP1_Msk
#define _HRTIM_MICR_MCMP2_Pos          (1U)
#define _HRTIM_MICR_MCMP2_Msk          (0x1UL << _HRTIM_MICR_MCMP2_Pos)
#define _HRTIM_MICR_MCMP2              _HRTIM_MICR_MCMP2_Msk
#define _HRTIM_MICR_MCMP3_Pos          (2U)
#define _HRTIM_MICR_MCMP3_Msk          (0x1UL << _HRTIM_MICR_MCMP3_Pos)
#define _HRTIM_MICR_MCMP3              _HRTIM_MICR_MCMP3_Msk
#define _HRTIM_MICR_MCMP4_Pos          (3U)
#define _HRTIM_MICR_MCMP4_Msk          (0x1UL << _HRTIM_MICR_MCMP4_Pos)
#define _HRTIM_MICR_MCMP4              _HRTIM_MICR_MCMP4_Msk
#define _HRTIM_MICR_MREP_Pos           (4U)
#define _HRTIM_MICR_MREP_Msk           (0x1UL << _HRTIM_MICR_MREP_Pos)
#define _HRTIM_MICR_MREP               _HRTIM_MICR_MREP_Msk
#define _HRTIM_MICR_SYNC_Pos           (5U)
#define _HRTIM_MICR_SYNC_Msk           (0x1UL << _HRTIM_MICR_SYNC_Pos)
#define _HRTIM_MICR_SYNC               _HRTIM_MICR_SYNC_Msk
#define _HRTIM_MICR_MUPD_Pos           (6U)
#define _HRTIM_MICR_MUPD_Msk           (0x1UL << _HRTIM_MICR_MUPD_Pos)
#define _HRTIM_MICR_MUPD               _HRTIM_MICR_MUPD_Msk
#define _HRTIM_MDIER_MCMP1IE_Pos       (0U)
#define _HRTIM_MDIER_MCMP1IE_Msk       (0x1UL << _HRTIM_MDIER_MCMP1IE_Pos)
#define _HRTIM_MDIER_MCMP1IE           _HRTIM_MDIER_MCMP1IE_Msk
#define _HRTIM_MDIER_MCMP2IE_Pos       (1U)
#define _HRTIM_MDIER_MCMP2IE_Msk       (0x1UL << _HRTIM_MDIER_MCMP2IE_Pos)
#define _HRTIM_MDIER_MCMP2IE           _HRTIM_MDIER_MCMP2IE_Msk
#define _HRTIM_MDIER_MCMP3IE_Pos       (2U)
#define _HRTIM_MDIER_MCMP3IE_Msk       (0x1UL << _HRTIM_MDIER_MCMP3IE_Pos)
#define _HRTIM_MDIER_MCMP3IE           _HRTIM_MDIER_MCMP3IE_Msk
#define _HRTIM_MDIER_MCMP4IE_Pos       (3U)
#define _HRTIM_MDIER_MCMP4IE_Msk       (0x1UL << _HRTIM_MDIER_MCMP4IE_Pos)
#define _HRTIM_MDIER_MCMP4IE           _HRTIM_MDIER_MCMP4IE_Msk
#define _HRTIM_MDIER_MREPIE_Pos        (4U)
#define _HRTIM_MDIER_MREPIE_Msk        (0x1UL << _HRTIM_MDIER_MREPIE_Pos)
#define _HRTIM_MDIER_MREPIE            _HRTIM_MDIER_MREPIE_Msk
#define _HRTIM_MDIER_SYNCIE_Pos        (5U)
#define _HRTIM_MDIER_SYNCIE_Msk        (0x1UL << _HRTIM_MDIER_SYNCIE_Pos)
#define _HRTIM_MDIER_SYNCIE            _HRTIM_MDIER_SYNCIE_Msk
#define _HRTIM_MDIER_MUPDIE_Pos        (6U)
#define _HRTIM_MDIER_MUPDIE_Msk        (0x1UL << _HRTIM_MDIER_MUPDIE_Pos)
#define _HRTIM_MDIER_MUPDIE            _HRTIM_MDIER_MUPDIE_Msk
#define _HRTIM_MDIER_MCMP1DE_Pos       (16U)
#define _HRTIM_MDIER_MCMP1DE_Msk       (0x1UL << _HRTIM_MDIER_MCMP1DE_Pos)
#define _HRTIM_MDIER_MCMP1DE           _HRTIM_MDIER_MCMP1DE_Msk
#define _HRTIM_MDIER_MCMP2DE_Pos       (17U)
#define _HRTIM_MDIER_MCMP2DE_Msk       (0x1UL << _HRTIM_MDIER_MCMP2DE_Pos)
#define _HRTIM_MDIER_MCMP2DE           _HRTIM_MDIER_MCMP2DE_Msk
#define _HRTIM_MDIER_MCMP3DE_Pos       (18U)
#define _HRTIM_MDIER_MCMP3DE_Msk       (0x1UL << _HRTIM_MDIER_MCMP3DE_Pos)
#define _HRTIM_MDIER_MCMP3DE           _HRTIM_MDIER_MCMP3DE_Msk
#define _HRTIM_MDIER_MCMP4DE_Pos       (19U)
#define _HRTIM_MDIER_MCMP4DE_Msk       (0x1UL << _HRTIM_MDIER_MCMP4DE_Pos)
#define _HRTIM_MDIER_MCMP4DE           _HRTIM_MDIER_MCMP4DE_Msk
#define _HRTIM_MDIER_MREPDE_Pos        (20U)
#define _HRTIM_MDIER_MREPDE_Msk        (0x1UL << _HRTIM_MDIER_MREPDE_Pos)
#define _HRTIM_MDIER_MREPDE            _HRTIM_MDIER_MREPDE_Msk
#define _HRTIM_MDIER_SYNCDE_Pos        (21U)
#define _HRTIM_MDIER_SYNCDE_Msk        (0x1UL << _HRTIM_MDIER_SYNCDE_Pos)
#define _HRTIM_MDIER_SYNCDE            _HRTIM_MDIER_SYNCDE_Msk
#define _HRTIM_MDIER_MUPDDE_Pos        (22U)
#define _HRTIM_MDIER_MUPDDE_Msk        (0x1UL << _HRTIM_MDIER_MUPDDE_Pos)
#define _HRTIM_MDIER_MUPDDE            _HRTIM_MDIER_MUPDDE_Msk
#define _HRTIM_MCNTR_MCNTR_Pos         (0U)
#define _HRTIM_MCNTR_MCNTR_Msk         (0xFFFFUL << _HRTIM_MCNTR_MCNTR_Pos)
#define _HRTIM_MCNTR_MCNTR             _HRTIM_MCNTR_MCNTR_Msk
#define _HRTIM_MPER_MPER_Pos           (0U)
#define _HRTIM_MPER_MPER_Msk           (0xFFFFUL << _HRTIM_MPER_MPER_Pos)
#define _HRTIM_MPER_MPER               _HRTIM_MPER_MPER_Msk
#define _HRTIM_MREP_MREP_Pos           (0U)
#define _HRTIM_MREP_MREP_Msk           (0xFFUL << _HRTIM_MREP_MREP_Pos)
#define _HRTIM_MREP_MREP               _HRTIM_MREP_MREP_Msk
#define _HRTIM_MCMP1R_MCMP1R_Pos       (0U)
#define _HRTIM_MCMP1R_MCMP1R_Msk       (0xFFFFUL << _HRTIM_MCMP1R_MCMP1R_Pos)
#define _HRTIM_MCMP1R_MCMP1R           _HRTIM_MCMP1R_MCMP1R_Msk
#define _HRTIM_MCMP1R_MCMP2R_Pos       (0U)
#define _HRTIM_MCMP1R_MCMP2R_Msk       (0xFFFFUL << _HRTIM_MCMP1R_MCMP2R_Pos)
#define _HRTIM_MCMP1R_MCMP2R           _HRTIM_MCMP1R_MCMP2R_Msk
#define _HRTIM_MCMP1R_MCMP3R_Pos       (0U)
#define _HRTIM_MCMP1R_MCMP3R_Msk       (0xFFFFUL << _HRTIM_MCMP1R_MCMP3R_Pos)
#define _HRTIM_MCMP1R_MCMP3R           _HRTIM_MCMP1R_MCMP3R_Msk
#define _HRTIM_MCMP1R_MCMP4R_Pos       (0U)
#define _HRTIM_MCMP1R_MCMP4R_Msk       (0xFFFFUL << _HRTIM_MCMP1R_MCMP4R_Pos)
#define _HRTIM_MCMP1R_MCMP4R           _HRTIM_MCMP1R_MCMP4R_Msk
#define _HRTIM_TIMCR_CK_PSC_Pos        (0U)
#define _HRTIM_TIMCR_CK_PSC_Msk        (0x7UL << _HRTIM_TIMCR_CK_PSC_Pos)
#define _HRTIM_TIMCR_CK_PSC            _HRTIM_TIMCR_CK_PSC_Msk
#define _HRTIM_TIMCR_CK_PSC_0          (0x1UL << _HRTIM_TIMCR_CK_PSC_Pos)
#define _HRTIM_TIMCR_CK_PSC_1          (0x2UL << _HRTIM_TIMCR_CK_PSC_Pos)
#define _HRTIM_TIMCR_CK_PSC_2          (0x4UL << _HRTIM_TIMCR_CK_PSC_Pos)
#define _HRTIM_TIMCR_CONT_Pos          (3U)
#define _HRTIM_TIMCR_CONT_Msk          (0x1UL << _HRTIM_TIMCR_CONT_Pos)
#define _HRTIM_TIMCR_CONT              _HRTIM_TIMCR_CONT_Msk
#define _HRTIM_TIMCR_RETRIG_Pos        (4U)
#define _HRTIM_TIMCR_RETRIG_Msk        (0x1UL << _HRTIM_TIMCR_RETRIG_Pos)
#define _HRTIM_TIMCR_RETRIG            _HRTIM_TIMCR_RETRIG_Msk
#define _HRTIM_TIMCR_HALF_Pos          (5U)
#define _HRTIM_TIMCR_HALF_Msk          (0x1UL << _HRTIM_TIMCR_HALF_Pos)
#define _HRTIM_TIMCR_HALF              _HRTIM_TIMCR_HALF_Msk
#define _HRTIM_TIMCR_PSHPLL_Pos        (6U)
#define _HRTIM_TIMCR_PSHPLL_Msk        (0x1UL << _HRTIM_TIMCR_PSHPLL_Pos)
#define _HRTIM_TIMCR_PSHPLL            _HRTIM_TIMCR_PSHPLL_Msk
#define _HRTIM_TIMCR_SYNCRST_Pos       (10U)
#define _HRTIM_TIMCR_SYNCRST_Msk       (0x1UL << _HRTIM_TIMCR_SYNCRST_Pos)
#define _HRTIM_TIMCR_SYNCRST           _HRTIM_TIMCR_SYNCRST_Msk
#define _HRTIM_TIMCR_SYNCSTRT_Pos      (11U)
#define _HRTIM_TIMCR_SYNCSTRT_Msk      (0x1UL << _HRTIM_TIMCR_SYNCSTRT_Pos)
#define _HRTIM_TIMCR_SYNCSTRT          _HRTIM_TIMCR_SYNCSTRT_Msk
#define _HRTIM_TIMCR_DELCMP2_Pos       (12U)
#define _HRTIM_TIMCR_DELCMP2_Msk       (0x3UL << _HRTIM_TIMCR_DELCMP2_Pos)
#define _HRTIM_TIMCR_DELCMP2           _HRTIM_TIMCR_DELCMP2_Msk
#define _HRTIM_TIMCR_DELCMP2_0         (0x1UL << _HRTIM_TIMCR_DELCMP2_Pos)
#define _HRTIM_TIMCR_DELCMP2_1         (0x2UL << _HRTIM_TIMCR_DELCMP2_Pos)
#define _HRTIM_TIMCR_DELCMP4_Pos       (14U)
#define _HRTIM_TIMCR_DELCMP4_Msk       (0x3UL << _HRTIM_TIMCR_DELCMP4_Pos)
#define _HRTIM_TIMCR_DELCMP4           _HRTIM_TIMCR_DELCMP4_Msk
#define _HRTIM_TIMCR_DELCMP4_0         (0x1UL << _HRTIM_TIMCR_DELCMP4_Pos)
#define _HRTIM_TIMCR_DELCMP4_1         (0x2UL << _HRTIM_TIMCR_DELCMP4_Pos)
#define _HRTIM_TIMCR_TREPU_Pos         (17U)
#define _HRTIM_TIMCR_TREPU_Msk         (0x1UL << _HRTIM_TIMCR_TREPU_Pos)
#define _HRTIM_TIMCR_TREPU             _HRTIM_TIMCR_TREPU_Msk
#define _HRTIM_TIMCR_TRSTU_Pos         (18U)
#define _HRTIM_TIMCR_TRSTU_Msk         (0x1UL << _HRTIM_TIMCR_TRSTU_Pos)
#define _HRTIM_TIMCR_TRSTU             _HRTIM_TIMCR_TRSTU_Msk
#define _HRTIM_TIMCR_TAU_Pos           (19U)
#define _HRTIM_TIMCR_TAU_Msk           (0x1UL << _HRTIM_TIMCR_TAU_Pos)
#define _HRTIM_TIMCR_TAU               _HRTIM_TIMCR_TAU_Msk
#define _HRTIM_TIMCR_TBU_Pos           (20U)
#define _HRTIM_TIMCR_TBU_Msk           (0x1UL << _HRTIM_TIMCR_TBU_Pos)
#define _HRTIM_TIMCR_TBU               _HRTIM_TIMCR_TBU_Msk
#define _HRTIM_TIMCR_TCU_Pos           (21U)
#define _HRTIM_TIMCR_TCU_Msk           (0x1UL << _HRTIM_TIMCR_TCU_Pos)
#define _HRTIM_TIMCR_TCU               _HRTIM_TIMCR_TCU_Msk
#define _HRTIM_TIMCR_TDU_Pos           (22U)
#define _HRTIM_TIMCR_TDU_Msk           (0x1UL << _HRTIM_TIMCR_TDU_Pos)
#define _HRTIM_TIMCR_TDU               _HRTIM_TIMCR_TDU_Msk
#define _HRTIM_TIMCR_TEU_Pos           (23U)
#define _HRTIM_TIMCR_TEU_Msk           (0x1UL << _HRTIM_TIMCR_TEU_Pos)
#define _HRTIM_TIMCR_TEU               _HRTIM_TIMCR_TEU_Msk
#define _HRTIM_TIMCR_MSTU_Pos          (24U)
#define _HRTIM_TIMCR_MSTU_Msk          (0x1UL << _HRTIM_TIMCR_MSTU_Pos)
#define _HRTIM_TIMCR_MSTU              _HRTIM_TIMCR_MSTU_Msk
#define _HRTIM_TIMCR_DACSYNC_Pos       (25U)
#define _HRTIM_TIMCR_DACSYNC_Msk       (0x3UL << _HRTIM_TIMCR_DACSYNC_Pos)
#define _HRTIM_TIMCR_DACSYNC           _HRTIM_TIMCR_DACSYNC_Msk
#define _HRTIM_TIMCR_DACSYNC_0         (0x1UL << _HRTIM_TIMCR_DACSYNC_Pos)
#define _HRTIM_TIMCR_DACSYNC_1         (0x2UL << _HRTIM_TIMCR_DACSYNC_Pos)
#define _HRTIM_TIMCR_PREEN_Pos         (27U)
#define _HRTIM_TIMCR_PREEN_Msk         (0x1UL << _HRTIM_TIMCR_PREEN_Pos)
#define _HRTIM_TIMCR_PREEN             _HRTIM_TIMCR_PREEN_Msk
#define _HRTIM_TIMCR_UPDGAT_Pos        (28U)
#define _HRTIM_TIMCR_UPDGAT_Msk        (0xFUL << _HRTIM_TIMCR_UPDGAT_Pos)
#define _HRTIM_TIMCR_UPDGAT            _HRTIM_TIMCR_UPDGAT_Msk
#define _HRTIM_TIMCR_UPDGAT_0          (0x1UL << _HRTIM_TIMCR_UPDGAT_Pos)
#define _HRTIM_TIMCR_UPDGAT_1          (0x2UL << _HRTIM_TIMCR_UPDGAT_Pos)
#define _HRTIM_TIMCR_UPDGAT_2          (0x4UL << _HRTIM_TIMCR_UPDGAT_Pos)
#define _HRTIM_TIMCR_UPDGAT_3          (0x8UL << _HRTIM_TIMCR_UPDGAT_Pos)
#define _HRTIM_TIMISR_CMP1_Pos         (0U)
#define _HRTIM_TIMISR_CMP1_Msk         (0x1UL << _HRTIM_TIMISR_CMP1_Pos)
#define _HRTIM_TIMISR_CMP1             _HRTIM_TIMISR_CMP1_Msk
#define _HRTIM_TIMISR_CMP2_Pos         (1U)
#define _HRTIM_TIMISR_CMP2_Msk         (0x1UL << _HRTIM_TIMISR_CMP2_Pos)
#define _HRTIM_TIMISR_CMP2             _HRTIM_TIMISR_CMP2_Msk
#define _HRTIM_TIMISR_CMP3_Pos         (2U)
#define _HRTIM_TIMISR_CMP3_Msk         (0x1UL << _HRTIM_TIMISR_CMP3_Pos)
#define _HRTIM_TIMISR_CMP3             _HRTIM_TIMISR_CMP3_Msk
#define _HRTIM_TIMISR_CMP4_Pos         (3U)
#define _HRTIM_TIMISR_CMP4_Msk         (0x1UL << _HRTIM_TIMISR_CMP4_Pos)
#define _HRTIM_TIMISR_CMP4             _HRTIM_TIMISR_CMP4_Msk
#define _HRTIM_TIMISR_REP_Pos          (4U)
#define _HRTIM_TIMISR_REP_Msk          (0x1UL << _HRTIM_TIMISR_REP_Pos)
#define _HRTIM_TIMISR_REP              _HRTIM_TIMISR_REP_Msk
#define _HRTIM_TIMISR_UPD_Pos          (6U)
#define _HRTIM_TIMISR_UPD_Msk          (0x1UL << _HRTIM_TIMISR_UPD_Pos)
#define _HRTIM_TIMISR_UPD              _HRTIM_TIMISR_UPD_Msk
#define _HRTIM_TIMISR_CPT1_Pos         (7U)
#define _HRTIM_TIMISR_CPT1_Msk         (0x1UL << _HRTIM_TIMISR_CPT1_Pos)
#define _HRTIM_TIMISR_CPT1             _HRTIM_TIMISR_CPT1_Msk
#define _HRTIM_TIMISR_CPT2_Pos         (8U)
#define _HRTIM_TIMISR_CPT2_Msk         (0x1UL << _HRTIM_TIMISR_CPT2_Pos)
#define _HRTIM_TIMISR_CPT2             _HRTIM_TIMISR_CPT2_Msk
#define _HRTIM_TIMISR_SET1_Pos         (9U)
#define _HRTIM_TIMISR_SET1_Msk         (0x1UL << _HRTIM_TIMISR_SET1_Pos)
#define _HRTIM_TIMISR_SET1             _HRTIM_TIMISR_SET1_Msk
#define _HRTIM_TIMISR_RST1_Pos         (10U)
#define _HRTIM_TIMISR_RST1_Msk         (0x1UL << _HRTIM_TIMISR_RST1_Pos)
#define _HRTIM_TIMISR_RST1             _HRTIM_TIMISR_RST1_Msk
#define _HRTIM_TIMISR_SET2_Pos         (11U)
#define _HRTIM_TIMISR_SET2_Msk         (0x1UL << _HRTIM_TIMISR_SET2_Pos)
#define _HRTIM_TIMISR_SET2             _HRTIM_TIMISR_SET2_Msk
#define _HRTIM_TIMISR_RST2_Pos         (12U)
#define _HRTIM_TIMISR_RST2_Msk         (0x1UL << _HRTIM_TIMISR_RST2_Pos)
#define _HRTIM_TIMISR_RST2             _HRTIM_TIMISR_RST2_Msk
#define _HRTIM_TIMISR_RST_Pos          (13U)
#define _HRTIM_TIMISR_RST_Msk          (0x1UL << _HRTIM_TIMISR_RST_Pos)
#define _HRTIM_TIMISR_RST              _HRTIM_TIMISR_RST_Msk
#define _HRTIM_TIMISR_DLYPRT_Pos       (14U)
#define _HRTIM_TIMISR_DLYPRT_Msk       (0x1UL << _HRTIM_TIMISR_DLYPRT_Pos)
#define _HRTIM_TIMISR_DLYPRT           _HRTIM_TIMISR_DLYPRT_Msk
#define _HRTIM_TIMISR_CPPSTAT_Pos      (16U)
#define _HRTIM_TIMISR_CPPSTAT_Msk      (0x1UL << _HRTIM_TIMISR_CPPSTAT_Pos)
#define _HRTIM_TIMISR_CPPSTAT          _HRTIM_TIMISR_CPPSTAT_Msk
#define _HRTIM_TIMISR_IPPSTAT_Pos      (17U)
#define _HRTIM_TIMISR_IPPSTAT_Msk      (0x1UL << _HRTIM_TIMISR_IPPSTAT_Pos)
#define _HRTIM_TIMISR_IPPSTAT          _HRTIM_TIMISR_IPPSTAT_Msk
#define _HRTIM_TIMISR_O1STAT_Pos       (18U)
#define _HRTIM_TIMISR_O1STAT_Msk       (0x1UL << _HRTIM_TIMISR_O1STAT_Pos)
#define _HRTIM_TIMISR_O1STAT           _HRTIM_TIMISR_O1STAT_Msk
#define _HRTIM_TIMISR_O2STAT_Pos       (19U)
#define _HRTIM_TIMISR_O2STAT_Msk       (0x1UL << _HRTIM_TIMISR_O2STAT_Pos)
#define _HRTIM_TIMISR_O2STAT           _HRTIM_TIMISR_O2STAT_Msk
#define _HRTIM_TIMISR_O1CPY_Pos        (20U)
#define _HRTIM_TIMISR_O1CPY_Msk        (0x1UL << _HRTIM_TIMISR_O1CPY_Pos)
#define _HRTIM_TIMISR_O1CPY            _HRTIM_TIMISR_O1CPY_Msk
#define _HRTIM_TIMISR_O2CPY_Pos        (21U)
#define _HRTIM_TIMISR_O2CPY_Msk        (0x1UL << _HRTIM_TIMISR_O2CPY_Pos)
#define _HRTIM_TIMISR_O2CPY            _HRTIM_TIMISR_O2CPY_Msk
#define _HRTIM_TIMICR_CMP1C_Pos        (0U)
#define _HRTIM_TIMICR_CMP1C_Msk        (0x1UL << _HRTIM_TIMICR_CMP1C_Pos)
#define _HRTIM_TIMICR_CMP1C            _HRTIM_TIMICR_CMP1C_Msk
#define _HRTIM_TIMICR_CMP2C_Pos        (1U)
#define _HRTIM_TIMICR_CMP2C_Msk        (0x1UL << _HRTIM_TIMICR_CMP2C_Pos)
#define _HRTIM_TIMICR_CMP2C            _HRTIM_TIMICR_CMP2C_Msk
#define _HRTIM_TIMICR_CMP3C_Pos        (2U)
#define _HRTIM_TIMICR_CMP3C_Msk        (0x1UL << _HRTIM_TIMICR_CMP3C_Pos)
#define _HRTIM_TIMICR_CMP3C            _HRTIM_TIMICR_CMP3C_Msk
#define _HRTIM_TIMICR_CMP4C_Pos        (3U)
#define _HRTIM_TIMICR_CMP4C_Msk        (0x1UL << _HRTIM_TIMICR_CMP4C_Pos)
#define _HRTIM_TIMICR_CMP4C            _HRTIM_TIMICR_CMP4C_Msk
#define _HRTIM_TIMICR_REPC_Pos         (4U)
#define _HRTIM_TIMICR_REPC_Msk         (0x1UL << _HRTIM_TIMICR_REPC_Pos)
#define _HRTIM_TIMICR_REPC             _HRTIM_TIMICR_REPC_Msk
#define _HRTIM_TIMICR_UPDC_Pos         (6U)
#define _HRTIM_TIMICR_UPDC_Msk         (0x1UL << _HRTIM_TIMICR_UPDC_Pos)
#define _HRTIM_TIMICR_UPDC             _HRTIM_TIMICR_UPDC_Msk
#define _HRTIM_TIMICR_CPT1C_Pos        (7U)
#define _HRTIM_TIMICR_CPT1C_Msk        (0x1UL << _HRTIM_TIMICR_CPT1C_Pos)
#define _HRTIM_TIMICR_CPT1C            _HRTIM_TIMICR_CPT1C_Msk
#define _HRTIM_TIMICR_CPT2C_Pos        (8U)
#define _HRTIM_TIMICR_CPT2C_Msk        (0x1UL << _HRTIM_TIMICR_CPT2C_Pos)
#define _HRTIM_TIMICR_CPT2C            _HRTIM_TIMICR_CPT2C_Msk
#define _HRTIM_TIMICR_SET1C_Pos        (9U)
#define _HRTIM_TIMICR_SET1C_Msk        (0x1UL << _HRTIM_TIMICR_SET1C_Pos)
#define _HRTIM_TIMICR_SET1C            _HRTIM_TIMICR_SET1C_Msk
#define _HRTIM_TIMICR_RST1C_Pos        (10U)
#define _HRTIM_TIMICR_RST1C_Msk        (0x1UL << _HRTIM_TIMICR_RST1C_Pos)
#define _HRTIM_TIMICR_RST1C            _HRTIM_TIMICR_RST1C_Msk
#define _HRTIM_TIMICR_SET2C_Pos        (11U)
#define _HRTIM_TIMICR_SET2C_Msk        (0x1UL << _HRTIM_TIMICR_SET2C_Pos)
#define _HRTIM_TIMICR_SET2C            _HRTIM_TIMICR_SET2C_Msk
#define _HRTIM_TIMICR_RST2C_Pos        (12U)
#define _HRTIM_TIMICR_RST2C_Msk        (0x1UL << _HRTIM_TIMICR_RST2C_Pos)
#define _HRTIM_TIMICR_RST2C            _HRTIM_TIMICR_RST2C_Msk
#define _HRTIM_TIMICR_RSTC_Pos         (13U)
#define _HRTIM_TIMICR_RSTC_Msk         (0x1UL << _HRTIM_TIMICR_RSTC_Pos)
#define _HRTIM_TIMICR_RSTC             _HRTIM_TIMICR_RSTC_Msk
#define _HRTIM_TIMICR_DLYPRTC_Pos      (14U)
#define _HRTIM_TIMICR_DLYPRTC_Msk      (0x1UL << _HRTIM_TIMICR_DLYPRTC_Pos)
#define _HRTIM_TIMICR_DLYPRTC          _HRTIM_TIMICR_DLYPRTC_Msk
#define _HRTIM_TIMDIER_CMP1IE_Pos      (0U)
#define _HRTIM_TIMDIER_CMP1IE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP1IE_Pos)
#define _HRTIM_TIMDIER_CMP1IE          _HRTIM_TIMDIER_CMP1IE_Msk
#define _HRTIM_TIMDIER_CMP2IE_Pos      (1U)
#define _HRTIM_TIMDIER_CMP2IE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP2IE_Pos)
#define _HRTIM_TIMDIER_CMP2IE          _HRTIM_TIMDIER_CMP2IE_Msk
#define _HRTIM_TIMDIER_CMP3IE_Pos      (2U)
#define _HRTIM_TIMDIER_CMP3IE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP3IE_Pos)
#define _HRTIM_TIMDIER_CMP3IE          _HRTIM_TIMDIER_CMP3IE_Msk
#define _HRTIM_TIMDIER_CMP4IE_Pos      (3U)
#define _HRTIM_TIMDIER_CMP4IE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP4IE_Pos)
#define _HRTIM_TIMDIER_CMP4IE          _HRTIM_TIMDIER_CMP4IE_Msk
#define _HRTIM_TIMDIER_REPIE_Pos       (4U)
#define _HRTIM_TIMDIER_REPIE_Msk       (0x1UL << _HRTIM_TIMDIER_REPIE_Pos)
#define _HRTIM_TIMDIER_REPIE           _HRTIM_TIMDIER_REPIE_Msk
#define _HRTIM_TIMDIER_UPDIE_Pos       (6U)
#define _HRTIM_TIMDIER_UPDIE_Msk       (0x1UL << _HRTIM_TIMDIER_UPDIE_Pos)
#define _HRTIM_TIMDIER_UPDIE           _HRTIM_TIMDIER_UPDIE_Msk
#define _HRTIM_TIMDIER_CPT1IE_Pos      (7U)
#define _HRTIM_TIMDIER_CPT1IE_Msk      (0x1UL << _HRTIM_TIMDIER_CPT1IE_Pos)
#define _HRTIM_TIMDIER_CPT1IE          _HRTIM_TIMDIER_CPT1IE_Msk
#define _HRTIM_TIMDIER_CPT2IE_Pos      (8U)
#define _HRTIM_TIMDIER_CPT2IE_Msk      (0x1UL << _HRTIM_TIMDIER_CPT2IE_Pos)
#define _HRTIM_TIMDIER_CPT2IE          _HRTIM_TIMDIER_CPT2IE_Msk
#define _HRTIM_TIMDIER_SET1IE_Pos      (9U)
#define _HRTIM_TIMDIER_SET1IE_Msk      (0x1UL << _HRTIM_TIMDIER_SET1IE_Pos)
#define _HRTIM_TIMDIER_SET1IE          _HRTIM_TIMDIER_SET1IE_Msk
#define _HRTIM_TIMDIER_RST1IE_Pos      (10U)
#define _HRTIM_TIMDIER_RST1IE_Msk      (0x1UL << _HRTIM_TIMDIER_RST1IE_Pos)
#define _HRTIM_TIMDIER_RST1IE          _HRTIM_TIMDIER_RST1IE_Msk
#define _HRTIM_TIMDIER_SET2IE_Pos      (11U)
#define _HRTIM_TIMDIER_SET2IE_Msk      (0x1UL << _HRTIM_TIMDIER_SET2IE_Pos)
#define _HRTIM_TIMDIER_SET2IE          _HRTIM_TIMDIER_SET2IE_Msk
#define _HRTIM_TIMDIER_RST2IE_Pos      (12U)
#define _HRTIM_TIMDIER_RST2IE_Msk      (0x1UL << _HRTIM_TIMDIER_RST2IE_Pos)
#define _HRTIM_TIMDIER_RST2IE          _HRTIM_TIMDIER_RST2IE_Msk
#define _HRTIM_TIMDIER_RSTIE_Pos       (13U)
#define _HRTIM_TIMDIER_RSTIE_Msk       (0x1UL << _HRTIM_TIMDIER_RSTIE_Pos)
#define _HRTIM_TIMDIER_RSTIE           _HRTIM_TIMDIER_RSTIE_Msk
#define _HRTIM_TIMDIER_DLYPRTIE_Pos    (14U)
#define _HRTIM_TIMDIER_DLYPRTIE_Msk    (0x1UL << _HRTIM_TIMDIER_DLYPRTIE_Pos)
#define _HRTIM_TIMDIER_DLYPRTIE        _HRTIM_TIMDIER_DLYPRTIE_Msk
#define _HRTIM_TIMDIER_CMP1DE_Pos      (16U)
#define _HRTIM_TIMDIER_CMP1DE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP1DE_Pos)
#define _HRTIM_TIMDIER_CMP1DE          _HRTIM_TIMDIER_CMP1DE_Msk
#define _HRTIM_TIMDIER_CMP2DE_Pos      (17U)
#define _HRTIM_TIMDIER_CMP2DE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP2DE_Pos)
#define _HRTIM_TIMDIER_CMP2DE          _HRTIM_TIMDIER_CMP2DE_Msk
#define _HRTIM_TIMDIER_CMP3DE_Pos      (18U)
#define _HRTIM_TIMDIER_CMP3DE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP3DE_Pos)
#define _HRTIM_TIMDIER_CMP3DE          _HRTIM_TIMDIER_CMP3DE_Msk
#define _HRTIM_TIMDIER_CMP4DE_Pos      (19U)
#define _HRTIM_TIMDIER_CMP4DE_Msk      (0x1UL << _HRTIM_TIMDIER_CMP4DE_Pos)
#define _HRTIM_TIMDIER_CMP4DE          _HRTIM_TIMDIER_CMP4DE_Msk
#define _HRTIM_TIMDIER_REPDE_Pos       (20U)
#define _HRTIM_TIMDIER_REPDE_Msk       (0x1UL << _HRTIM_TIMDIER_REPDE_Pos)
#define _HRTIM_TIMDIER_REPDE           _HRTIM_TIMDIER_REPDE_Msk
#define _HRTIM_TIMDIER_UPDDE_Pos       (22U)
#define _HRTIM_TIMDIER_UPDDE_Msk       (0x1UL << _HRTIM_TIMDIER_UPDDE_Pos)
#define _HRTIM_TIMDIER_UPDDE           _HRTIM_TIMDIER_UPDDE_Msk
#define _HRTIM_TIMDIER_CPT1DE_Pos      (23U)
#define _HRTIM_TIMDIER_CPT1DE_Msk      (0x1UL << _HRTIM_TIMDIER_CPT1DE_Pos)
#define _HRTIM_TIMDIER_CPT1DE          _HRTIM_TIMDIER_CPT1DE_Msk
#define _HRTIM_TIMDIER_CPT2DE_Pos      (24U)
#define _HRTIM_TIMDIER_CPT2DE_Msk      (0x1UL << _HRTIM_TIMDIER_CPT2DE_Pos)
#define _HRTIM_TIMDIER_CPT2DE          _HRTIM_TIMDIER_CPT2DE_Msk
#define _HRTIM_TIMDIER_SET1DE_Pos      (25U)
#define _HRTIM_TIMDIER_SET1DE_Msk      (0x1UL << _HRTIM_TIMDIER_SET1DE_Pos)
#define _HRTIM_TIMDIER_SET1DE          _HRTIM_TIMDIER_SET1DE_Msk
#define _HRTIM_TIMDIER_RST1DE_Pos      (26U)
#define _HRTIM_TIMDIER_RST1DE_Msk      (0x1UL << _HRTIM_TIMDIER_RST1DE_Pos)
#define _HRTIM_TIMDIER_RST1DE          _HRTIM_TIMDIER_RST1DE_Msk
#define _HRTIM_TIMDIER_SET2DE_Pos      (27U)
#define _HRTIM_TIMDIER_SET2DE_Msk      (0x1UL << _HRTIM_TIMDIER_SET2DE_Pos)
#define _HRTIM_TIMDIER_SET2DE          _HRTIM_TIMDIER_SET2DE_Msk
#define _HRTIM_TIMDIER_RST2DE_Pos      (28U)
#define _HRTIM_TIMDIER_RST2DE_Msk      (0x1UL << _HRTIM_TIMDIER_RST2DE_Pos)
#define _HRTIM_TIMDIER_RST2DE          _HRTIM_TIMDIER_RST2DE_Msk
#define _HRTIM_TIMDIER_RSTDE_Pos       (29U)
#define _HRTIM_TIMDIER_RSTDE_Msk       (0x1UL << _HRTIM_TIMDIER_RSTDE_Pos)
#define _HRTIM_TIMDIER_RSTDE           _HRTIM_TIMDIER_RSTDE_Msk
#define _HRTIM_TIMDIER_DLYPRTDE_Pos    (30U)
#define _HRTIM_TIMDIER_DLYPRTDE_Msk    (0x1UL << _HRTIM_TIMDIER_DLYPRTDE_Pos)
#define _HRTIM_TIMDIER_DLYPRTDE        _HRTIM_TIMDIER_DLYPRTDE_Msk
#define _HRTIM_CNTR_CNTR_Pos           (0U)
#define _HRTIM_CNTR_CNTR_Msk           (0xFFFFUL << _HRTIM_CNTR_CNTR_Pos)
#define _HRTIM_CNTR_CNTR               _HRTIM_CNTR_CNTR_Msk
#define _HRTIM_PER_PER_Pos             (0U)
#define _HRTIM_PER_PER_Msk             (0xFFFFUL << _HRTIM_PER_PER_Pos)
#define _HRTIM_PER_PER                 _HRTIM_PER_PER_Msk
#define _HRTIM_REP_REP_Pos             (0U)
#define _HRTIM_REP_REP_Msk             (0xFFUL << _HRTIM_REP_REP_Pos)
#define _HRTIM_REP_REP                 _HRTIM_REP_REP_Msk
#define _HRTIM_CMP1R_CMP1R_Pos         (0U)
#define _HRTIM_CMP1R_CMP1R_Msk         (0xFFFFUL << _HRTIM_CMP1R_CMP1R_Pos)
#define _HRTIM_CMP1R_CMP1R             _HRTIM_CMP1R_CMP1R_Msk
#define _HRTIM_CMP1CR_CMP1CR_Pos       (0U)
#define _HRTIM_CMP1CR_CMP1CR_Msk       (0xFFFFFFFFUL << _HRTIM_CMP1CR_CMP1CR_Pos)
#define _HRTIM_CMP1CR_CMP1CR           _HRTIM_CMP1CR_CMP1CR_Msk
#define _HRTIM_CMP2R_CMP2R_Pos         (0U)
#define _HRTIM_CMP2R_CMP2R_Msk         (0xFFFFUL << _HRTIM_CMP2R_CMP2R_Pos)
#define _HRTIM_CMP2R_CMP2R             _HRTIM_CMP2R_CMP2R_Msk
#define _HRTIM_CMP3R_CMP3R_Pos         (0U)
#define _HRTIM_CMP3R_CMP3R_Msk         (0xFFFFUL << _HRTIM_CMP3R_CMP3R_Pos)
#define _HRTIM_CMP3R_CMP3R             _HRTIM_CMP3R_CMP3R_Msk
#define _HRTIM_CMP4R_CMP4R_Pos         (0U)
#define _HRTIM_CMP4R_CMP4R_Msk         (0xFFFFUL << _HRTIM_CMP4R_CMP4R_Pos)
#define _HRTIM_CMP4R_CMP4R             _HRTIM_CMP4R_CMP4R_Msk
#define _HRTIM_CPT1R_CPT1R_Pos         (0U)
#define _HRTIM_CPT1R_CPT1R_Msk         (0xFFFFUL << _HRTIM_CPT1R_CPT1R_Pos)
#define _HRTIM_CPT1R_CPT1R             _HRTIM_CPT1R_CPT1R_Msk
#define _HRTIM_CPT2R_CPT2R_Pos         (0U)
#define _HRTIM_CPT2R_CPT2R_Msk         (0xFFFFUL << _HRTIM_CPT2R_CPT2R_Pos)
#define _HRTIM_CPT2R_CPT2R             _HRTIM_CPT2R_CPT2R_Msk
#define _HRTIM_DTR_DTR_Pos             (0U)
#define _HRTIM_DTR_DTR_Msk             (0x1FFUL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR                 _HRTIM_DTR_DTR_Msk
#define _HRTIM_DTR_DTR_0               (0x001UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_1               (0x002UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_2               (0x004UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_3               (0x008UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_4               (0x010UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_5               (0x020UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_6               (0x040UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_7               (0x080UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_DTR_8               (0x100UL << _HRTIM_DTR_DTR_Pos)
#define _HRTIM_DTR_SDTR_Pos            (9U)
#define _HRTIM_DTR_SDTR_Msk            (0x1UL << _HRTIM_DTR_SDTR_Pos)
#define _HRTIM_DTR_SDTR                _HRTIM_DTR_SDTR_Msk
#define _HRTIM_DTR_DTPRSC_Pos          (10U)
#define _HRTIM_DTR_DTPRSC_Msk          (0x7UL << _HRTIM_DTR_DTPRSC_Pos)
#define _HRTIM_DTR_DTPRSC              _HRTIM_DTR_DTPRSC_Msk
#define _HRTIM_DTR_DTPRSC_0            (0x1UL << _HRTIM_DTR_DTPRSC_Pos)
#define _HRTIM_DTR_DTPRSC_1            (0x2UL << _HRTIM_DTR_DTPRSC_Pos)
#define _HRTIM_DTR_DTPRSC_2            (0x4UL << _HRTIM_DTR_DTPRSC_Pos)
#define _HRTIM_DTR_DTRSLK_Pos          (14U)
#define _HRTIM_DTR_DTRSLK_Msk          (0x1UL << _HRTIM_DTR_DTRSLK_Pos)
#define _HRTIM_DTR_DTRSLK              _HRTIM_DTR_DTRSLK_Msk
#define _HRTIM_DTR_DTRLK_Pos           (15U)
#define _HRTIM_DTR_DTRLK_Msk           (0x1UL << _HRTIM_DTR_DTRLK_Pos)
#define _HRTIM_DTR_DTRLK               _HRTIM_DTR_DTRLK_Msk
#define _HRTIM_DTR_DTF_Pos             (16U)
#define _HRTIM_DTR_DTF_Msk             (0x1FFUL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF                 _HRTIM_DTR_DTF_Msk
#define _HRTIM_DTR_DTF_0               (0x001UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_1               (0x002UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_2               (0x004UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_3               (0x008UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_4               (0x010UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_5               (0x020UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_6               (0x040UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_7               (0x080UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_DTF_8               (0x100UL << _HRTIM_DTR_DTF_Pos)
#define _HRTIM_DTR_SDTF_Pos            (25U)
#define _HRTIM_DTR_SDTF_Msk            (0x1UL << _HRTIM_DTR_SDTF_Pos)
#define _HRTIM_DTR_SDTF                _HRTIM_DTR_SDTF_Msk
#define _HRTIM_DTR_DTFSLK_Pos          (30U)
#define _HRTIM_DTR_DTFSLK_Msk          (0x1UL << _HRTIM_DTR_DTFSLK_Pos)
#define _HRTIM_DTR_DTFSLK              _HRTIM_DTR_DTFSLK_Msk
#define _HRTIM_DTR_DTFLK_Pos           (31U)
#define _HRTIM_DTR_DTFLK_Msk           (0x1UL << _HRTIM_DTR_DTFLK_Pos)
#define _HRTIM_DTR_DTFLK               _HRTIM_DTR_DTFLK_Msk
#define _HRTIM_SET1R_SST_Pos           (0U)
#define _HRTIM_SET1R_SST_Msk           (0x1UL << _HRTIM_SET1R_SST_Pos)
#define _HRTIM_SET1R_SST               _HRTIM_SET1R_SST_Msk
#define _HRTIM_SET1R_RESYNC_Pos        (1U)
#define _HRTIM_SET1R_RESYNC_Msk        (0x1UL << _HRTIM_SET1R_RESYNC_Pos)
#define _HRTIM_SET1R_RESYNC            _HRTIM_SET1R_RESYNC_Msk
#define _HRTIM_SET1R_PER_Pos           (2U)
#define _HRTIM_SET1R_PER_Msk           (0x1UL << _HRTIM_SET1R_PER_Pos)
#define _HRTIM_SET1R_PER               _HRTIM_SET1R_PER_Msk
#define _HRTIM_SET1R_CMP1_Pos          (3U)
#define _HRTIM_SET1R_CMP1_Msk          (0x1UL << _HRTIM_SET1R_CMP1_Pos)
#define _HRTIM_SET1R_CMP1              _HRTIM_SET1R_CMP1_Msk
#define _HRTIM_SET1R_CMP2_Pos          (4U)
#define _HRTIM_SET1R_CMP2_Msk          (0x1UL << _HRTIM_SET1R_CMP2_Pos)
#define _HRTIM_SET1R_CMP2              _HRTIM_SET1R_CMP2_Msk
#define _HRTIM_SET1R_CMP3_Pos          (5U)
#define _HRTIM_SET1R_CMP3_Msk          (0x1UL << _HRTIM_SET1R_CMP3_Pos)
#define _HRTIM_SET1R_CMP3              _HRTIM_SET1R_CMP3_Msk
#define _HRTIM_SET1R_CMP4_Pos          (6U)
#define _HRTIM_SET1R_CMP4_Msk          (0x1UL << _HRTIM_SET1R_CMP4_Pos)
#define _HRTIM_SET1R_CMP4              _HRTIM_SET1R_CMP4_Msk
#define _HRTIM_SET1R_MSTPER_Pos        (7U)
#define _HRTIM_SET1R_MSTPER_Msk        (0x1UL << _HRTIM_SET1R_MSTPER_Pos)
#define _HRTIM_SET1R_MSTPER            _HRTIM_SET1R_MSTPER_Msk
#define _HRTIM_SET1R_MSTCMP1_Pos       (8U)
#define _HRTIM_SET1R_MSTCMP1_Msk       (0x1UL << _HRTIM_SET1R_MSTCMP1_Pos)
#define _HRTIM_SET1R_MSTCMP1           _HRTIM_SET1R_MSTCMP1_Msk
#define _HRTIM_SET1R_MSTCMP2_Pos       (9U)
#define _HRTIM_SET1R_MSTCMP2_Msk       (0x1UL << _HRTIM_SET1R_MSTCMP2_Pos)
#define _HRTIM_SET1R_MSTCMP2           _HRTIM_SET1R_MSTCMP2_Msk
#define _HRTIM_SET1R_MSTCMP3_Pos       (10U)
#define _HRTIM_SET1R_MSTCMP3_Msk       (0x1UL << _HRTIM_SET1R_MSTCMP3_Pos)
#define _HRTIM_SET1R_MSTCMP3           _HRTIM_SET1R_MSTCMP3_Msk
#define _HRTIM_SET1R_MSTCMP4_Pos       (11U)
#define _HRTIM_SET1R_MSTCMP4_Msk       (0x1UL << _HRTIM_SET1R_MSTCMP4_Pos)
#define _HRTIM_SET1R_MSTCMP4           _HRTIM_SET1R_MSTCMP4_Msk
#define _HRTIM_SET1R_TIMEVNT1_Pos      (12U)
#define _HRTIM_SET1R_TIMEVNT1_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT1_Pos)
#define _HRTIM_SET1R_TIMEVNT1          _HRTIM_SET1R_TIMEVNT1_Msk
#define _HRTIM_SET1R_TIMEVNT2_Pos      (13U)
#define _HRTIM_SET1R_TIMEVNT2_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT2_Pos)
#define _HRTIM_SET1R_TIMEVNT2          _HRTIM_SET1R_TIMEVNT2_Msk
#define _HRTIM_SET1R_TIMEVNT3_Pos      (14U)
#define _HRTIM_SET1R_TIMEVNT3_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT3_Pos)
#define _HRTIM_SET1R_TIMEVNT3          _HRTIM_SET1R_TIMEVNT3_Msk
#define _HRTIM_SET1R_TIMEVNT4_Pos      (15U)
#define _HRTIM_SET1R_TIMEVNT4_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT4_Pos)
#define _HRTIM_SET1R_TIMEVNT4          _HRTIM_SET1R_TIMEVNT4_Msk
#define _HRTIM_SET1R_TIMEVNT5_Pos      (16U)
#define _HRTIM_SET1R_TIMEVNT5_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT5_Pos)
#define _HRTIM_SET1R_TIMEVNT5          _HRTIM_SET1R_TIMEVNT5_Msk
#define _HRTIM_SET1R_TIMEVNT6_Pos      (17U)
#define _HRTIM_SET1R_TIMEVNT6_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT6_Pos)
#define _HRTIM_SET1R_TIMEVNT6          _HRTIM_SET1R_TIMEVNT6_Msk
#define _HRTIM_SET1R_TIMEVNT7_Pos      (18U)
#define _HRTIM_SET1R_TIMEVNT7_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT7_Pos)
#define _HRTIM_SET1R_TIMEVNT7          _HRTIM_SET1R_TIMEVNT7_Msk
#define _HRTIM_SET1R_TIMEVNT8_Pos      (19U)
#define _HRTIM_SET1R_TIMEVNT8_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT8_Pos)
#define _HRTIM_SET1R_TIMEVNT8          _HRTIM_SET1R_TIMEVNT8_Msk
#define _HRTIM_SET1R_TIMEVNT9_Pos      (20U)
#define _HRTIM_SET1R_TIMEVNT9_Msk      (0x1UL << _HRTIM_SET1R_TIMEVNT9_Pos)
#define _HRTIM_SET1R_TIMEVNT9          _HRTIM_SET1R_TIMEVNT9_Msk
#define _HRTIM_SET1R_EXTVNT1_Pos       (21U)
#define _HRTIM_SET1R_EXTVNT1_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT1_Pos)
#define _HRTIM_SET1R_EXTVNT1           _HRTIM_SET1R_EXTVNT1_Msk
#define _HRTIM_SET1R_EXTVNT2_Pos       (22U)
#define _HRTIM_SET1R_EXTVNT2_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT2_Pos)
#define _HRTIM_SET1R_EXTVNT2           _HRTIM_SET1R_EXTVNT2_Msk
#define _HRTIM_SET1R_EXTVNT3_Pos       (23U)
#define _HRTIM_SET1R_EXTVNT3_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT3_Pos)
#define _HRTIM_SET1R_EXTVNT3           _HRTIM_SET1R_EXTVNT3_Msk
#define _HRTIM_SET1R_EXTVNT4_Pos       (24U)
#define _HRTIM_SET1R_EXTVNT4_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT4_Pos)
#define _HRTIM_SET1R_EXTVNT4           _HRTIM_SET1R_EXTVNT4_Msk
#define _HRTIM_SET1R_EXTVNT5_Pos       (25U)
#define _HRTIM_SET1R_EXTVNT5_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT5_Pos)
#define _HRTIM_SET1R_EXTVNT5           _HRTIM_SET1R_EXTVNT5_Msk
#define _HRTIM_SET1R_EXTVNT6_Pos       (26U)
#define _HRTIM_SET1R_EXTVNT6_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT6_Pos)
#define _HRTIM_SET1R_EXTVNT6           _HRTIM_SET1R_EXTVNT6_Msk
#define _HRTIM_SET1R_EXTVNT7_Pos       (27U)
#define _HRTIM_SET1R_EXTVNT7_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT7_Pos)
#define _HRTIM_SET1R_EXTVNT7           _HRTIM_SET1R_EXTVNT7_Msk
#define _HRTIM_SET1R_EXTVNT8_Pos       (28U)
#define _HRTIM_SET1R_EXTVNT8_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT8_Pos)
#define _HRTIM_SET1R_EXTVNT8           _HRTIM_SET1R_EXTVNT8_Msk
#define _HRTIM_SET1R_EXTVNT9_Pos       (29U)
#define _HRTIM_SET1R_EXTVNT9_Msk       (0x1UL << _HRTIM_SET1R_EXTVNT9_Pos)
#define _HRTIM_SET1R_EXTVNT9           _HRTIM_SET1R_EXTVNT9_Msk
#define _HRTIM_SET1R_EXTVNT10_Pos      (30U)
#define _HRTIM_SET1R_EXTVNT10_Msk      (0x1UL << _HRTIM_SET1R_EXTVNT10_Pos)
#define _HRTIM_SET1R_EXTVNT10          _HRTIM_SET1R_EXTVNT10_Msk
#define _HRTIM_SET1R_UPDATE_Pos        (31U)
#define _HRTIM_SET1R_UPDATE_Msk        (0x1UL << _HRTIM_SET1R_UPDATE_Pos)
#define _HRTIM_SET1R_UPDATE            _HRTIM_SET1R_UPDATE_Msk
#define _HRTIM_RST1R_SRT_Pos           (0U)
#define _HRTIM_RST1R_SRT_Msk           (0x1UL << _HRTIM_RST1R_SRT_Pos)
#define _HRTIM_RST1R_SRT               _HRTIM_RST1R_SRT_Msk
#define _HRTIM_RST1R_RESYNC_Pos        (1U)
#define _HRTIM_RST1R_RESYNC_Msk        (0x1UL << _HRTIM_RST1R_RESYNC_Pos)
#define _HRTIM_RST1R_RESYNC            _HRTIM_RST1R_RESYNC_Msk
#define _HRTIM_RST1R_PER_Pos           (2U)
#define _HRTIM_RST1R_PER_Msk           (0x1UL << _HRTIM_RST1R_PER_Pos)
#define _HRTIM_RST1R_PER               _HRTIM_RST1R_PER_Msk
#define _HRTIM_RST1R_CMP1_Pos          (3U)
#define _HRTIM_RST1R_CMP1_Msk          (0x1UL << _HRTIM_RST1R_CMP1_Pos)
#define _HRTIM_RST1R_CMP1              _HRTIM_RST1R_CMP1_Msk
#define _HRTIM_RST1R_CMP2_Pos          (4U)
#define _HRTIM_RST1R_CMP2_Msk          (0x1UL << _HRTIM_RST1R_CMP2_Pos)
#define _HRTIM_RST1R_CMP2              _HRTIM_RST1R_CMP2_Msk
#define _HRTIM_RST1R_CMP3_Pos          (5U)
#define _HRTIM_RST1R_CMP3_Msk          (0x1UL << _HRTIM_RST1R_CMP3_Pos)
#define _HRTIM_RST1R_CMP3              _HRTIM_RST1R_CMP3_Msk
#define _HRTIM_RST1R_CMP4_Pos          (6U)
#define _HRTIM_RST1R_CMP4_Msk          (0x1UL << _HRTIM_RST1R_CMP4_Pos)
#define _HRTIM_RST1R_CMP4              _HRTIM_RST1R_CMP4_Msk
#define _HRTIM_RST1R_MSTPER_Pos        (7U)
#define _HRTIM_RST1R_MSTPER_Msk        (0x1UL << _HRTIM_RST1R_MSTPER_Pos)
#define _HRTIM_RST1R_MSTPER            _HRTIM_RST1R_MSTPER_Msk
#define _HRTIM_RST1R_MSTCMP1_Pos       (8U)
#define _HRTIM_RST1R_MSTCMP1_Msk       (0x1UL << _HRTIM_RST1R_MSTCMP1_Pos)
#define _HRTIM_RST1R_MSTCMP1           _HRTIM_RST1R_MSTCMP1_Msk
#define _HRTIM_RST1R_MSTCMP2_Pos       (9U)
#define _HRTIM_RST1R_MSTCMP2_Msk       (0x1UL << _HRTIM_RST1R_MSTCMP2_Pos)
#define _HRTIM_RST1R_MSTCMP2           _HRTIM_RST1R_MSTCMP2_Msk
#define _HRTIM_RST1R_MSTCMP3_Pos       (10U)
#define _HRTIM_RST1R_MSTCMP3_Msk       (0x1UL << _HRTIM_RST1R_MSTCMP3_Pos)
#define _HRTIM_RST1R_MSTCMP3           _HRTIM_RST1R_MSTCMP3_Msk
#define _HRTIM_RST1R_MSTCMP4_Pos       (11U)
#define _HRTIM_RST1R_MSTCMP4_Msk       (0x1UL << _HRTIM_RST1R_MSTCMP4_Pos)
#define _HRTIM_RST1R_MSTCMP4           _HRTIM_RST1R_MSTCMP4_Msk
#define _HRTIM_RST1R_TIMEVNT1_Pos      (12U)
#define _HRTIM_RST1R_TIMEVNT1_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT1_Pos)
#define _HRTIM_RST1R_TIMEVNT1          _HRTIM_RST1R_TIMEVNT1_Msk
#define _HRTIM_RST1R_TIMEVNT2_Pos      (13U)
#define _HRTIM_RST1R_TIMEVNT2_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT2_Pos)
#define _HRTIM_RST1R_TIMEVNT2          _HRTIM_RST1R_TIMEVNT2_Msk
#define _HRTIM_RST1R_TIMEVNT3_Pos      (14U)
#define _HRTIM_RST1R_TIMEVNT3_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT3_Pos)
#define _HRTIM_RST1R_TIMEVNT3          _HRTIM_RST1R_TIMEVNT3_Msk
#define _HRTIM_RST1R_TIMEVNT4_Pos      (15U)
#define _HRTIM_RST1R_TIMEVNT4_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT4_Pos)
#define _HRTIM_RST1R_TIMEVNT4          _HRTIM_RST1R_TIMEVNT4_Msk
#define _HRTIM_RST1R_TIMEVNT5_Pos      (16U)
#define _HRTIM_RST1R_TIMEVNT5_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT5_Pos)
#define _HRTIM_RST1R_TIMEVNT5          _HRTIM_RST1R_TIMEVNT5_Msk
#define _HRTIM_RST1R_TIMEVNT6_Pos      (17U)
#define _HRTIM_RST1R_TIMEVNT6_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT6_Pos)
#define _HRTIM_RST1R_TIMEVNT6          _HRTIM_RST1R_TIMEVNT6_Msk
#define _HRTIM_RST1R_TIMEVNT7_Pos      (18U)
#define _HRTIM_RST1R_TIMEVNT7_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT7_Pos)
#define _HRTIM_RST1R_TIMEVNT7          _HRTIM_RST1R_TIMEVNT7_Msk
#define _HRTIM_RST1R_TIMEVNT8_Pos      (19U)
#define _HRTIM_RST1R_TIMEVNT8_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT8_Pos)
#define _HRTIM_RST1R_TIMEVNT8          _HRTIM_RST1R_TIMEVNT8_Msk
#define _HRTIM_RST1R_TIMEVNT9_Pos      (20U)
#define _HRTIM_RST1R_TIMEVNT9_Msk      (0x1UL << _HRTIM_RST1R_TIMEVNT9_Pos)
#define _HRTIM_RST1R_TIMEVNT9          _HRTIM_RST1R_TIMEVNT9_Msk
#define _HRTIM_RST1R_EXTVNT1_Pos       (21U)
#define _HRTIM_RST1R_EXTVNT1_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT1_Pos)
#define _HRTIM_RST1R_EXTVNT1           _HRTIM_RST1R_EXTVNT1_Msk
#define _HRTIM_RST1R_EXTVNT2_Pos       (22U)
#define _HRTIM_RST1R_EXTVNT2_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT2_Pos)
#define _HRTIM_RST1R_EXTVNT2           _HRTIM_RST1R_EXTVNT2_Msk
#define _HRTIM_RST1R_EXTVNT3_Pos       (23U)
#define _HRTIM_RST1R_EXTVNT3_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT3_Pos)
#define _HRTIM_RST1R_EXTVNT3           _HRTIM_RST1R_EXTVNT3_Msk
#define _HRTIM_RST1R_EXTVNT4_Pos       (24U)
#define _HRTIM_RST1R_EXTVNT4_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT4_Pos)
#define _HRTIM_RST1R_EXTVNT4           _HRTIM_RST1R_EXTVNT4_Msk
#define _HRTIM_RST1R_EXTVNT5_Pos       (25U)
#define _HRTIM_RST1R_EXTVNT5_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT5_Pos)
#define _HRTIM_RST1R_EXTVNT5           _HRTIM_RST1R_EXTVNT5_Msk
#define _HRTIM_RST1R_EXTVNT6_Pos       (26U)
#define _HRTIM_RST1R_EXTVNT6_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT6_Pos)
#define _HRTIM_RST1R_EXTVNT6           _HRTIM_RST1R_EXTVNT6_Msk
#define _HRTIM_RST1R_EXTVNT7_Pos       (27U)
#define _HRTIM_RST1R_EXTVNT7_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT7_Pos)
#define _HRTIM_RST1R_EXTVNT7           _HRTIM_RST1R_EXTVNT7_Msk
#define _HRTIM_RST1R_EXTVNT8_Pos       (28U)
#define _HRTIM_RST1R_EXTVNT8_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT8_Pos)
#define _HRTIM_RST1R_EXTVNT8           _HRTIM_RST1R_EXTVNT8_Msk
#define _HRTIM_RST1R_EXTVNT9_Pos       (29U)
#define _HRTIM_RST1R_EXTVNT9_Msk       (0x1UL << _HRTIM_RST1R_EXTVNT9_Pos)
#define _HRTIM_RST1R_EXTVNT9           _HRTIM_RST1R_EXTVNT9_Msk
#define _HRTIM_RST1R_EXTVNT10_Pos      (30U)
#define _HRTIM_RST1R_EXTVNT10_Msk      (0x1UL << _HRTIM_RST1R_EXTVNT10_Pos)
#define _HRTIM_RST1R_EXTVNT10          _HRTIM_RST1R_EXTVNT10_Msk
#define _HRTIM_RST1R_UPDATE_Pos        (31U)
#define _HRTIM_RST1R_UPDATE_Msk        (0x1UL << _HRTIM_RST1R_UPDATE_Pos)
#define _HRTIM_RST1R_UPDATE            _HRTIM_RST1R_UPDATE_Msk
#define _HRTIM_SET2R_SST_Pos           (0U)
#define _HRTIM_SET2R_SST_Msk           (0x1UL << _HRTIM_SET2R_SST_Pos)
#define _HRTIM_SET2R_SST               _HRTIM_SET2R_SST_Msk
#define _HRTIM_SET2R_RESYNC_Pos        (1U)
#define _HRTIM_SET2R_RESYNC_Msk        (0x1UL << _HRTIM_SET2R_RESYNC_Pos)
#define _HRTIM_SET2R_RESYNC            _HRTIM_SET2R_RESYNC_Msk
#define _HRTIM_SET2R_PER_Pos           (2U)
#define _HRTIM_SET2R_PER_Msk           (0x1UL << _HRTIM_SET2R_PER_Pos)
#define _HRTIM_SET2R_PER               _HRTIM_SET2R_PER_Msk
#define _HRTIM_SET2R_CMP1_Pos          (3U)
#define _HRTIM_SET2R_CMP1_Msk          (0x1UL << _HRTIM_SET2R_CMP1_Pos)
#define _HRTIM_SET2R_CMP1              _HRTIM_SET2R_CMP1_Msk
#define _HRTIM_SET2R_CMP2_Pos          (4U)
#define _HRTIM_SET2R_CMP2_Msk          (0x1UL << _HRTIM_SET2R_CMP2_Pos)
#define _HRTIM_SET2R_CMP2              _HRTIM_SET2R_CMP2_Msk
#define _HRTIM_SET2R_CMP3_Pos          (5U)
#define _HRTIM_SET2R_CMP3_Msk          (0x1UL << _HRTIM_SET2R_CMP3_Pos)
#define _HRTIM_SET2R_CMP3              _HRTIM_SET2R_CMP3_Msk
#define _HRTIM_SET2R_CMP4_Pos          (6U)
#define _HRTIM_SET2R_CMP4_Msk          (0x1UL << _HRTIM_SET2R_CMP4_Pos)
#define _HRTIM_SET2R_CMP4              _HRTIM_SET2R_CMP4_Msk
#define _HRTIM_SET2R_MSTPER_Pos        (7U)
#define _HRTIM_SET2R_MSTPER_Msk        (0x1UL << _HRTIM_SET2R_MSTPER_Pos)
#define _HRTIM_SET2R_MSTPER            _HRTIM_SET2R_MSTPER_Msk
#define _HRTIM_SET2R_MSTCMP1_Pos       (8U)
#define _HRTIM_SET2R_MSTCMP1_Msk       (0x1UL << _HRTIM_SET2R_MSTCMP1_Pos)
#define _HRTIM_SET2R_MSTCMP1           _HRTIM_SET2R_MSTCMP1_Msk
#define _HRTIM_SET2R_MSTCMP2_Pos       (9U)
#define _HRTIM_SET2R_MSTCMP2_Msk       (0x1UL << _HRTIM_SET2R_MSTCMP2_Pos)
#define _HRTIM_SET2R_MSTCMP2           _HRTIM_SET2R_MSTCMP2_Msk
#define _HRTIM_SET2R_MSTCMP3_Pos       (10U)
#define _HRTIM_SET2R_MSTCMP3_Msk       (0x1UL << _HRTIM_SET2R_MSTCMP3_Pos)
#define _HRTIM_SET2R_MSTCMP3           _HRTIM_SET2R_MSTCMP3_Msk
#define _HRTIM_SET2R_MSTCMP4_Pos       (11U)
#define _HRTIM_SET2R_MSTCMP4_Msk       (0x1UL << _HRTIM_SET2R_MSTCMP4_Pos)
#define _HRTIM_SET2R_MSTCMP4           _HRTIM_SET2R_MSTCMP4_Msk
#define _HRTIM_SET2R_TIMEVNT1_Pos      (12U)
#define _HRTIM_SET2R_TIMEVNT1_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT1_Pos)
#define _HRTIM_SET2R_TIMEVNT1          _HRTIM_SET2R_TIMEVNT1_Msk
#define _HRTIM_SET2R_TIMEVNT2_Pos      (13U)
#define _HRTIM_SET2R_TIMEVNT2_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT2_Pos)
#define _HRTIM_SET2R_TIMEVNT2          _HRTIM_SET2R_TIMEVNT2_Msk
#define _HRTIM_SET2R_TIMEVNT3_Pos      (14U)
#define _HRTIM_SET2R_TIMEVNT3_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT3_Pos)
#define _HRTIM_SET2R_TIMEVNT3          _HRTIM_SET2R_TIMEVNT3_Msk
#define _HRTIM_SET2R_TIMEVNT4_Pos      (15U)
#define _HRTIM_SET2R_TIMEVNT4_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT4_Pos)
#define _HRTIM_SET2R_TIMEVNT4          _HRTIM_SET2R_TIMEVNT4_Msk
#define _HRTIM_SET2R_TIMEVNT5_Pos      (16U)
#define _HRTIM_SET2R_TIMEVNT5_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT5_Pos)
#define _HRTIM_SET2R_TIMEVNT5          _HRTIM_SET2R_TIMEVNT5_Msk
#define _HRTIM_SET2R_TIMEVNT6_Pos      (17U)
#define _HRTIM_SET2R_TIMEVNT6_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT6_Pos)
#define _HRTIM_SET2R_TIMEVNT6          _HRTIM_SET2R_TIMEVNT6_Msk
#define _HRTIM_SET2R_TIMEVNT7_Pos      (18U)
#define _HRTIM_SET2R_TIMEVNT7_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT7_Pos)
#define _HRTIM_SET2R_TIMEVNT7          _HRTIM_SET2R_TIMEVNT7_Msk
#define _HRTIM_SET2R_TIMEVNT8_Pos      (19U)
#define _HRTIM_SET2R_TIMEVNT8_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT8_Pos)
#define _HRTIM_SET2R_TIMEVNT8          _HRTIM_SET2R_TIMEVNT8_Msk
#define _HRTIM_SET2R_TIMEVNT9_Pos      (20U)
#define _HRTIM_SET2R_TIMEVNT9_Msk      (0x1UL << _HRTIM_SET2R_TIMEVNT9_Pos)
#define _HRTIM_SET2R_TIMEVNT9          _HRTIM_SET2R_TIMEVNT9_Msk
#define _HRTIM_SET2R_EXTVNT1_Pos       (21U)
#define _HRTIM_SET2R_EXTVNT1_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT1_Pos)
#define _HRTIM_SET2R_EXTVNT1           _HRTIM_SET2R_EXTVNT1_Msk
#define _HRTIM_SET2R_EXTVNT2_Pos       (22U)
#define _HRTIM_SET2R_EXTVNT2_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT2_Pos)
#define _HRTIM_SET2R_EXTVNT2           _HRTIM_SET2R_EXTVNT2_Msk
#define _HRTIM_SET2R_EXTVNT3_Pos       (23U)
#define _HRTIM_SET2R_EXTVNT3_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT3_Pos)
#define _HRTIM_SET2R_EXTVNT3           _HRTIM_SET2R_EXTVNT3_Msk
#define _HRTIM_SET2R_EXTVNT4_Pos       (24U)
#define _HRTIM_SET2R_EXTVNT4_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT4_Pos)
#define _HRTIM_SET2R_EXTVNT4           _HRTIM_SET2R_EXTVNT4_Msk
#define _HRTIM_SET2R_EXTVNT5_Pos       (25U)
#define _HRTIM_SET2R_EXTVNT5_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT5_Pos)
#define _HRTIM_SET2R_EXTVNT5           _HRTIM_SET2R_EXTVNT5_Msk
#define _HRTIM_SET2R_EXTVNT6_Pos       (26U)
#define _HRTIM_SET2R_EXTVNT6_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT6_Pos)
#define _HRTIM_SET2R_EXTVNT6           _HRTIM_SET2R_EXTVNT6_Msk
#define _HRTIM_SET2R_EXTVNT7_Pos       (27U)
#define _HRTIM_SET2R_EXTVNT7_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT7_Pos)
#define _HRTIM_SET2R_EXTVNT7           _HRTIM_SET2R_EXTVNT7_Msk
#define _HRTIM_SET2R_EXTVNT8_Pos       (28U)
#define _HRTIM_SET2R_EXTVNT8_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT8_Pos)
#define _HRTIM_SET2R_EXTVNT8           _HRTIM_SET2R_EXTVNT8_Msk
#define _HRTIM_SET2R_EXTVNT9_Pos       (29U)
#define _HRTIM_SET2R_EXTVNT9_Msk       (0x1UL << _HRTIM_SET2R_EXTVNT9_Pos)
#define _HRTIM_SET2R_EXTVNT9           _HRTIM_SET2R_EXTVNT9_Msk
#define _HRTIM_SET2R_EXTVNT10_Pos      (30U)
#define _HRTIM_SET2R_EXTVNT10_Msk      (0x1UL << _HRTIM_SET2R_EXTVNT10_Pos)
#define _HRTIM_SET2R_EXTVNT10          _HRTIM_SET2R_EXTVNT10_Msk
#define _HRTIM_SET2R_UPDATE_Pos        (31U)
#define _HRTIM_SET2R_UPDATE_Msk        (0x1UL << _HRTIM_SET2R_UPDATE_Pos)
#define _HRTIM_SET2R_UPDATE            _HRTIM_SET2R_UPDATE_Msk
#define _HRTIM_RST2R_SRT_Pos           (0U)
#define _HRTIM_RST2R_SRT_Msk           (0x1UL << _HRTIM_RST2R_SRT_Pos)
#define _HRTIM_RST2R_SRT               _HRTIM_RST2R_SRT_Msk
#define _HRTIM_RST2R_RESYNC_Pos        (1U)
#define _HRTIM_RST2R_RESYNC_Msk        (0x1UL << _HRTIM_RST2R_RESYNC_Pos)
#define _HRTIM_RST2R_RESYNC            _HRTIM_RST2R_RESYNC_Msk
#define _HRTIM_RST2R_PER_Pos           (2U)
#define _HRTIM_RST2R_PER_Msk           (0x1UL << _HRTIM_RST2R_PER_Pos)
#define _HRTIM_RST2R_PER               _HRTIM_RST2R_PER_Msk
#define _HRTIM_RST2R_CMP1_Pos          (3U)
#define _HRTIM_RST2R_CMP1_Msk          (0x1UL << _HRTIM_RST2R_CMP1_Pos)
#define _HRTIM_RST2R_CMP1              _HRTIM_RST2R_CMP1_Msk
#define _HRTIM_RST2R_CMP2_Pos          (4U)
#define _HRTIM_RST2R_CMP2_Msk          (0x1UL << _HRTIM_RST2R_CMP2_Pos)
#define _HRTIM_RST2R_CMP2              _HRTIM_RST2R_CMP2_Msk
#define _HRTIM_RST2R_CMP3_Pos          (5U)
#define _HRTIM_RST2R_CMP3_Msk          (0x1UL << _HRTIM_RST2R_CMP3_Pos)
#define _HRTIM_RST2R_CMP3              _HRTIM_RST2R_CMP3_Msk
#define _HRTIM_RST2R_CMP4_Pos          (6U)
#define _HRTIM_RST2R_CMP4_Msk          (0x1UL << _HRTIM_RST2R_CMP4_Pos)
#define _HRTIM_RST2R_CMP4              _HRTIM_RST2R_CMP4_Msk
#define _HRTIM_RST2R_MSTPER_Pos        (7U)
#define _HRTIM_RST2R_MSTPER_Msk        (0x1UL << _HRTIM_RST2R_MSTPER_Pos)
#define _HRTIM_RST2R_MSTPER            _HRTIM_RST2R_MSTPER_Msk
#define _HRTIM_RST2R_MSTCMP1_Pos       (8U)
#define _HRTIM_RST2R_MSTCMP1_Msk       (0x1UL << _HRTIM_RST2R_MSTCMP1_Pos)
#define _HRTIM_RST2R_MSTCMP1           _HRTIM_RST2R_MSTCMP1_Msk
#define _HRTIM_RST2R_MSTCMP2_Pos       (9U)
#define _HRTIM_RST2R_MSTCMP2_Msk       (0x1UL << _HRTIM_RST2R_MSTCMP2_Pos)
#define _HRTIM_RST2R_MSTCMP2           _HRTIM_RST2R_MSTCMP2_Msk
#define _HRTIM_RST2R_MSTCMP3_Pos       (10U)
#define _HRTIM_RST2R_MSTCMP3_Msk       (0x1UL << _HRTIM_RST2R_MSTCMP3_Pos)
#define _HRTIM_RST2R_MSTCMP3           _HRTIM_RST2R_MSTCMP3_Msk
#define _HRTIM_RST2R_MSTCMP4_Pos       (11U)
#define _HRTIM_RST2R_MSTCMP4_Msk       (0x1UL << _HRTIM_RST2R_MSTCMP4_Pos)
#define _HRTIM_RST2R_MSTCMP4           _HRTIM_RST2R_MSTCMP4_Msk
#define _HRTIM_RST2R_TIMEVNT1_Pos      (12U)
#define _HRTIM_RST2R_TIMEVNT1_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT1_Pos)
#define _HRTIM_RST2R_TIMEVNT1          _HRTIM_RST2R_TIMEVNT1_Msk
#define _HRTIM_RST2R_TIMEVNT2_Pos      (13U)
#define _HRTIM_RST2R_TIMEVNT2_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT2_Pos)
#define _HRTIM_RST2R_TIMEVNT2          _HRTIM_RST2R_TIMEVNT2_Msk
#define _HRTIM_RST2R_TIMEVNT3_Pos      (14U)
#define _HRTIM_RST2R_TIMEVNT3_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT3_Pos)
#define _HRTIM_RST2R_TIMEVNT3          _HRTIM_RST2R_TIMEVNT3_Msk
#define _HRTIM_RST2R_TIMEVNT4_Pos      (15U)
#define _HRTIM_RST2R_TIMEVNT4_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT4_Pos)
#define _HRTIM_RST2R_TIMEVNT4          _HRTIM_RST2R_TIMEVNT4_Msk
#define _HRTIM_RST2R_TIMEVNT5_Pos      (16U)
#define _HRTIM_RST2R_TIMEVNT5_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT5_Pos)
#define _HRTIM_RST2R_TIMEVNT5          _HRTIM_RST2R_TIMEVNT5_Msk
#define _HRTIM_RST2R_TIMEVNT6_Pos      (17U)
#define _HRTIM_RST2R_TIMEVNT6_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT6_Pos)
#define _HRTIM_RST2R_TIMEVNT6          _HRTIM_RST2R_TIMEVNT6_Msk
#define _HRTIM_RST2R_TIMEVNT7_Pos      (18U)
#define _HRTIM_RST2R_TIMEVNT7_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT7_Pos)
#define _HRTIM_RST2R_TIMEVNT7          _HRTIM_RST2R_TIMEVNT7_Msk
#define _HRTIM_RST2R_TIMEVNT8_Pos      (19U)
#define _HRTIM_RST2R_TIMEVNT8_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT8_Pos)
#define _HRTIM_RST2R_TIMEVNT8          _HRTIM_RST2R_TIMEVNT8_Msk
#define _HRTIM_RST2R_TIMEVNT9_Pos      (20U)
#define _HRTIM_RST2R_TIMEVNT9_Msk      (0x1UL << _HRTIM_RST2R_TIMEVNT9_Pos)
#define _HRTIM_RST2R_TIMEVNT9          _HRTIM_RST2R_TIMEVNT9_Msk
#define _HRTIM_RST2R_EXTVNT1_Pos       (21U)
#define _HRTIM_RST2R_EXTVNT1_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT1_Pos)
#define _HRTIM_RST2R_EXTVNT1           _HRTIM_RST2R_EXTVNT1_Msk
#define _HRTIM_RST2R_EXTVNT2_Pos       (22U)
#define _HRTIM_RST2R_EXTVNT2_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT2_Pos)
#define _HRTIM_RST2R_EXTVNT2           _HRTIM_RST2R_EXTVNT2_Msk
#define _HRTIM_RST2R_EXTVNT3_Pos       (23U)
#define _HRTIM_RST2R_EXTVNT3_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT3_Pos)
#define _HRTIM_RST2R_EXTVNT3           _HRTIM_RST2R_EXTVNT3_Msk
#define _HRTIM_RST2R_EXTVNT4_Pos       (24U)
#define _HRTIM_RST2R_EXTVNT4_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT4_Pos)
#define _HRTIM_RST2R_EXTVNT4           _HRTIM_RST2R_EXTVNT4_Msk
#define _HRTIM_RST2R_EXTVNT5_Pos       (25U)
#define _HRTIM_RST2R_EXTVNT5_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT5_Pos)
#define _HRTIM_RST2R_EXTVNT5           _HRTIM_RST2R_EXTVNT5_Msk
#define _HRTIM_RST2R_EXTVNT6_Pos       (26U)
#define _HRTIM_RST2R_EXTVNT6_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT6_Pos)
#define _HRTIM_RST2R_EXTVNT6           _HRTIM_RST2R_EXTVNT6_Msk
#define _HRTIM_RST2R_EXTVNT7_Pos       (27U)
#define _HRTIM_RST2R_EXTVNT7_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT7_Pos)
#define _HRTIM_RST2R_EXTVNT7           _HRTIM_RST2R_EXTVNT7_Msk
#define _HRTIM_RST2R_EXTVNT8_Pos       (28U)
#define _HRTIM_RST2R_EXTVNT8_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT8_Pos)
#define _HRTIM_RST2R_EXTVNT8           _HRTIM_RST2R_EXTVNT8_Msk
#define _HRTIM_RST2R_EXTVNT9_Pos       (29U)
#define _HRTIM_RST2R_EXTVNT9_Msk       (0x1UL << _HRTIM_RST2R_EXTVNT9_Pos)
#define _HRTIM_RST2R_EXTVNT9           _HRTIM_RST2R_EXTVNT9_Msk
#define _HRTIM_RST2R_EXTVNT10_Pos      (30U)
#define _HRTIM_RST2R_EXTVNT10_Msk      (0x1UL << _HRTIM_RST2R_EXTVNT10_Pos)
#define _HRTIM_RST2R_EXTVNT10          _HRTIM_RST2R_EXTVNT10_Msk
#define _HRTIM_RST2R_UPDATE_Pos        (31U)
#define _HRTIM_RST2R_UPDATE_Msk        (0x1UL << _HRTIM_RST2R_UPDATE_Pos)
#define _HRTIM_RST2R_UPDATE            _HRTIM_RST2R_UPDATE_Msk
#define _HRTIM_EEFR1_EE1LTCH_Pos       (0U)
#define _HRTIM_EEFR1_EE1LTCH_Msk       (0x1UL << _HRTIM_EEFR1_EE1LTCH_Pos)
#define _HRTIM_EEFR1_EE1LTCH           _HRTIM_EEFR1_EE1LTCH_Msk
#define _HRTIM_EEFR1_EE1FLTR_Pos       (1U)
#define _HRTIM_EEFR1_EE1FLTR_Msk       (0xFUL << _HRTIM_EEFR1_EE1FLTR_Pos)
#define _HRTIM_EEFR1_EE1FLTR           _HRTIM_EEFR1_EE1FLTR_Msk
#define _HRTIM_EEFR1_EE1FLTR_0         (0x1UL << _HRTIM_EEFR1_EE1FLTR_Pos)
#define _HRTIM_EEFR1_EE1FLTR_1         (0x2UL << _HRTIM_EEFR1_EE1FLTR_Pos)
#define _HRTIM_EEFR1_EE1FLTR_2         (0x4UL << _HRTIM_EEFR1_EE1FLTR_Pos)
#define _HRTIM_EEFR1_EE1FLTR_3         (0x8UL << _HRTIM_EEFR1_EE1FLTR_Pos)
#define _HRTIM_EEFR1_EE2LTCH_Pos       (6U)
#define _HRTIM_EEFR1_EE2LTCH_Msk       (0x1UL << _HRTIM_EEFR1_EE2LTCH_Pos)
#define _HRTIM_EEFR1_EE2LTCH           _HRTIM_EEFR1_EE2LTCH_Msk
#define _HRTIM_EEFR1_EE2FLTR_Pos       (7U)
#define _HRTIM_EEFR1_EE2FLTR_Msk       (0xFUL << _HRTIM_EEFR1_EE2FLTR_Pos)
#define _HRTIM_EEFR1_EE2FLTR           _HRTIM_EEFR1_EE2FLTR_Msk
#define _HRTIM_EEFR1_EE2FLTR_0         (0x1UL << _HRTIM_EEFR1_EE2FLTR_Pos)
#define _HRTIM_EEFR1_EE2FLTR_1         (0x2UL << _HRTIM_EEFR1_EE2FLTR_Pos)
#define _HRTIM_EEFR1_EE2FLTR_2         (0x4UL << _HRTIM_EEFR1_EE2FLTR_Pos)
#define _HRTIM_EEFR1_EE2FLTR_3         (0x8UL << _HRTIM_EEFR1_EE2FLTR_Pos)
#define _HRTIM_EEFR1_EE3LTCH_Pos       (12U)
#define _HRTIM_EEFR1_EE3LTCH_Msk       (0x1UL << _HRTIM_EEFR1_EE3LTCH_Pos)
#define _HRTIM_EEFR1_EE3LTCH           _HRTIM_EEFR1_EE3LTCH_Msk
#define _HRTIM_EEFR1_EE3FLTR_Pos       (13U)
#define _HRTIM_EEFR1_EE3FLTR_Msk       (0xFUL << _HRTIM_EEFR1_EE3FLTR_Pos)
#define _HRTIM_EEFR1_EE3FLTR           _HRTIM_EEFR1_EE3FLTR_Msk
#define _HRTIM_EEFR1_EE3FLTR_0         (0x1UL << _HRTIM_EEFR1_EE3FLTR_Pos)
#define _HRTIM_EEFR1_EE3FLTR_1         (0x2UL << _HRTIM_EEFR1_EE3FLTR_Pos)
#define _HRTIM_EEFR1_EE3FLTR_2         (0x4UL << _HRTIM_EEFR1_EE3FLTR_Pos)
#define _HRTIM_EEFR1_EE3FLTR_3         (0x8UL << _HRTIM_EEFR1_EE3FLTR_Pos)
#define _HRTIM_EEFR1_EE4LTCH_Pos       (18U)
#define _HRTIM_EEFR1_EE4LTCH_Msk       (0x1UL << _HRTIM_EEFR1_EE4LTCH_Pos)
#define _HRTIM_EEFR1_EE4LTCH           _HRTIM_EEFR1_EE4LTCH_Msk
#define _HRTIM_EEFR1_EE4FLTR_Pos       (19U)
#define _HRTIM_EEFR1_EE4FLTR_Msk       (0xFUL << _HRTIM_EEFR1_EE4FLTR_Pos)
#define _HRTIM_EEFR1_EE4FLTR           _HRTIM_EEFR1_EE4FLTR_Msk
#define _HRTIM_EEFR1_EE4FLTR_0         (0x1UL << _HRTIM_EEFR1_EE4FLTR_Pos)
#define _HRTIM_EEFR1_EE4FLTR_1         (0x2UL << _HRTIM_EEFR1_EE4FLTR_Pos)
#define _HRTIM_EEFR1_EE4FLTR_2         (0x4UL << _HRTIM_EEFR1_EE4FLTR_Pos)
#define _HRTIM_EEFR1_EE4FLTR_3         (0x8UL << _HRTIM_EEFR1_EE4FLTR_Pos)
#define _HRTIM_EEFR1_EE5LTCH_Pos       (24U)
#define _HRTIM_EEFR1_EE5LTCH_Msk       (0x1UL << _HRTIM_EEFR1_EE5LTCH_Pos)
#define _HRTIM_EEFR1_EE5LTCH           _HRTIM_EEFR1_EE5LTCH_Msk
#define _HRTIM_EEFR1_EE5FLTR_Pos       (25U)
#define _HRTIM_EEFR1_EE5FLTR_Msk       (0xFUL << _HRTIM_EEFR1_EE5FLTR_Pos)
#define _HRTIM_EEFR1_EE5FLTR           _HRTIM_EEFR1_EE5FLTR_Msk
#define _HRTIM_EEFR1_EE5FLTR_0         (0x1UL << _HRTIM_EEFR1_EE5FLTR_Pos)
#define _HRTIM_EEFR1_EE5FLTR_1         (0x2UL << _HRTIM_EEFR1_EE5FLTR_Pos)
#define _HRTIM_EEFR1_EE5FLTR_2         (0x4UL << _HRTIM_EEFR1_EE5FLTR_Pos)
#define _HRTIM_EEFR1_EE5FLTR_3         (0x8UL << _HRTIM_EEFR1_EE5FLTR_Pos)
#define _HRTIM_EEFR2_EE6LTCH_Pos       (0U)
#define _HRTIM_EEFR2_EE6LTCH_Msk       (0x1UL << _HRTIM_EEFR2_EE6LTCH_Pos)
#define _HRTIM_EEFR2_EE6LTCH           _HRTIM_EEFR2_EE6LTCH_Msk
#define _HRTIM_EEFR2_EE6FLTR_Pos       (1U)
#define _HRTIM_EEFR2_EE6FLTR_Msk       (0xFUL << _HRTIM_EEFR2_EE6FLTR_Pos)
#define _HRTIM_EEFR2_EE6FLTR           _HRTIM_EEFR2_EE6FLTR_Msk
#define _HRTIM_EEFR2_EE6FLTR_0         (0x1UL << _HRTIM_EEFR2_EE6FLTR_Pos)
#define _HRTIM_EEFR2_EE6FLTR_1         (0x2UL << _HRTIM_EEFR2_EE6FLTR_Pos)
#define _HRTIM_EEFR2_EE6FLTR_2         (0x4UL << _HRTIM_EEFR2_EE6FLTR_Pos)
#define _HRTIM_EEFR2_EE6FLTR_3         (0x8UL << _HRTIM_EEFR2_EE6FLTR_Pos)
#define _HRTIM_EEFR2_EE7LTCH_Pos       (6U)
#define _HRTIM_EEFR2_EE7LTCH_Msk       (0x1UL << _HRTIM_EEFR2_EE7LTCH_Pos)
#define _HRTIM_EEFR2_EE7LTCH           _HRTIM_EEFR2_EE7LTCH_Msk
#define _HRTIM_EEFR2_EE7FLTR_Pos       (7U)
#define _HRTIM_EEFR2_EE7FLTR_Msk       (0xFUL << _HRTIM_EEFR2_EE7FLTR_Pos)
#define _HRTIM_EEFR2_EE7FLTR           _HRTIM_EEFR2_EE7FLTR_Msk
#define _HRTIM_EEFR2_EE7FLTR_0         (0x1UL << _HRTIM_EEFR2_EE7FLTR_Pos)
#define _HRTIM_EEFR2_EE7FLTR_1         (0x2UL << _HRTIM_EEFR2_EE7FLTR_Pos)
#define _HRTIM_EEFR2_EE7FLTR_2         (0x4UL << _HRTIM_EEFR2_EE7FLTR_Pos)
#define _HRTIM_EEFR2_EE7FLTR_3         (0x8UL << _HRTIM_EEFR2_EE7FLTR_Pos)
#define _HRTIM_EEFR2_EE8LTCH_Pos       (12U)
#define _HRTIM_EEFR2_EE8LTCH_Msk       (0x1UL << _HRTIM_EEFR2_EE8LTCH_Pos)
#define _HRTIM_EEFR2_EE8LTCH           _HRTIM_EEFR2_EE8LTCH_Msk
#define _HRTIM_EEFR2_EE8FLTR_Pos       (13U)
#define _HRTIM_EEFR2_EE8FLTR_Msk       (0xFUL << _HRTIM_EEFR2_EE8FLTR_Pos)
#define _HRTIM_EEFR2_EE8FLTR           _HRTIM_EEFR2_EE8FLTR_Msk
#define _HRTIM_EEFR2_EE8FLTR_0         (0x1UL << _HRTIM_EEFR2_EE8FLTR_Pos)
#define _HRTIM_EEFR2_EE8FLTR_1         (0x2UL << _HRTIM_EEFR2_EE8FLTR_Pos)
#define _HRTIM_EEFR2_EE8FLTR_2         (0x4UL << _HRTIM_EEFR2_EE8FLTR_Pos)
#define _HRTIM_EEFR2_EE8FLTR_3         (0x8UL << _HRTIM_EEFR2_EE8FLTR_Pos)
#define _HRTIM_EEFR2_EE9LTCH_Pos       (18U)
#define _HRTIM_EEFR2_EE9LTCH_Msk       (0x1UL << _HRTIM_EEFR2_EE9LTCH_Pos)
#define _HRTIM_EEFR2_EE9LTCH           _HRTIM_EEFR2_EE9LTCH_Msk
#define _HRTIM_EEFR2_EE9FLTR_Pos       (19U)
#define _HRTIM_EEFR2_EE9FLTR_Msk       (0xFUL << _HRTIM_EEFR2_EE9FLTR_Pos)
#define _HRTIM_EEFR2_EE9FLTR           _HRTIM_EEFR2_EE9FLTR_Msk
#define _HRTIM_EEFR2_EE9FLTR_0         (0x1UL << _HRTIM_EEFR2_EE9FLTR_Pos)
#define _HRTIM_EEFR2_EE9FLTR_1         (0x2UL << _HRTIM_EEFR2_EE9FLTR_Pos)
#define _HRTIM_EEFR2_EE9FLTR_2         (0x4UL << _HRTIM_EEFR2_EE9FLTR_Pos)
#define _HRTIM_EEFR2_EE9FLTR_3         (0x8UL << _HRTIM_EEFR2_EE9FLTR_Pos)
#define _HRTIM_EEFR2_EE10LTCH_Pos      (24U)
#define _HRTIM_EEFR2_EE10LTCH_Msk      (0x1UL << _HRTIM_EEFR2_EE10LTCH_Pos)
#define _HRTIM_EEFR2_EE10LTCH          _HRTIM_EEFR2_EE10LTCH_Msk
#define _HRTIM_EEFR2_EE10FLTR_Pos      (25U)
#define _HRTIM_EEFR2_EE10FLTR_Msk      (0xFUL << _HRTIM_EEFR2_EE10FLTR_Pos)
#define _HRTIM_EEFR2_EE10FLTR          _HRTIM_EEFR2_EE10FLTR_Msk
#define _HRTIM_EEFR2_EE10FLTR_0        (0x1UL << _HRTIM_EEFR2_EE10FLTR_Pos)
#define _HRTIM_EEFR2_EE10FLTR_1        (0x2UL << _HRTIM_EEFR2_EE10FLTR_Pos)
#define _HRTIM_EEFR2_EE10FLTR_2        (0x4UL << _HRTIM_EEFR2_EE10FLTR_Pos)
#define _HRTIM_EEFR2_EE10FLTR_3        (0x8UL << _HRTIM_EEFR2_EE10FLTR_Pos)
#define _HRTIM_RSTR_UPDATE_Pos         (1U)
#define _HRTIM_RSTR_UPDATE_Msk         (0x1UL << _HRTIM_RSTR_UPDATE_Pos)
#define _HRTIM_RSTR_UPDATE             _HRTIM_RSTR_UPDATE_Msk
#define _HRTIM_RSTR_CMP2_Pos           (2U)
#define _HRTIM_RSTR_CMP2_Msk           (0x1UL << _HRTIM_RSTR_CMP2_Pos)
#define _HRTIM_RSTR_CMP2               _HRTIM_RSTR_CMP2_Msk
#define _HRTIM_RSTR_CMP4_Pos           (3U)
#define _HRTIM_RSTR_CMP4_Msk           (0x1UL << _HRTIM_RSTR_CMP4_Pos)
#define _HRTIM_RSTR_CMP4               _HRTIM_RSTR_CMP4_Msk
#define _HRTIM_RSTR_MSTPER_Pos         (4U)
#define _HRTIM_RSTR_MSTPER_Msk         (0x1UL << _HRTIM_RSTR_MSTPER_Pos)
#define _HRTIM_RSTR_MSTPER             _HRTIM_RSTR_MSTPER_Msk
#define _HRTIM_RSTR_MSTCMP1_Pos        (5U)
#define _HRTIM_RSTR_MSTCMP1_Msk        (0x1UL << _HRTIM_RSTR_MSTCMP1_Pos)
#define _HRTIM_RSTR_MSTCMP1            _HRTIM_RSTR_MSTCMP1_Msk
#define _HRTIM_RSTR_MSTCMP2_Pos        (6U)
#define _HRTIM_RSTR_MSTCMP2_Msk        (0x1UL << _HRTIM_RSTR_MSTCMP2_Pos)
#define _HRTIM_RSTR_MSTCMP2            _HRTIM_RSTR_MSTCMP2_Msk
#define _HRTIM_RSTR_MSTCMP3_Pos        (7U)
#define _HRTIM_RSTR_MSTCMP3_Msk        (0x1UL << _HRTIM_RSTR_MSTCMP3_Pos)
#define _HRTIM_RSTR_MSTCMP3            _HRTIM_RSTR_MSTCMP3_Msk
#define _HRTIM_RSTR_MSTCMP4_Pos        (8U)
#define _HRTIM_RSTR_MSTCMP4_Msk        (0x1UL << _HRTIM_RSTR_MSTCMP4_Pos)
#define _HRTIM_RSTR_MSTCMP4            _HRTIM_RSTR_MSTCMP4_Msk
#define _HRTIM_RSTR_EXTEVNT1_Pos       (9U)
#define _HRTIM_RSTR_EXTEVNT1_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT1_Pos)
#define _HRTIM_RSTR_EXTEVNT1           _HRTIM_RSTR_EXTEVNT1_Msk
#define _HRTIM_RSTR_EXTEVNT2_Pos       (10U)
#define _HRTIM_RSTR_EXTEVNT2_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT2_Pos)
#define _HRTIM_RSTR_EXTEVNT2           _HRTIM_RSTR_EXTEVNT2_Msk
#define _HRTIM_RSTR_EXTEVNT3_Pos       (11U)
#define _HRTIM_RSTR_EXTEVNT3_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT3_Pos)
#define _HRTIM_RSTR_EXTEVNT3           _HRTIM_RSTR_EXTEVNT3_Msk
#define _HRTIM_RSTR_EXTEVNT4_Pos       (12U)
#define _HRTIM_RSTR_EXTEVNT4_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT4_Pos)
#define _HRTIM_RSTR_EXTEVNT4           _HRTIM_RSTR_EXTEVNT4_Msk
#define _HRTIM_RSTR_EXTEVNT5_Pos       (13U)
#define _HRTIM_RSTR_EXTEVNT5_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT5_Pos)
#define _HRTIM_RSTR_EXTEVNT5           _HRTIM_RSTR_EXTEVNT5_Msk
#define _HRTIM_RSTR_EXTEVNT6_Pos       (14U)
#define _HRTIM_RSTR_EXTEVNT6_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT6_Pos)
#define _HRTIM_RSTR_EXTEVNT6           _HRTIM_RSTR_EXTEVNT6_Msk
#define _HRTIM_RSTR_EXTEVNT7_Pos       (15U)
#define _HRTIM_RSTR_EXTEVNT7_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT7_Pos)
#define _HRTIM_RSTR_EXTEVNT7           _HRTIM_RSTR_EXTEVNT7_Msk
#define _HRTIM_RSTR_EXTEVNT8_Pos       (16U)
#define _HRTIM_RSTR_EXTEVNT8_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT8_Pos)
#define _HRTIM_RSTR_EXTEVNT8           _HRTIM_RSTR_EXTEVNT8_Msk
#define _HRTIM_RSTR_EXTEVNT9_Pos       (17U)
#define _HRTIM_RSTR_EXTEVNT9_Msk       (0x1UL << _HRTIM_RSTR_EXTEVNT9_Pos)
#define _HRTIM_RSTR_EXTEVNT9           _HRTIM_RSTR_EXTEVNT9_Msk
#define _HRTIM_RSTR_EXTEVNT10_Pos      (18U)
#define _HRTIM_RSTR_EXTEVNT10_Msk      (0x1UL << _HRTIM_RSTR_EXTEVNT10_Pos)
#define _HRTIM_RSTR_EXTEVNT10          _HRTIM_RSTR_EXTEVNT10_Msk
#define _HRTIM_RSTR_TIMBCMP1_Pos       (19U)
#define _HRTIM_RSTR_TIMBCMP1_Msk       (0x1UL << _HRTIM_RSTR_TIMBCMP1_Pos)
#define _HRTIM_RSTR_TIMBCMP1           _HRTIM_RSTR_TIMBCMP1_Msk
#define _HRTIM_RSTR_TIMBCMP2_Pos       (20U)
#define _HRTIM_RSTR_TIMBCMP2_Msk       (0x1UL << _HRTIM_RSTR_TIMBCMP2_Pos)
#define _HRTIM_RSTR_TIMBCMP2           _HRTIM_RSTR_TIMBCMP2_Msk
#define _HRTIM_RSTR_TIMBCMP4_Pos       (21U)
#define _HRTIM_RSTR_TIMBCMP4_Msk       (0x1UL << _HRTIM_RSTR_TIMBCMP4_Pos)
#define _HRTIM_RSTR_TIMBCMP4           _HRTIM_RSTR_TIMBCMP4_Msk
#define _HRTIM_RSTR_TIMCCMP1_Pos       (22U)
#define _HRTIM_RSTR_TIMCCMP1_Msk       (0x1UL << _HRTIM_RSTR_TIMCCMP1_Pos)
#define _HRTIM_RSTR_TIMCCMP1           _HRTIM_RSTR_TIMCCMP1_Msk
#define _HRTIM_RSTR_TIMCCMP2_Pos       (23U)
#define _HRTIM_RSTR_TIMCCMP2_Msk       (0x1UL << _HRTIM_RSTR_TIMCCMP2_Pos)
#define _HRTIM_RSTR_TIMCCMP2           _HRTIM_RSTR_TIMCCMP2_Msk
#define _HRTIM_RSTR_TIMCCMP4_Pos       (24U)
#define _HRTIM_RSTR_TIMCCMP4_Msk       (0x1UL << _HRTIM_RSTR_TIMCCMP4_Pos)
#define _HRTIM_RSTR_TIMCCMP4           _HRTIM_RSTR_TIMCCMP4_Msk
#define _HRTIM_RSTR_TIMDCMP1_Pos       (25U)
#define _HRTIM_RSTR_TIMDCMP1_Msk       (0x1UL << _HRTIM_RSTR_TIMDCMP1_Pos)
#define _HRTIM_RSTR_TIMDCMP1           _HRTIM_RSTR_TIMDCMP1_Msk
#define _HRTIM_RSTR_TIMDCMP2_Pos       (26U)
#define _HRTIM_RSTR_TIMDCMP2_Msk       (0x1UL << _HRTIM_RSTR_TIMDCMP2_Pos)
#define _HRTIM_RSTR_TIMDCMP2           _HRTIM_RSTR_TIMDCMP2_Msk
#define _HRTIM_RSTR_TIMDCMP4_Pos       (27U)
#define _HRTIM_RSTR_TIMDCMP4_Msk       (0x1UL << _HRTIM_RSTR_TIMDCMP4_Pos)
#define _HRTIM_RSTR_TIMDCMP4           _HRTIM_RSTR_TIMDCMP4_Msk
#define _HRTIM_RSTR_TIMECMP1_Pos       (28U)
#define _HRTIM_RSTR_TIMECMP1_Msk       (0x1UL << _HRTIM_RSTR_TIMECMP1_Pos)
#define _HRTIM_RSTR_TIMECMP1           _HRTIM_RSTR_TIMECMP1_Msk
#define _HRTIM_RSTR_TIMECMP2_Pos       (29U)
#define _HRTIM_RSTR_TIMECMP2_Msk       (0x1UL << _HRTIM_RSTR_TIMECMP2_Pos)
#define _HRTIM_RSTR_TIMECMP2           _HRTIM_RSTR_TIMECMP2_Msk
#define _HRTIM_RSTR_TIMECMP4_Pos       (30U)
#define _HRTIM_RSTR_TIMECMP4_Msk       (0x1UL << _HRTIM_RSTR_TIMECMP4_Pos)
#define _HRTIM_RSTR_TIMECMP4           _HRTIM_RSTR_TIMECMP4_Msk
#define _HRTIM_RSTBR_TIMACMP1_Pos       (19U)
#define _HRTIM_RSTBR_TIMACMP1_Msk       (0x1UL << _HRTIM_RSTBR_TIMACMP1_Pos)
#define _HRTIM_RSTBR_TIMACMP1           _HRTIM_RSTBR_TIMACMP1_Msk
#define _HRTIM_RSTBR_TIMACMP2_Pos       (20U)
#define _HRTIM_RSTBR_TIMACMP2_Msk       (0x1UL << _HRTIM_RSTBR_TIMACMP2_Pos)
#define _HRTIM_RSTBR_TIMACMP2           _HRTIM_RSTBR_TIMACMP2_Msk
#define _HRTIM_RSTBR_TIMACMP4_Pos       (21U)
#define _HRTIM_RSTBR_TIMACMP4_Msk       (0x1UL << _HRTIM_RSTBR_TIMACMP4_Pos)
#define _HRTIM_RSTBR_TIMACMP4           _HRTIM_RSTBR_TIMACMP4_Msk
#define _HRTIM_RSTBR_TIMCCMP1_Pos       (22U)
#define _HRTIM_RSTBR_TIMCCMP1_Msk       (0x1UL << _HRTIM_RSTBR_TIMCCMP1_Pos)
#define _HRTIM_RSTBR_TIMCCMP1           _HRTIM_RSTBR_TIMCCMP1_Msk
#define _HRTIM_RSTBR_TIMCCMP2_Pos       (23U)
#define _HRTIM_RSTBR_TIMCCMP2_Msk       (0x1UL << _HRTIM_RSTBR_TIMCCMP2_Pos)
#define _HRTIM_RSTBR_TIMCCMP2           _HRTIM_RSTBR_TIMCCMP2_Msk
#define _HRTIM_RSTBR_TIMCCMP4_Pos       (24U)
#define _HRTIM_RSTBR_TIMCCMP4_Msk       (0x1UL << _HRTIM_RSTBR_TIMCCMP4_Pos)
#define _HRTIM_RSTBR_TIMCCMP4           _HRTIM_RSTBR_TIMCCMP4_Msk
#define _HRTIM_RSTBR_TIMDCMP1_Pos       (25U)
#define _HRTIM_RSTBR_TIMDCMP1_Msk       (0x1UL << _HRTIM_RSTBR_TIMDCMP1_Pos)
#define _HRTIM_RSTBR_TIMDCMP1           _HRTIM_RSTBR_TIMDCMP1_Msk
#define _HRTIM_RSTBR_TIMDCMP2_Pos       (26U)
#define _HRTIM_RSTBR_TIMDCMP2_Msk       (0x1UL << _HRTIM_RSTBR_TIMDCMP2_Pos)
#define _HRTIM_RSTBR_TIMDCMP2           _HRTIM_RSTBR_TIMDCMP2_Msk
#define _HRTIM_RSTBR_TIMDCMP4_Pos       (27U)
#define _HRTIM_RSTBR_TIMDCMP4_Msk       (0x1UL << _HRTIM_RSTBR_TIMDCMP4_Pos)
#define _HRTIM_RSTBR_TIMDCMP4           _HRTIM_RSTBR_TIMDCMP4_Msk
#define _HRTIM_RSTBR_TIMECMP1_Pos       (28U)
#define _HRTIM_RSTBR_TIMECMP1_Msk       (0x1UL << _HRTIM_RSTBR_TIMECMP1_Pos)
#define _HRTIM_RSTBR_TIMECMP1           _HRTIM_RSTBR_TIMECMP1_Msk
#define _HRTIM_RSTBR_TIMECMP2_Pos       (29U)
#define _HRTIM_RSTBR_TIMECMP2_Msk       (0x1UL << _HRTIM_RSTBR_TIMECMP2_Pos)
#define _HRTIM_RSTBR_TIMECMP2           _HRTIM_RSTBR_TIMECMP2_Msk
#define _HRTIM_RSTBR_TIMECMP4_Pos       (30U)
#define _HRTIM_RSTBR_TIMECMP4_Msk       (0x1UL << _HRTIM_RSTBR_TIMECMP4_Pos)
#define _HRTIM_RSTBR_TIMECMP4           _HRTIM_RSTBR_TIMECMP4_Msk
#define _HRTIM_RSTCR_TIMACMP1_Pos       (19U)
#define _HRTIM_RSTCR_TIMACMP1_Msk       (0x1UL << _HRTIM_RSTCR_TIMACMP1_Pos)
#define _HRTIM_RSTCR_TIMACMP1           _HRTIM_RSTCR_TIMACMP1_Msk
#define _HRTIM_RSTCR_TIMACMP2_Pos       (20U)
#define _HRTIM_RSTCR_TIMACMP2_Msk       (0x1UL << _HRTIM_RSTCR_TIMACMP2_Pos)
#define _HRTIM_RSTCR_TIMACMP2           _HRTIM_RSTCR_TIMACMP2_Msk
#define _HRTIM_RSTCR_TIMACMP4_Pos       (21U)
#define _HRTIM_RSTCR_TIMACMP4_Msk       (0x1UL << _HRTIM_RSTCR_TIMACMP4_Pos)
#define _HRTIM_RSTCR_TIMACMP4           _HRTIM_RSTCR_TIMACMP4_Msk
#define _HRTIM_RSTCR_TIMBCMP1_Pos       (22U)
#define _HRTIM_RSTCR_TIMBCMP1_Msk       (0x1UL << _HRTIM_RSTCR_TIMBCMP1_Pos)
#define _HRTIM_RSTCR_TIMBCMP1           _HRTIM_RSTCR_TIMBCMP1_Msk
#define _HRTIM_RSTCR_TIMBCMP2_Pos       (23U)
#define _HRTIM_RSTCR_TIMBCMP2_Msk       (0x1UL << _HRTIM_RSTCR_TIMBCMP2_Pos)
#define _HRTIM_RSTCR_TIMBCMP2           _HRTIM_RSTCR_TIMBCMP2_Msk
#define _HRTIM_RSTCR_TIMBCMP4_Pos       (24U)
#define _HRTIM_RSTCR_TIMBCMP4_Msk       (0x1UL << _HRTIM_RSTCR_TIMBCMP4_Pos)
#define _HRTIM_RSTCR_TIMBCMP4           _HRTIM_RSTCR_TIMBCMP4_Msk
#define _HRTIM_RSTCR_TIMDCMP1_Pos       (25U)
#define _HRTIM_RSTCR_TIMDCMP1_Msk       (0x1UL << _HRTIM_RSTCR_TIMDCMP1_Pos)
#define _HRTIM_RSTCR_TIMDCMP1           _HRTIM_RSTCR_TIMDCMP1_Msk
#define _HRTIM_RSTCR_TIMDCMP2_Pos       (26U)
#define _HRTIM_RSTCR_TIMDCMP2_Msk       (0x1UL << _HRTIM_RSTCR_TIMDCMP2_Pos)
#define _HRTIM_RSTCR_TIMDCMP2           _HRTIM_RSTCR_TIMDCMP2_Msk
#define _HRTIM_RSTCR_TIMDCMP4_Pos       (27U)
#define _HRTIM_RSTCR_TIMDCMP4_Msk       (0x1UL << _HRTIM_RSTCR_TIMDCMP4_Pos)
#define _HRTIM_RSTCR_TIMDCMP4           _HRTIM_RSTCR_TIMDCMP4_Msk
#define _HRTIM_RSTCR_TIMECMP1_Pos       (28U)
#define _HRTIM_RSTCR_TIMECMP1_Msk       (0x1UL << _HRTIM_RSTCR_TIMECMP1_Pos)
#define _HRTIM_RSTCR_TIMECMP1           _HRTIM_RSTCR_TIMECMP1_Msk
#define _HRTIM_RSTCR_TIMECMP2_Pos       (29U)
#define _HRTIM_RSTCR_TIMECMP2_Msk       (0x1UL << _HRTIM_RSTCR_TIMECMP2_Pos)
#define _HRTIM_RSTCR_TIMECMP2           _HRTIM_RSTCR_TIMECMP2_Msk
#define _HRTIM_RSTCR_TIMECMP4_Pos       (30U)
#define _HRTIM_RSTCR_TIMECMP4_Msk       (0x1UL << _HRTIM_RSTCR_TIMECMP4_Pos)
#define _HRTIM_RSTCR_TIMECMP4           _HRTIM_RSTCR_TIMECMP4_Msk
#define _HRTIM_RSTDR_TIMACMP1_Pos       (19U)
#define _HRTIM_RSTDR_TIMACMP1_Msk       (0x1UL << _HRTIM_RSTDR_TIMACMP1_Pos)
#define _HRTIM_RSTDR_TIMACMP1           _HRTIM_RSTDR_TIMACMP1_Msk
#define _HRTIM_RSTDR_TIMACMP2_Pos       (20U)
#define _HRTIM_RSTDR_TIMACMP2_Msk       (0x1UL << _HRTIM_RSTDR_TIMACMP2_Pos)
#define _HRTIM_RSTDR_TIMACMP2           _HRTIM_RSTDR_TIMACMP2_Msk
#define _HRTIM_RSTDR_TIMACMP4_Pos       (21U)
#define _HRTIM_RSTDR_TIMACMP4_Msk       (0x1UL << _HRTIM_RSTDR_TIMACMP4_Pos)
#define _HRTIM_RSTDR_TIMACMP4           _HRTIM_RSTDR_TIMACMP4_Msk
#define _HRTIM_RSTDR_TIMBCMP1_Pos       (22U)
#define _HRTIM_RSTDR_TIMBCMP1_Msk       (0x1UL << _HRTIM_RSTDR_TIMBCMP1_Pos)
#define _HRTIM_RSTDR_TIMBCMP1           _HRTIM_RSTDR_TIMBCMP1_Msk
#define _HRTIM_RSTDR_TIMBCMP2_Pos       (23U)
#define _HRTIM_RSTDR_TIMBCMP2_Msk       (0x1UL << _HRTIM_RSTDR_TIMBCMP2_Pos)
#define _HRTIM_RSTDR_TIMBCMP2           _HRTIM_RSTDR_TIMBCMP2_Msk
#define _HRTIM_RSTDR_TIMBCMP4_Pos       (24U)
#define _HRTIM_RSTDR_TIMBCMP4_Msk       (0x1UL << _HRTIM_RSTDR_TIMBCMP4_Pos)
#define _HRTIM_RSTDR_TIMBCMP4           _HRTIM_RSTDR_TIMBCMP4_Msk
#define _HRTIM_RSTDR_TIMCCMP1_Pos       (25U)
#define _HRTIM_RSTDR_TIMCCMP1_Msk       (0x1UL << _HRTIM_RSTDR_TIMCCMP1_Pos)
#define _HRTIM_RSTDR_TIMCCMP1           _HRTIM_RSTDR_TIMCCMP1_Msk
#define _HRTIM_RSTDR_TIMCCMP2_Pos       (26U)
#define _HRTIM_RSTDR_TIMCCMP2_Msk       (0x1UL << _HRTIM_RSTDR_TIMCCMP2_Pos)
#define _HRTIM_RSTDR_TIMCCMP2           _HRTIM_RSTDR_TIMCCMP2_Msk
#define _HRTIM_RSTDR_TIMCCMP4_Pos       (27U)
#define _HRTIM_RSTDR_TIMCCMP4_Msk       (0x1UL << _HRTIM_RSTDR_TIMCCMP4_Pos)
#define _HRTIM_RSTDR_TIMCCMP4           _HRTIM_RSTDR_TIMCCMP4_Msk
#define _HRTIM_RSTDR_TIMECMP1_Pos       (28U)
#define _HRTIM_RSTDR_TIMECMP1_Msk       (0x1UL << _HRTIM_RSTDR_TIMECMP1_Pos)
#define _HRTIM_RSTDR_TIMECMP1           _HRTIM_RSTDR_TIMECMP1_Msk
#define _HRTIM_RSTDR_TIMECMP2_Pos       (29U)
#define _HRTIM_RSTDR_TIMECMP2_Msk       (0x1UL << _HRTIM_RSTDR_TIMECMP2_Pos)
#define _HRTIM_RSTDR_TIMECMP2           _HRTIM_RSTDR_TIMECMP2_Msk
#define _HRTIM_RSTDR_TIMECMP4_Pos       (30U)
#define _HRTIM_RSTDR_TIMECMP4_Msk       (0x1UL << _HRTIM_RSTDR_TIMECMP4_Pos)
#define _HRTIM_RSTDR_TIMECMP4           _HRTIM_RSTDR_TIMECMP4_Msk
#define _HRTIM_RSTER_TIMACMP1_Pos       (19U)
#define _HRTIM_RSTER_TIMACMP1_Msk       (0x1UL << _HRTIM_RSTER_TIMACMP1_Pos)
#define _HRTIM_RSTER_TIMACMP1           _HRTIM_RSTER_TIMACMP1_Msk
#define _HRTIM_RSTER_TIMACMP2_Pos       (20U)
#define _HRTIM_RSTER_TIMACMP2_Msk       (0x1UL << _HRTIM_RSTER_TIMACMP2_Pos)
#define _HRTIM_RSTER_TIMACMP2           _HRTIM_RSTER_TIMACMP2_Msk
#define _HRTIM_RSTER_TIMACMP4_Pos       (21U)
#define _HRTIM_RSTER_TIMACMP4_Msk       (0x1UL << _HRTIM_RSTER_TIMACMP4_Pos)
#define _HRTIM_RSTER_TIMACMP4           _HRTIM_RSTER_TIMACMP4_Msk
#define _HRTIM_RSTER_TIMBCMP1_Pos       (22U)
#define _HRTIM_RSTER_TIMBCMP1_Msk       (0x1UL << _HRTIM_RSTER_TIMBCMP1_Pos)
#define _HRTIM_RSTER_TIMBCMP1           _HRTIM_RSTER_TIMBCMP1_Msk
#define _HRTIM_RSTER_TIMBCMP2_Pos       (23U)
#define _HRTIM_RSTER_TIMBCMP2_Msk       (0x1UL << _HRTIM_RSTER_TIMBCMP2_Pos)
#define _HRTIM_RSTER_TIMBCMP2           _HRTIM_RSTER_TIMBCMP2_Msk
#define _HRTIM_RSTER_TIMBCMP4_Pos       (24U)
#define _HRTIM_RSTER_TIMBCMP4_Msk       (0x1UL << _HRTIM_RSTER_TIMBCMP4_Pos)
#define _HRTIM_RSTER_TIMBCMP4           _HRTIM_RSTER_TIMBCMP4_Msk
#define _HRTIM_RSTER_TIMCCMP1_Pos       (25U)
#define _HRTIM_RSTER_TIMCCMP1_Msk       (0x1UL << _HRTIM_RSTER_TIMCCMP1_Pos)
#define _HRTIM_RSTER_TIMCCMP1           _HRTIM_RSTER_TIMCCMP1_Msk
#define _HRTIM_RSTER_TIMCCMP2_Pos       (26U)
#define _HRTIM_RSTER_TIMCCMP2_Msk       (0x1UL << _HRTIM_RSTER_TIMCCMP2_Pos)
#define _HRTIM_RSTER_TIMCCMP2           _HRTIM_RSTER_TIMCCMP2_Msk
#define _HRTIM_RSTER_TIMCCMP4_Pos       (27U)
#define _HRTIM_RSTER_TIMCCMP4_Msk       (0x1UL << _HRTIM_RSTER_TIMCCMP4_Pos)
#define _HRTIM_RSTER_TIMCCMP4           _HRTIM_RSTER_TIMCCMP4_Msk
#define _HRTIM_RSTER_TIMDCMP1_Pos       (28U)
#define _HRTIM_RSTER_TIMDCMP1_Msk       (0x1UL << _HRTIM_RSTER_TIMDCMP1_Pos)
#define _HRTIM_RSTER_TIMDCMP1           _HRTIM_RSTER_TIMDCMP1_Msk
#define _HRTIM_RSTER_TIMDCMP2_Pos       (29U)
#define _HRTIM_RSTER_TIMDCMP2_Msk       (0x1UL << _HRTIM_RSTER_TIMDCMP2_Pos)
#define _HRTIM_RSTER_TIMDCMP2           _HRTIM_RSTER_TIMDCMP2_Msk
#define _HRTIM_RSTER_TIMDCMP4_Pos       (30U)
#define _HRTIM_RSTER_TIMDCMP4_Msk       (0x1UL << _HRTIM_RSTER_TIMDCMP4_Pos)
#define _HRTIM_RSTER_TIMDCMP4           _HRTIM_RSTER_TIMDCMP4_Msk
#define _HRTIM_CHPR_CARFRQ_Pos         (0U)
#define _HRTIM_CHPR_CARFRQ_Msk         (0xFUL << _HRTIM_CHPR_CARFRQ_Pos)
#define _HRTIM_CHPR_CARFRQ             _HRTIM_CHPR_CARFRQ_Msk
#define _HRTIM_CHPR_CARFRQ_0           (0x1UL << _HRTIM_CHPR_CARFRQ_Pos)
#define _HRTIM_CHPR_CARFRQ_1           (0x2UL << _HRTIM_CHPR_CARFRQ_Pos)
#define _HRTIM_CHPR_CARFRQ_2           (0x4UL << _HRTIM_CHPR_CARFRQ_Pos)
#define _HRTIM_CHPR_CARFRQ_3           (0x8UL << _HRTIM_CHPR_CARFRQ_Pos)
#define _HRTIM_CHPR_CARDTY_Pos         (4U)
#define _HRTIM_CHPR_CARDTY_Msk         (0x7UL << _HRTIM_CHPR_CARDTY_Pos)
#define _HRTIM_CHPR_CARDTY             _HRTIM_CHPR_CARDTY_Msk
#define _HRTIM_CHPR_CARDTY_0           (0x1UL << _HRTIM_CHPR_CARDTY_Pos)
#define _HRTIM_CHPR_CARDTY_1           (0x2UL << _HRTIM_CHPR_CARDTY_Pos)
#define _HRTIM_CHPR_CARDTY_2           (0x4UL << _HRTIM_CHPR_CARDTY_Pos)
#define _HRTIM_CHPR_STRPW_Pos          (7U)
#define _HRTIM_CHPR_STRPW_Msk          (0xFUL << _HRTIM_CHPR_STRPW_Pos)
#define _HRTIM_CHPR_STRPW              _HRTIM_CHPR_STRPW_Msk
#define _HRTIM_CHPR_STRPW_0            (0x1UL << _HRTIM_CHPR_STRPW_Pos)
#define _HRTIM_CHPR_STRPW_1            (0x2UL << _HRTIM_CHPR_STRPW_Pos)
#define _HRTIM_CHPR_STRPW_2            (0x4UL << _HRTIM_CHPR_STRPW_Pos)
#define _HRTIM_CHPR_STRPW_3            (0x8UL << _HRTIM_CHPR_STRPW_Pos)
#define _HRTIM_CPT1CR_SWCPT_Pos        (0U)
#define _HRTIM_CPT1CR_SWCPT_Msk        (0x1UL << _HRTIM_CPT1CR_SWCPT_Pos)
#define _HRTIM_CPT1CR_SWCPT            _HRTIM_CPT1CR_SWCPT_Msk
#define _HRTIM_CPT1CR_UPDCPT_Pos       (1U)
#define _HRTIM_CPT1CR_UPDCPT_Msk       (0x1UL << _HRTIM_CPT1CR_UPDCPT_Pos)
#define _HRTIM_CPT1CR_UPDCPT           _HRTIM_CPT1CR_UPDCPT_Msk
#define _HRTIM_CPT1CR_EXEV1CPT_Pos     (2U)
#define _HRTIM_CPT1CR_EXEV1CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV1CPT_Pos)
#define _HRTIM_CPT1CR_EXEV1CPT         _HRTIM_CPT1CR_EXEV1CPT_Msk
#define _HRTIM_CPT1CR_EXEV2CPT_Pos     (3U)
#define _HRTIM_CPT1CR_EXEV2CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV2CPT_Pos)
#define _HRTIM_CPT1CR_EXEV2CPT         _HRTIM_CPT1CR_EXEV2CPT_Msk
#define _HRTIM_CPT1CR_EXEV3CPT_Pos     (4U)
#define _HRTIM_CPT1CR_EXEV3CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV3CPT_Pos)
#define _HRTIM_CPT1CR_EXEV3CPT         _HRTIM_CPT1CR_EXEV3CPT_Msk
#define _HRTIM_CPT1CR_EXEV4CPT_Pos     (5U)
#define _HRTIM_CPT1CR_EXEV4CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV4CPT_Pos)
#define _HRTIM_CPT1CR_EXEV4CPT         _HRTIM_CPT1CR_EXEV4CPT_Msk
#define _HRTIM_CPT1CR_EXEV5CPT_Pos     (6U)
#define _HRTIM_CPT1CR_EXEV5CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV5CPT_Pos)
#define _HRTIM_CPT1CR_EXEV5CPT         _HRTIM_CPT1CR_EXEV5CPT_Msk
#define _HRTIM_CPT1CR_EXEV6CPT_Pos     (7U)
#define _HRTIM_CPT1CR_EXEV6CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV6CPT_Pos)
#define _HRTIM_CPT1CR_EXEV6CPT         _HRTIM_CPT1CR_EXEV6CPT_Msk
#define _HRTIM_CPT1CR_EXEV7CPT_Pos     (8U)
#define _HRTIM_CPT1CR_EXEV7CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV7CPT_Pos)
#define _HRTIM_CPT1CR_EXEV7CPT         _HRTIM_CPT1CR_EXEV7CPT_Msk
#define _HRTIM_CPT1CR_EXEV8CPT_Pos     (9U)
#define _HRTIM_CPT1CR_EXEV8CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV8CPT_Pos)
#define _HRTIM_CPT1CR_EXEV8CPT         _HRTIM_CPT1CR_EXEV8CPT_Msk
#define _HRTIM_CPT1CR_EXEV9CPT_Pos     (10U)
#define _HRTIM_CPT1CR_EXEV9CPT_Msk     (0x1UL << _HRTIM_CPT1CR_EXEV9CPT_Pos)
#define _HRTIM_CPT1CR_EXEV9CPT         _HRTIM_CPT1CR_EXEV9CPT_Msk
#define _HRTIM_CPT1CR_EXEV10CPT_Pos    (11U)
#define _HRTIM_CPT1CR_EXEV10CPT_Msk    (0x1UL << _HRTIM_CPT1CR_EXEV10CPT_Pos)
#define _HRTIM_CPT1CR_EXEV10CPT        _HRTIM_CPT1CR_EXEV10CPT_Msk
#define _HRTIM_CPT1CR_TA1SET_Pos       (12U)
#define _HRTIM_CPT1CR_TA1SET_Msk       (0x1UL << _HRTIM_CPT1CR_TA1SET_Pos)
#define _HRTIM_CPT1CR_TA1SET           _HRTIM_CPT1CR_TA1SET_Msk
#define _HRTIM_CPT1CR_TA1RST_Pos       (13U)
#define _HRTIM_CPT1CR_TA1RST_Msk       (0x1UL << _HRTIM_CPT1CR_TA1RST_Pos)
#define _HRTIM_CPT1CR_TA1RST           _HRTIM_CPT1CR_TA1RST_Msk
#define _HRTIM_CPT1CR_TIMACMP1_Pos     (14U)
#define _HRTIM_CPT1CR_TIMACMP1_Msk     (0x1UL << _HRTIM_CPT1CR_TIMACMP1_Pos)
#define _HRTIM_CPT1CR_TIMACMP1         _HRTIM_CPT1CR_TIMACMP1_Msk
#define _HRTIM_CPT1CR_TIMACMP2_Pos     (15U)
#define _HRTIM_CPT1CR_TIMACMP2_Msk     (0x1UL << _HRTIM_CPT1CR_TIMACMP2_Pos)
#define _HRTIM_CPT1CR_TIMACMP2         _HRTIM_CPT1CR_TIMACMP2_Msk
#define _HRTIM_CPT1CR_TB1SET_Pos       (16U)
#define _HRTIM_CPT1CR_TB1SET_Msk       (0x1UL << _HRTIM_CPT1CR_TB1SET_Pos)
#define _HRTIM_CPT1CR_TB1SET           _HRTIM_CPT1CR_TB1SET_Msk
#define _HRTIM_CPT1CR_TB1RST_Pos       (17U)
#define _HRTIM_CPT1CR_TB1RST_Msk       (0x1UL << _HRTIM_CPT1CR_TB1RST_Pos)
#define _HRTIM_CPT1CR_TB1RST           _HRTIM_CPT1CR_TB1RST_Msk
#define _HRTIM_CPT1CR_TIMBCMP1_Pos     (18U)
#define _HRTIM_CPT1CR_TIMBCMP1_Msk     (0x1UL << _HRTIM_CPT1CR_TIMBCMP1_Pos)
#define _HRTIM_CPT1CR_TIMBCMP1         _HRTIM_CPT1CR_TIMBCMP1_Msk
#define _HRTIM_CPT1CR_TIMBCMP2_Pos     (19U)
#define _HRTIM_CPT1CR_TIMBCMP2_Msk     (0x1UL << _HRTIM_CPT1CR_TIMBCMP2_Pos)
#define _HRTIM_CPT1CR_TIMBCMP2         _HRTIM_CPT1CR_TIMBCMP2_Msk
#define _HRTIM_CPT1CR_TC1SET_Pos       (20U)
#define _HRTIM_CPT1CR_TC1SET_Msk       (0x1UL << _HRTIM_CPT1CR_TC1SET_Pos)
#define _HRTIM_CPT1CR_TC1SET           _HRTIM_CPT1CR_TC1SET_Msk
#define _HRTIM_CPT1CR_TC1RST_Pos       (21U)
#define _HRTIM_CPT1CR_TC1RST_Msk       (0x1UL << _HRTIM_CPT1CR_TC1RST_Pos)
#define _HRTIM_CPT1CR_TC1RST           _HRTIM_CPT1CR_TC1RST_Msk
#define _HRTIM_CPT1CR_TIMCCMP1_Pos     (22U)
#define _HRTIM_CPT1CR_TIMCCMP1_Msk     (0x1UL << _HRTIM_CPT1CR_TIMCCMP1_Pos)
#define _HRTIM_CPT1CR_TIMCCMP1         _HRTIM_CPT1CR_TIMCCMP1_Msk
#define _HRTIM_CPT1CR_TIMCCMP2_Pos     (23U)
#define _HRTIM_CPT1CR_TIMCCMP2_Msk     (0x1UL << _HRTIM_CPT1CR_TIMCCMP2_Pos)
#define _HRTIM_CPT1CR_TIMCCMP2         _HRTIM_CPT1CR_TIMCCMP2_Msk
#define _HRTIM_CPT1CR_TD1SET_Pos       (24U)
#define _HRTIM_CPT1CR_TD1SET_Msk       (0x1UL << _HRTIM_CPT1CR_TD1SET_Pos)
#define _HRTIM_CPT1CR_TD1SET           _HRTIM_CPT1CR_TD1SET_Msk
#define _HRTIM_CPT1CR_TD1RST_Pos       (25U)
#define _HRTIM_CPT1CR_TD1RST_Msk       (0x1UL << _HRTIM_CPT1CR_TD1RST_Pos)
#define _HRTIM_CPT1CR_TD1RST           _HRTIM_CPT1CR_TD1RST_Msk
#define _HRTIM_CPT1CR_TIMDCMP1_Pos     (26U)
#define _HRTIM_CPT1CR_TIMDCMP1_Msk     (0x1UL << _HRTIM_CPT1CR_TIMDCMP1_Pos)
#define _HRTIM_CPT1CR_TIMDCMP1         _HRTIM_CPT1CR_TIMDCMP1_Msk
#define _HRTIM_CPT1CR_TIMDCMP2_Pos     (27U)
#define _HRTIM_CPT1CR_TIMDCMP2_Msk     (0x1UL << _HRTIM_CPT1CR_TIMDCMP2_Pos)
#define _HRTIM_CPT1CR_TIMDCMP2         _HRTIM_CPT1CR_TIMDCMP2_Msk
#define _HRTIM_CPT1CR_TE1SET_Pos       (28U)
#define _HRTIM_CPT1CR_TE1SET_Msk       (0x1UL << _HRTIM_CPT1CR_TE1SET_Pos)
#define _HRTIM_CPT1CR_TE1SET           _HRTIM_CPT1CR_TE1SET_Msk
#define _HRTIM_CPT1CR_TE1RST_Pos       (29U)
#define _HRTIM_CPT1CR_TE1RST_Msk       (0x1UL << _HRTIM_CPT1CR_TE1RST_Pos)
#define _HRTIM_CPT1CR_TE1RST           _HRTIM_CPT1CR_TE1RST_Msk
#define _HRTIM_CPT1CR_TIMECMP1_Pos     (30U)
#define _HRTIM_CPT1CR_TIMECMP1_Msk     (0x1UL << _HRTIM_CPT1CR_TIMECMP1_Pos)
#define _HRTIM_CPT1CR_TIMECMP1         _HRTIM_CPT1CR_TIMECMP1_Msk
#define _HRTIM_CPT1CR_TIMECMP2_Pos     (31U)
#define _HRTIM_CPT1CR_TIMECMP2_Msk     (0x1UL << _HRTIM_CPT1CR_TIMECMP2_Pos)
#define _HRTIM_CPT1CR_TIMECMP2         _HRTIM_CPT1CR_TIMECMP2_Msk
#define _HRTIM_CPT2CR_SWCPT_Pos        (0U)
#define _HRTIM_CPT2CR_SWCPT_Msk        (0x1UL << _HRTIM_CPT2CR_SWCPT_Pos)
#define _HRTIM_CPT2CR_SWCPT            _HRTIM_CPT2CR_SWCPT_Msk
#define _HRTIM_CPT2CR_UPDCPT_Pos       (1U)
#define _HRTIM_CPT2CR_UPDCPT_Msk       (0x1UL << _HRTIM_CPT2CR_UPDCPT_Pos)
#define _HRTIM_CPT2CR_UPDCPT           _HRTIM_CPT2CR_UPDCPT_Msk
#define _HRTIM_CPT2CR_EXEV1CPT_Pos     (2U)
#define _HRTIM_CPT2CR_EXEV1CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV1CPT_Pos)
#define _HRTIM_CPT2CR_EXEV1CPT         _HRTIM_CPT2CR_EXEV1CPT_Msk
#define _HRTIM_CPT2CR_EXEV2CPT_Pos     (3U)
#define _HRTIM_CPT2CR_EXEV2CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV2CPT_Pos)
#define _HRTIM_CPT2CR_EXEV2CPT         _HRTIM_CPT2CR_EXEV2CPT_Msk
#define _HRTIM_CPT2CR_EXEV3CPT_Pos     (4U)
#define _HRTIM_CPT2CR_EXEV3CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV3CPT_Pos)
#define _HRTIM_CPT2CR_EXEV3CPT         _HRTIM_CPT2CR_EXEV3CPT_Msk
#define _HRTIM_CPT2CR_EXEV4CPT_Pos     (5U)
#define _HRTIM_CPT2CR_EXEV4CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV4CPT_Pos)
#define _HRTIM_CPT2CR_EXEV4CPT         _HRTIM_CPT2CR_EXEV4CPT_Msk
#define _HRTIM_CPT2CR_EXEV5CPT_Pos     (6U)
#define _HRTIM_CPT2CR_EXEV5CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV5CPT_Pos)
#define _HRTIM_CPT2CR_EXEV5CPT         _HRTIM_CPT2CR_EXEV5CPT_Msk
#define _HRTIM_CPT2CR_EXEV6CPT_Pos     (7U)
#define _HRTIM_CPT2CR_EXEV6CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV6CPT_Pos)
#define _HRTIM_CPT2CR_EXEV6CPT         _HRTIM_CPT2CR_EXEV6CPT_Msk
#define _HRTIM_CPT2CR_EXEV7CPT_Pos     (8U)
#define _HRTIM_CPT2CR_EXEV7CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV7CPT_Pos)
#define _HRTIM_CPT2CR_EXEV7CPT         _HRTIM_CPT2CR_EXEV7CPT_Msk
#define _HRTIM_CPT2CR_EXEV8CPT_Pos     (9U)
#define _HRTIM_CPT2CR_EXEV8CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV8CPT_Pos)
#define _HRTIM_CPT2CR_EXEV8CPT         _HRTIM_CPT2CR_EXEV8CPT_Msk
#define _HRTIM_CPT2CR_EXEV9CPT_Pos     (10U)
#define _HRTIM_CPT2CR_EXEV9CPT_Msk     (0x1UL << _HRTIM_CPT2CR_EXEV9CPT_Pos)
#define _HRTIM_CPT2CR_EXEV9CPT         _HRTIM_CPT2CR_EXEV9CPT_Msk
#define _HRTIM_CPT2CR_EXEV10CPT_Pos    (11U)
#define _HRTIM_CPT2CR_EXEV10CPT_Msk    (0x1UL << _HRTIM_CPT2CR_EXEV10CPT_Pos)
#define _HRTIM_CPT2CR_EXEV10CPT        _HRTIM_CPT2CR_EXEV10CPT_Msk
#define _HRTIM_CPT2CR_TA1SET_Pos       (12U)
#define _HRTIM_CPT2CR_TA1SET_Msk       (0x1UL << _HRTIM_CPT2CR_TA1SET_Pos)
#define _HRTIM_CPT2CR_TA1SET           _HRTIM_CPT2CR_TA1SET_Msk
#define _HRTIM_CPT2CR_TA1RST_Pos       (13U)
#define _HRTIM_CPT2CR_TA1RST_Msk       (0x1UL << _HRTIM_CPT2CR_TA1RST_Pos)
#define _HRTIM_CPT2CR_TA1RST           _HRTIM_CPT2CR_TA1RST_Msk
#define _HRTIM_CPT2CR_TIMACMP1_Pos     (14U)
#define _HRTIM_CPT2CR_TIMACMP1_Msk     (0x1UL << _HRTIM_CPT2CR_TIMACMP1_Pos)
#define _HRTIM_CPT2CR_TIMACMP1         _HRTIM_CPT2CR_TIMACMP1_Msk
#define _HRTIM_CPT2CR_TIMACMP2_Pos     (15U)
#define _HRTIM_CPT2CR_TIMACMP2_Msk     (0x1UL << _HRTIM_CPT2CR_TIMACMP2_Pos)
#define _HRTIM_CPT2CR_TIMACMP2         _HRTIM_CPT2CR_TIMACMP2_Msk
#define _HRTIM_CPT2CR_TB1SET_Pos       (16U)
#define _HRTIM_CPT2CR_TB1SET_Msk       (0x1UL << _HRTIM_CPT2CR_TB1SET_Pos)
#define _HRTIM_CPT2CR_TB1SET           _HRTIM_CPT2CR_TB1SET_Msk
#define _HRTIM_CPT2CR_TB1RST_Pos       (17U)
#define _HRTIM_CPT2CR_TB1RST_Msk       (0x1UL << _HRTIM_CPT2CR_TB1RST_Pos)
#define _HRTIM_CPT2CR_TB1RST           _HRTIM_CPT2CR_TB1RST_Msk
#define _HRTIM_CPT2CR_TIMBCMP1_Pos     (18U)
#define _HRTIM_CPT2CR_TIMBCMP1_Msk     (0x1UL << _HRTIM_CPT2CR_TIMBCMP1_Pos)
#define _HRTIM_CPT2CR_TIMBCMP1         _HRTIM_CPT2CR_TIMBCMP1_Msk
#define _HRTIM_CPT2CR_TIMBCMP2_Pos     (19U)
#define _HRTIM_CPT2CR_TIMBCMP2_Msk     (0x1UL << _HRTIM_CPT2CR_TIMBCMP2_Pos)
#define _HRTIM_CPT2CR_TIMBCMP2         _HRTIM_CPT2CR_TIMBCMP2_Msk
#define _HRTIM_CPT2CR_TC1SET_Pos       (20U)
#define _HRTIM_CPT2CR_TC1SET_Msk       (0x1UL << _HRTIM_CPT2CR_TC1SET_Pos)
#define _HRTIM_CPT2CR_TC1SET           _HRTIM_CPT2CR_TC1SET_Msk
#define _HRTIM_CPT2CR_TC1RST_Pos       (21U)
#define _HRTIM_CPT2CR_TC1RST_Msk       (0x1UL << _HRTIM_CPT2CR_TC1RST_Pos)
#define _HRTIM_CPT2CR_TC1RST           _HRTIM_CPT2CR_TC1RST_Msk
#define _HRTIM_CPT2CR_TIMCCMP1_Pos     (22U)
#define _HRTIM_CPT2CR_TIMCCMP1_Msk     (0x1UL << _HRTIM_CPT2CR_TIMCCMP1_Pos)
#define _HRTIM_CPT2CR_TIMCCMP1         _HRTIM_CPT2CR_TIMCCMP1_Msk
#define _HRTIM_CPT2CR_TIMCCMP2_Pos     (23U)
#define _HRTIM_CPT2CR_TIMCCMP2_Msk     (0x1UL << _HRTIM_CPT2CR_TIMCCMP2_Pos)
#define _HRTIM_CPT2CR_TIMCCMP2         _HRTIM_CPT2CR_TIMCCMP2_Msk
#define _HRTIM_CPT2CR_TD1SET_Pos       (24U)
#define _HRTIM_CPT2CR_TD1SET_Msk       (0x1UL << _HRTIM_CPT2CR_TD1SET_Pos)
#define _HRTIM_CPT2CR_TD1SET           _HRTIM_CPT2CR_TD1SET_Msk
#define _HRTIM_CPT2CR_TD1RST_Pos       (25U)
#define _HRTIM_CPT2CR_TD1RST_Msk       (0x1UL << _HRTIM_CPT2CR_TD1RST_Pos)
#define _HRTIM_CPT2CR_TD1RST           _HRTIM_CPT2CR_TD1RST_Msk
#define _HRTIM_CPT2CR_TIMDCMP1_Pos     (26U)
#define _HRTIM_CPT2CR_TIMDCMP1_Msk     (0x1UL << _HRTIM_CPT2CR_TIMDCMP1_Pos)
#define _HRTIM_CPT2CR_TIMDCMP1         _HRTIM_CPT2CR_TIMDCMP1_Msk
#define _HRTIM_CPT2CR_TIMDCMP2_Pos     (27U)
#define _HRTIM_CPT2CR_TIMDCMP2_Msk     (0x1UL << _HRTIM_CPT2CR_TIMDCMP2_Pos)
#define _HRTIM_CPT2CR_TIMDCMP2         _HRTIM_CPT2CR_TIMDCMP2_Msk
#define _HRTIM_CPT2CR_TE1SET_Pos       (28U)
#define _HRTIM_CPT2CR_TE1SET_Msk       (0x1UL << _HRTIM_CPT2CR_TE1SET_Pos)
#define _HRTIM_CPT2CR_TE1SET           _HRTIM_CPT2CR_TE1SET_Msk
#define _HRTIM_CPT2CR_TE1RST_Pos       (29U)
#define _HRTIM_CPT2CR_TE1RST_Msk       (0x1UL << _HRTIM_CPT2CR_TE1RST_Pos)
#define _HRTIM_CPT2CR_TE1RST           _HRTIM_CPT2CR_TE1RST_Msk
#define _HRTIM_CPT2CR_TIMECMP1_Pos     (30U)
#define _HRTIM_CPT2CR_TIMECMP1_Msk     (0x1UL << _HRTIM_CPT2CR_TIMECMP1_Pos)
#define _HRTIM_CPT2CR_TIMECMP1         _HRTIM_CPT2CR_TIMECMP1_Msk
#define _HRTIM_CPT2CR_TIMECMP2_Pos     (31U)
#define _HRTIM_CPT2CR_TIMECMP2_Msk     (0x1UL << _HRTIM_CPT2CR_TIMECMP2_Pos)
#define _HRTIM_CPT2CR_TIMECMP2         _HRTIM_CPT2CR_TIMECMP2_Msk
#define _HRTIM_OUTR_POL1_Pos           (1U)
#define _HRTIM_OUTR_POL1_Msk           (0x1UL << _HRTIM_OUTR_POL1_Pos)
#define _HRTIM_OUTR_POL1               _HRTIM_OUTR_POL1_Msk
#define _HRTIM_OUTR_IDLM1_Pos          (2U)
#define _HRTIM_OUTR_IDLM1_Msk          (0x1UL << _HRTIM_OUTR_IDLM1_Pos)
#define _HRTIM_OUTR_IDLM1              _HRTIM_OUTR_IDLM1_Msk
#define _HRTIM_OUTR_IDLES1_Pos         (3U)
#define _HRTIM_OUTR_IDLES1_Msk         (0x1UL << _HRTIM_OUTR_IDLES1_Pos)
#define _HRTIM_OUTR_IDLES1             _HRTIM_OUTR_IDLES1_Msk
#define _HRTIM_OUTR_FAULT1_Pos         (4U)
#define _HRTIM_OUTR_FAULT1_Msk         (0x3UL << _HRTIM_OUTR_FAULT1_Pos)
#define _HRTIM_OUTR_FAULT1             _HRTIM_OUTR_FAULT1_Msk
#define _HRTIM_OUTR_FAULT1_0           (0x1UL << _HRTIM_OUTR_FAULT1_Pos)
#define _HRTIM_OUTR_FAULT1_1           (0x2UL << _HRTIM_OUTR_FAULT1_Pos)
#define _HRTIM_OUTR_CHP1_Pos           (6U)
#define _HRTIM_OUTR_CHP1_Msk           (0x1UL << _HRTIM_OUTR_CHP1_Pos)
#define _HRTIM_OUTR_CHP1               _HRTIM_OUTR_CHP1_Msk
#define _HRTIM_OUTR_DIDL1_Pos          (7U)
#define _HRTIM_OUTR_DIDL1_Msk          (0x1UL << _HRTIM_OUTR_DIDL1_Pos)
#define _HRTIM_OUTR_DIDL1              _HRTIM_OUTR_DIDL1_Msk
#define _HRTIM_OUTR_DTEN_Pos           (8U)
#define _HRTIM_OUTR_DTEN_Msk           (0x1UL << _HRTIM_OUTR_DTEN_Pos)
#define _HRTIM_OUTR_DTEN               _HRTIM_OUTR_DTEN_Msk
#define _HRTIM_OUTR_DLYPRTEN_Pos       (9U)
#define _HRTIM_OUTR_DLYPRTEN_Msk       (0x1UL << _HRTIM_OUTR_DLYPRTEN_Pos)
#define _HRTIM_OUTR_DLYPRTEN           _HRTIM_OUTR_DLYPRTEN_Msk
#define _HRTIM_OUTR_DLYPRT_Pos         (10U)
#define _HRTIM_OUTR_DLYPRT_Msk         (0x7UL << _HRTIM_OUTR_DLYPRT_Pos)
#define _HRTIM_OUTR_DLYPRT             _HRTIM_OUTR_DLYPRT_Msk
#define _HRTIM_OUTR_DLYPRT_0           (0x1UL << _HRTIM_OUTR_DLYPRT_Pos)
#define _HRTIM_OUTR_DLYPRT_1           (0x2UL << _HRTIM_OUTR_DLYPRT_Pos)
#define _HRTIM_OUTR_DLYPRT_2           (0x4UL << _HRTIM_OUTR_DLYPRT_Pos)
#define _HRTIM_OUTR_POL2_Pos           (17U)
#define _HRTIM_OUTR_POL2_Msk           (0x1UL << _HRTIM_OUTR_POL2_Pos)
#define _HRTIM_OUTR_POL2               _HRTIM_OUTR_POL2_Msk
#define _HRTIM_OUTR_IDLM2_Pos          (18U)
#define _HRTIM_OUTR_IDLM2_Msk          (0x1UL << _HRTIM_OUTR_IDLM2_Pos)
#define _HRTIM_OUTR_IDLM2              _HRTIM_OUTR_IDLM2_Msk
#define _HRTIM_OUTR_IDLES2_Pos         (19U)
#define _HRTIM_OUTR_IDLES2_Msk         (0x1UL << _HRTIM_OUTR_IDLES2_Pos)
#define _HRTIM_OUTR_IDLES2             _HRTIM_OUTR_IDLES2_Msk
#define _HRTIM_OUTR_FAULT2_Pos         (20U)
#define _HRTIM_OUTR_FAULT2_Msk         (0x3UL << _HRTIM_OUTR_FAULT2_Pos)
#define _HRTIM_OUTR_FAULT2             _HRTIM_OUTR_FAULT2_Msk
#define _HRTIM_OUTR_FAULT2_0           (0x1UL << _HRTIM_OUTR_FAULT2_Pos)
#define _HRTIM_OUTR_FAULT2_1           (0x2UL << _HRTIM_OUTR_FAULT2_Pos)
#define _HRTIM_OUTR_CHP2_Pos           (22U)
#define _HRTIM_OUTR_CHP2_Msk           (0x1UL << _HRTIM_OUTR_CHP2_Pos)
#define _HRTIM_OUTR_CHP2               _HRTIM_OUTR_CHP2_Msk
#define _HRTIM_OUTR_DIDL2_Pos          (23U)
#define _HRTIM_OUTR_DIDL2_Msk          (0x1UL << _HRTIM_OUTR_DIDL2_Pos)
#define _HRTIM_OUTR_DIDL2              _HRTIM_OUTR_DIDL2_Msk
#define _HRTIM_FLTR_FLT1EN_Pos         (0U)
#define _HRTIM_FLTR_FLT1EN_Msk         (0x1UL << _HRTIM_FLTR_FLT1EN_Pos)
#define _HRTIM_FLTR_FLT1EN             _HRTIM_FLTR_FLT1EN_Msk
#define _HRTIM_FLTR_FLT2EN_Pos         (1U)
#define _HRTIM_FLTR_FLT2EN_Msk         (0x1UL << _HRTIM_FLTR_FLT2EN_Pos)
#define _HRTIM_FLTR_FLT2EN             _HRTIM_FLTR_FLT2EN_Msk
#define _HRTIM_FLTR_FLT3EN_Pos         (2U)
#define _HRTIM_FLTR_FLT3EN_Msk         (0x1UL << _HRTIM_FLTR_FLT3EN_Pos)
#define _HRTIM_FLTR_FLT3EN             _HRTIM_FLTR_FLT3EN_Msk
#define _HRTIM_FLTR_FLT4EN_Pos         (3U)
#define _HRTIM_FLTR_FLT4EN_Msk         (0x1UL << _HRTIM_FLTR_FLT4EN_Pos)
#define _HRTIM_FLTR_FLT4EN             _HRTIM_FLTR_FLT4EN_Msk
#define _HRTIM_FLTR_FLT5EN_Pos         (4U)
#define _HRTIM_FLTR_FLT5EN_Msk         (0x1UL << _HRTIM_FLTR_FLT5EN_Pos)
#define _HRTIM_FLTR_FLT5EN             _HRTIM_FLTR_FLT5EN_Msk
#define _HRTIM_FLTR_FLTLCK_Pos         (31U)
#define _HRTIM_FLTR_FLTLCK_Msk         (0x1UL << _HRTIM_FLTR_FLTLCK_Pos)
#define _HRTIM_FLTR_FLTLCK             _HRTIM_FLTR_FLTLCK_Msk
#define _HRTIM_CR1_MUDIS_Pos           (0U)
#define _HRTIM_CR1_MUDIS_Msk           (0x1UL << _HRTIM_CR1_MUDIS_Pos)
#define _HRTIM_CR1_MUDIS               _HRTIM_CR1_MUDIS_Msk
#define _HRTIM_CR1_TAUDIS_Pos          (1U)
#define _HRTIM_CR1_TAUDIS_Msk          (0x1UL << _HRTIM_CR1_TAUDIS_Pos)
#define _HRTIM_CR1_TAUDIS              _HRTIM_CR1_TAUDIS_Msk
#define _HRTIM_CR1_TBUDIS_Pos          (2U)
#define _HRTIM_CR1_TBUDIS_Msk          (0x1UL << _HRTIM_CR1_TBUDIS_Pos)
#define _HRTIM_CR1_TBUDIS              _HRTIM_CR1_TBUDIS_Msk
#define _HRTIM_CR1_TCUDIS_Pos          (3U)
#define _HRTIM_CR1_TCUDIS_Msk          (0x1UL << _HRTIM_CR1_TCUDIS_Pos)
#define _HRTIM_CR1_TCUDIS              _HRTIM_CR1_TCUDIS_Msk
#define _HRTIM_CR1_TDUDIS_Pos          (4U)
#define _HRTIM_CR1_TDUDIS_Msk          (0x1UL << _HRTIM_CR1_TDUDIS_Pos)
#define _HRTIM_CR1_TDUDIS              _HRTIM_CR1_TDUDIS_Msk
#define _HRTIM_CR1_TEUDIS_Pos          (5U)
#define _HRTIM_CR1_TEUDIS_Msk          (0x1UL << _HRTIM_CR1_TEUDIS_Pos)
#define _HRTIM_CR1_TEUDIS              _HRTIM_CR1_TEUDIS_Msk
#define _HRTIM_CR1_ADC1USRC_Pos        (16U)
#define _HRTIM_CR1_ADC1USRC_Msk        (0x7UL << _HRTIM_CR1_ADC1USRC_Pos)
#define _HRTIM_CR1_ADC1USRC            _HRTIM_CR1_ADC1USRC_Msk
#define _HRTIM_CR1_ADC1USRC_0          (0x1UL << _HRTIM_CR1_ADC1USRC_Pos)
#define _HRTIM_CR1_ADC1USRC_1          (0x2UL << _HRTIM_CR1_ADC1USRC_Pos)
#define _HRTIM_CR1_ADC1USRC_2          (0x4UL << _HRTIM_CR1_ADC1USRC_Pos)
#define _HRTIM_CR1_ADC2USRC_Pos        (19U)
#define _HRTIM_CR1_ADC2USRC_Msk        (0x7UL << _HRTIM_CR1_ADC2USRC_Pos)
#define _HRTIM_CR1_ADC2USRC            _HRTIM_CR1_ADC2USRC_Msk
#define _HRTIM_CR1_ADC2USRC_0          (0x1UL << _HRTIM_CR1_ADC2USRC_Pos)
#define _HRTIM_CR1_ADC2USRC_1          (0x2UL << _HRTIM_CR1_ADC2USRC_Pos)
#define _HRTIM_CR1_ADC2USRC_2          (0x4UL << _HRTIM_CR1_ADC2USRC_Pos)
#define _HRTIM_CR1_ADC3USRC_Pos        (22U)
#define _HRTIM_CR1_ADC3USRC_Msk        (0x7UL << _HRTIM_CR1_ADC3USRC_Pos)
#define _HRTIM_CR1_ADC3USRC            _HRTIM_CR1_ADC3USRC_Msk
#define _HRTIM_CR1_ADC3USRC_0          (0x1UL << _HRTIM_CR1_ADC3USRC_Pos)
#define _HRTIM_CR1_ADC3USRC_1          (0x2UL << _HRTIM_CR1_ADC3USRC_Pos)
#define _HRTIM_CR1_ADC3USRC_2          (0x4UL << _HRTIM_CR1_ADC3USRC_Pos)
#define _HRTIM_CR1_ADC4USRC_Pos        (25U)
#define _HRTIM_CR1_ADC4USRC_Msk        (0x7UL << _HRTIM_CR1_ADC4USRC_Pos)
#define _HRTIM_CR1_ADC4USRC            _HRTIM_CR1_ADC4USRC_Msk
#define _HRTIM_CR1_ADC4USRC_0          (0x1UL << _HRTIM_CR1_ADC4USRC_Pos)
#define _HRTIM_CR1_ADC4USRC_1          (0x2UL << _HRTIM_CR1_ADC4USRC_Pos)
#define _HRTIM_CR1_ADC4USRC_2          (0x0UL << _HRTIM_CR1_ADC4USRC_Pos)
#define _HRTIM_CR2_MSWU_Pos            (0U)
#define _HRTIM_CR2_MSWU_Msk            (0x1UL << _HRTIM_CR2_MSWU_Pos)
#define _HRTIM_CR2_MSWU                _HRTIM_CR2_MSWU_Msk
#define _HRTIM_CR2_TASWU_Pos           (1U)
#define _HRTIM_CR2_TASWU_Msk           (0x1UL << _HRTIM_CR2_TASWU_Pos)
#define _HRTIM_CR2_TASWU               _HRTIM_CR2_TASWU_Msk
#define _HRTIM_CR2_TBSWU_Pos           (2U)
#define _HRTIM_CR2_TBSWU_Msk           (0x1UL << _HRTIM_CR2_TBSWU_Pos)
#define _HRTIM_CR2_TBSWU               _HRTIM_CR2_TBSWU_Msk
#define _HRTIM_CR2_TCSWU_Pos           (3U)
#define _HRTIM_CR2_TCSWU_Msk           (0x1UL << _HRTIM_CR2_TCSWU_Pos)
#define _HRTIM_CR2_TCSWU               _HRTIM_CR2_TCSWU_Msk
#define _HRTIM_CR2_TDSWU_Pos           (4U)
#define _HRTIM_CR2_TDSWU_Msk           (0x1UL << _HRTIM_CR2_TDSWU_Pos)
#define _HRTIM_CR2_TDSWU               _HRTIM_CR2_TDSWU_Msk
#define _HRTIM_CR2_TESWU_Pos           (5U)
#define _HRTIM_CR2_TESWU_Msk           (0x1UL << _HRTIM_CR2_TESWU_Pos)
#define _HRTIM_CR2_TESWU               _HRTIM_CR2_TESWU_Msk
#define _HRTIM_CR2_MRST_Pos            (8U)
#define _HRTIM_CR2_MRST_Msk            (0x1UL << _HRTIM_CR2_MRST_Pos)
#define _HRTIM_CR2_MRST                _HRTIM_CR2_MRST_Msk
#define _HRTIM_CR2_TARST_Pos           (9U)
#define _HRTIM_CR2_TARST_Msk           (0x1UL << _HRTIM_CR2_TARST_Pos)
#define _HRTIM_CR2_TARST               _HRTIM_CR2_TARST_Msk
#define _HRTIM_CR2_TBRST_Pos           (10U)
#define _HRTIM_CR2_TBRST_Msk           (0x1UL << _HRTIM_CR2_TBRST_Pos)
#define _HRTIM_CR2_TBRST               _HRTIM_CR2_TBRST_Msk
#define _HRTIM_CR2_TCRST_Pos           (11U)
#define _HRTIM_CR2_TCRST_Msk           (0x1UL << _HRTIM_CR2_TCRST_Pos)
#define _HRTIM_CR2_TCRST               _HRTIM_CR2_TCRST_Msk
#define _HRTIM_CR2_TDRST_Pos           (12U)
#define _HRTIM_CR2_TDRST_Msk           (0x1UL << _HRTIM_CR2_TDRST_Pos)
#define _HRTIM_CR2_TDRST               _HRTIM_CR2_TDRST_Msk
#define _HRTIM_CR2_TERST_Pos           (13U)
#define _HRTIM_CR2_TERST_Msk           (0x1UL << _HRTIM_CR2_TERST_Pos)
#define _HRTIM_CR2_TERST               _HRTIM_CR2_TERST_Msk
#define _HRTIM_ISR_FLT1_Pos            (0U)
#define _HRTIM_ISR_FLT1_Msk            (0x1UL << _HRTIM_ISR_FLT1_Pos)
#define _HRTIM_ISR_FLT1                _HRTIM_ISR_FLT1_Msk
#define _HRTIM_ISR_FLT2_Pos            (1U)
#define _HRTIM_ISR_FLT2_Msk            (0x1UL << _HRTIM_ISR_FLT2_Pos)
#define _HRTIM_ISR_FLT2                _HRTIM_ISR_FLT2_Msk
#define _HRTIM_ISR_FLT3_Pos            (2U)
#define _HRTIM_ISR_FLT3_Msk            (0x1UL << _HRTIM_ISR_FLT3_Pos)
#define _HRTIM_ISR_FLT3                _HRTIM_ISR_FLT3_Msk
#define _HRTIM_ISR_FLT4_Pos            (3U)
#define _HRTIM_ISR_FLT4_Msk            (0x1UL << _HRTIM_ISR_FLT4_Pos)
#define _HRTIM_ISR_FLT4                _HRTIM_ISR_FLT4_Msk
#define _HRTIM_ISR_FLT5_Pos            (4U)
#define _HRTIM_ISR_FLT5_Msk            (0x1UL << _HRTIM_ISR_FLT5_Pos)
#define _HRTIM_ISR_FLT5                _HRTIM_ISR_FLT5_Msk
#define _HRTIM_ISR_SYSFLT_Pos          (5U)
#define _HRTIM_ISR_SYSFLT_Msk          (0x1UL << _HRTIM_ISR_SYSFLT_Pos)
#define _HRTIM_ISR_SYSFLT              _HRTIM_ISR_SYSFLT_Msk
#define _HRTIM_ISR_BMPER_Pos           (17U)
#define _HRTIM_ISR_BMPER_Msk           (0x1UL << _HRTIM_ISR_BMPER_Pos)
#define _HRTIM_ISR_BMPER               _HRTIM_ISR_BMPER_Msk
#define _HRTIM_ICR_FLT1C_Pos           (0U)
#define _HRTIM_ICR_FLT1C_Msk           (0x1UL << _HRTIM_ICR_FLT1C_Pos)
#define _HRTIM_ICR_FLT1C               _HRTIM_ICR_FLT1C_Msk
#define _HRTIM_ICR_FLT2C_Pos           (1U)
#define _HRTIM_ICR_FLT2C_Msk           (0x1UL << _HRTIM_ICR_FLT2C_Pos)
#define _HRTIM_ICR_FLT2C               _HRTIM_ICR_FLT2C_Msk
#define _HRTIM_ICR_FLT3C_Pos           (2U)
#define _HRTIM_ICR_FLT3C_Msk           (0x1UL << _HRTIM_ICR_FLT3C_Pos)
#define _HRTIM_ICR_FLT3C               _HRTIM_ICR_FLT3C_Msk
#define _HRTIM_ICR_FLT4C_Pos           (3U)
#define _HRTIM_ICR_FLT4C_Msk           (0x1UL << _HRTIM_ICR_FLT4C_Pos)
#define _HRTIM_ICR_FLT4C               _HRTIM_ICR_FLT4C_Msk
#define _HRTIM_ICR_FLT5C_Pos           (4U)
#define _HRTIM_ICR_FLT5C_Msk           (0x1UL << _HRTIM_ICR_FLT5C_Pos)
#define _HRTIM_ICR_FLT5C               _HRTIM_ICR_FLT5C_Msk
#define _HRTIM_ICR_SYSFLTC_Pos         (5U)
#define _HRTIM_ICR_SYSFLTC_Msk         (0x1UL << _HRTIM_ICR_SYSFLTC_Pos)
#define _HRTIM_ICR_SYSFLTC             _HRTIM_ICR_SYSFLTC_Msk
#define _HRTIM_ICR_BMPERC_Pos          (17U)
#define _HRTIM_ICR_BMPERC_Msk          (0x1UL << _HRTIM_ICR_BMPERC_Pos)
#define _HRTIM_ICR_BMPERC              _HRTIM_ICR_BMPERC_Msk
#define _HRTIM_IER_FLT1_Pos            (0U)
#define _HRTIM_IER_FLT1_Msk            (0x1UL << _HRTIM_IER_FLT1_Pos)
#define _HRTIM_IER_FLT1                _HRTIM_IER_FLT1_Msk
#define _HRTIM_IER_FLT2_Pos            (1U)
#define _HRTIM_IER_FLT2_Msk            (0x1UL << _HRTIM_IER_FLT2_Pos)
#define _HRTIM_IER_FLT2                _HRTIM_IER_FLT2_Msk
#define _HRTIM_IER_FLT3_Pos            (2U)
#define _HRTIM_IER_FLT3_Msk            (0x1UL << _HRTIM_IER_FLT3_Pos)
#define _HRTIM_IER_FLT3                _HRTIM_IER_FLT3_Msk
#define _HRTIM_IER_FLT4_Pos            (3U)
#define _HRTIM_IER_FLT4_Msk            (0x1UL << _HRTIM_IER_FLT4_Pos)
#define _HRTIM_IER_FLT4                _HRTIM_IER_FLT4_Msk
#define _HRTIM_IER_FLT5_Pos            (4U)
#define _HRTIM_IER_FLT5_Msk            (0x1UL << _HRTIM_IER_FLT5_Pos)
#define _HRTIM_IER_FLT5                _HRTIM_IER_FLT5_Msk
#define _HRTIM_IER_SYSFLT_Pos          (5U)
#define _HRTIM_IER_SYSFLT_Msk          (0x1UL << _HRTIM_IER_SYSFLT_Pos)
#define _HRTIM_IER_SYSFLT              _HRTIM_IER_SYSFLT_Msk
#define _HRTIM_IER_BMPER_Pos           (17U)
#define _HRTIM_IER_BMPER_Msk           (0x1UL << _HRTIM_IER_BMPER_Pos)
#define _HRTIM_IER_BMPER               _HRTIM_IER_BMPER_Msk
#define _HRTIM_OENR_TA1OEN_Pos         (0U)
#define _HRTIM_OENR_TA1OEN_Msk         (0x1UL << _HRTIM_OENR_TA1OEN_Pos)
#define _HRTIM_OENR_TA1OEN             _HRTIM_OENR_TA1OEN_Msk
#define _HRTIM_OENR_TA2OEN_Pos         (1U)
#define _HRTIM_OENR_TA2OEN_Msk         (0x1UL << _HRTIM_OENR_TA2OEN_Pos)
#define _HRTIM_OENR_TA2OEN             _HRTIM_OENR_TA2OEN_Msk
#define _HRTIM_OENR_TB1OEN_Pos         (2U)
#define _HRTIM_OENR_TB1OEN_Msk         (0x1UL << _HRTIM_OENR_TB1OEN_Pos)
#define _HRTIM_OENR_TB1OEN             _HRTIM_OENR_TB1OEN_Msk
#define _HRTIM_OENR_TB2OEN_Pos         (3U)
#define _HRTIM_OENR_TB2OEN_Msk         (0x1UL << _HRTIM_OENR_TB2OEN_Pos)
#define _HRTIM_OENR_TB2OEN             _HRTIM_OENR_TB2OEN_Msk
#define _HRTIM_OENR_TC1OEN_Pos         (4U)
#define _HRTIM_OENR_TC1OEN_Msk         (0x1UL << _HRTIM_OENR_TC1OEN_Pos)
#define _HRTIM_OENR_TC1OEN             _HRTIM_OENR_TC1OEN_Msk
#define _HRTIM_OENR_TC2OEN_Pos         (5U)
#define _HRTIM_OENR_TC2OEN_Msk         (0x1UL << _HRTIM_OENR_TC2OEN_Pos)
#define _HRTIM_OENR_TC2OEN             _HRTIM_OENR_TC2OEN_Msk
#define _HRTIM_OENR_TD1OEN_Pos         (6U)
#define _HRTIM_OENR_TD1OEN_Msk         (0x1UL << _HRTIM_OENR_TD1OEN_Pos)
#define _HRTIM_OENR_TD1OEN             _HRTIM_OENR_TD1OEN_Msk
#define _HRTIM_OENR_TD2OEN_Pos         (7U)
#define _HRTIM_OENR_TD2OEN_Msk         (0x1UL << _HRTIM_OENR_TD2OEN_Pos)
#define _HRTIM_OENR_TD2OEN             _HRTIM_OENR_TD2OEN_Msk
#define _HRTIM_OENR_TE1OEN_Pos         (8U)
#define _HRTIM_OENR_TE1OEN_Msk         (0x1UL << _HRTIM_OENR_TE1OEN_Pos)
#define _HRTIM_OENR_TE1OEN             _HRTIM_OENR_TE1OEN_Msk
#define _HRTIM_OENR_TE2OEN_Pos         (9U)
#define _HRTIM_OENR_TE2OEN_Msk         (0x1UL << _HRTIM_OENR_TE2OEN_Pos)
#define _HRTIM_OENR_TE2OEN             _HRTIM_OENR_TE2OEN_Msk
#define _HRTIM_ODISR_TA1ODIS_Pos       (0U)
#define _HRTIM_ODISR_TA1ODIS_Msk       (0x1UL << _HRTIM_ODISR_TA1ODIS_Pos)
#define _HRTIM_ODISR_TA1ODIS           _HRTIM_ODISR_TA1ODIS_Msk
#define _HRTIM_ODISR_TA2ODIS_Pos       (1U)
#define _HRTIM_ODISR_TA2ODIS_Msk       (0x1UL << _HRTIM_ODISR_TA2ODIS_Pos)
#define _HRTIM_ODISR_TA2ODIS           _HRTIM_ODISR_TA2ODIS_Msk
#define _HRTIM_ODISR_TB1ODIS_Pos       (2U)
#define _HRTIM_ODISR_TB1ODIS_Msk       (0x1UL << _HRTIM_ODISR_TB1ODIS_Pos)
#define _HRTIM_ODISR_TB1ODIS           _HRTIM_ODISR_TB1ODIS_Msk
#define _HRTIM_ODISR_TB2ODIS_Pos       (3U)
#define _HRTIM_ODISR_TB2ODIS_Msk       (0x1UL << _HRTIM_ODISR_TB2ODIS_Pos)
#define _HRTIM_ODISR_TB2ODIS           _HRTIM_ODISR_TB2ODIS_Msk
#define _HRTIM_ODISR_TC1ODIS_Pos       (4U)
#define _HRTIM_ODISR_TC1ODIS_Msk       (0x1UL << _HRTIM_ODISR_TC1ODIS_Pos)
#define _HRTIM_ODISR_TC1ODIS           _HRTIM_ODISR_TC1ODIS_Msk
#define _HRTIM_ODISR_TC2ODIS_Pos       (5U)
#define _HRTIM_ODISR_TC2ODIS_Msk       (0x1UL << _HRTIM_ODISR_TC2ODIS_Pos)
#define _HRTIM_ODISR_TC2ODIS           _HRTIM_ODISR_TC2ODIS_Msk
#define _HRTIM_ODISR_TD1ODIS_Pos       (6U)
#define _HRTIM_ODISR_TD1ODIS_Msk       (0x1UL << _HRTIM_ODISR_TD1ODIS_Pos)
#define _HRTIM_ODISR_TD1ODIS           _HRTIM_ODISR_TD1ODIS_Msk
#define _HRTIM_ODISR_TD2ODIS_Pos       (7U)
#define _HRTIM_ODISR_TD2ODIS_Msk       (0x1UL << _HRTIM_ODISR_TD2ODIS_Pos)
#define _HRTIM_ODISR_TD2ODIS           _HRTIM_ODISR_TD2ODIS_Msk
#define _HRTIM_ODISR_TE1ODIS_Pos       (8U)
#define _HRTIM_ODISR_TE1ODIS_Msk       (0x1UL << _HRTIM_ODISR_TE1ODIS_Pos)
#define _HRTIM_ODISR_TE1ODIS           _HRTIM_ODISR_TE1ODIS_Msk
#define _HRTIM_ODISR_TE2ODIS_Pos       (9U)
#define _HRTIM_ODISR_TE2ODIS_Msk       (0x1UL << _HRTIM_ODISR_TE2ODIS_Pos)
#define _HRTIM_ODISR_TE2ODIS           _HRTIM_ODISR_TE2ODIS_Msk
#define _HRTIM_ODSR_TA1ODS_Pos         (0U)
#define _HRTIM_ODSR_TA1ODS_Msk         (0x1UL << _HRTIM_ODSR_TA1ODS_Pos)
#define _HRTIM_ODSR_TA1ODS             _HRTIM_ODSR_TA1ODS_Msk
#define _HRTIM_ODSR_TA2ODS_Pos         (1U)
#define _HRTIM_ODSR_TA2ODS_Msk         (0x1UL << _HRTIM_ODSR_TA2ODS_Pos)
#define _HRTIM_ODSR_TA2ODS             _HRTIM_ODSR_TA2ODS_Msk
#define _HRTIM_ODSR_TB1ODS_Pos         (2U)
#define _HRTIM_ODSR_TB1ODS_Msk         (0x1UL << _HRTIM_ODSR_TB1ODS_Pos)
#define _HRTIM_ODSR_TB1ODS             _HRTIM_ODSR_TB1ODS_Msk
#define _HRTIM_ODSR_TB2ODS_Pos         (3U)
#define _HRTIM_ODSR_TB2ODS_Msk         (0x1UL << _HRTIM_ODSR_TB2ODS_Pos)
#define _HRTIM_ODSR_TB2ODS             _HRTIM_ODSR_TB2ODS_Msk
#define _HRTIM_ODSR_TC1ODS_Pos         (4U)
#define _HRTIM_ODSR_TC1ODS_Msk         (0x1UL << _HRTIM_ODSR_TC1ODS_Pos)
#define _HRTIM_ODSR_TC1ODS             _HRTIM_ODSR_TC1ODS_Msk
#define _HRTIM_ODSR_TC2ODS_Pos         (5U)
#define _HRTIM_ODSR_TC2ODS_Msk         (0x1UL << _HRTIM_ODSR_TC2ODS_Pos)
#define _HRTIM_ODSR_TC2ODS             _HRTIM_ODSR_TC2ODS_Msk
#define _HRTIM_ODSR_TD1ODS_Pos         (6U)
#define _HRTIM_ODSR_TD1ODS_Msk         (0x1UL << _HRTIM_ODSR_TD1ODS_Pos)
#define _HRTIM_ODSR_TD1ODS             _HRTIM_ODSR_TD1ODS_Msk
#define _HRTIM_ODSR_TD2ODS_Pos         (7U)
#define _HRTIM_ODSR_TD2ODS_Msk         (0x1UL << _HRTIM_ODSR_TD2ODS_Pos)
#define _HRTIM_ODSR_TD2ODS             _HRTIM_ODSR_TD2ODS_Msk
#define _HRTIM_ODSR_TE1ODS_Pos         (8U)
#define _HRTIM_ODSR_TE1ODS_Msk         (0x1UL << _HRTIM_ODSR_TE1ODS_Pos)
#define _HRTIM_ODSR_TE1ODS             _HRTIM_ODSR_TE1ODS_Msk
#define _HRTIM_ODSR_TE2ODS_Pos         (9U)
#define _HRTIM_ODSR_TE2ODS_Msk         (0x1UL << _HRTIM_ODSR_TE2ODS_Pos)
#define _HRTIM_ODSR_TE2ODS             _HRTIM_ODSR_TE2ODS_Msk
#define _HRTIM_BMCR_BME_Pos            (0U)
#define _HRTIM_BMCR_BME_Msk            (0x1UL << _HRTIM_BMCR_BME_Pos)
#define _HRTIM_BMCR_BME                _HRTIM_BMCR_BME_Msk
#define _HRTIM_BMCR_BMOM_Pos           (1U)
#define _HRTIM_BMCR_BMOM_Msk           (0x1UL << _HRTIM_BMCR_BMOM_Pos)
#define _HRTIM_BMCR_BMOM               _HRTIM_BMCR_BMOM_Msk
#define _HRTIM_BMCR_BMCLK_Pos          (2U)
#define _HRTIM_BMCR_BMCLK_Msk          (0xFUL << _HRTIM_BMCR_BMCLK_Pos)
#define _HRTIM_BMCR_BMCLK              _HRTIM_BMCR_BMCLK_Msk
#define _HRTIM_BMCR_BMCLK_0            (0x1UL << _HRTIM_BMCR_BMCLK_Pos)
#define _HRTIM_BMCR_BMCLK_1            (0x2UL << _HRTIM_BMCR_BMCLK_Pos)
#define _HRTIM_BMCR_BMCLK_2            (0x4UL << _HRTIM_BMCR_BMCLK_Pos)
#define _HRTIM_BMCR_BMCLK_3            (0x8UL << _HRTIM_BMCR_BMCLK_Pos)
#define _HRTIM_BMCR_BMPRSC_Pos         (6U)
#define _HRTIM_BMCR_BMPRSC_Msk         (0xFUL << _HRTIM_BMCR_BMPRSC_Pos)
#define _HRTIM_BMCR_BMPRSC             _HRTIM_BMCR_BMPRSC_Msk
#define _HRTIM_BMCR_BMPRSC_0           (0x1UL << _HRTIM_BMCR_BMPRSC_Pos)
#define _HRTIM_BMCR_BMPRSC_1           (0x2UL << _HRTIM_BMCR_BMPRSC_Pos)
#define _HRTIM_BMCR_BMPRSC_2           (0x4UL << _HRTIM_BMCR_BMPRSC_Pos)
#define _HRTIM_BMCR_BMPRSC_3           (0x8UL << _HRTIM_BMCR_BMPRSC_Pos)
#define _HRTIM_BMCR_BMPREN_Pos         (10U)
#define _HRTIM_BMCR_BMPREN_Msk         (0x1UL << _HRTIM_BMCR_BMPREN_Pos)
#define _HRTIM_BMCR_BMPREN             _HRTIM_BMCR_BMPREN_Msk
#define _HRTIM_BMCR_MTBM_Pos           (16U)
#define _HRTIM_BMCR_MTBM_Msk           (0x1UL << _HRTIM_BMCR_MTBM_Pos)
#define _HRTIM_BMCR_MTBM               _HRTIM_BMCR_MTBM_Msk
#define _HRTIM_BMCR_TABM_Pos           (17U)
#define _HRTIM_BMCR_TABM_Msk           (0x1UL << _HRTIM_BMCR_TABM_Pos)
#define _HRTIM_BMCR_TABM               _HRTIM_BMCR_TABM_Msk
#define _HRTIM_BMCR_TBBM_Pos           (18U)
#define _HRTIM_BMCR_TBBM_Msk           (0x1UL << _HRTIM_BMCR_TBBM_Pos)
#define _HRTIM_BMCR_TBBM               _HRTIM_BMCR_TBBM_Msk
#define _HRTIM_BMCR_TCBM_Pos           (19U)
#define _HRTIM_BMCR_TCBM_Msk           (0x1UL << _HRTIM_BMCR_TCBM_Pos)
#define _HRTIM_BMCR_TCBM               _HRTIM_BMCR_TCBM_Msk
#define _HRTIM_BMCR_TDBM_Pos           (20U)
#define _HRTIM_BMCR_TDBM_Msk           (0x1UL << _HRTIM_BMCR_TDBM_Pos)
#define _HRTIM_BMCR_TDBM               _HRTIM_BMCR_TDBM_Msk
#define _HRTIM_BMCR_TEBM_Pos           (21U)
#define _HRTIM_BMCR_TEBM_Msk           (0x1UL << _HRTIM_BMCR_TEBM_Pos)
#define _HRTIM_BMCR_TEBM               _HRTIM_BMCR_TEBM_Msk
#define _HRTIM_BMCR_BMSTAT_Pos         (31U)
#define _HRTIM_BMCR_BMSTAT_Msk         (0x1UL << _HRTIM_BMCR_BMSTAT_Pos)
#define _HRTIM_BMCR_BMSTAT             _HRTIM_BMCR_BMSTAT_Msk
#define _HRTIM_BMTRGR_SW_Pos           (0U)
#define _HRTIM_BMTRGR_SW_Msk           (0x1UL << _HRTIM_BMTRGR_SW_Pos)
#define _HRTIM_BMTRGR_SW               _HRTIM_BMTRGR_SW_Msk
#define _HRTIM_BMTRGR_MSTRST_Pos       (1U)
#define _HRTIM_BMTRGR_MSTRST_Msk       (0x1UL << _HRTIM_BMTRGR_MSTRST_Pos)
#define _HRTIM_BMTRGR_MSTRST           _HRTIM_BMTRGR_MSTRST_Msk
#define _HRTIM_BMTRGR_MSTREP_Pos       (2U)
#define _HRTIM_BMTRGR_MSTREP_Msk       (0x1UL << _HRTIM_BMTRGR_MSTREP_Pos)
#define _HRTIM_BMTRGR_MSTREP           _HRTIM_BMTRGR_MSTREP_Msk
#define _HRTIM_BMTRGR_MSTCMP1_Pos      (3U)
#define _HRTIM_BMTRGR_MSTCMP1_Msk      (0x1UL << _HRTIM_BMTRGR_MSTCMP1_Pos)
#define _HRTIM_BMTRGR_MSTCMP1          _HRTIM_BMTRGR_MSTCMP1_Msk
#define _HRTIM_BMTRGR_MSTCMP2_Pos      (4U)
#define _HRTIM_BMTRGR_MSTCMP2_Msk      (0x1UL << _HRTIM_BMTRGR_MSTCMP2_Pos)
#define _HRTIM_BMTRGR_MSTCMP2          _HRTIM_BMTRGR_MSTCMP2_Msk
#define _HRTIM_BMTRGR_MSTCMP3_Pos      (5U)
#define _HRTIM_BMTRGR_MSTCMP3_Msk      (0x1UL << _HRTIM_BMTRGR_MSTCMP3_Pos)
#define _HRTIM_BMTRGR_MSTCMP3          _HRTIM_BMTRGR_MSTCMP3_Msk
#define _HRTIM_BMTRGR_MSTCMP4_Pos      (6U)
#define _HRTIM_BMTRGR_MSTCMP4_Msk      (0x1UL << _HRTIM_BMTRGR_MSTCMP4_Pos)
#define _HRTIM_BMTRGR_MSTCMP4          _HRTIM_BMTRGR_MSTCMP4_Msk
#define _HRTIM_BMTRGR_TARST_Pos        (7U)
#define _HRTIM_BMTRGR_TARST_Msk        (0x1UL << _HRTIM_BMTRGR_TARST_Pos)
#define _HRTIM_BMTRGR_TARST            _HRTIM_BMTRGR_TARST_Msk
#define _HRTIM_BMTRGR_TAREP_Pos        (8U)
#define _HRTIM_BMTRGR_TAREP_Msk        (0x1UL << _HRTIM_BMTRGR_TAREP_Pos)
#define _HRTIM_BMTRGR_TAREP            _HRTIM_BMTRGR_TAREP_Msk
#define _HRTIM_BMTRGR_TACMP1_Pos       (9U)
#define _HRTIM_BMTRGR_TACMP1_Msk       (0x1UL << _HRTIM_BMTRGR_TACMP1_Pos)
#define _HRTIM_BMTRGR_TACMP1           _HRTIM_BMTRGR_TACMP1_Msk
#define _HRTIM_BMTRGR_TACMP2_Pos       (10U)
#define _HRTIM_BMTRGR_TACMP2_Msk       (0x1UL << _HRTIM_BMTRGR_TACMP2_Pos)
#define _HRTIM_BMTRGR_TACMP2           _HRTIM_BMTRGR_TACMP2_Msk
#define _HRTIM_BMTRGR_TBRST_Pos        (11U)
#define _HRTIM_BMTRGR_TBRST_Msk        (0x1UL << _HRTIM_BMTRGR_TBRST_Pos)
#define _HRTIM_BMTRGR_TBRST            _HRTIM_BMTRGR_TBRST_Msk
#define _HRTIM_BMTRGR_TBREP_Pos        (12U)
#define _HRTIM_BMTRGR_TBREP_Msk        (0x1UL << _HRTIM_BMTRGR_TBREP_Pos)
#define _HRTIM_BMTRGR_TBREP            _HRTIM_BMTRGR_TBREP_Msk
#define _HRTIM_BMTRGR_TBCMP1_Pos       (13U)
#define _HRTIM_BMTRGR_TBCMP1_Msk       (0x1UL << _HRTIM_BMTRGR_TBCMP1_Pos)
#define _HRTIM_BMTRGR_TBCMP1           _HRTIM_BMTRGR_TBCMP1_Msk
#define _HRTIM_BMTRGR_TBCMP2_Pos       (14U)
#define _HRTIM_BMTRGR_TBCMP2_Msk       (0x1UL << _HRTIM_BMTRGR_TBCMP2_Pos)
#define _HRTIM_BMTRGR_TBCMP2           _HRTIM_BMTRGR_TBCMP2_Msk
#define _HRTIM_BMTRGR_TCRST_Pos        (15U)
#define _HRTIM_BMTRGR_TCRST_Msk        (0x1UL << _HRTIM_BMTRGR_TCRST_Pos)
#define _HRTIM_BMTRGR_TCRST            _HRTIM_BMTRGR_TCRST_Msk
#define _HRTIM_BMTRGR_TCREP_Pos        (16U)
#define _HRTIM_BMTRGR_TCREP_Msk        (0x1UL << _HRTIM_BMTRGR_TCREP_Pos)
#define _HRTIM_BMTRGR_TCREP            _HRTIM_BMTRGR_TCREP_Msk
#define _HRTIM_BMTRGR_TCCMP1_Pos       (17U)
#define _HRTIM_BMTRGR_TCCMP1_Msk       (0x1UL << _HRTIM_BMTRGR_TCCMP1_Pos)
#define _HRTIM_BMTRGR_TCCMP1           _HRTIM_BMTRGR_TCCMP1_Msk
#define _HRTIM_BMTRGR_TCCMP2_Pos       (18U)
#define _HRTIM_BMTRGR_TCCMP2_Msk       (0x1UL << _HRTIM_BMTRGR_TCCMP2_Pos)
#define _HRTIM_BMTRGR_TCCMP2           _HRTIM_BMTRGR_TCCMP2_Msk
#define _HRTIM_BMTRGR_TDRST_Pos        (19U)
#define _HRTIM_BMTRGR_TDRST_Msk        (0x1UL << _HRTIM_BMTRGR_TDRST_Pos)
#define _HRTIM_BMTRGR_TDRST            _HRTIM_BMTRGR_TDRST_Msk
#define _HRTIM_BMTRGR_TDREP_Pos        (20U)
#define _HRTIM_BMTRGR_TDREP_Msk        (0x1UL << _HRTIM_BMTRGR_TDREP_Pos)
#define _HRTIM_BMTRGR_TDREP            _HRTIM_BMTRGR_TDREP_Msk
#define _HRTIM_BMTRGR_TDCMP1_Pos       (21U)
#define _HRTIM_BMTRGR_TDCMP1_Msk       (0x1UL << _HRTIM_BMTRGR_TDCMP1_Pos)
#define _HRTIM_BMTRGR_TDCMP1           _HRTIM_BMTRGR_TDCMP1_Msk
#define _HRTIM_BMTRGR_TDCMP2_Pos       (22U)
#define _HRTIM_BMTRGR_TDCMP2_Msk       (0x1UL << _HRTIM_BMTRGR_TDCMP2_Pos)
#define _HRTIM_BMTRGR_TDCMP2           _HRTIM_BMTRGR_TDCMP2_Msk
#define _HRTIM_BMTRGR_TERST_Pos        (23U)
#define _HRTIM_BMTRGR_TERST_Msk        (0x1UL << _HRTIM_BMTRGR_TERST_Pos)
#define _HRTIM_BMTRGR_TERST            _HRTIM_BMTRGR_TERST_Msk
#define _HRTIM_BMTRGR_TEREP_Pos        (24U)
#define _HRTIM_BMTRGR_TEREP_Msk        (0x1UL << _HRTIM_BMTRGR_TEREP_Pos)
#define _HRTIM_BMTRGR_TEREP            _HRTIM_BMTRGR_TEREP_Msk
#define _HRTIM_BMTRGR_TECMP1_Pos       (25U)
#define _HRTIM_BMTRGR_TECMP1_Msk       (0x1UL << _HRTIM_BMTRGR_TECMP1_Pos)
#define _HRTIM_BMTRGR_TECMP1           _HRTIM_BMTRGR_TECMP1_Msk
#define _HRTIM_BMTRGR_TECMP2_Pos       (26U)
#define _HRTIM_BMTRGR_TECMP2_Msk       (0x1UL << _HRTIM_BMTRGR_TECMP2_Pos)
#define _HRTIM_BMTRGR_TECMP2           _HRTIM_BMTRGR_TECMP2_Msk
#define _HRTIM_BMTRGR_TAEEV7_Pos       (27U)
#define _HRTIM_BMTRGR_TAEEV7_Msk       (0x1UL << _HRTIM_BMTRGR_TAEEV7_Pos)
#define _HRTIM_BMTRGR_TAEEV7           _HRTIM_BMTRGR_TAEEV7_Msk
#define _HRTIM_BMTRGR_TDEEV8_Pos       (28U)
#define _HRTIM_BMTRGR_TDEEV8_Msk       (0x1UL << _HRTIM_BMTRGR_TDEEV8_Pos)
#define _HRTIM_BMTRGR_TDEEV8           _HRTIM_BMTRGR_TDEEV8_Msk
#define _HRTIM_BMTRGR_EEV7_Pos         (29U)
#define _HRTIM_BMTRGR_EEV7_Msk         (0x1UL << _HRTIM_BMTRGR_EEV7_Pos)
#define _HRTIM_BMTRGR_EEV7             _HRTIM_BMTRGR_EEV7_Msk
#define _HRTIM_BMTRGR_EEV8_Pos         (30U)
#define _HRTIM_BMTRGR_EEV8_Msk         (0x1UL << _HRTIM_BMTRGR_EEV8_Pos)
#define _HRTIM_BMTRGR_EEV8             _HRTIM_BMTRGR_EEV8_Msk
#define _HRTIM_BMTRGR_OCHPEV_Pos       (31U)
#define _HRTIM_BMTRGR_OCHPEV_Msk       (0x1UL << _HRTIM_BMTRGR_OCHPEV_Pos)
#define _HRTIM_BMTRGR_OCHPEV           _HRTIM_BMTRGR_OCHPEV_Msk
#define _HRTIM_BMCMPR_BMCMPR_Pos       (0U)
#define _HRTIM_BMCMPR_BMCMPR_Msk       (0xFFFFUL << _HRTIM_BMCMPR_BMCMPR_Pos)
#define _HRTIM_BMCMPR_BMCMPR           _HRTIM_BMCMPR_BMCMPR_Msk
#define _HRTIM_BMPER_BMPER_Pos         (0U)
#define _HRTIM_BMPER_BMPER_Msk         (0xFFFFUL << _HRTIM_BMPER_BMPER_Pos)
#define _HRTIM_BMPER_BMPER             _HRTIM_BMPER_BMPER_Msk
#define _HRTIM_EECR1_EE1SRC_Pos        (0U)
#define _HRTIM_EECR1_EE1SRC_Msk        (0x3UL << _HRTIM_EECR1_EE1SRC_Pos)
#define _HRTIM_EECR1_EE1SRC            _HRTIM_EECR1_EE1SRC_Msk
#define _HRTIM_EECR1_EE1SRC_0          (0x1UL << _HRTIM_EECR1_EE1SRC_Pos)
#define _HRTIM_EECR1_EE1SRC_1          (0x2UL << _HRTIM_EECR1_EE1SRC_Pos)
#define _HRTIM_EECR1_EE1POL_Pos        (2U)
#define _HRTIM_EECR1_EE1POL_Msk        (0x1UL << _HRTIM_EECR1_EE1POL_Pos)
#define _HRTIM_EECR1_EE1POL            _HRTIM_EECR1_EE1POL_Msk
#define _HRTIM_EECR1_EE1SNS_Pos        (3U)
#define _HRTIM_EECR1_EE1SNS_Msk        (0x3UL << _HRTIM_EECR1_EE1SNS_Pos)
#define _HRTIM_EECR1_EE1SNS            _HRTIM_EECR1_EE1SNS_Msk
#define _HRTIM_EECR1_EE1SNS_0          (0x1UL << _HRTIM_EECR1_EE1SNS_Pos)
#define _HRTIM_EECR1_EE1SNS_1          (0x2UL << _HRTIM_EECR1_EE1SNS_Pos)
#define _HRTIM_EECR1_EE1FAST_Pos       (5U)
#define _HRTIM_EECR1_EE1FAST_Msk       (0x1UL << _HRTIM_EECR1_EE1FAST_Pos)
#define _HRTIM_EECR1_EE1FAST           _HRTIM_EECR1_EE1FAST_Msk
#define _HRTIM_EECR1_EE2SRC_Pos        (6U)
#define _HRTIM_EECR1_EE2SRC_Msk        (0x3UL << _HRTIM_EECR1_EE2SRC_Pos)
#define _HRTIM_EECR1_EE2SRC            _HRTIM_EECR1_EE2SRC_Msk
#define _HRTIM_EECR1_EE2SRC_0          (0x1UL << _HRTIM_EECR1_EE2SRC_Pos)
#define _HRTIM_EECR1_EE2SRC_1          (0x2UL << _HRTIM_EECR1_EE2SRC_Pos)
#define _HRTIM_EECR1_EE2POL_Pos        (8U)
#define _HRTIM_EECR1_EE2POL_Msk        (0x1UL << _HRTIM_EECR1_EE2POL_Pos)
#define _HRTIM_EECR1_EE2POL            _HRTIM_EECR1_EE2POL_Msk
#define _HRTIM_EECR1_EE2SNS_Pos        (9U)
#define _HRTIM_EECR1_EE2SNS_Msk        (0x3UL << _HRTIM_EECR1_EE2SNS_Pos)
#define _HRTIM_EECR1_EE2SNS            _HRTIM_EECR1_EE2SNS_Msk
#define _HRTIM_EECR1_EE2SNS_0          (0x1UL << _HRTIM_EECR1_EE2SNS_Pos)
#define _HRTIM_EECR1_EE2SNS_1          (0x2UL << _HRTIM_EECR1_EE2SNS_Pos)
#define _HRTIM_EECR1_EE2FAST_Pos       (11U)
#define _HRTIM_EECR1_EE2FAST_Msk       (0x1UL << _HRTIM_EECR1_EE2FAST_Pos)
#define _HRTIM_EECR1_EE2FAST           _HRTIM_EECR1_EE2FAST_Msk
#define _HRTIM_EECR1_EE3SRC_Pos        (12U)
#define _HRTIM_EECR1_EE3SRC_Msk        (0x3UL << _HRTIM_EECR1_EE3SRC_Pos)
#define _HRTIM_EECR1_EE3SRC            _HRTIM_EECR1_EE3SRC_Msk
#define _HRTIM_EECR1_EE3SRC_0          (0x1UL << _HRTIM_EECR1_EE3SRC_Pos)
#define _HRTIM_EECR1_EE3SRC_1          (0x2UL << _HRTIM_EECR1_EE3SRC_Pos)
#define _HRTIM_EECR1_EE3POL_Pos        (14U)
#define _HRTIM_EECR1_EE3POL_Msk        (0x1UL << _HRTIM_EECR1_EE3POL_Pos)
#define _HRTIM_EECR1_EE3POL            _HRTIM_EECR1_EE3POL_Msk
#define _HRTIM_EECR1_EE3SNS_Pos        (15U)
#define _HRTIM_EECR1_EE3SNS_Msk        (0x3UL << _HRTIM_EECR1_EE3SNS_Pos)
#define _HRTIM_EECR1_EE3SNS            _HRTIM_EECR1_EE3SNS_Msk
#define _HRTIM_EECR1_EE3SNS_0          (0x1UL << _HRTIM_EECR1_EE3SNS_Pos)
#define _HRTIM_EECR1_EE3SNS_1          (0x2UL << _HRTIM_EECR1_EE3SNS_Pos)
#define _HRTIM_EECR1_EE3FAST_Pos       (17U)
#define _HRTIM_EECR1_EE3FAST_Msk       (0x1UL << _HRTIM_EECR1_EE3FAST_Pos)
#define _HRTIM_EECR1_EE3FAST           _HRTIM_EECR1_EE3FAST_Msk
#define _HRTIM_EECR1_EE4SRC_Pos        (18U)
#define _HRTIM_EECR1_EE4SRC_Msk        (0x3UL << _HRTIM_EECR1_EE4SRC_Pos)
#define _HRTIM_EECR1_EE4SRC            _HRTIM_EECR1_EE4SRC_Msk
#define _HRTIM_EECR1_EE4SRC_0          (0x1UL << _HRTIM_EECR1_EE4SRC_Pos)
#define _HRTIM_EECR1_EE4SRC_1          (0x2UL << _HRTIM_EECR1_EE4SRC_Pos)
#define _HRTIM_EECR1_EE4POL_Pos        (20U)
#define _HRTIM_EECR1_EE4POL_Msk        (0x1UL << _HRTIM_EECR1_EE4POL_Pos)
#define _HRTIM_EECR1_EE4POL            _HRTIM_EECR1_EE4POL_Msk
#define _HRTIM_EECR1_EE4SNS_Pos        (21U)
#define _HRTIM_EECR1_EE4SNS_Msk        (0x3UL << _HRTIM_EECR1_EE4SNS_Pos)
#define _HRTIM_EECR1_EE4SNS            _HRTIM_EECR1_EE4SNS_Msk
#define _HRTIM_EECR1_EE4SNS_0          (0x1UL << _HRTIM_EECR1_EE4SNS_Pos)
#define _HRTIM_EECR1_EE4SNS_1          (0x2UL << _HRTIM_EECR1_EE4SNS_Pos)
#define _HRTIM_EECR1_EE4FAST_Pos       (23U)
#define _HRTIM_EECR1_EE4FAST_Msk       (0x1UL << _HRTIM_EECR1_EE4FAST_Pos)
#define _HRTIM_EECR1_EE4FAST           _HRTIM_EECR1_EE4FAST_Msk
#define _HRTIM_EECR1_EE5SRC_Pos        (24U)
#define _HRTIM_EECR1_EE5SRC_Msk        (0x3UL << _HRTIM_EECR1_EE5SRC_Pos)
#define _HRTIM_EECR1_EE5SRC            _HRTIM_EECR1_EE5SRC_Msk
#define _HRTIM_EECR1_EE5SRC_0          (0x1UL << _HRTIM_EECR1_EE5SRC_Pos)
#define _HRTIM_EECR1_EE5SRC_1          (0x2UL << _HRTIM_EECR1_EE5SRC_Pos)
#define _HRTIM_EECR1_EE5POL_Pos        (26U)
#define _HRTIM_EECR1_EE5POL_Msk        (0x1UL << _HRTIM_EECR1_EE5POL_Pos)
#define _HRTIM_EECR1_EE5POL            _HRTIM_EECR1_EE5POL_Msk
#define _HRTIM_EECR1_EE5SNS_Pos        (27U)
#define _HRTIM_EECR1_EE5SNS_Msk        (0x3UL << _HRTIM_EECR1_EE5SNS_Pos)
#define _HRTIM_EECR1_EE5SNS            _HRTIM_EECR1_EE5SNS_Msk
#define _HRTIM_EECR1_EE5SNS_0          (0x1UL << _HRTIM_EECR1_EE5SNS_Pos)
#define _HRTIM_EECR1_EE5SNS_1          (0x2UL << _HRTIM_EECR1_EE5SNS_Pos)
#define _HRTIM_EECR1_EE5FAST_Pos       (29U)
#define _HRTIM_EECR1_EE5FAST_Msk       (0x1UL << _HRTIM_EECR1_EE5FAST_Pos)
#define _HRTIM_EECR1_EE5FAST           _HRTIM_EECR1_EE5FAST_Msk
#define _HRTIM_EECR2_EE6SRC_Pos        (0U)
#define _HRTIM_EECR2_EE6SRC_Msk        (0x3UL << _HRTIM_EECR2_EE6SRC_Pos)
#define _HRTIM_EECR2_EE6SRC            _HRTIM_EECR2_EE6SRC_Msk
#define _HRTIM_EECR2_EE6SRC_0          (0x1UL << _HRTIM_EECR2_EE6SRC_Pos)
#define _HRTIM_EECR2_EE6SRC_1          (0x2UL << _HRTIM_EECR2_EE6SRC_Pos)
#define _HRTIM_EECR2_EE6POL_Pos        (2U)
#define _HRTIM_EECR2_EE6POL_Msk        (0x1UL << _HRTIM_EECR2_EE6POL_Pos)
#define _HRTIM_EECR2_EE6POL            _HRTIM_EECR2_EE6POL_Msk
#define _HRTIM_EECR2_EE6SNS_Pos        (3U)
#define _HRTIM_EECR2_EE6SNS_Msk        (0x3UL << _HRTIM_EECR2_EE6SNS_Pos)
#define _HRTIM_EECR2_EE6SNS            _HRTIM_EECR2_EE6SNS_Msk
#define _HRTIM_EECR2_EE6SNS_0          (0x1UL << _HRTIM_EECR2_EE6SNS_Pos)
#define _HRTIM_EECR2_EE6SNS_1          (0x2UL << _HRTIM_EECR2_EE6SNS_Pos)
#define _HRTIM_EECR2_EE7SRC_Pos        (6U)
#define _HRTIM_EECR2_EE7SRC_Msk        (0x3UL << _HRTIM_EECR2_EE7SRC_Pos)
#define _HRTIM_EECR2_EE7SRC            _HRTIM_EECR2_EE7SRC_Msk
#define _HRTIM_EECR2_EE7SRC_0          (0x1UL << _HRTIM_EECR2_EE7SRC_Pos)
#define _HRTIM_EECR2_EE7SRC_1          (0x2UL << _HRTIM_EECR2_EE7SRC_Pos)
#define _HRTIM_EECR2_EE7POL_Pos        (8U)
#define _HRTIM_EECR2_EE7POL_Msk        (0x1UL << _HRTIM_EECR2_EE7POL_Pos)
#define _HRTIM_EECR2_EE7POL            _HRTIM_EECR2_EE7POL_Msk
#define _HRTIM_EECR2_EE7SNS_Pos        (9U)
#define _HRTIM_EECR2_EE7SNS_Msk        (0x3UL << _HRTIM_EECR2_EE7SNS_Pos)
#define _HRTIM_EECR2_EE7SNS            _HRTIM_EECR2_EE7SNS_Msk
#define _HRTIM_EECR2_EE7SNS_0          (0x1UL << _HRTIM_EECR2_EE7SNS_Pos)
#define _HRTIM_EECR2_EE7SNS_1          (0x2UL << _HRTIM_EECR2_EE7SNS_Pos)
#define _HRTIM_EECR2_EE8SRC_Pos        (12U)
#define _HRTIM_EECR2_EE8SRC_Msk        (0x3UL << _HRTIM_EECR2_EE8SRC_Pos)
#define _HRTIM_EECR2_EE8SRC            _HRTIM_EECR2_EE8SRC_Msk
#define _HRTIM_EECR2_EE8SRC_0          (0x1UL << _HRTIM_EECR2_EE8SRC_Pos)
#define _HRTIM_EECR2_EE8SRC_1          (0x2UL << _HRTIM_EECR2_EE8SRC_Pos)
#define _HRTIM_EECR2_EE8POL_Pos        (14U)
#define _HRTIM_EECR2_EE8POL_Msk        (0x1UL << _HRTIM_EECR2_EE8POL_Pos)
#define _HRTIM_EECR2_EE8POL            _HRTIM_EECR2_EE8POL_Msk
#define _HRTIM_EECR2_EE8SNS_Pos        (15U)
#define _HRTIM_EECR2_EE8SNS_Msk        (0x3UL << _HRTIM_EECR2_EE8SNS_Pos)
#define _HRTIM_EECR2_EE8SNS            _HRTIM_EECR2_EE8SNS_Msk
#define _HRTIM_EECR2_EE8SNS_0          (0x1UL << _HRTIM_EECR2_EE8SNS_Pos)
#define _HRTIM_EECR2_EE8SNS_1          (0x2UL << _HRTIM_EECR2_EE8SNS_Pos)
#define _HRTIM_EECR2_EE9SRC_Pos        (18U)
#define _HRTIM_EECR2_EE9SRC_Msk        (0x3UL << _HRTIM_EECR2_EE9SRC_Pos)
#define _HRTIM_EECR2_EE9SRC            _HRTIM_EECR2_EE9SRC_Msk
#define _HRTIM_EECR2_EE9SRC_0          (0x1UL << _HRTIM_EECR2_EE9SRC_Pos)
#define _HRTIM_EECR2_EE9SRC_1          (0x2UL << _HRTIM_EECR2_EE9SRC_Pos)
#define _HRTIM_EECR2_EE9POL_Pos        (20U)
#define _HRTIM_EECR2_EE9POL_Msk        (0x1UL << _HRTIM_EECR2_EE9POL_Pos)
#define _HRTIM_EECR2_EE9POL            _HRTIM_EECR2_EE9POL_Msk
#define _HRTIM_EECR2_EE9SNS_Pos        (21U)
#define _HRTIM_EECR2_EE9SNS_Msk        (0x3UL << _HRTIM_EECR2_EE9SNS_Pos)
#define _HRTIM_EECR2_EE9SNS            _HRTIM_EECR2_EE9SNS_Msk
#define _HRTIM_EECR2_EE9SNS_0          (0x1UL << _HRTIM_EECR2_EE9SNS_Pos)
#define _HRTIM_EECR2_EE9SNS_1          (0x2UL << _HRTIM_EECR2_EE9SNS_Pos)
#define _HRTIM_EECR2_EE10SRC_Pos       (24U)
#define _HRTIM_EECR2_EE10SRC_Msk       (0x3UL << _HRTIM_EECR2_EE10SRC_Pos)
#define _HRTIM_EECR2_EE10SRC           _HRTIM_EECR2_EE10SRC_Msk
#define _HRTIM_EECR2_EE10SRC_0         (0x1UL << _HRTIM_EECR2_EE10SRC_Pos)
#define _HRTIM_EECR2_EE10SRC_1         (0x2UL << _HRTIM_EECR2_EE10SRC_Pos)
#define _HRTIM_EECR2_EE10POL_Pos       (26U)
#define _HRTIM_EECR2_EE10POL_Msk       (0x1UL << _HRTIM_EECR2_EE10POL_Pos)
#define _HRTIM_EECR2_EE10POL           _HRTIM_EECR2_EE10POL_Msk
#define _HRTIM_EECR2_EE10SNS_Pos       (27U)
#define _HRTIM_EECR2_EE10SNS_Msk       (0x3UL << _HRTIM_EECR2_EE10SNS_Pos)
#define _HRTIM_EECR2_EE10SNS           _HRTIM_EECR2_EE10SNS_Msk
#define _HRTIM_EECR2_EE10SNS_0         (0x1UL << _HRTIM_EECR2_EE10SNS_Pos)
#define _HRTIM_EECR2_EE10SNS_1         (0x2UL << _HRTIM_EECR2_EE10SNS_Pos)
#define _HRTIM_EECR3_EE6F_Pos          (0U)
#define _HRTIM_EECR3_EE6F_Msk          (0xFUL << _HRTIM_EECR3_EE6F_Pos)
#define _HRTIM_EECR3_EE6F              _HRTIM_EECR3_EE6F_Msk
#define _HRTIM_EECR3_EE6F_0            (0x1UL << _HRTIM_EECR3_EE6F_Pos)
#define _HRTIM_EECR3_EE6F_1            (0x2UL << _HRTIM_EECR3_EE6F_Pos)
#define _HRTIM_EECR3_EE6F_2            (0x4UL << _HRTIM_EECR3_EE6F_Pos)
#define _HRTIM_EECR3_EE6F_3            (0x8UL << _HRTIM_EECR3_EE6F_Pos)
#define _HRTIM_EECR3_EE7F_Pos          (6U)
#define _HRTIM_EECR3_EE7F_Msk          (0xFUL << _HRTIM_EECR3_EE7F_Pos)
#define _HRTIM_EECR3_EE7F              _HRTIM_EECR3_EE7F_Msk
#define _HRTIM_EECR3_EE7F_0            (0x1UL << _HRTIM_EECR3_EE7F_Pos)
#define _HRTIM_EECR3_EE7F_1            (0x2UL << _HRTIM_EECR3_EE7F_Pos)
#define _HRTIM_EECR3_EE7F_2            (0x4UL << _HRTIM_EECR3_EE7F_Pos)
#define _HRTIM_EECR3_EE7F_3            (0x8UL << _HRTIM_EECR3_EE7F_Pos)
#define _HRTIM_EECR3_EE8F_Pos          (12U)
#define _HRTIM_EECR3_EE8F_Msk          (0xFUL << _HRTIM_EECR3_EE8F_Pos)
#define _HRTIM_EECR3_EE8F              _HRTIM_EECR3_EE8F_Msk
#define _HRTIM_EECR3_EE8F_0            (0x1UL << _HRTIM_EECR3_EE8F_Pos)
#define _HRTIM_EECR3_EE8F_1            (0x2UL << _HRTIM_EECR3_EE8F_Pos)
#define _HRTIM_EECR3_EE8F_2            (0x4UL << _HRTIM_EECR3_EE8F_Pos)
#define _HRTIM_EECR3_EE8F_3            (0x8UL << _HRTIM_EECR3_EE8F_Pos)
#define _HRTIM_EECR3_EE9F_Pos          (18U)
#define _HRTIM_EECR3_EE9F_Msk          (0xFUL << _HRTIM_EECR3_EE9F_Pos)
#define _HRTIM_EECR3_EE9F              _HRTIM_EECR3_EE9F_Msk
#define _HRTIM_EECR3_EE9F_0            (0x1UL << _HRTIM_EECR3_EE9F_Pos)
#define _HRTIM_EECR3_EE9F_1            (0x2UL << _HRTIM_EECR3_EE9F_Pos)
#define _HRTIM_EECR3_EE9F_2            (0x4UL << _HRTIM_EECR3_EE9F_Pos)
#define _HRTIM_EECR3_EE9F_3            (0x8UL << _HRTIM_EECR3_EE9F_Pos)
#define _HRTIM_EECR3_EE10F_Pos         (24U)
#define _HRTIM_EECR3_EE10F_Msk         (0xFUL << _HRTIM_EECR3_EE10F_Pos)
#define _HRTIM_EECR3_EE10F             _HRTIM_EECR3_EE10F_Msk
#define _HRTIM_EECR3_EE10F_0           (0x1UL << _HRTIM_EECR3_EE10F_Pos)
#define _HRTIM_EECR3_EE10F_1           (0x2UL << _HRTIM_EECR3_EE10F_Pos)
#define _HRTIM_EECR3_EE10F_2           (0x4UL << _HRTIM_EECR3_EE10F_Pos)
#define _HRTIM_EECR3_EE10F_3           (0x8UL << _HRTIM_EECR3_EE10F_Pos)
#define _HRTIM_EECR3_EEVSD_Pos         (30U)
#define _HRTIM_EECR3_EEVSD_Msk         (0x3UL << _HRTIM_EECR3_EEVSD_Pos)
#define _HRTIM_EECR3_EEVSD             _HRTIM_EECR3_EEVSD_Msk
#define _HRTIM_EECR3_EEVSD_0           (0x1UL << _HRTIM_EECR3_EEVSD_Pos)
#define _HRTIM_EECR3_EEVSD_1           (0x2UL << _HRTIM_EECR3_EEVSD_Pos)
#define _HRTIM_ADC1R_AD1MC1_Pos        (0U)
#define _HRTIM_ADC1R_AD1MC1_Msk        (0x1UL << _HRTIM_ADC1R_AD1MC1_Pos)
#define _HRTIM_ADC1R_AD1MC1            _HRTIM_ADC1R_AD1MC1_Msk
#define _HRTIM_ADC1R_AD1MC2_Pos        (1U)
#define _HRTIM_ADC1R_AD1MC2_Msk        (0x1UL << _HRTIM_ADC1R_AD1MC2_Pos)
#define _HRTIM_ADC1R_AD1MC2            _HRTIM_ADC1R_AD1MC2_Msk
#define _HRTIM_ADC1R_AD1MC3_Pos        (2U)
#define _HRTIM_ADC1R_AD1MC3_Msk        (0x1UL << _HRTIM_ADC1R_AD1MC3_Pos)
#define _HRTIM_ADC1R_AD1MC3            _HRTIM_ADC1R_AD1MC3_Msk
#define _HRTIM_ADC1R_AD1MC4_Pos        (3U)
#define _HRTIM_ADC1R_AD1MC4_Msk        (0x1UL << _HRTIM_ADC1R_AD1MC4_Pos)
#define _HRTIM_ADC1R_AD1MC4            _HRTIM_ADC1R_AD1MC4_Msk
#define _HRTIM_ADC1R_AD1MPER_Pos       (4U)
#define _HRTIM_ADC1R_AD1MPER_Msk       (0x1UL << _HRTIM_ADC1R_AD1MPER_Pos)
#define _HRTIM_ADC1R_AD1MPER           _HRTIM_ADC1R_AD1MPER_Msk
#define _HRTIM_ADC1R_AD1EEV1_Pos       (5U)
#define _HRTIM_ADC1R_AD1EEV1_Msk       (0x1UL << _HRTIM_ADC1R_AD1EEV1_Pos)
#define _HRTIM_ADC1R_AD1EEV1           _HRTIM_ADC1R_AD1EEV1_Msk
#define _HRTIM_ADC1R_AD1EEV2_Pos       (6U)
#define _HRTIM_ADC1R_AD1EEV2_Msk       (0x1UL << _HRTIM_ADC1R_AD1EEV2_Pos)
#define _HRTIM_ADC1R_AD1EEV2           _HRTIM_ADC1R_AD1EEV2_Msk
#define _HRTIM_ADC1R_AD1EEV3_Pos       (7U)
#define _HRTIM_ADC1R_AD1EEV3_Msk       (0x1UL << _HRTIM_ADC1R_AD1EEV3_Pos)
#define _HRTIM_ADC1R_AD1EEV3           _HRTIM_ADC1R_AD1EEV3_Msk
#define _HRTIM_ADC1R_AD1EEV4_Pos       (8U)
#define _HRTIM_ADC1R_AD1EEV4_Msk       (0x1UL << _HRTIM_ADC1R_AD1EEV4_Pos)
#define _HRTIM_ADC1R_AD1EEV4           _HRTIM_ADC1R_AD1EEV4_Msk
#define _HRTIM_ADC1R_AD1EEV5_Pos       (9U)
#define _HRTIM_ADC1R_AD1EEV5_Msk       (0x1UL << _HRTIM_ADC1R_AD1EEV5_Pos)
#define _HRTIM_ADC1R_AD1EEV5           _HRTIM_ADC1R_AD1EEV5_Msk
#define _HRTIM_ADC1R_AD1TAC2_Pos       (10U)
#define _HRTIM_ADC1R_AD1TAC2_Msk       (0x1UL << _HRTIM_ADC1R_AD1TAC2_Pos)
#define _HRTIM_ADC1R_AD1TAC2           _HRTIM_ADC1R_AD1TAC2_Msk
#define _HRTIM_ADC1R_AD1TAC3_Pos       (11U)
#define _HRTIM_ADC1R_AD1TAC3_Msk       (0x1UL << _HRTIM_ADC1R_AD1TAC3_Pos)
#define _HRTIM_ADC1R_AD1TAC3           _HRTIM_ADC1R_AD1TAC3_Msk
#define _HRTIM_ADC1R_AD1TAC4_Pos       (12U)
#define _HRTIM_ADC1R_AD1TAC4_Msk       (0x1UL << _HRTIM_ADC1R_AD1TAC4_Pos)
#define _HRTIM_ADC1R_AD1TAC4           _HRTIM_ADC1R_AD1TAC4_Msk
#define _HRTIM_ADC1R_AD1TAPER_Pos      (13U)
#define _HRTIM_ADC1R_AD1TAPER_Msk      (0x1UL << _HRTIM_ADC1R_AD1TAPER_Pos)
#define _HRTIM_ADC1R_AD1TAPER          _HRTIM_ADC1R_AD1TAPER_Msk
#define _HRTIM_ADC1R_AD1TARST_Pos      (14U)
#define _HRTIM_ADC1R_AD1TARST_Msk      (0x1UL << _HRTIM_ADC1R_AD1TARST_Pos)
#define _HRTIM_ADC1R_AD1TARST          _HRTIM_ADC1R_AD1TARST_Msk
#define _HRTIM_ADC1R_AD1TBC2_Pos       (15U)
#define _HRTIM_ADC1R_AD1TBC2_Msk       (0x1UL << _HRTIM_ADC1R_AD1TBC2_Pos)
#define _HRTIM_ADC1R_AD1TBC2           _HRTIM_ADC1R_AD1TBC2_Msk
#define _HRTIM_ADC1R_AD1TBC3_Pos       (16U)
#define _HRTIM_ADC1R_AD1TBC3_Msk       (0x1UL << _HRTIM_ADC1R_AD1TBC3_Pos)
#define _HRTIM_ADC1R_AD1TBC3           _HRTIM_ADC1R_AD1TBC3_Msk
#define _HRTIM_ADC1R_AD1TBC4_Pos       (17U)
#define _HRTIM_ADC1R_AD1TBC4_Msk       (0x1UL << _HRTIM_ADC1R_AD1TBC4_Pos)
#define _HRTIM_ADC1R_AD1TBC4           _HRTIM_ADC1R_AD1TBC4_Msk
#define _HRTIM_ADC1R_AD1TBPER_Pos      (18U)
#define _HRTIM_ADC1R_AD1TBPER_Msk      (0x1UL << _HRTIM_ADC1R_AD1TBPER_Pos)
#define _HRTIM_ADC1R_AD1TBPER          _HRTIM_ADC1R_AD1TBPER_Msk
#define _HRTIM_ADC1R_AD1TBRST_Pos      (19U)
#define _HRTIM_ADC1R_AD1TBRST_Msk      (0x1UL << _HRTIM_ADC1R_AD1TBRST_Pos)
#define _HRTIM_ADC1R_AD1TBRST          _HRTIM_ADC1R_AD1TBRST_Msk
#define _HRTIM_ADC1R_AD1TCC2_Pos       (20U)
#define _HRTIM_ADC1R_AD1TCC2_Msk       (0x1UL << _HRTIM_ADC1R_AD1TCC2_Pos)
#define _HRTIM_ADC1R_AD1TCC2           _HRTIM_ADC1R_AD1TCC2_Msk
#define _HRTIM_ADC1R_AD1TCC3_Pos       (21U)
#define _HRTIM_ADC1R_AD1TCC3_Msk       (0x1UL << _HRTIM_ADC1R_AD1TCC3_Pos)
#define _HRTIM_ADC1R_AD1TCC3           _HRTIM_ADC1R_AD1TCC3_Msk
#define _HRTIM_ADC1R_AD1TCC4_Pos       (22U)
#define _HRTIM_ADC1R_AD1TCC4_Msk       (0x1UL << _HRTIM_ADC1R_AD1TCC4_Pos)
#define _HRTIM_ADC1R_AD1TCC4           _HRTIM_ADC1R_AD1TCC4_Msk
#define _HRTIM_ADC1R_AD1TCPER_Pos      (23U)
#define _HRTIM_ADC1R_AD1TCPER_Msk      (0x1UL << _HRTIM_ADC1R_AD1TCPER_Pos)
#define _HRTIM_ADC1R_AD1TCPER          _HRTIM_ADC1R_AD1TCPER_Msk
#define _HRTIM_ADC1R_AD1TDC2_Pos       (24U)
#define _HRTIM_ADC1R_AD1TDC2_Msk       (0x1UL << _HRTIM_ADC1R_AD1TDC2_Pos)
#define _HRTIM_ADC1R_AD1TDC2           _HRTIM_ADC1R_AD1TDC2_Msk
#define _HRTIM_ADC1R_AD1TDC3_Pos       (25U)
#define _HRTIM_ADC1R_AD1TDC3_Msk       (0x1UL << _HRTIM_ADC1R_AD1TDC3_Pos)
#define _HRTIM_ADC1R_AD1TDC3           _HRTIM_ADC1R_AD1TDC3_Msk
#define _HRTIM_ADC1R_AD1TDC4_Pos       (26U)
#define _HRTIM_ADC1R_AD1TDC4_Msk       (0x1UL << _HRTIM_ADC1R_AD1TDC4_Pos)
#define _HRTIM_ADC1R_AD1TDC4           _HRTIM_ADC1R_AD1TDC4_Msk
#define _HRTIM_ADC1R_AD1TDPER_Pos      (27U)
#define _HRTIM_ADC1R_AD1TDPER_Msk      (0x1UL << _HRTIM_ADC1R_AD1TDPER_Pos)
#define _HRTIM_ADC1R_AD1TDPER          _HRTIM_ADC1R_AD1TDPER_Msk
#define _HRTIM_ADC1R_AD1TEC2_Pos       (28U)
#define _HRTIM_ADC1R_AD1TEC2_Msk       (0x1UL << _HRTIM_ADC1R_AD1TEC2_Pos)
#define _HRTIM_ADC1R_AD1TEC2           _HRTIM_ADC1R_AD1TEC2_Msk
#define _HRTIM_ADC1R_AD1TEC3_Pos       (29U)
#define _HRTIM_ADC1R_AD1TEC3_Msk       (0x1UL << _HRTIM_ADC1R_AD1TEC3_Pos)
#define _HRTIM_ADC1R_AD1TEC3           _HRTIM_ADC1R_AD1TEC3_Msk
#define _HRTIM_ADC1R_AD1TEC4_Pos       (30U)
#define _HRTIM_ADC1R_AD1TEC4_Msk       (0x1UL << _HRTIM_ADC1R_AD1TEC4_Pos)
#define _HRTIM_ADC1R_AD1TEC4           _HRTIM_ADC1R_AD1TEC4_Msk
#define _HRTIM_ADC1R_AD1TEPER_Pos      (31U)
#define _HRTIM_ADC1R_AD1TEPER_Msk      (0x1UL << _HRTIM_ADC1R_AD1TEPER_Pos)
#define _HRTIM_ADC1R_AD1TEPER          _HRTIM_ADC1R_AD1TEPER_Msk
#define _HRTIM_ADC2R_AD2MC1_Pos        (0U)
#define _HRTIM_ADC2R_AD2MC1_Msk        (0x1UL << _HRTIM_ADC2R_AD2MC1_Pos)
#define _HRTIM_ADC2R_AD2MC1            _HRTIM_ADC2R_AD2MC1_Msk
#define _HRTIM_ADC2R_AD2MC2_Pos        (1U)
#define _HRTIM_ADC2R_AD2MC2_Msk        (0x1UL << _HRTIM_ADC2R_AD2MC2_Pos)
#define _HRTIM_ADC2R_AD2MC2            _HRTIM_ADC2R_AD2MC2_Msk
#define _HRTIM_ADC2R_AD2MC3_Pos        (2U)
#define _HRTIM_ADC2R_AD2MC3_Msk        (0x1UL << _HRTIM_ADC2R_AD2MC3_Pos)
#define _HRTIM_ADC2R_AD2MC3            _HRTIM_ADC2R_AD2MC3_Msk
#define _HRTIM_ADC2R_AD2MC4_Pos        (3U)
#define _HRTIM_ADC2R_AD2MC4_Msk        (0x1UL << _HRTIM_ADC2R_AD2MC4_Pos)
#define _HRTIM_ADC2R_AD2MC4            _HRTIM_ADC2R_AD2MC4_Msk
#define _HRTIM_ADC2R_AD2MPER_Pos       (4U)
#define _HRTIM_ADC2R_AD2MPER_Msk       (0x1UL << _HRTIM_ADC2R_AD2MPER_Pos)
#define _HRTIM_ADC2R_AD2MPER           _HRTIM_ADC2R_AD2MPER_Msk
#define _HRTIM_ADC2R_AD2EEV6_Pos       (5U)
#define _HRTIM_ADC2R_AD2EEV6_Msk       (0x1UL << _HRTIM_ADC2R_AD2EEV6_Pos)
#define _HRTIM_ADC2R_AD2EEV6           _HRTIM_ADC2R_AD2EEV6_Msk
#define _HRTIM_ADC2R_AD2EEV7_Pos       (6U)
#define _HRTIM_ADC2R_AD2EEV7_Msk       (0x1UL << _HRTIM_ADC2R_AD2EEV7_Pos)
#define _HRTIM_ADC2R_AD2EEV7           _HRTIM_ADC2R_AD2EEV7_Msk
#define _HRTIM_ADC2R_AD2EEV8_Pos       (7U)
#define _HRTIM_ADC2R_AD2EEV8_Msk       (0x1UL << _HRTIM_ADC2R_AD2EEV8_Pos)
#define _HRTIM_ADC2R_AD2EEV8           _HRTIM_ADC2R_AD2EEV8_Msk
#define _HRTIM_ADC2R_AD2EEV9_Pos       (8U)
#define _HRTIM_ADC2R_AD2EEV9_Msk       (0x1UL << _HRTIM_ADC2R_AD2EEV9_Pos)
#define _HRTIM_ADC2R_AD2EEV9           _HRTIM_ADC2R_AD2EEV9_Msk
#define _HRTIM_ADC2R_AD2EEV10_Pos      (9U)
#define _HRTIM_ADC2R_AD2EEV10_Msk      (0x1UL << _HRTIM_ADC2R_AD2EEV10_Pos)
#define _HRTIM_ADC2R_AD2EEV10          _HRTIM_ADC2R_AD2EEV10_Msk
#define _HRTIM_ADC2R_AD2TAC2_Pos       (10U)
#define _HRTIM_ADC2R_AD2TAC2_Msk       (0x1UL << _HRTIM_ADC2R_AD2TAC2_Pos)
#define _HRTIM_ADC2R_AD2TAC2           _HRTIM_ADC2R_AD2TAC2_Msk
#define _HRTIM_ADC2R_AD2TAC3_Pos       (11U)
#define _HRTIM_ADC2R_AD2TAC3_Msk       (0x1UL << _HRTIM_ADC2R_AD2TAC3_Pos)
#define _HRTIM_ADC2R_AD2TAC3           _HRTIM_ADC2R_AD2TAC3_Msk
#define _HRTIM_ADC2R_AD2TAC4_Pos       (12U)
#define _HRTIM_ADC2R_AD2TAC4_Msk       (0x1UL << _HRTIM_ADC2R_AD2TAC4_Pos)
#define _HRTIM_ADC2R_AD2TAC4           _HRTIM_ADC2R_AD2TAC4_Msk
#define _HRTIM_ADC2R_AD2TAPER_Pos      (13U)
#define _HRTIM_ADC2R_AD2TAPER_Msk      (0x1UL << _HRTIM_ADC2R_AD2TAPER_Pos)
#define _HRTIM_ADC2R_AD2TAPER          _HRTIM_ADC2R_AD2TAPER_Msk
#define _HRTIM_ADC2R_AD2TBC2_Pos       (14U)
#define _HRTIM_ADC2R_AD2TBC2_Msk       (0x1UL << _HRTIM_ADC2R_AD2TBC2_Pos)
#define _HRTIM_ADC2R_AD2TBC2           _HRTIM_ADC2R_AD2TBC2_Msk
#define _HRTIM_ADC2R_AD2TBC3_Pos       (15U)
#define _HRTIM_ADC2R_AD2TBC3_Msk       (0x1UL << _HRTIM_ADC2R_AD2TBC3_Pos)
#define _HRTIM_ADC2R_AD2TBC3           _HRTIM_ADC2R_AD2TBC3_Msk
#define _HRTIM_ADC2R_AD2TBC4_Pos       (16U)
#define _HRTIM_ADC2R_AD2TBC4_Msk       (0x1UL << _HRTIM_ADC2R_AD2TBC4_Pos)
#define _HRTIM_ADC2R_AD2TBC4           _HRTIM_ADC2R_AD2TBC4_Msk
#define _HRTIM_ADC2R_AD2TBPER_Pos      (17U)
#define _HRTIM_ADC2R_AD2TBPER_Msk      (0x1UL << _HRTIM_ADC2R_AD2TBPER_Pos)
#define _HRTIM_ADC2R_AD2TBPER          _HRTIM_ADC2R_AD2TBPER_Msk
#define _HRTIM_ADC2R_AD2TCC2_Pos       (18U)
#define _HRTIM_ADC2R_AD2TCC2_Msk       (0x1UL << _HRTIM_ADC2R_AD2TCC2_Pos)
#define _HRTIM_ADC2R_AD2TCC2           _HRTIM_ADC2R_AD2TCC2_Msk
#define _HRTIM_ADC2R_AD2TCC3_Pos       (19U)
#define _HRTIM_ADC2R_AD2TCC3_Msk       (0x1UL << _HRTIM_ADC2R_AD2TCC3_Pos)
#define _HRTIM_ADC2R_AD2TCC3           _HRTIM_ADC2R_AD2TCC3_Msk
#define _HRTIM_ADC2R_AD2TCC4_Pos       (20U)
#define _HRTIM_ADC2R_AD2TCC4_Msk       (0x1UL << _HRTIM_ADC2R_AD2TCC4_Pos)
#define _HRTIM_ADC2R_AD2TCC4           _HRTIM_ADC2R_AD2TCC4_Msk
#define _HRTIM_ADC2R_AD2TCPER_Pos      (21U)
#define _HRTIM_ADC2R_AD2TCPER_Msk      (0x1UL << _HRTIM_ADC2R_AD2TCPER_Pos)
#define _HRTIM_ADC2R_AD2TCPER          _HRTIM_ADC2R_AD2TCPER_Msk
#define _HRTIM_ADC2R_AD2TCRST_Pos      (22U)
#define _HRTIM_ADC2R_AD2TCRST_Msk      (0x1UL << _HRTIM_ADC2R_AD2TCRST_Pos)
#define _HRTIM_ADC2R_AD2TCRST          _HRTIM_ADC2R_AD2TCRST_Msk
#define _HRTIM_ADC2R_AD2TDC2_Pos       (23U)
#define _HRTIM_ADC2R_AD2TDC2_Msk       (0x1UL << _HRTIM_ADC2R_AD2TDC2_Pos)
#define _HRTIM_ADC2R_AD2TDC2           _HRTIM_ADC2R_AD2TDC2_Msk
#define _HRTIM_ADC2R_AD2TDC3_Pos       (24U)
#define _HRTIM_ADC2R_AD2TDC3_Msk       (0x1UL << _HRTIM_ADC2R_AD2TDC3_Pos)
#define _HRTIM_ADC2R_AD2TDC3           _HRTIM_ADC2R_AD2TDC3_Msk
#define _HRTIM_ADC2R_AD2TDC4_Pos       (25U)
#define _HRTIM_ADC2R_AD2TDC4_Msk       (0x1UL << _HRTIM_ADC2R_AD2TDC4_Pos)
#define _HRTIM_ADC2R_AD2TDC4           _HRTIM_ADC2R_AD2TDC4_Msk
#define _HRTIM_ADC2R_AD2TDPER_Pos      (26U)
#define _HRTIM_ADC2R_AD2TDPER_Msk      (0x1UL << _HRTIM_ADC2R_AD2TDPER_Pos)
#define _HRTIM_ADC2R_AD2TDPER          _HRTIM_ADC2R_AD2TDPER_Msk
#define _HRTIM_ADC2R_AD2TDRST_Pos      (27U)
#define _HRTIM_ADC2R_AD2TDRST_Msk      (0x1UL << _HRTIM_ADC2R_AD2TDRST_Pos)
#define _HRTIM_ADC2R_AD2TDRST          _HRTIM_ADC2R_AD2TDRST_Msk
#define _HRTIM_ADC2R_AD2TEC2_Pos       (28U)
#define _HRTIM_ADC2R_AD2TEC2_Msk       (0x1UL << _HRTIM_ADC2R_AD2TEC2_Pos)
#define _HRTIM_ADC2R_AD2TEC2           _HRTIM_ADC2R_AD2TEC2_Msk
#define _HRTIM_ADC2R_AD2TEC3_Pos       (29U)
#define _HRTIM_ADC2R_AD2TEC3_Msk       (0x1UL << _HRTIM_ADC2R_AD2TEC3_Pos)
#define _HRTIM_ADC2R_AD2TEC3           _HRTIM_ADC2R_AD2TEC3_Msk
#define _HRTIM_ADC2R_AD2TEC4_Pos       (30U)
#define _HRTIM_ADC2R_AD2TEC4_Msk       (0x1UL << _HRTIM_ADC2R_AD2TEC4_Pos)
#define _HRTIM_ADC2R_AD2TEC4           _HRTIM_ADC2R_AD2TEC4_Msk
#define _HRTIM_ADC2R_AD2TERST_Pos      (31U)
#define _HRTIM_ADC2R_AD2TERST_Msk      (0x1UL << _HRTIM_ADC2R_AD2TERST_Pos)
#define _HRTIM_ADC2R_AD2TERST          _HRTIM_ADC2R_AD2TERST_Msk
#define _HRTIM_ADC3R_AD3MC1_Pos        (0U)
#define _HRTIM_ADC3R_AD3MC1_Msk        (0x1UL << _HRTIM_ADC3R_AD3MC1_Pos)
#define _HRTIM_ADC3R_AD3MC1            _HRTIM_ADC3R_AD3MC1_Msk
#define _HRTIM_ADC3R_AD3MC2_Pos        (1U)
#define _HRTIM_ADC3R_AD3MC2_Msk        (0x1UL << _HRTIM_ADC3R_AD3MC2_Pos)
#define _HRTIM_ADC3R_AD3MC2            _HRTIM_ADC3R_AD3MC2_Msk
#define _HRTIM_ADC3R_AD3MC3_Pos        (2U)
#define _HRTIM_ADC3R_AD3MC3_Msk        (0x1UL << _HRTIM_ADC3R_AD3MC3_Pos)
#define _HRTIM_ADC3R_AD3MC3            _HRTIM_ADC3R_AD3MC3_Msk
#define _HRTIM_ADC3R_AD3MC4_Pos        (3U)
#define _HRTIM_ADC3R_AD3MC4_Msk        (0x1UL << _HRTIM_ADC3R_AD3MC4_Pos)
#define _HRTIM_ADC3R_AD3MC4            _HRTIM_ADC3R_AD3MC4_Msk
#define _HRTIM_ADC3R_AD3MPER_Pos       (4U)
#define _HRTIM_ADC3R_AD3MPER_Msk       (0x1UL << _HRTIM_ADC3R_AD3MPER_Pos)
#define _HRTIM_ADC3R_AD3MPER           _HRTIM_ADC3R_AD3MPER_Msk
#define _HRTIM_ADC3R_AD3EEV1_Pos       (5U)
#define _HRTIM_ADC3R_AD3EEV1_Msk       (0x1UL << _HRTIM_ADC3R_AD3EEV1_Pos)
#define _HRTIM_ADC3R_AD3EEV1           _HRTIM_ADC3R_AD3EEV1_Msk
#define _HRTIM_ADC3R_AD3EEV2_Pos       (6U)
#define _HRTIM_ADC3R_AD3EEV2_Msk       (0x1UL << _HRTIM_ADC3R_AD3EEV2_Pos)
#define _HRTIM_ADC3R_AD3EEV2           _HRTIM_ADC3R_AD3EEV2_Msk
#define _HRTIM_ADC3R_AD3EEV3_Pos       (7U)
#define _HRTIM_ADC3R_AD3EEV3_Msk       (0x1UL << _HRTIM_ADC3R_AD3EEV3_Pos)
#define _HRTIM_ADC3R_AD3EEV3           _HRTIM_ADC3R_AD3EEV3_Msk
#define _HRTIM_ADC3R_AD3EEV4_Pos       (8U)
#define _HRTIM_ADC3R_AD3EEV4_Msk       (0x1UL << _HRTIM_ADC3R_AD3EEV4_Pos)
#define _HRTIM_ADC3R_AD3EEV4           _HRTIM_ADC3R_AD3EEV4_Msk
#define _HRTIM_ADC3R_AD3EEV5_Pos       (9U)
#define _HRTIM_ADC3R_AD3EEV5_Msk       (0x1UL << _HRTIM_ADC3R_AD3EEV5_Pos)
#define _HRTIM_ADC3R_AD3EEV5           _HRTIM_ADC3R_AD3EEV5_Msk
#define _HRTIM_ADC3R_AD3TAC2_Pos       (10U)
#define _HRTIM_ADC3R_AD3TAC2_Msk       (0x1UL << _HRTIM_ADC3R_AD3TAC2_Pos)
#define _HRTIM_ADC3R_AD3TAC2           _HRTIM_ADC3R_AD3TAC2_Msk
#define _HRTIM_ADC3R_AD3TAC3_Pos       (11U)
#define _HRTIM_ADC3R_AD3TAC3_Msk       (0x1UL << _HRTIM_ADC3R_AD3TAC3_Pos)
#define _HRTIM_ADC3R_AD3TAC3           _HRTIM_ADC3R_AD3TAC3_Msk
#define _HRTIM_ADC3R_AD3TAC4_Pos       (12U)
#define _HRTIM_ADC3R_AD3TAC4_Msk       (0x1UL << _HRTIM_ADC3R_AD3TAC4_Pos)
#define _HRTIM_ADC3R_AD3TAC4           _HRTIM_ADC3R_AD3TAC4_Msk
#define _HRTIM_ADC3R_AD3TAPER_Pos      (13U)
#define _HRTIM_ADC3R_AD3TAPER_Msk      (0x1UL << _HRTIM_ADC3R_AD3TAPER_Pos)
#define _HRTIM_ADC3R_AD3TAPER          _HRTIM_ADC3R_AD3TAPER_Msk
#define _HRTIM_ADC3R_AD3TARST_Pos      (14U)
#define _HRTIM_ADC3R_AD3TARST_Msk      (0x1UL << _HRTIM_ADC3R_AD3TARST_Pos)
#define _HRTIM_ADC3R_AD3TARST          _HRTIM_ADC3R_AD3TARST_Msk
#define _HRTIM_ADC3R_AD3TBC2_Pos       (15U)
#define _HRTIM_ADC3R_AD3TBC2_Msk       (0x1UL << _HRTIM_ADC3R_AD3TBC2_Pos)
#define _HRTIM_ADC3R_AD3TBC2           _HRTIM_ADC3R_AD3TBC2_Msk
#define _HRTIM_ADC3R_AD3TBC3_Pos       (16U)
#define _HRTIM_ADC3R_AD3TBC3_Msk       (0x1UL << _HRTIM_ADC3R_AD3TBC3_Pos)
#define _HRTIM_ADC3R_AD3TBC3           _HRTIM_ADC3R_AD3TBC3_Msk
#define _HRTIM_ADC3R_AD3TBC4_Pos       (17U)
#define _HRTIM_ADC3R_AD3TBC4_Msk       (0x1UL << _HRTIM_ADC3R_AD3TBC4_Pos)
#define _HRTIM_ADC3R_AD3TBC4           _HRTIM_ADC3R_AD3TBC4_Msk
#define _HRTIM_ADC3R_AD3TBPER_Pos      (18U)
#define _HRTIM_ADC3R_AD3TBPER_Msk      (0x1UL << _HRTIM_ADC3R_AD3TBPER_Pos)
#define _HRTIM_ADC3R_AD3TBPER          _HRTIM_ADC3R_AD3TBPER_Msk
#define _HRTIM_ADC3R_AD3TBRST_Pos      (19U)
#define _HRTIM_ADC3R_AD3TBRST_Msk      (0x1UL << _HRTIM_ADC3R_AD3TBRST_Pos)
#define _HRTIM_ADC3R_AD3TBRST          _HRTIM_ADC3R_AD3TBRST_Msk
#define _HRTIM_ADC3R_AD3TCC2_Pos       (20U)
#define _HRTIM_ADC3R_AD3TCC2_Msk       (0x1UL << _HRTIM_ADC3R_AD3TCC2_Pos)
#define _HRTIM_ADC3R_AD3TCC2           _HRTIM_ADC3R_AD3TCC2_Msk
#define _HRTIM_ADC3R_AD3TCC3_Pos       (21U)
#define _HRTIM_ADC3R_AD3TCC3_Msk       (0x1UL << _HRTIM_ADC3R_AD3TCC3_Pos)
#define _HRTIM_ADC3R_AD3TCC3           _HRTIM_ADC3R_AD3TCC3_Msk
#define _HRTIM_ADC3R_AD3TCC4_Pos       (22U)
#define _HRTIM_ADC3R_AD3TCC4_Msk       (0x1UL << _HRTIM_ADC3R_AD3TCC4_Pos)
#define _HRTIM_ADC3R_AD3TCC4           _HRTIM_ADC3R_AD3TCC4_Msk
#define _HRTIM_ADC3R_AD3TCPER_Pos      (23U)
#define _HRTIM_ADC3R_AD3TCPER_Msk      (0x1UL << _HRTIM_ADC3R_AD3TCPER_Pos)
#define _HRTIM_ADC3R_AD3TCPER          _HRTIM_ADC3R_AD3TCPER_Msk
#define _HRTIM_ADC3R_AD3TDC2_Pos       (24U)
#define _HRTIM_ADC3R_AD3TDC2_Msk       (0x1UL << _HRTIM_ADC3R_AD3TDC2_Pos)
#define _HRTIM_ADC3R_AD3TDC2           _HRTIM_ADC3R_AD3TDC2_Msk
#define _HRTIM_ADC3R_AD3TDC3_Pos       (25U)
#define _HRTIM_ADC3R_AD3TDC3_Msk       (0x1UL << _HRTIM_ADC3R_AD3TDC3_Pos)
#define _HRTIM_ADC3R_AD3TDC3           _HRTIM_ADC3R_AD3TDC3_Msk
#define _HRTIM_ADC3R_AD3TDC4_Pos       (26U)
#define _HRTIM_ADC3R_AD3TDC4_Msk       (0x1UL << _HRTIM_ADC3R_AD3TDC4_Pos)
#define _HRTIM_ADC3R_AD3TDC4           _HRTIM_ADC3R_AD3TDC4_Msk
#define _HRTIM_ADC3R_AD3TDPER_Pos      (27U)
#define _HRTIM_ADC3R_AD3TDPER_Msk      (0x1UL << _HRTIM_ADC3R_AD3TDPER_Pos)
#define _HRTIM_ADC3R_AD3TDPER          _HRTIM_ADC3R_AD3TDPER_Msk
#define _HRTIM_ADC3R_AD3TEC2_Pos       (28U)
#define _HRTIM_ADC3R_AD3TEC2_Msk       (0x1UL << _HRTIM_ADC3R_AD3TEC2_Pos)
#define _HRTIM_ADC3R_AD3TEC2           _HRTIM_ADC3R_AD3TEC2_Msk
#define _HRTIM_ADC3R_AD3TEC3_Pos       (29U)
#define _HRTIM_ADC3R_AD3TEC3_Msk       (0x1UL << _HRTIM_ADC3R_AD3TEC3_Pos)
#define _HRTIM_ADC3R_AD3TEC3           _HRTIM_ADC3R_AD3TEC3_Msk
#define _HRTIM_ADC3R_AD3TEC4_Pos       (30U)
#define _HRTIM_ADC3R_AD3TEC4_Msk       (0x1UL << _HRTIM_ADC3R_AD3TEC4_Pos)
#define _HRTIM_ADC3R_AD3TEC4           _HRTIM_ADC3R_AD3TEC4_Msk
#define _HRTIM_ADC3R_AD3TEPER_Pos      (31U)
#define _HRTIM_ADC3R_AD3TEPER_Msk      (0x1UL << _HRTIM_ADC3R_AD3TEPER_Pos)
#define _HRTIM_ADC3R_AD3TEPER          _HRTIM_ADC3R_AD3TEPER_Msk
#define _HRTIM_ADC4R_AD4MC1_Pos        (0U)
#define _HRTIM_ADC4R_AD4MC1_Msk        (0x1UL << _HRTIM_ADC4R_AD4MC1_Pos)
#define _HRTIM_ADC4R_AD4MC1            _HRTIM_ADC4R_AD4MC1_Msk
#define _HRTIM_ADC4R_AD4MC2_Pos        (1U)
#define _HRTIM_ADC4R_AD4MC2_Msk        (0x1UL << _HRTIM_ADC4R_AD4MC2_Pos)
#define _HRTIM_ADC4R_AD4MC2            _HRTIM_ADC4R_AD4MC2_Msk
#define _HRTIM_ADC4R_AD4MC3_Pos        (2U)
#define _HRTIM_ADC4R_AD4MC3_Msk        (0x1UL << _HRTIM_ADC4R_AD4MC3_Pos)
#define _HRTIM_ADC4R_AD4MC3            _HRTIM_ADC4R_AD4MC3_Msk
#define _HRTIM_ADC4R_AD4MC4_Pos        (3U)
#define _HRTIM_ADC4R_AD4MC4_Msk        (0x1UL << _HRTIM_ADC4R_AD4MC4_Pos)
#define _HRTIM_ADC4R_AD4MC4            _HRTIM_ADC4R_AD4MC4_Msk
#define _HRTIM_ADC4R_AD4MPER_Pos       (4U)
#define _HRTIM_ADC4R_AD4MPER_Msk       (0x1UL << _HRTIM_ADC4R_AD4MPER_Pos)
#define _HRTIM_ADC4R_AD4MPER           _HRTIM_ADC4R_AD4MPER_Msk
#define _HRTIM_ADC4R_AD4EEV6_Pos       (5U)
#define _HRTIM_ADC4R_AD4EEV6_Msk       (0x1UL << _HRTIM_ADC4R_AD4EEV6_Pos)
#define _HRTIM_ADC4R_AD4EEV6           _HRTIM_ADC4R_AD4EEV6_Msk
#define _HRTIM_ADC4R_AD4EEV7_Pos       (6U)
#define _HRTIM_ADC4R_AD4EEV7_Msk       (0x1UL << _HRTIM_ADC4R_AD4EEV7_Pos)
#define _HRTIM_ADC4R_AD4EEV7           _HRTIM_ADC4R_AD4EEV7_Msk
#define _HRTIM_ADC4R_AD4EEV8_Pos       (7U)
#define _HRTIM_ADC4R_AD4EEV8_Msk       (0x1UL << _HRTIM_ADC4R_AD4EEV8_Pos)
#define _HRTIM_ADC4R_AD4EEV8           _HRTIM_ADC4R_AD4EEV8_Msk
#define _HRTIM_ADC4R_AD4EEV9_Pos       (8U)
#define _HRTIM_ADC4R_AD4EEV9_Msk       (0x1UL << _HRTIM_ADC4R_AD4EEV9_Pos)
#define _HRTIM_ADC4R_AD4EEV9           _HRTIM_ADC4R_AD4EEV9_Msk
#define _HRTIM_ADC4R_AD4EEV10_Pos      (9U)
#define _HRTIM_ADC4R_AD4EEV10_Msk      (0x1UL << _HRTIM_ADC4R_AD4EEV10_Pos)
#define _HRTIM_ADC4R_AD4EEV10          _HRTIM_ADC4R_AD4EEV10_Msk
#define _HRTIM_ADC4R_AD4TAC2_Pos       (10U)
#define _HRTIM_ADC4R_AD4TAC2_Msk       (0x1UL << _HRTIM_ADC4R_AD4TAC2_Pos)
#define _HRTIM_ADC4R_AD4TAC2           _HRTIM_ADC4R_AD4TAC2_Msk
#define _HRTIM_ADC4R_AD4TAC3_Pos       (11U)
#define _HRTIM_ADC4R_AD4TAC3_Msk       (0x1UL << _HRTIM_ADC4R_AD4TAC3_Pos)
#define _HRTIM_ADC4R_AD4TAC3           _HRTIM_ADC4R_AD4TAC3_Msk
#define _HRTIM_ADC4R_AD4TAC4_Pos       (12U)
#define _HRTIM_ADC4R_AD4TAC4_Msk       (0x1UL << _HRTIM_ADC4R_AD4TAC4_Pos)
#define _HRTIM_ADC4R_AD4TAC4           _HRTIM_ADC4R_AD4TAC4_Msk
#define _HRTIM_ADC4R_AD4TAPER_Pos      (13U)
#define _HRTIM_ADC4R_AD4TAPER_Msk      (0x1UL << _HRTIM_ADC4R_AD4TAPER_Pos)
#define _HRTIM_ADC4R_AD4TAPER          _HRTIM_ADC4R_AD4TAPER_Msk
#define _HRTIM_ADC4R_AD4TBC2_Pos       (14U)
#define _HRTIM_ADC4R_AD4TBC2_Msk       (0x1UL << _HRTIM_ADC4R_AD4TBC2_Pos)
#define _HRTIM_ADC4R_AD4TBC2           _HRTIM_ADC4R_AD4TBC2_Msk
#define _HRTIM_ADC4R_AD4TBC3_Pos       (15U)
#define _HRTIM_ADC4R_AD4TBC3_Msk       (0x1UL << _HRTIM_ADC4R_AD4TBC3_Pos)
#define _HRTIM_ADC4R_AD4TBC3           _HRTIM_ADC4R_AD4TBC3_Msk
#define _HRTIM_ADC4R_AD4TBC4_Pos       (16U)
#define _HRTIM_ADC4R_AD4TBC4_Msk       (0x1UL << _HRTIM_ADC4R_AD4TBC4_Pos)
#define _HRTIM_ADC4R_AD4TBC4           _HRTIM_ADC4R_AD4TBC4_Msk
#define _HRTIM_ADC4R_AD4TBPER_Pos      (17U)
#define _HRTIM_ADC4R_AD4TBPER_Msk      (0x1UL << _HRTIM_ADC4R_AD4TBPER_Pos)
#define _HRTIM_ADC4R_AD4TBPER          _HRTIM_ADC4R_AD4TBPER_Msk
#define _HRTIM_ADC4R_AD4TCC2_Pos       (18U)
#define _HRTIM_ADC4R_AD4TCC2_Msk       (0x1UL << _HRTIM_ADC4R_AD4TCC2_Pos)
#define _HRTIM_ADC4R_AD4TCC2           _HRTIM_ADC4R_AD4TCC2_Msk
#define _HRTIM_ADC4R_AD4TCC3_Pos       (19U)
#define _HRTIM_ADC4R_AD4TCC3_Msk       (0x1UL << _HRTIM_ADC4R_AD4TCC3_Pos)
#define _HRTIM_ADC4R_AD4TCC3           _HRTIM_ADC4R_AD4TCC3_Msk
#define _HRTIM_ADC4R_AD4TCC4_Pos       (20U)
#define _HRTIM_ADC4R_AD4TCC4_Msk       (0x1UL << _HRTIM_ADC4R_AD4TCC4_Pos)
#define _HRTIM_ADC4R_AD4TCC4           _HRTIM_ADC4R_AD4TCC4_Msk
#define _HRTIM_ADC4R_AD4TCPER_Pos      (21U)
#define _HRTIM_ADC4R_AD4TCPER_Msk      (0x1UL << _HRTIM_ADC4R_AD4TCPER_Pos)
#define _HRTIM_ADC4R_AD4TCPER          _HRTIM_ADC4R_AD4TCPER_Msk
#define _HRTIM_ADC4R_AD4TCRST_Pos      (22U)
#define _HRTIM_ADC4R_AD4TCRST_Msk      (0x1UL << _HRTIM_ADC4R_AD4TCRST_Pos)
#define _HRTIM_ADC4R_AD4TCRST          _HRTIM_ADC4R_AD4TCRST_Msk
#define _HRTIM_ADC4R_AD4TDC2_Pos       (23U)
#define _HRTIM_ADC4R_AD4TDC2_Msk       (0x1UL << _HRTIM_ADC4R_AD4TDC2_Pos)
#define _HRTIM_ADC4R_AD4TDC2           _HRTIM_ADC4R_AD4TDC2_Msk
#define _HRTIM_ADC4R_AD4TDC3_Pos       (24U)
#define _HRTIM_ADC4R_AD4TDC3_Msk       (0x1UL << _HRTIM_ADC4R_AD4TDC3_Pos)
#define _HRTIM_ADC4R_AD4TDC3           _HRTIM_ADC4R_AD4TDC3_Msk
#define _HRTIM_ADC4R_AD4TDC4_Pos       (25U)
#define _HRTIM_ADC4R_AD4TDC4_Msk       (0x1UL << _HRTIM_ADC4R_AD4TDC4_Pos)
#define _HRTIM_ADC4R_AD4TDC4           _HRTIM_ADC4R_AD4TDC4_Msk
#define _HRTIM_ADC4R_AD4TDPER_Pos      (26U)
#define _HRTIM_ADC4R_AD4TDPER_Msk      (0x1UL << _HRTIM_ADC4R_AD4TDPER_Pos)
#define _HRTIM_ADC4R_AD4TDPER          _HRTIM_ADC4R_AD4TDPER_Msk
#define _HRTIM_ADC4R_AD4TDRST_Pos      (27U)
#define _HRTIM_ADC4R_AD4TDRST_Msk      (0x1UL << _HRTIM_ADC4R_AD4TDRST_Pos)
#define _HRTIM_ADC4R_AD4TDRST          _HRTIM_ADC4R_AD4TDRST_Msk
#define _HRTIM_ADC4R_AD4TEC2_Pos       (28U)
#define _HRTIM_ADC4R_AD4TEC2_Msk       (0x1UL << _HRTIM_ADC4R_AD4TEC2_Pos)
#define _HRTIM_ADC4R_AD4TEC2           _HRTIM_ADC4R_AD4TEC2_Msk
#define _HRTIM_ADC4R_AD4TEC3_Pos       (29U)
#define _HRTIM_ADC4R_AD4TEC3_Msk       (0x1UL << _HRTIM_ADC4R_AD4TEC3_Pos)
#define _HRTIM_ADC4R_AD4TEC3           _HRTIM_ADC4R_AD4TEC3_Msk
#define _HRTIM_ADC4R_AD4TEC4_Pos       (30U)
#define _HRTIM_ADC4R_AD4TEC4_Msk       (0x1UL << _HRTIM_ADC4R_AD4TEC4_Pos)
#define _HRTIM_ADC4R_AD4TEC4           _HRTIM_ADC4R_AD4TEC4_Msk
#define _HRTIM_ADC4R_AD4TERST_Pos      (31U)
#define _HRTIM_ADC4R_AD4TERST_Msk      (0x1UL << _HRTIM_ADC4R_AD4TERST_Pos)
#define _HRTIM_ADC4R_AD4TERST          _HRTIM_ADC4R_AD4TERST_Msk
#define _HRTIM_FLTINR1_FLT1E_Pos       (0U)
#define _HRTIM_FLTINR1_FLT1E_Msk       (0x1UL << _HRTIM_FLTINR1_FLT1E_Pos)
#define _HRTIM_FLTINR1_FLT1E           _HRTIM_FLTINR1_FLT1E_Msk
#define _HRTIM_FLTINR1_FLT1P_Pos       (1U)
#define _HRTIM_FLTINR1_FLT1P_Msk       (0x1UL << _HRTIM_FLTINR1_FLT1P_Pos)
#define _HRTIM_FLTINR1_FLT1P           _HRTIM_FLTINR1_FLT1P_Msk
#define _HRTIM_FLTINR1_FLT1SRC_Pos     (2U)
#define _HRTIM_FLTINR1_FLT1SRC_Msk     (0x1UL << _HRTIM_FLTINR1_FLT1SRC_Pos)
#define _HRTIM_FLTINR1_FLT1SRC         _HRTIM_FLTINR1_FLT1SRC_Msk
#define _HRTIM_FLTINR1_FLT1F_Pos       (3U)
#define _HRTIM_FLTINR1_FLT1F_Msk       (0xFUL << _HRTIM_FLTINR1_FLT1F_Pos)
#define _HRTIM_FLTINR1_FLT1F           _HRTIM_FLTINR1_FLT1F_Msk
#define _HRTIM_FLTINR1_FLT1F_0         (0x1UL << _HRTIM_FLTINR1_FLT1F_Pos)
#define _HRTIM_FLTINR1_FLT1F_1         (0x2UL << _HRTIM_FLTINR1_FLT1F_Pos)
#define _HRTIM_FLTINR1_FLT1F_2         (0x4UL << _HRTIM_FLTINR1_FLT1F_Pos)
#define _HRTIM_FLTINR1_FLT1F_3         (0x8UL << _HRTIM_FLTINR1_FLT1F_Pos)
#define _HRTIM_FLTINR1_FLT1LCK_Pos     (7U)
#define _HRTIM_FLTINR1_FLT1LCK_Msk     (0x1UL << _HRTIM_FLTINR1_FLT1LCK_Pos)
#define _HRTIM_FLTINR1_FLT1LCK         _HRTIM_FLTINR1_FLT1LCK_Msk
#define _HRTIM_FLTINR1_FLT2E_Pos       (8U)
#define _HRTIM_FLTINR1_FLT2E_Msk       (0x1UL << _HRTIM_FLTINR1_FLT2E_Pos)
#define _HRTIM_FLTINR1_FLT2E           _HRTIM_FLTINR1_FLT2E_Msk
#define _HRTIM_FLTINR1_FLT2P_Pos       (9U)
#define _HRTIM_FLTINR1_FLT2P_Msk       (0x1UL << _HRTIM_FLTINR1_FLT2P_Pos)
#define _HRTIM_FLTINR1_FLT2P           _HRTIM_FLTINR1_FLT2P_Msk
#define _HRTIM_FLTINR1_FLT2SRC_Pos     (10U)
#define _HRTIM_FLTINR1_FLT2SRC_Msk     (0x1UL << _HRTIM_FLTINR1_FLT2SRC_Pos)
#define _HRTIM_FLTINR1_FLT2SRC         _HRTIM_FLTINR1_FLT2SRC_Msk
#define _HRTIM_FLTINR1_FLT2F_Pos       (11U)
#define _HRTIM_FLTINR1_FLT2F_Msk       (0xFUL << _HRTIM_FLTINR1_FLT2F_Pos)
#define _HRTIM_FLTINR1_FLT2F           _HRTIM_FLTINR1_FLT2F_Msk
#define _HRTIM_FLTINR1_FLT2F_0         (0x1UL << _HRTIM_FLTINR1_FLT2F_Pos)
#define _HRTIM_FLTINR1_FLT2F_1         (0x2UL << _HRTIM_FLTINR1_FLT2F_Pos)
#define _HRTIM_FLTINR1_FLT2F_2         (0x4UL << _HRTIM_FLTINR1_FLT2F_Pos)
#define _HRTIM_FLTINR1_FLT2F_3         (0x8UL << _HRTIM_FLTINR1_FLT2F_Pos)
#define _HRTIM_FLTINR1_FLT2LCK_Pos     (15U)
#define _HRTIM_FLTINR1_FLT2LCK_Msk     (0x1UL << _HRTIM_FLTINR1_FLT2LCK_Pos)
#define _HRTIM_FLTINR1_FLT2LCK         _HRTIM_FLTINR1_FLT2LCK_Msk
#define _HRTIM_FLTINR1_FLT3E_Pos       (16U)
#define _HRTIM_FLTINR1_FLT3E_Msk       (0x1UL << _HRTIM_FLTINR1_FLT3E_Pos)
#define _HRTIM_FLTINR1_FLT3E           _HRTIM_FLTINR1_FLT3E_Msk
#define _HRTIM_FLTINR1_FLT3P_Pos       (17U)
#define _HRTIM_FLTINR1_FLT3P_Msk       (0x1UL << _HRTIM_FLTINR1_FLT3P_Pos)
#define _HRTIM_FLTINR1_FLT3P           _HRTIM_FLTINR1_FLT3P_Msk
#define _HRTIM_FLTINR1_FLT3SRC_Pos     (18U)
#define _HRTIM_FLTINR1_FLT3SRC_Msk     (0x1UL << _HRTIM_FLTINR1_FLT3SRC_Pos)
#define _HRTIM_FLTINR1_FLT3SRC         _HRTIM_FLTINR1_FLT3SRC_Msk
#define _HRTIM_FLTINR1_FLT3F_Pos       (19U)
#define _HRTIM_FLTINR1_FLT3F_Msk       (0xFUL << _HRTIM_FLTINR1_FLT3F_Pos)
#define _HRTIM_FLTINR1_FLT3F           _HRTIM_FLTINR1_FLT3F_Msk
#define _HRTIM_FLTINR1_FLT3F_0         (0x1UL << _HRTIM_FLTINR1_FLT3F_Pos)
#define _HRTIM_FLTINR1_FLT3F_1         (0x2UL << _HRTIM_FLTINR1_FLT3F_Pos)
#define _HRTIM_FLTINR1_FLT3F_2         (0x4UL << _HRTIM_FLTINR1_FLT3F_Pos)
#define _HRTIM_FLTINR1_FLT3F_3         (0x8UL << _HRTIM_FLTINR1_FLT3F_Pos)
#define _HRTIM_FLTINR1_FLT3LCK_Pos     (23U)
#define _HRTIM_FLTINR1_FLT3LCK_Msk     (0x1UL << _HRTIM_FLTINR1_FLT3LCK_Pos)
#define _HRTIM_FLTINR1_FLT3LCK         _HRTIM_FLTINR1_FLT3LCK_Msk
#define _HRTIM_FLTINR1_FLT4E_Pos       (24U)
#define _HRTIM_FLTINR1_FLT4E_Msk       (0x1UL << _HRTIM_FLTINR1_FLT4E_Pos)
#define _HRTIM_FLTINR1_FLT4E           _HRTIM_FLTINR1_FLT4E_Msk
#define _HRTIM_FLTINR1_FLT4P_Pos       (25U)
#define _HRTIM_FLTINR1_FLT4P_Msk       (0x1UL << _HRTIM_FLTINR1_FLT4P_Pos)
#define _HRTIM_FLTINR1_FLT4P           _HRTIM_FLTINR1_FLT4P_Msk
#define _HRTIM_FLTINR1_FLT4SRC_Pos     (26U)
#define _HRTIM_FLTINR1_FLT4SRC_Msk     (0x1UL << _HRTIM_FLTINR1_FLT4SRC_Pos)
#define _HRTIM_FLTINR1_FLT4SRC         _HRTIM_FLTINR1_FLT4SRC_Msk
#define _HRTIM_FLTINR1_FLT4F_Pos       (27U)
#define _HRTIM_FLTINR1_FLT4F_Msk       (0xFUL << _HRTIM_FLTINR1_FLT4F_Pos)
#define _HRTIM_FLTINR1_FLT4F           _HRTIM_FLTINR1_FLT4F_Msk
#define _HRTIM_FLTINR1_FLT4F_0         (0x1UL << _HRTIM_FLTINR1_FLT4F_Pos)
#define _HRTIM_FLTINR1_FLT4F_1         (0x2UL << _HRTIM_FLTINR1_FLT4F_Pos)
#define _HRTIM_FLTINR1_FLT4F_2         (0x4UL << _HRTIM_FLTINR1_FLT4F_Pos)
#define _HRTIM_FLTINR1_FLT4F_3         (0x8UL << _HRTIM_FLTINR1_FLT4F_Pos)
#define _HRTIM_FLTINR1_FLT4LCK_Pos     (31U)
#define _HRTIM_FLTINR1_FLT4LCK_Msk     (0x1UL << _HRTIM_FLTINR1_FLT4LCK_Pos)
#define _HRTIM_FLTINR1_FLT4LCK         _HRTIM_FLTINR1_FLT4LCK_Msk
#define _HRTIM_FLTINR2_FLT5E_Pos       (0U)
#define _HRTIM_FLTINR2_FLT5E_Msk       (0x1UL << _HRTIM_FLTINR2_FLT5E_Pos)
#define _HRTIM_FLTINR2_FLT5E           _HRTIM_FLTINR2_FLT5E_Msk
#define _HRTIM_FLTINR2_FLT5P_Pos       (1U)
#define _HRTIM_FLTINR2_FLT5P_Msk       (0x1UL << _HRTIM_FLTINR2_FLT5P_Pos)
#define _HRTIM_FLTINR2_FLT5P           _HRTIM_FLTINR2_FLT5P_Msk
#define _HRTIM_FLTINR2_FLT5SRC_Pos     (2U)
#define _HRTIM_FLTINR2_FLT5SRC_Msk     (0x1UL << _HRTIM_FLTINR2_FLT5SRC_Pos)
#define _HRTIM_FLTINR2_FLT5SRC         _HRTIM_FLTINR2_FLT5SRC_Msk
#define _HRTIM_FLTINR2_FLT5F_Pos       (3U)
#define _HRTIM_FLTINR2_FLT5F_Msk       (0xFUL << _HRTIM_FLTINR2_FLT5F_Pos)
#define _HRTIM_FLTINR2_FLT5F           _HRTIM_FLTINR2_FLT5F_Msk
#define _HRTIM_FLTINR2_FLT5F_0         (0x1UL << _HRTIM_FLTINR2_FLT5F_Pos)
#define _HRTIM_FLTINR2_FLT5F_1         (0x2UL << _HRTIM_FLTINR2_FLT5F_Pos)
#define _HRTIM_FLTINR2_FLT5F_2         (0x4UL << _HRTIM_FLTINR2_FLT5F_Pos)
#define _HRTIM_FLTINR2_FLT5F_3         (0x8UL << _HRTIM_FLTINR2_FLT5F_Pos)
#define _HRTIM_FLTINR2_FLT5LCK_Pos     (7U)
#define _HRTIM_FLTINR2_FLT5LCK_Msk     (0x1UL << _HRTIM_FLTINR2_FLT5LCK_Pos)
#define _HRTIM_FLTINR2_FLT5LCK         _HRTIM_FLTINR2_FLT5LCK_Msk
#define _HRTIM_FLTINR2_FLTSD_Pos       (24U)
#define _HRTIM_FLTINR2_FLTSD_Msk       (0x3UL << _HRTIM_FLTINR2_FLTSD_Pos)
#define _HRTIM_FLTINR2_FLTSD           _HRTIM_FLTINR2_FLTSD_Msk
#define _HRTIM_FLTINR2_FLTSD_0         (0x1UL << _HRTIM_FLTINR2_FLTSD_Pos)
#define _HRTIM_FLTINR2_FLTSD_1         (0x2UL << _HRTIM_FLTINR2_FLTSD_Pos)
#define _HRTIM_BDMUPR_MCR_Pos          (0U)
#define _HRTIM_BDMUPR_MCR_Msk          (0x1UL << _HRTIM_BDMUPR_MCR_Pos)
#define _HRTIM_BDMUPR_MCR              _HRTIM_BDMUPR_MCR_Msk
#define _HRTIM_BDMUPR_MICR_Pos         (1U)
#define _HRTIM_BDMUPR_MICR_Msk         (0x1UL << _HRTIM_BDMUPR_MICR_Pos)
#define _HRTIM_BDMUPR_MICR             _HRTIM_BDMUPR_MICR_Msk
#define _HRTIM_BDMUPR_MDIER_Pos        (2U)
#define _HRTIM_BDMUPR_MDIER_Msk        (0x1UL << _HRTIM_BDMUPR_MDIER_Pos)
#define _HRTIM_BDMUPR_MDIER            _HRTIM_BDMUPR_MDIER_Msk
#define _HRTIM_BDMUPR_MCNT_Pos         (3U)
#define _HRTIM_BDMUPR_MCNT_Msk         (0x1UL << _HRTIM_BDMUPR_MCNT_Pos)
#define _HRTIM_BDMUPR_MCNT             _HRTIM_BDMUPR_MCNT_Msk
#define _HRTIM_BDMUPR_MPER_Pos         (4U)
#define _HRTIM_BDMUPR_MPER_Msk         (0x1UL << _HRTIM_BDMUPR_MPER_Pos)
#define _HRTIM_BDMUPR_MPER             _HRTIM_BDMUPR_MPER_Msk
#define _HRTIM_BDMUPR_MREP_Pos         (5U)
#define _HRTIM_BDMUPR_MREP_Msk         (0x1UL << _HRTIM_BDMUPR_MREP_Pos)
#define _HRTIM_BDMUPR_MREP             _HRTIM_BDMUPR_MREP_Msk
#define _HRTIM_BDMUPR_MCMP1_Pos        (6U)
#define _HRTIM_BDMUPR_MCMP1_Msk        (0x1UL << _HRTIM_BDMUPR_MCMP1_Pos)
#define _HRTIM_BDMUPR_MCMP1            _HRTIM_BDMUPR_MCMP1_Msk
#define _HRTIM_BDMUPR_MCMP2_Pos        (7U)
#define _HRTIM_BDMUPR_MCMP2_Msk        (0x1UL << _HRTIM_BDMUPR_MCMP2_Pos)
#define _HRTIM_BDMUPR_MCMP2            _HRTIM_BDMUPR_MCMP2_Msk
#define _HRTIM_BDMUPR_MCMP3_Pos        (8U)
#define _HRTIM_BDMUPR_MCMP3_Msk        (0x1UL << _HRTIM_BDMUPR_MCMP3_Pos)
#define _HRTIM_BDMUPR_MCMP3            _HRTIM_BDMUPR_MCMP3_Msk
#define _HRTIM_BDMUPR_MCMP4_Pos        (9U)
#define _HRTIM_BDMUPR_MCMP4_Msk        (0x1UL << _HRTIM_BDMUPR_MCMP4_Pos)
#define _HRTIM_BDMUPR_MCMP4            _HRTIM_BDMUPR_MCMP4_Msk
#define _HRTIM_BDTUPR_TIMCR_Pos        (0U)
#define _HRTIM_BDTUPR_TIMCR_Msk        (0x1UL << _HRTIM_BDTUPR_TIMCR_Pos)
#define _HRTIM_BDTUPR_TIMCR            _HRTIM_BDTUPR_TIMCR_Msk
#define _HRTIM_BDTUPR_TIMICR_Pos       (1U)
#define _HRTIM_BDTUPR_TIMICR_Msk       (0x1UL << _HRTIM_BDTUPR_TIMICR_Pos)
#define _HRTIM_BDTUPR_TIMICR           _HRTIM_BDTUPR_TIMICR_Msk
#define _HRTIM_BDTUPR_TIMDIER_Pos      (2U)
#define _HRTIM_BDTUPR_TIMDIER_Msk      (0x1UL << _HRTIM_BDTUPR_TIMDIER_Pos)
#define _HRTIM_BDTUPR_TIMDIER          _HRTIM_BDTUPR_TIMDIER_Msk
#define _HRTIM_BDTUPR_TIMCNT_Pos       (3U)
#define _HRTIM_BDTUPR_TIMCNT_Msk       (0x1UL << _HRTIM_BDTUPR_TIMCNT_Pos)
#define _HRTIM_BDTUPR_TIMCNT           _HRTIM_BDTUPR_TIMCNT_Msk
#define _HRTIM_BDTUPR_TIMPER_Pos       (4U)
#define _HRTIM_BDTUPR_TIMPER_Msk       (0x1UL << _HRTIM_BDTUPR_TIMPER_Pos)
#define _HRTIM_BDTUPR_TIMPER           _HRTIM_BDTUPR_TIMPER_Msk
#define _HRTIM_BDTUPR_TIMREP_Pos       (5U)
#define _HRTIM_BDTUPR_TIMREP_Msk       (0x1UL << _HRTIM_BDTUPR_TIMREP_Pos)
#define _HRTIM_BDTUPR_TIMREP           _HRTIM_BDTUPR_TIMREP_Msk
#define _HRTIM_BDTUPR_TIMCMP1_Pos      (6U)
#define _HRTIM_BDTUPR_TIMCMP1_Msk      (0x1UL << _HRTIM_BDTUPR_TIMCMP1_Pos)
#define _HRTIM_BDTUPR_TIMCMP1          _HRTIM_BDTUPR_TIMCMP1_Msk
#define _HRTIM_BDTUPR_TIMCMP2_Pos      (7U)
#define _HRTIM_BDTUPR_TIMCMP2_Msk      (0x1UL << _HRTIM_BDTUPR_TIMCMP2_Pos)
#define _HRTIM_BDTUPR_TIMCMP2          _HRTIM_BDTUPR_TIMCMP2_Msk
#define _HRTIM_BDTUPR_TIMCMP3_Pos      (8U)
#define _HRTIM_BDTUPR_TIMCMP3_Msk      (0x1UL << _HRTIM_BDTUPR_TIMCMP3_Pos)
#define _HRTIM_BDTUPR_TIMCMP3          _HRTIM_BDTUPR_TIMCMP3_Msk
#define _HRTIM_BDTUPR_TIMCMP4_Pos      (9U)
#define _HRTIM_BDTUPR_TIMCMP4_Msk      (0x1UL << _HRTIM_BDTUPR_TIMCMP4_Pos)
#define _HRTIM_BDTUPR_TIMCMP4          _HRTIM_BDTUPR_TIMCMP4_Msk
#define _HRTIM_BDTUPR_TIMDTR_Pos       (10U)
#define _HRTIM_BDTUPR_TIMDTR_Msk       (0x1UL << _HRTIM_BDTUPR_TIMDTR_Pos)
#define _HRTIM_BDTUPR_TIMDTR           _HRTIM_BDTUPR_TIMDTR_Msk
#define _HRTIM_BDTUPR_TIMSET1R_Pos     (11U)
#define _HRTIM_BDTUPR_TIMSET1R_Msk     (0x1UL << _HRTIM_BDTUPR_TIMSET1R_Pos)
#define _HRTIM_BDTUPR_TIMSET1R         _HRTIM_BDTUPR_TIMSET1R_Msk
#define _HRTIM_BDTUPR_TIMRST1R_Pos     (12U)
#define _HRTIM_BDTUPR_TIMRST1R_Msk     (0x1UL << _HRTIM_BDTUPR_TIMRST1R_Pos)
#define _HRTIM_BDTUPR_TIMRST1R         _HRTIM_BDTUPR_TIMRST1R_Msk
#define _HRTIM_BDTUPR_TIMSET2R_Pos     (13U)
#define _HRTIM_BDTUPR_TIMSET2R_Msk     (0x1UL << _HRTIM_BDTUPR_TIMSET2R_Pos)
#define _HRTIM_BDTUPR_TIMSET2R         _HRTIM_BDTUPR_TIMSET2R_Msk
#define _HRTIM_BDTUPR_TIMRST2R_Pos     (14U)
#define _HRTIM_BDTUPR_TIMRST2R_Msk     (0x1UL << _HRTIM_BDTUPR_TIMRST2R_Pos)
#define _HRTIM_BDTUPR_TIMRST2R         _HRTIM_BDTUPR_TIMRST2R_Msk
#define _HRTIM_BDTUPR_TIMEEFR1_Pos     (15U)
#define _HRTIM_BDTUPR_TIMEEFR1_Msk     (0x1UL << _HRTIM_BDTUPR_TIMEEFR1_Pos)
#define _HRTIM_BDTUPR_TIMEEFR1         _HRTIM_BDTUPR_TIMEEFR1_Msk
#define _HRTIM_BDTUPR_TIMEEFR2_Pos     (16U)
#define _HRTIM_BDTUPR_TIMEEFR2_Msk     (0x1UL << _HRTIM_BDTUPR_TIMEEFR2_Pos)
#define _HRTIM_BDTUPR_TIMEEFR2         _HRTIM_BDTUPR_TIMEEFR2_Msk
#define _HRTIM_BDTUPR_TIMRSTR_Pos      (17U)
#define _HRTIM_BDTUPR_TIMRSTR_Msk      (0x1UL << _HRTIM_BDTUPR_TIMRSTR_Pos)
#define _HRTIM_BDTUPR_TIMRSTR          _HRTIM_BDTUPR_TIMRSTR_Msk
#define _HRTIM_BDTUPR_TIMCHPR_Pos      (18U)
#define _HRTIM_BDTUPR_TIMCHPR_Msk      (0x1UL << _HRTIM_BDTUPR_TIMCHPR_Pos)
#define _HRTIM_BDTUPR_TIMCHPR          _HRTIM_BDTUPR_TIMCHPR_Msk
#define _HRTIM_BDTUPR_TIMOUTR_Pos      (19U)
#define _HRTIM_BDTUPR_TIMOUTR_Msk      (0x1UL << _HRTIM_BDTUPR_TIMOUTR_Pos)
#define _HRTIM_BDTUPR_TIMOUTR          _HRTIM_BDTUPR_TIMOUTR_Msk
#define _HRTIM_BDTUPR_TIMFLTR_Pos      (20U)
#define _HRTIM_BDTUPR_TIMFLTR_Msk      (0x1UL << _HRTIM_BDTUPR_TIMFLTR_Pos)
#define _HRTIM_BDTUPR_TIMFLTR          _HRTIM_BDTUPR_TIMFLTR_Msk
#define _HRTIM_BDMADR_BDMADR_Pos       (0U)
#define _HRTIM_BDMADR_BDMADR_Msk       (0xFFFFFFFFUL << _HRTIM_BDMADR_BDMADR_Pos)
#define _HRTIM_BDMADR_BDMADR           _HRTIM_BDMADR_BDMADR_Msk
#define _HRTIM_REGISTER_MASTER_MCR 0x00U
#define _HRTIM_REGISTER_MASTER_MISR 0x04U
#define _HRTIM_REGISTER_MASTER_MICR 0x08U
#define _HRTIM_REGISTER_MASTER_MDIER 0x0CU
#define _HRTIM_REGISTER_MASTER_MCNTR 0x10U
#define _HRTIM_REGISTER_MASTER_MPER 0x14U
#define _HRTIM_REGISTER_MASTER_MREP 0x18U
#define _HRTIM_REGISTER_MASTER_MCMP1R 0x1CU
#define _HRTIM_REGISTER_MASTER_MCMP2R 0x24U
#define _HRTIM_REGISTER_MASTER_MCMP3R 0x28U
#define _HRTIM_REGISTER_MASTER_MCMP4R 0x2CU
#define _HRTIM_REGISTER_TIMER_TIMxCR 0x00U
#define _HRTIM_REGISTER_TIMER_TIMxISR 0x04U
#define _HRTIM_REGISTER_TIMER_TIMxICR 0x08U
#define _HRTIM_REGISTER_TIMER_TIMxDIER 0x0CU
#define _HRTIM_REGISTER_TIMER_CNTxR 0x10U
#define _HRTIM_REGISTER_TIMER_PERxR 0x14U
#define _HRTIM_REGISTER_TIMER_REPxR 0x18U
#define _HRTIM_REGISTER_TIMER_CMP1xR 0x1CU
#define _HRTIM_REGISTER_TIMER_CMP1CxR 0x20U
#define _HRTIM_REGISTER_TIMER_CMP2xR 0x24U
#define _HRTIM_REGISTER_TIMER_CMP3xR 0x28U
#define _HRTIM_REGISTER_TIMER_CMP4xR 0x2CU
#define _HRTIM_REGISTER_TIMER_CPT1xR 0x30U
#define _HRTIM_REGISTER_TIMER_CPT2xR 0x34U
#define _HRTIM_REGISTER_TIMER_DTxR 0x38U
#define _HRTIM_REGISTER_TIMER_SETx1R 0x3CU
#define _HRTIM_REGISTER_TIMER_RSTx1R 0x40U
#define _HRTIM_REGISTER_TIMER_SETx2R 0x44U
#define _HRTIM_REGISTER_TIMER_RSTx2R 0x48U
#define _HRTIM_REGISTER_TIMER_EEFxR1 0x4CU
#define _HRTIM_REGISTER_TIMER_EEFxR2 0x50U
#define _HRTIM_REGISTER_TIMER_RSTxR 0x54U
#define _HRTIM_REGISTER_TIMER_CHPxR 0x58U
#define _HRTIM_REGISTER_TIMER_CPT1xCR 0x5CU
#define _HRTIM_REGISTER_TIMER_CPT2xCR 0x60U
#define _HRTIM_REGISTER_TIMER_OUTxR 0x64U
#define _HRTIM_REGISTER_TIMER_FLTxR 0x68U
#define _HRTIM_REGISTER_COMMON_CR1 0x00U
#define _HRTIM_REGISTER_COMMON_CR2 0x04U
#define _HRTIM_REGISTER_COMMON_ISR 0x08U
#define _HRTIM_REGISTER_COMMON_ICR 0x0CU
#define _HRTIM_REGISTER_COMMON_IER 0x10U
#define _HRTIM_REGISTER_COMMON_OENR 0x14U
#define _HRTIM_REGISTER_COMMON_ODISR 0x18U
#define _HRTIM_REGISTER_COMMON_ODSR 0x1CU
#define _HRTIM_REGISTER_COMMON_BMCR 0x20U
#define _HRTIM_REGISTER_COMMON_BMTRGR 0x24U
#define _HRTIM_REGISTER_COMMON_BMCMPR 0x28U
#define _HRTIM_REGISTER_COMMON_BMPER 0x2CU
#define _HRTIM_REGISTER_COMMON_EECR1 0x30U
#define _HRTIM_REGISTER_COMMON_EECR2 0x34U
#define _HRTIM_REGISTER_COMMON_EECR3 0x38U
#define _HRTIM_REGISTER_COMMON_ADC1R 0x3CU
#define _HRTIM_REGISTER_COMMON_ADC2R 0x40U
#define _HRTIM_REGISTER_COMMON_ADC3R 0x44U
#define _HRTIM_REGISTER_COMMON_ADC4R 0x48U
#define _HRTIM_REGISTER_COMMON_RESERVED0 0x4CU
#define _HRTIM_REGISTER_COMMON_FLTINR1 0x50U
#define _HRTIM_REGISTER_COMMON_FLTINR2 0x54U
#define _HRTIM_REGISTER_COMMON_BDMUPR 0x58U
#define _HRTIM_REGISTER_COMMON_BDTAUPR 0x5CU
#define _HRTIM_REGISTER_COMMON_BDTBUPR 0x60U
#define _HRTIM_REGISTER_COMMON_BDTCUPR 0x64U
#define _HRTIM_REGISTER_COMMON_BDTDUPR 0x68U
#define _HRTIM_REGISTER_COMMON_BDTEUPR 0x6CU
#define _HRTIM_REGISTER_COMMON_BDMADR 0x70U

#ifndef _HRTIM_DMA_STOP_POLL_LIMIT
#define _HRTIM_DMA_STOP_POLL_LIMIT 65536U
#endif
#define _HRTIM_ERROR_PARAM 1U
#define _HRTIM_ERROR_BUSY 2U
#define _HRTIM_ERROR_DMA 4U
#define _HRTIM_ERROR_TIMEOUT 8U
#define _HRTIM_ERROR_CLOCK 16U
#define _HRTIM_ALL_COUNTERS (_HRTIM_MCR_MCEN | _HRTIM_MCR_TACEN | _HRTIM_MCR_TBCEN | _HRTIM_MCR_TCCEN | _HRTIM_MCR_TDCEN | _HRTIM_MCR_TECEN)
#define _HRTIM_MASTER_EVENTS (_HRTIM_MISR_MCMP1 | _HRTIM_MISR_MCMP2 | _HRTIM_MISR_MCMP3 | _HRTIM_MISR_MCMP4 | _HRTIM_MISR_MREP | _HRTIM_MISR_SYNC | _HRTIM_MISR_MUPD)
#define _HRTIM_TIMER_EVENTS (_HRTIM_TIMISR_CMP1 | _HRTIM_TIMISR_CMP2 | _HRTIM_TIMISR_CMP3 | _HRTIM_TIMISR_CMP4 | _HRTIM_TIMISR_REP | _HRTIM_TIMISR_UPD | _HRTIM_TIMISR_CPT1 | _HRTIM_TIMISR_CPT2 | _HRTIM_TIMISR_SET1 | _HRTIM_TIMISR_RST1 | _HRTIM_TIMISR_SET2 | _HRTIM_TIMISR_RST2 | _HRTIM_TIMISR_RST | _HRTIM_TIMISR_DLYPRT)
#define _HRTIM_COMMON_EVENTS (_HRTIM_ISR_FLT1 | _HRTIM_ISR_FLT2 | _HRTIM_ISR_FLT3 | _HRTIM_ISR_FLT4 | _HRTIM_ISR_FLT5 | _HRTIM_ISR_SYSFLT | _HRTIM_ISR_BMPER)
#define _HRTIM_ERROR_NONE 0U
#define _HRTIM_SYNCOPTION_MASTER 1U
#define _HRTIM_SYNCOPTION_SLAVE 2U
#define _HRTIM_PRESCALERRATIO_DIV1 5U
#define _HRTIM_PRESCALERRATIO_DIV2 6U
#define _HRTIM_PRESCALERRATIO_DIV4 7U
#define _HRTIM_BASICOCMODE_TOGGLE 0U
#define _HRTIM_BASICOCMODE_ACTIVE 1U
#define _HRTIM_BASICOCMODE_INACTIVE 2U
#define _HRTIM_BASE_H7 (D2_APB2PERIPH_BASE + 0x7400U)
#define _HRTIM_TIMER_STRIDE 0x80U
#define _HRTIM_COMMON_OFFSET 0x380U
#define _HRTIM_REGISTER_SPAN 0x3F4U
#define _HRTIM_DMA_REQUEST_MASTER 95U
#define _HRTIM_DMA_REQUEST_TIMER_A 96U
#define _HRTIM_OUTPUTSTATE_IDLE 1U
#define _HRTIM_OUTPUTSTATE_RUN 2U
#define _HRTIM_OUTPUTSTATE_FAULT 3U
#define _HRTIM_RCC_GATE_POS 29U
#define _HRTIM_RCC_CLOCK_SOURCE_POS 14U
#define _HRTIM_RCC_TIMPRE_POS 15U
#endif
#endif
