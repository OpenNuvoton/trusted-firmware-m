/*
 * Copyright (c) 2017-2022 Arm Limited. All rights reserved.
 * Copyright (c) 2020 Nuvoton Technology Corp. All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef __REGION_DEFS_H__
#define __REGION_DEFS_H__

#include "flash_layout.h"
#include "partition_m3351.h"

#define BL2_HEAP_SIZE           (0x0001000)
#define BL2_MSP_STACK_SIZE      (0x0001800)

#ifdef ENABLE_HEAP
    #define S_HEAP_SIZE             (0x0000200)
#endif

#define S_MSP_STACK_SIZE        (0x0000800)
#define S_PSP_STACK_SIZE        (0x0000800)

#define NS_HEAP_SIZE            (0x0001000)
#define NS_STACK_SIZE           (0x0001000)

/* MPC granularity is 128 KB on AN519 MPS2 FPGA image. Alignment
 * of partitions is defined in accordance with this constraint.
 */

#ifdef BL2
#ifndef LINK_TO_SECONDARY_PARTITION
#define S_IMAGE_PRIMARY_PARTITION_OFFSET   (FLASH_AREA_0_OFFSET)
#define S_IMAGE_SECONDARY_PARTITION_OFFSET (FLASH_AREA_0_OFFSET)
#else
#error "No secondary partition supported!"
#endif /* !LINK_TO_SECONDARY_PARTITION */
#else
#define S_IMAGE_PRIMARY_PARTITION_OFFSET (0x0)
#endif /* BL2 */

#ifndef LINK_TO_SECONDARY_PARTITION
#ifdef FMC_SECURE_ROM_SIZE
#define NS_IMAGE_PRIMARY_PARTITION_OFFSET (FMC_SECURE_ROM_SIZE)
#else
#define NS_IMAGE_PRIMARY_PARTITION_OFFSET (0x80000)
#endif
#else
#error "No secondary partition supported!"
#endif /* !LINK_TO_SECONDARY_PARTITION */

/* Boot partition structure if MCUBoot is used:
 * partition start: Bootloader header
 * partition start + 0x400: Image area
 * partition end: Trailer
 */
/* IMAGE_CODE_SIZE is the space available for the software binary image.
 * It is less than the FLASH_S_PARTITION_SIZE + FLASH_NS_PARTITION_SIZE
 * because we reserve space for the image header and trailer introduced
 * by the bootloader.
 */

#define IMAGE_S_CODE_SIZE    (FLASH_S_PARTITION_SIZE - BL2_HEADER_SIZE - BL2_TRAILER_SIZE)
#define IMAGE_NS_CODE_SIZE   (FLASH_NS_PARTITION_SIZE - BL2_HEADER_SIZE - BL2_TRAILER_SIZE)

/* Alias definitions for secure and non-secure areas*/
#define S_ROM_ALIAS(x)  (S_ROM_ALIAS_BASE + (x))
#define NS_ROM_ALIAS(x) (NS_ROM_ALIAS_BASE + (x))

#define S_RAM_ALIAS(x)  (S_RAM_ALIAS_BASE + (x))
#define NS_RAM_ALIAS(x) (NS_RAM_ALIAS_BASE + (x))

/* Secure regions */
#define S_IMAGE_PRIMARY_AREA_OFFSET \
                        (S_IMAGE_PRIMARY_PARTITION_OFFSET + BL2_HEADER_SIZE)       /* 0x8400 */
#define S_CODE_START    (S_ROM_ALIAS(S_IMAGE_PRIMARY_AREA_OFFSET))                 /* 0x8400 */
#define S_CODE_SIZE     (IMAGE_S_CODE_SIZE)
#define S_CODE_LIMIT    (S_CODE_START + S_CODE_SIZE - 1)

/* MKROM Mailbox definitions (retained in Secure SRAM) */
#define SBR_CFG_SRAM_BASE                 (S_RAM_ALIAS_BASE)                 /* 0x20000000 */
#define SBR_CDI_SRAM_BASE                 (SBR_CFG_SRAM_BASE + 0x20)         /* 0x20000020 */
#define SBR_HUK_SRAM_BASE                 (SBR_CFG_SRAM_BASE + 0x20)         /* 0x20000020 */
#define SBR_SRAM_MAILBOX_SIZE             (0x40)                             /* 64 Bytes reserved */

