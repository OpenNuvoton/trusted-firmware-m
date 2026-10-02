#-------------------------------------------------------------------------------
# Copyright (c) 2020-2024, Arm Limited. All rights reserved.
# Copyright (c) 2020 Nuvoton Technology Corp. All rights reserved.
#
# SPDX-License-Identifier: BSD-3-Clause
#
#-------------------------------------------------------------------------------

cmake_policy(SET CMP0076 NEW)
set(CMAKE_CURRENT_SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR})

#========================= Platform region defs ===============================#
target_include_directories(platform_region_defs
    INTERFACE
        .
        partition
)

#========================= Platform common defs ===============================#

# Specify the location of platform specific build dependencies.
target_sources(tfm_s
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/device/source/startup_m3351.c
)
target_add_scatter_file(tfm_s
    $<$<AND:$<VERSION_LESS:${TFM_ISOLATION_LEVEL},3>,$<C_COMPILER_ID:ARMClang>>:${CMAKE_BINARY_DIR}/generated/platform/ext/common/armclang/tfm_common_s.sct>
    $<$<AND:$<VERSION_LESS:${TFM_ISOLATION_LEVEL},3>,$<C_COMPILER_ID:GNU>>:${CMAKE_BINARY_DIR}/generated/platform/ext/common/gcc/tfm_common_s.ld>
    $<$<AND:$<VERSION_LESS:${TFM_ISOLATION_LEVEL},3>,$<C_COMPILER_ID:IAR>>:${CMAKE_BINARY_DIR}/generated/platform/ext/common/iar/tfm_common_s.icf>
)

if(BL2)
    target_sources(bl2
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/device/source/startup_m3351.c
    )

    target_add_scatter_file(bl2
        $<$<C_COMPILER_ID:ARMClang>:${PLATFORM_DIR}/ext/common/armclang/tfm_common_bl2.sct>
        $<$<C_COMPILER_ID:GNU>:${PLATFORM_DIR}/ext/common/gcc/tfm_common_bl2.ld>
        $<$<C_COMPILER_ID:IAR>:${PLATFORM_DIR}/ext/common/iar/tfm_common_bl2.icf>
    )

    # TF-PSA-Crypto for BL2
    if(MCUBOOT_ENC_IMAGES)
        target_sources(bl2_crypto
            PRIVATE
                ${TF_PSA_CRYPTO_PATH}/drivers/builtin/src/cipher.c
                ${TF_PSA_CRYPTO_PATH}/drivers/builtin/src/cipher_wrap.c
                ${TF_PSA_CRYPTO_PATH}/drivers/builtin/src/psa_crypto_cipher.c
        )

        # MCUBOOT_ENCRYPT_RSA (RSA-OAEP) needs RNG. Override
        # mbedtls_psa_external_get_random to support it.
        if(MCUBOOT_ENCRYPT_RSA)
	    target_sources(bl2
                PRIVATE
                    accelerator/mbedtls_crypto_platform.c
            )
        endif()
    endif()
endif()

#========================= Platform Secure ====================================#

target_include_directories(platform_s
    PUBLIC
        .
        ../common/
        ../common/cmsis_drivers/config
        ../common/native_drivers
        ../common/retarget
        partition
        device/include
        device/config
        services/include
        bsp/Device/Nuvoton/M3351/Include
        bsp/Library/StdDriver/inc
        ../common/bsp/Include
        ../common/bsp/StdDriver/inc
        ${PLATFORM_DIR}/ext/driver
)

