# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
idf_component_register(
	SRCS
		"main.c"
	PRIV_REQUIRES
		esp_app_format
		esp_hal_wdt
		esp_rom
		fatfs
		nvs_flash
		badge-bsp
		supertux
		tpk_sdlog
		tpk_crashlog
		tpk_heartbeat
	INCLUDE_DIRS
		"."
)
if(SX_RELEASE)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE SX_RELEASE=1)
endif()