#define S_DATA_START    (S_RAM_ALIAS(SBR_SRAM_MAILBOX_SIZE))
#ifdef SCU_SECURE_SRAM_SIZE
#define S_DATA_SIZE     (SCU_SECURE_SRAM_SIZE - SBR_SRAM_MAILBOX_SIZE)
#else
#define S_DATA_SIZE     (64 * 1024 - SBR_SRAM_MAILBOX_SIZE)
#endif
#define S_DATA_LIMIT    (S_DATA_START + S_DATA_SIZE - 1)

/* M3351 reserves a 1 KiB vector remap page (FMC_VECMAP_SIZE). */
#define S_CODE_VECTOR_TABLE_SIZE    (0x400)

/* Non-secure regions */
#define NS_IMAGE_PRIMARY_AREA_OFFSET \
                        (NS_IMAGE_PRIMARY_PARTITION_OFFSET + BL2_HEADER_SIZE)
#define NS_CODE_START   (NS_ROM_ALIAS(NS_IMAGE_PRIMARY_AREA_OFFSET))
#define NS_CODE_SIZE    (IMAGE_NS_CODE_SIZE)
#define NS_CODE_LIMIT   (NS_CODE_START + NS_CODE_SIZE - 1)

#ifdef NON_SECURE_SRAM_BASE
#define NS_DATA_START   (NON_SECURE_SRAM_BASE)
#else
#define NS_DATA_START   (NS_RAM_ALIAS(S_DATA_SIZE + SBR_SRAM_MAILBOX_SIZE))
#endif
#define NS_DATA_SIZE    (TOTAL_RAM_SIZE - (S_DATA_SIZE + SBR_SRAM_MAILBOX_SIZE))
#define NS_DATA_LIMIT   (NS_DATA_START + NS_DATA_SIZE - 1)

/* NS partition information is used for MPC and SAU configuration */
#define NS_PARTITION_START \
            (NS_ROM_ALIAS(NS_IMAGE_PRIMARY_PARTITION_OFFSET))
#define NS_PARTITION_SIZE (FLASH_NS_PARTITION_SIZE)

/* Secondary partition for new images in case of firmware upgrade */
#define SECONDARY_PARTITION_START \
            (NS_ROM_ALIAS(S_IMAGE_SECONDARY_PARTITION_OFFSET))
#define SECONDARY_PARTITION_SIZE (FLASH_S_PARTITION_SIZE + \
                                  FLASH_NS_PARTITION_SIZE)

#ifdef BL2
/* Bootloader regions */
#ifdef M3351_BL2_SIGNED
/* MKROM (L0) verifies BL2 as an MCUboot-format image: a 1 KB header precedes
 * the code (VTOR needs 1 KB alignment) and the TLV area follows it.
 */
#define BL2_L0_HEADER_SIZE (0x400)
#define BL2_L0_TLV_SIZE    (0x200)
#else
#define BL2_L0_HEADER_SIZE (0x0)
#define BL2_L0_TLV_SIZE    (0x0)
#endif
#define BL2_CODE_START    (S_ROM_ALIAS(FLASH_AREA_BL2_OFFSET + BL2_L0_HEADER_SIZE))
#define BL2_CODE_SIZE     (FLASH_AREA_BL2_SIZE - BL2_L0_HEADER_SIZE - BL2_L0_TLV_SIZE)
#define BL2_CODE_LIMIT    (BL2_CODE_START + BL2_CODE_SIZE - 1)

#define BL2_DATA_START    (S_RAM_ALIAS(SBR_SRAM_MAILBOX_SIZE))
#define BL2_DATA_SIZE     (TOTAL_RAM_SIZE - SBR_SRAM_MAILBOX_SIZE)
#define BL2_DATA_LIMIT    (BL2_DATA_START + BL2_DATA_SIZE - 1)
#endif /* BL2 */

/* Shared data area between bootloader and runtime firmware.
 * Shared data area is allocated after the MKROM mailbox, it is overlapping
 * with TF-M Secure code's MSP stack
 */
#define BOOT_TFM_SHARED_DATA_BASE S_DATA_START
#define BOOT_TFM_SHARED_DATA_SIZE (0x400 - SBR_SRAM_MAILBOX_SIZE)
#define BOOT_TFM_SHARED_DATA_LIMIT (BOOT_TFM_SHARED_DATA_BASE + BOOT_TFM_SHARED_DATA_SIZE - 1)
#define SHARED_BOOT_MEASUREMENT_BASE BOOT_TFM_SHARED_DATA_BASE
#define SHARED_BOOT_MEASUREMENT_SIZE BOOT_TFM_SHARED_DATA_SIZE
#define SHARED_BOOT_MEASUREMENT_LIMIT BOOT_TFM_SHARED_DATA_LIMIT

#endif /* __REGION_DEFS_H__ */
