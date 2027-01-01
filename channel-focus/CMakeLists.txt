cmake_minimum_required(VERSION 3.16)
project(suite_channel_focus VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
include(GNUInstallDirs)

get_filename_component(SUITE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

set(HEARTH_DSP_DIR "${SUITE_ROOT}/third_party/hearth-dsp"
    CACHE PATH "Path to the hearth-dsp checkout")
if(NOT EXISTS "${HEARTH_DSP_DIR}/include/hdsp/hdsp.hpp")
  message(FATAL_ERROR "hearth-dsp not found at ${HEARTH_DSP_DIR}")
endif()

include_directories(
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${HEARTH_DSP_DIR}/include")

# Plug-ins and UIs from different bundles share a host process.  With default
# visibility the dynamic linker can bind suite::Panel/kParamSpecs/Shared to a
# different plug-in's copy (REAPER dlopens with global scope), so hide
# everything except the entry points, which the export macros mark.
if(NOT COMMAND suite_hide_symbols)
  function(suite_hide_symbols target)
    set_target_properties(${target} PROPERTIES
      CXX_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN YES)
  endfunction()
endif()

enable_testing()

set(CLAP_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/clap"
    CACHE PATH "Directory where CLAP bundles are installed")
set(VST3_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/vst3"
    CACHE PATH "Directory where VST3 bundles are installed")
set(AU_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/au"
    CACHE PATH "Directory where AU bundles are installed")
set(LV2_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/lv2"
    CACHE PATH "Directory where the LV2 bundle is installed")

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
if(NOT APPLE)
  pkg_check_modules(LV2 REQUIRED IMPORTED_TARGET lv2)
endif()
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
# The editor hosts are X11 today.  macOS builds the portable subset (DSP,
# panel, tests, tools) until a Cocoa view lands, so X11 stays optional.
option(SUITE_NO_X11 "Skip X11 editor targets (portable subset)" OFF)
if(APPLE OR SUITE_NO_X11)
  set(SUITE_X11 OFF)
else()
  pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)
  set(SUITE_X11 ON)
endif()

set(SUITE_UI_SOURCES src/ui/panel.cpp)
set(SUITE_DSP_SOURCES "")

# ---------------------------------------------------------------------------
# CLAP plugin: one cairo editor (X11 on Linux, Cocoa on macOS).
# ---------------------------------------------------------------------------
set(SUITE_RESOURCE_FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Jost-ExtraBold.ttf"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/OFL.txt")

if(APPLE)
enable_language(OBJCXX)
add_library(suite_channel_focus MODULE
  src/clap/suite_channel_focus_clap.cpp
  ${SUITE_UI_SOURCES}
  ${SUITE_DSP_SOURCES}
  src/ui/cocoa_view.mm)
target_include_directories(suite_channel_focus PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${SUITE_ROOT}/third_party/clap/include"
  "${HEARTH_DSP_DIR}/include"
  ${CAIRO_INCLUDE_DIRS})
target_compile_definitions(suite_channel_focus PRIVATE SUITE_MACOS_COCOA=1)
target_compile_options(suite_channel_focus PRIVATE -fobjc-arc)
target_link_libraries(suite_channel_focus PRIVATE
  PkgConfig::CAIRO PkgConfig::FREETYPE
  "-framework Cocoa" "-framework CoreGraphics" "-framework QuartzCore"
  Threads::Threads ${CMAKE_DL_LIBS})
target_compile_features(suite_channel_focus PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(suite_channel_focus PRIVATE -Wall -Wextra -fvisibility=hidden)
endif()
set_target_properties(suite_channel_focus PROPERTIES
  PREFIX ""
  OUTPUT_NAME "SuiteChannelFocus"
  SUFFIX ".dylib"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/macos")

set(SUITE_CLAP_BUNDLE "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.clap")
find_program(DYLIBBUNDLER dylibbundler)
add_custom_target(suite_channel_focus_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E remove_directory "${SUITE_CLAP_BUNDLE}"
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${SUITE_CLAP_BUNDLE}/Contents/MacOS"
  COMMAND ${CMAKE_COMMAND} -E copy
          "$<TARGET_FILE:suite_channel_focus>"
          "${SUITE_CLAP_BUNDLE}/Contents/MacOS/SuiteChannelFocus"
  COMMAND ${CMAKE_COMMAND} -E copy
          "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist"
          "${SUITE_CLAP_BUNDLE}/Contents/Info.plist"
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${SUITE_CLAP_BUNDLE}/Contents/Resources/SuiteChannelFocus.resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SUITE_RESOURCE_FILES}
          "${SUITE_CLAP_BUNDLE}/Contents/Resources/SuiteChannelFocus.resources/"
  DEPENDS suite_channel_focus ${SUITE_RESOURCE_FILES})
if(DYLIBBUNDLER)
  add_custom_command(TARGET suite_channel_focus_bundle POST_BUILD
    COMMAND "${DYLIBBUNDLER}" -od -b
            -x "${SUITE_CLAP_BUNDLE}/Contents/MacOS/SuiteChannelFocus"
            -d "${SUITE_CLAP_BUNDLE}/Contents/Frameworks"
            -p "@loader_path/../Frameworks")
endif()
# ---------------------------------------------------------------------------
# VST3 and AUv2 projections of the same CLAP (clap-wrapper)
#
# Both wrappers load the .clap we just built from their own Contents/PlugIns,
# so the bundles stay self-contained: no copy of the plug-in has to be
# installed for the wrapper to work.
# ---------------------------------------------------------------------------
# clap-wrapper 0.18's VST3 queryInterface uses an unqualified `iid`, which
# newer compilers reject as ambiguous with the Steinberg interface iids.
# Pass its `_iid` argument instead (same patch as Comp Suite/Tre/5153).
set(_cw_vst3_header
  "${SUITE_ROOT}/third_party/clap-wrapper/src/wrapasvst3.h")
if(EXISTS "${_cw_vst3_header}")
  file(READ "${_cw_vst3_header}" _cw_vst3_text)
  if(_cw_vst3_text MATCHES "iidEqual\\(iid,")
    string(REPLACE "iidEqual(iid," "iidEqual(_iid," _cw_vst3_text "${_cw_vst3_text}")
    file(WRITE "${_cw_vst3_header}" "${_cw_vst3_text}")
    message(STATUS "clap-wrapper: patched wrapasvst3.h for iid lookup")
  endif()
endif()

if(NOT TARGET clap)
  set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES ON)
  add_subdirectory(${SUITE_ROOT}/third_party/clap-wrapper EXCLUDE_FROM_ALL)
endif()

set(SUITE_VST3_BUNDLE "${CMAKE_BINARY_DIR}/vst3/SuiteChannelFocus.vst3")
set(SUITE_AUV2_BUNDLE "${CMAKE_BINARY_DIR}/au/SuiteChannelFocus.component")

add_library(suite_channel_focus_vst3 MODULE)
add_dependencies(suite_channel_focus_vst3 suite_channel_focus_bundle)
target_add_vst3_wrapper(TARGET suite_channel_focus_vst3
  OUTPUT_NAME "SuiteChannelFocus"
  BUNDLE_IDENTIFIER "com.tylorismusic.suitechannelfocus"
  BUNDLE_VERSION "${PROJECT_VERSION}"
  ASSET_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/vst3"
  MACOS_EMBEDDED_CLAP_LOCATION "${SUITE_CLAP_BUNDLE}")

add_library(suite_channel_focus_auv2 MODULE)
add_dependencies(suite_channel_focus_auv2 suite_channel_focus_bundle)
target_add_auv2_wrapper(TARGET suite_channel_focus_auv2
  OUTPUT_NAME "SuiteChannelFocus"
  BUNDLE_IDENTIFIER "com.tylorismusic.suitechannelfocus"
  BUNDLE_VERSION "${PROJECT_VERSION}"
  MANUFACTURER_NAME "tylorismusic"
  MANUFACTURER_CODE "Tylr"
  SUBTYPE_CODE "ScFc"
  INSTRUMENT_TYPE "aufx"
  MACOS_EMBEDDED_CLAP_LOCATION "${SUITE_CLAP_BUNDLE}")
# The AUv2 build helper loads the CLAP bundle to read its metadata, and
# clap-wrapper only orders it after the CLAP library -- not after our bundle
# target, whose POST_BUILD runs dylibbundler over the same bundle.  Without
# this the helper can dlopen a bundle that is being rewritten (SIGSEGV).
add_dependencies(suite_channel_focus_auv2-build-helper suite_channel_focus_bundle)
set_target_properties(suite_channel_focus_auv2 PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/au")

# The wrapper generates Contents/Info.plist with its AudioComponents entry at
# build time and copies it PRE_BUILD, but CMake writes its own default bundle
# plist when the wrapper links -- and only then.  A build where the CLAP
# changed but the wrapper did not relink kept whatever plist happened to be
# there, which is how a component ends up registered nowhere.  An always-run
# target installs the generated plist after every build; the signing targets
# depend on it, so the signature covers it.
add_custom_target(suite_channel_focus_auv2_plist ALL
  COMMAND ${CMAKE_COMMAND} -E copy
          "${CMAKE_BINARY_DIR}/suite_channel_focus_auv2-build-helper-output/auv2_Info.plist"
          "$<TARGET_BUNDLE_DIR:suite_channel_focus_auv2>/Contents/Info.plist"
  COMMENT "Installing the generated AUv2 Info.plist"
  DEPENDS suite_channel_focus_auv2)

# Embedding the CLAP happens PRE_BUILD, which invalidates any signature the
# wrapper had, so re-sign the finished bundles.
find_program(CODESIGN codesign)
if(CODESIGN)
  add_custom_target(suite_channel_focus_clap_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${SUITE_CLAP_BUNDLE}"
    COMMENT "Ad-hoc signing ${SUITE_CLAP_BUNDLE}"
    DEPENDS suite_channel_focus_bundle
    VERBATIM)
  add_custom_target(suite_channel_focus_vst3_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${SUITE_VST3_BUNDLE}"
    COMMENT "Ad-hoc signing ${SUITE_VST3_BUNDLE}"
    DEPENDS suite_channel_focus_vst3
    VERBATIM)
  add_custom_target(suite_channel_focus_auv2_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${SUITE_AUV2_BUNDLE}"
    COMMENT "Ad-hoc signing ${SUITE_AUV2_BUNDLE}"
    DEPENDS suite_channel_focus_auv2
    VERBATIM)
  add_dependencies(suite_channel_focus_auv2_sign suite_channel_focus_auv2_plist)
  # Wrappers embed and inspect the CLAP bundle; make sure our signature has
  # finished before they copy or dlopen it.
  add_dependencies(suite_channel_focus_vst3 suite_channel_focus_clap_sign)
  add_dependencies(suite_channel_focus_auv2 suite_channel_focus_clap_sign)
  add_dependencies(suite_channel_focus_auv2-build-helper suite_channel_focus_clap_sign)
endif()

install(DIRECTORY "${SUITE_CLAP_BUNDLE}" DESTINATION "${CLAP_DIR}")
install(DIRECTORY "${SUITE_VST3_BUNDLE}" DESTINATION "${VST3_DIR}")
install(DIRECTORY "${SUITE_AUV2_BUNDLE}" DESTINATION "${AU_DIR}")
elseif(SUITE_X11)
add_library(suite_channel_focus MODULE
  src/clap/suite_channel_focus_clap.cpp
  ${SUITE_UI_SOURCES}
  ${SUITE_DSP_SOURCES})
target_include_directories(suite_channel_focus PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${SUITE_ROOT}/third_party/clap/include"
  "${HEARTH_DSP_DIR}/include")
target_link_libraries(suite_channel_focus PRIVATE
  PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11
  Threads::Threads ${CMAKE_DL_LIBS})
target_compile_features(suite_channel_focus PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(suite_channel_focus PRIVATE -Wall -Wextra -fvisibility=hidden)
endif()
set_target_properties(suite_channel_focus PROPERTIES
  PREFIX ""
  OUTPUT_NAME "SuiteChannelFocus"
  SUFFIX ".clap"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/clap")

add_custom_target(suite_channel_focus_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SUITE_RESOURCE_FILES}
          "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.resources/"
  DEPENDS suite_channel_focus ${SUITE_RESOURCE_FILES})

install(TARGETS suite_channel_focus LIBRARY DESTINATION "${CLAP_DIR}")
install(FILES ${SUITE_RESOURCE_FILES}
        DESTINATION "${CLAP_DIR}/SuiteChannelFocus.resources")
endif()  # APPLE / SUITE_X11

# ---------------------------------------------------------------------------
# LV2 bundle (Linux only)
# ---------------------------------------------------------------------------
if(NOT APPLE)
set(LV2_BUNDLE_DIR "${CMAKE_BINARY_DIR}/lv2/suite-channel-focus.lv2")

add_library(suite_channel_focus_lv2 MODULE
  src/suite_channel_focus_lv2.cpp
  ${SUITE_DSP_SOURCES})
target_include_directories(suite_channel_focus_lv2 PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${HEARTH_DSP_DIR}/include")
target_link_libraries(suite_channel_focus_lv2 PRIVATE PkgConfig::LV2)
target_compile_features(suite_channel_focus_lv2 PRIVATE cxx_std_17)
set_target_properties(suite_channel_focus_lv2 PROPERTIES
  PREFIX ""
  OUTPUT_NAME "suite_channel_focus"
  LIBRARY_OUTPUT_DIRECTORY "${LV2_BUNDLE_DIR}")

if(SUITE_X11)
add_library(suite_channel_focus_lv2_ui MODULE
  src/ui/lv2_ui.cpp
  ${SUITE_UI_SOURCES})
target_include_directories(suite_channel_focus_lv2_ui PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${HEARTH_DSP_DIR}/include")
target_link_libraries(suite_channel_focus_lv2_ui PRIVATE
  PkgConfig::LV2 PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11)
target_compile_features(suite_channel_focus_lv2_ui PRIVATE cxx_std_17)
set_target_properties(suite_channel_focus_lv2_ui PROPERTIES
  PREFIX ""
  OUTPUT_NAME "suite_channel_focus_ui"
  LIBRARY_OUTPUT_DIRECTORY "${LV2_BUNDLE_DIR}")

add_custom_target(suite_channel_focus_lv2_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${LV2_BUNDLE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/manifest.ttl"
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/suite_channel_focus.ttl"
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/suite_channel_focus_presets.ttl"
          "${LV2_BUNDLE_DIR}/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SUITE_RESOURCE_FILES}
          "${LV2_BUNDLE_DIR}/"
  DEPENDS suite_channel_focus_lv2 suite_channel_focus_lv2_ui
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/manifest.ttl"
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/suite_channel_focus.ttl"
          "${CMAKE_CURRENT_SOURCE_DIR}/lv2/suite_channel_focus_presets.ttl"
          ${SUITE_RESOURCE_FILES})
endif()  # SUITE_X11

install(TARGETS suite_channel_focus_lv2 LIBRARY DESTINATION "${LV2_DIR}/suite-channel-focus.lv2")
if(SUITE_X11)
  install(TARGETS suite_channel_focus_lv2_ui
          LIBRARY DESTINATION "${LV2_DIR}/suite-channel-focus.lv2")
endif()
install(FILES
          lv2/manifest.ttl
          lv2/suite_channel_focus.ttl
          lv2/suite_channel_focus_presets.ttl
        ${SUITE_RESOURCE_FILES}
        DESTINATION "${LV2_DIR}/suite-channel-focus.lv2")
endif()  # NOT APPLE

# ---------------------------------------------------------------------------
# Tools
# ---------------------------------------------------------------------------
add_executable(focus_ttl_gen tools/gen_ttl.cpp)
target_include_directories(focus_ttl_gen PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(focus_ttl_gen PRIVATE cxx_std_17)
add_test(NAME focus_ttl
  COMMAND focus_ttl_gen --check --root "${CMAKE_CURRENT_SOURCE_DIR}")

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
add_executable(focus_dsp_test test/test_dsp.cpp ${SUITE_DSP_SOURCES})
target_include_directories(focus_dsp_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${HEARTH_DSP_DIR}/include")
target_compile_features(focus_dsp_test PRIVATE cxx_std_17)
add_test(NAME focus_dsp COMMAND focus_dsp_test)

add_executable(focus_peer_test test/peer_test.cpp)
target_include_directories(focus_peer_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(focus_peer_test PRIVATE cxx_std_17)
if(NOT APPLE)
  # The peer bus is a Linux shared-memory feature; elsewhere it is a no-op.
  add_test(NAME focus_peer COMMAND focus_peer_test)
endif()

add_executable(focus_panel_test test/test_panel.cpp ${SUITE_UI_SOURCES})
target_include_directories(focus_panel_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(focus_panel_test PRIVATE PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(focus_panel_test PRIVATE cxx_std_17)
add_test(NAME focus_panel COMMAND focus_panel_test)

add_executable(focus_ui_preview test/ui_preview.cpp ${SUITE_UI_SOURCES})
target_include_directories(focus_ui_preview PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(focus_ui_preview PRIVATE PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(focus_ui_preview PRIVATE cxx_std_17)

if(SUITE_X11)
add_executable(focus_clap_host_test test/clap_host_test.cpp)
target_include_directories(focus_clap_host_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src" "${SUITE_ROOT}/third_party/clap/include")
target_link_libraries(focus_clap_host_test PRIVATE
  PkgConfig::X11 ${CMAKE_DL_LIBS})
target_compile_features(focus_clap_host_test PRIVATE cxx_std_17)
add_dependencies(focus_clap_host_test suite_channel_focus_bundle)
find_program(XVFB_RUN xvfb-run)
if(XVFB_RUN)
  add_test(NAME focus_clap_host
    COMMAND "${XVFB_RUN}" -a -s "-screen 0 1600x1200x24"
      "$<TARGET_FILE:focus_clap_host_test>" "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.clap")
else()
  add_test(NAME focus_clap_host
    COMMAND focus_clap_host_test "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.clap")
endif()

add_executable(focus_lv2_host_test test/lv2_host_test.cpp)
target_include_directories(focus_lv2_host_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(focus_lv2_host_test PRIVATE
  PkgConfig::LV2 ${CMAKE_DL_LIBS})
target_compile_features(focus_lv2_host_test PRIVATE cxx_std_17)
add_dependencies(focus_lv2_host_test suite_channel_focus_lv2_bundle)
add_test(NAME focus_lv2_host
  COMMAND focus_lv2_host_test "${CMAKE_BINARY_DIR}/lv2/suite-channel-focus.lv2/suite_channel_focus.so")

add_executable(focus_lv2_ui_host_test test/lv2_ui_host_test.cpp)
target_include_directories(focus_lv2_ui_host_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(focus_lv2_ui_host_test PRIVATE
  PkgConfig::X11 ${CMAKE_DL_LIBS})
target_compile_features(focus_lv2_ui_host_test PRIVATE cxx_std_17)
add_dependencies(focus_lv2_ui_host_test suite_channel_focus_lv2_bundle)
if(XVFB_RUN)
  add_test(NAME focus_lv2_ui_host
    COMMAND "${XVFB_RUN}" -a -s "-screen 0 1600x1200x24"
      "$<TARGET_FILE:focus_lv2_ui_host_test>" "${CMAKE_BINARY_DIR}/lv2/suite-channel-focus.lv2")
else()
  add_test(NAME focus_lv2_ui_host
    COMMAND focus_lv2_ui_host_test "${CMAKE_BINARY_DIR}/lv2/suite-channel-focus.lv2")
endif()
endif()  # SUITE_X11

# ---------------------------------------------------------------------------
# Distribution
# ---------------------------------------------------------------------------
if(SUITE_X11)
add_custom_target(focus_dist
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/dist"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
          "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
          "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
          "${CMAKE_BINARY_DIR}/"
  COMMAND ${CMAKE_COMMAND} -E tar czf
          "dist/suite-channel-${PROJECT_VERSION}-linux-x86_64.tar.gz"
          README.md LICENSE THIRD_PARTY_NOTICES.md
          lv2/suite-channel-focus.lv2 clap/SuiteChannelFocus.clap clap/SuiteChannelFocus.resources
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  DEPENDS suite_channel_focus_lv2_bundle suite_channel_focus_bundle
  COMMENT "Packing suite-channel-${PROJECT_VERSION}")
endif()  # SUITE_X11

if(TARGET suite_channel_focus)
  suite_hide_symbols(suite_channel_focus)
endif()

if(TARGET suite_channel_focus_lv2)
  suite_hide_symbols(suite_channel_focus_lv2)
endif()

if(TARGET suite_channel_focus_lv2_ui)
  suite_hide_symbols(suite_channel_focus_lv2_ui)
endif()