target_sources(platform_s
    PRIVATE
        device/source/system_core_init.c
        cmsis_drivers/Driver_Flash.c
        cmsis_drivers/Driver_Flash_LDROM.c
        cmsis_drivers/Driver_Flash_DFMC.c
        ../common/cmsis_drivers/Driver_USART.c
        ../common/native_drivers/arm_uart_drv.c
        ../common/native_drivers/mpu_armv8m_drv.c
        ../common/native_drivers/timer_cmsdk_drv.c
        ../common/native_drivers/timer_cmsdk.c
        ../common/retarget/platform_retarget_dev.c
        bsp/Library/StdDriver/src/timer.c
        bsp/Library/StdDriver/src/clk.c
        bsp/Library/StdDriver/src/sys.c
        bsp/Library/StdDriver/src/uart.c
        bsp/Library/StdDriver/src/fmc.c
        bsp/Library/StdDriver/src/dfmc.c
        bsp/Library/StdDriver/src/rng.c
        services/src/tfm_platform_system.c
        services/src/tfm_platform_hal_ioctl.c
        services/src/tfm_platform_secure_guard.c
        uart_stdout.c
        nv_counters.c
        attest_hal.c
        $<$<OR:$<BOOL:${TFM_PARTITION_PLATFORM}>,$<BOOL:${TFM_S_REG_TEST}>,$<BOOL:${TFM_NS_REG_TEST}>>:${CMAKE_CURRENT_SOURCE_DIR}/plat_test.c>
)

target_compile_options(platform_s
    PUBLIC
        ${COMPILER_CMSE_FLAG}
)

target_compile_definitions(platform_s
    PUBLIC
        # Need adjustment for test build
        $<$<OR:$<BOOL:${TFM_S_REG_TEST}>,$<BOOL:${TFM_NS_REG_TEST}>>:TFM_NVT_REG_TEST>
        # TFM_S_CRYPTO_TEST_1034 relies on TFM_INTERNAL_TRUSTED_STORAGE_SERVICE
        $<$<BOOL:${TEST_S_CRYPTO}>:TFM_INTERNAL_TRUSTED_STORAGE_SERVICE>
    PRIVATE
        TFM_OTP_SHARED_BL2_LAYOUT
)

target_sources(tfm_sprt
    PRIVATE
        $<$<OR:$<BOOL:${TFM_PARTITION_SLIH_TEST}>,$<BOOL:${TFM_PARTITION_FLIH_TEST}>>:${CMAKE_CURRENT_SOURCE_DIR}/plat_test.c>
        $<$<OR:$<BOOL:${TFM_PARTITION_SLIH_TEST}>,$<BOOL:${TFM_PARTITION_FLIH_TEST}>>:${CMAKE_CURRENT_SOURCE_DIR}/../common/native_drivers/timer_cmsdk.c>
        $<$<OR:$<BOOL:${TFM_PARTITION_SLIH_TEST}>,$<BOOL:${TFM_PARTITION_FLIH_TEST}>>:${CMAKE_CURRENT_SOURCE_DIR}/../common/native_drivers/timer_cmsdk_drv.c>
        $<$<OR:$<BOOL:${TFM_PARTITION_SLIH_TEST}>,$<BOOL:${TFM_PARTITION_FLIH_TEST}>>:${CMAKE_CURRENT_SOURCE_DIR}/../common/retarget/platform_retarget_dev.c>
)

target_link_libraries(platform_s
    INTERFACE
        cmsis
    PRIVATE
        tfm_sprt
)

#========================= Platform BL2 =======================================#

if(BL2)
    target_sources(platform_bl2
        PRIVATE
            device/source/system_core_init.c
            boot_hal_bl2.c
            cmsis_drivers/Driver_Flash.c
            cmsis_drivers/Driver_Flash_LDROM.c
            cmsis_drivers/Driver_Flash_DFMC.c
            ../common/native_drivers/arm_uart_drv.c
            ../common/cmsis_drivers/Driver_USART.c
            ../common/retarget/platform_retarget_dev.c
            bsp/Library/StdDriver/src/clk.c
            bsp/Library/StdDriver/src/sys.c
            bsp/Library/StdDriver/src/fmc.c
            bsp/Library/StdDriver/src/dfmc.c
            bsp/Library/StdDriver/src/uart.c
            bsp/Library/StdDriver/src/rng.c
            uart_stdout.c
            nv_counters.c
    )
    target_include_directories(platform_bl2
        PUBLIC
            .
            partition
            bsp/Device/Nuvoton/M3351/Include
            bsp/Library/StdDriver/inc
            ../common/bsp/Include
            ../common/bsp/StdDriver/inc
            device/include
            device/config
            ../common/cmsis_drivers/config
        PRIVATE
            ../common/
            ${PLATFORM_DIR}/..
            ../common/native_drivers
    )
endif()

#========================= Platform Provisioning ==============================#

