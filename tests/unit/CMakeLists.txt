# Unit tests that need no board: the firmware's own source files, compiled
# unchanged for native_sim and run on the host.
#
#   west twister -T tests/unit -p native_sim/native/64
#
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(pmc_unit)

set(APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../app/src)

target_include_directories(app PRIVATE ${APP_SRC})
target_sources(app PRIVATE
    src/test_form_field.c
    src/test_co_sdo.c
    src/test_hostname_rule.c
    src/test_auth.c
    # The units under test, from the application tree, not copies of them.
    ${APP_SRC}/form_field.c
    ${APP_SRC}/co_sdo.c
    ${APP_SRC}/hostname_rule.c
    ${APP_SRC}/auth.c
)
