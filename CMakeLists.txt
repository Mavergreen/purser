cmake_minimum_required(VERSION 3.25)
project(Purser LANGUAGES C OBJC)

find_package(MavericksShipyard REQUIRED)
include(MavericksSparkle)

if(NOT DEFINED PURSER_VERSION)
  message(FATAL_ERROR "Set PURSER_VERSION to the Shipyard-derived package version")
endif()

set(PURSER_YYJSON_PIN "${CMAKE_CURRENT_SOURCE_DIR}/components/yyjson/version")
file(STRINGS "${PURSER_YYJSON_PIN}" PURSER_YYJSON_PIN_LINES REGEX "^(REPO|DIGEST|SHA256)=")
foreach(l IN LISTS PURSER_YYJSON_PIN_LINES)
  string(REGEX REPLACE "^([A-Z0-9]+)=(.*)$" "\\1" k "${l}")
  string(REGEX REPLACE "^([A-Z0-9]+)=(.*)$" "\\2" v "${l}")
  set(PURSER_YYJSON_${k} "${v}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PURSER_YYJSON_PIN}")
# platform: the tree's path names its commit, so a bump compiles fresh objects; the tarball's mtimes are the
# commit's, older than any object built before, and a fixed path would leave Make keeping the old ones.
set(PURSER_YYJSON_SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/yyjson-${PURSER_YYJSON_DIGEST}")
execute_process(COMMAND sh "${MavericksShipyard_SCRIPTS}/fetch_pinned_source.sh" "${PURSER_YYJSON_REPO}"
    "${PURSER_YYJSON_DIGEST}" "${PURSER_YYJSON_SHA256}" "${PURSER_YYJSON_SOURCE_DIR}"
  ERROR_VARIABLE PURSER_YYJSON_ERR RESULT_VARIABLE PURSER_YYJSON_RC)
if(NOT PURSER_YYJSON_RC EQUAL 0 OR NOT EXISTS "${PURSER_YYJSON_SOURCE_DIR}/src/yyjson.h")
  message(FATAL_ERROR "Purser parses JSON with the yyjson pinned in components/yyjson/version "
    "(REPO '${PURSER_YYJSON_REPO}', DIGEST '${PURSER_YYJSON_DIGEST}', SHA256 '${PURSER_YYJSON_SHA256}'): "
    "fetch_pinned_source.sh exited ${PURSER_YYJSON_RC} and said: ${PURSER_YYJSON_ERR}")
endif()
add_library(purser_yyjson OBJECT "${PURSER_YYJSON_SOURCE_DIR}/src/yyjson.c")
target_include_directories(purser_yyjson PUBLIC "${PURSER_YYJSON_SOURCE_DIR}/src")
set_target_properties(purser_yyjson PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_compile_options(purser_yyjson PRIVATE -O2)

file(GLOB PURSER_CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.c")
add_library(purser_core STATIC ${PURSER_CORE_SOURCES})
target_include_directories(purser_core PUBLIC src/core)
set_target_properties(purser_core PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_compile_options(purser_core PRIVATE -Wall -Wextra -Werror -Os)
target_link_libraries(purser_core PUBLIC purser_yyjson)

set(PURSER_YYJSON_LICENSE "${PURSER_YYJSON_SOURCE_DIR}/LICENSE")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-yyjson"
  COMMAND ${CMAKE_COMMAND} -E copy "${PURSER_YYJSON_LICENSE}" "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-yyjson"
  DEPENDS "${PURSER_YYJSON_LICENSE}")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/LICENSE-yyjson" PROPERTIES
  MACOSX_PACKAGE_LOCATION Resources GENERATED TRUE)

execute_process(COMMAND sh "${MavericksShipyard_SCRIPTS}/product-name.sh" updater-app purser
  OUTPUT_VARIABLE PURSER_UPDATER_APP OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE PURSER_UPDATER_RC)
if(NOT PURSER_UPDATER_RC EQUAL 0 OR PURSER_UPDATER_APP STREQUAL "")
  message(FATAL_ERROR "purser is not in shipyard's product registry (product-name.sh updater-app purser exited ${PURSER_UPDATER_RC})")
endif()

mavericks_add_updater_app(
  PRODUCT purser
  PRODUCT_NAME "Mavericks Purser"
  ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns"
  VERSION "${PURSER_VERSION}"
  CONFIRM_TITLE "Mavericks Purser updated"
  CONFIRM_BODY "Quit and reopen Purser to use the new version.")

set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns" PROPERTIES
  MACOSX_PACKAGE_LOCATION Resources)

add_executable(purser MACOSX_BUNDLE
  src/mac/main.m
  src/mac/AppDelegate.m
  src/mac/PURMac.m
  src/mac/PURStatusController.m
  "${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns"
  "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-yyjson")
set_target_properties(purser PROPERTIES
  OUTPUT_NAME Purser
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PURSER_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PURSER_VERSION}")
# spec: the compat guard's strict Objective-C analyzer reads sends best from optimized code
target_compile_options(purser PRIVATE -fobjc-arc -Wall -Wextra -Wno-unused-parameter -Werror -Os)
target_compile_definitions(purser PRIVATE
  PURSER_VERSION="${PURSER_VERSION}"
  PURSER_UPDATER_APP_PATH="/${PURSER_UPDATER_APP}")
target_link_libraries(purser PRIVATE purser_core "-framework Cocoa" "-framework Security")
mavericks_assert_binary_compatible(purser)