if(NOT PLATFORM_DEFAULT_PROVISIONING)
    target_sources(platform_s
        PRIVATE
            ${PLATFORM_DIR}/ext/common/provisioning_bundle/runtime_stub_provisioning.c
    )
    if(BL2)
        target_sources(platform_bl2
            PRIVATE
                ${PLATFORM_DIR}/ext/common/provisioning_bundle/runtime_stub_provisioning.c
        )
    endif()
endif()

if(PLATFORM_DEFAULT_PROVISIONING AND TFM_DUMMY_PROVISIONING)
    target_compile_definitions(platform_s
        PUBLIC
            # System reset request accessible from Secure/Non-secure,
            # not Secure only
            TFM_NVT_SYSRESETREQ_S_NS
        PRIVATE
            # Partition the memory without real provisioning
            TFM_NVT_INIT_NSCBA
            # Clean up DFMC for fresh test environment
            $<$<OR:$<BOOL:${TFM_S_REG_TEST}>,$<BOOL:${TFM_NS_REG_TEST}>>:TFM_NVT_CLEAN_DFMC>
    )
    if(BL2)
        target_compile_definitions(platform_bl2
            PRIVATE
                # Partition Flash/Data Flash without real provisioning
                TFM_NVT_INIT_NSCBA
        )
    endif()
endif()

#========================= Platform Crypto Keys ===============================#

if(TFM_PARTITION_CRYPTO AND NOT PLATFORM_DEFAULT_CRYPTO_KEYS)
    target_sources(platform_crypto_keys
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/crypto_keys.c
    )
    target_include_directories(platform_crypto_keys
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_compile_definitions(platform_crypto_keys
        PRIVATE
            $<$<BOOL:${TFM_DUMMY_PROVISIONING}>:TFM_DUMMY_PROVISIONING>
    )
    target_link_libraries(platform_crypto_keys
        PRIVATE
            platform_s
    )
endif()

#========================= Crypto Hardware Accelerator ========================#

if(M3351_CRYPTO_HW_ACCELERATOR)
    target_sources(platform_s
        PRIVATE
            accelerator/m3351_crypto_native.c
            accelerator/m3351_crypto_hash.c
            accelerator/m3351_crypto_cipher.c
    )
    target_include_directories(platform_s
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/accelerator
    )
    target_include_directories(tfm_config
        INTERFACE
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/accelerator>
    )
    target_compile_definitions(platform_s
        PUBLIC
            PSA_CRYPTO_DRIVER_M3351
    )

    if(BL2)
        target_sources(platform_bl2
            PRIVATE
                accelerator/m3351_crypto_native.c
                accelerator/m3351_crypto_hash.c
                accelerator/m3351_crypto_cipher.c
        )
        target_include_directories(platform_bl2
            PUBLIC
                ${CMAKE_CURRENT_SOURCE_DIR}/accelerator
        )
        target_compile_definitions(platform_bl2
            PUBLIC
                CRYPTO_HW_ACCELERATOR
                PSA_CRYPTO_DRIVER_M3351
                #MCUBOOT_HASH_STORAGE_DIRECTLY
        )
        target_compile_definitions(bootutil
            PRIVATE
                #MCUBOOT_HASH_STORAGE_DIRECTLY
        )
        target_compile_definitions(bl2_crypto_config
            INTERFACE
                CRYPTO_HW_ACCELERATOR
                PSA_CRYPTO_DRIVER_M3351
                #MCUBOOT_HASH_STORAGE_DIRECTLY
                TF_PSA_CRYPTO_ACCELERATOR_CONFIG_FILE="${CMAKE_CURRENT_SOURCE_DIR}/accelerator/tf_psa_crypto_extra_config.h"
        )
        target_include_directories(bl2_crypto_config
            INTERFACE
                ${CMAKE_CURRENT_SOURCE_DIR}/accelerator
        )
    endif()
endif()

#========================= tfm_spm ============================================#

target_sources(tfm_spm
    PRIVATE
        target_cfg.c
        tfm_hal_isolation.c
        tfm_hal_platform.c
        ../common/faults.c
        $<$<OR:$<BOOL:${CONFIG_TFM_FLIH_API}>,$<BOOL:${CONFIG_TFM_SLIH_API}>>:${PLATFORM_DIR}/ext/common/tfm_interrupts.c>
)



#========================= Files for building NS platform =====================#


if(NS)
    target_sources(platform_ns
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/device/source/startup_m3351.c
            ${CMAKE_CURRENT_SOURCE_DIR}/services/src/tfm_platform_hal_ioctl_api.c
    )
    target_add_scatter_file(platform_ns
        $<$<C_COMPILER_ID:ARMClang>:${CMAKE_CURRENT_SOURCE_DIR}/device/source/armclang/m3351_ns.sct>
        $<$<C_COMPILER_ID:GNU>:${CMAKE_CURRENT_SOURCE_DIR}/device/source/gcc/m3351_ns.ld>
        $<$<C_COMPILER_ID:IAR>:${CMAKE_CURRENT_SOURCE_DIR}/device/source/iar/m3351_ns.icf>
    )
    target_link_libraries(CMSIS_5_tfm_ns
        INTERFACE
            CMSIS_5_RTX_V8MBN
    )
endif()


install(FILES       ${TARGET_PLATFORM_PATH}/device/source/startup_m3351.c
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/arm_uart_drv.c
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/timer_cmsdk.c
                    ${TARGET_PLATFORM_PATH}/uart_stdout.c
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

install(DIRECTORY   ${TARGET_PLATFORM_PATH}/device
                    ${TARGET_PLATFORM_PATH}/bsp
                    ${TARGET_PLATFORM_PATH}/../common/cmsis_drivers
                    ${TARGET_PLATFORM_PATH}/../common/retarget
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

install(DIRECTORY   ${PLATFORM_DIR}/ext/target/nuvoton/common/bsp/StdDriver/inc
                    ${TARGET_PLATFORM_PATH}/bsp/Library/StdDriver/src
        DESTINATION ${INSTALL_PLATFORM_NS_DIR}/bsp/Library/StdDriver)

install(FILES       ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/arm_uart_drv.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/timer_cmsdk.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/uart_cmsdk_drv.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/native_drivers/timer_cmsdk_drv.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/target_cfg.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/tfm_peripherals_def.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/bsp/Include/acmp_reg.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/bsp/Include/bpwm_reg.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/bsp/Include/crc_reg.h
                    ${PLATFORM_DIR}/ext/target/nuvoton/common/bsp/Include/dac_reg.h
                    ${PLATFORM_DIR}/include/tfm_plat_defs.h
                    ${PLATFORM_DIR}/ext/common/uart_stdout.h
                    ${CMAKE_SOURCE_DIR}/lib/fih/inc/fih.h
        DESTINATION ${INSTALL_PLATFORM_NS_DIR}/include)

install(DIRECTORY   ${TARGET_PLATFORM_PATH}/partition
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

# copy all files from active platform directory
install(DIRECTORY   ${TARGET_PLATFORM_PATH}/ns/
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

install(FILES       ${TARGET_PLATFORM_PATH}/cpuarch.cmake
                    ${TARGET_PLATFORM_PATH}/config.cmake
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

install(FILES       ${TARGET_PLATFORM_PATH}/device/source/gcc/m3351_ns.ld
                    ${TARGET_PLATFORM_PATH}/device/source/armclang/m3351_ns.sct
                    ${TARGET_PLATFORM_PATH}/device/source/iar/m3351_ns.icf
        DESTINATION ${INSTALL_PLATFORM_NS_DIR}/linker_scripts)

# Install test configs
install(DIRECTORY   ${TARGET_PLATFORM_PATH}/tests
        DESTINATION ${INSTALL_PLATFORM_NS_DIR})

install(FILES       ${TARGET_PLATFORM_PATH}/tfm_builtin_key_ids.h
        DESTINATION ${INSTALL_INTERFACE_INC_DIR})

# Install Platform IOCTL
install(FILES       ${TARGET_PLATFORM_PATH}/services/include/tfm_platform_hal_ioctl_api.h
        DESTINATION ${INSTALL_INTERFACE_INC_DIR})
install(FILES       ${TARGET_PLATFORM_PATH}/services/src/tfm_platform_hal_ioctl_api.c
        DESTINATION ${INSTALL_INTERFACE_SRC_DIR})
