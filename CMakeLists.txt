cmake_minimum_required(VERSION 3.16)
project(suite_bundle VERSION 0.13.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
include(GNUInstallDirs)

set(HEARTH_DSP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hearth-dsp"
    CACHE PATH "Path to the hearth-dsp checkout")
set(DUSK_EQ_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dusk-4k"
    CACHE PATH "Path to the vendored Dusk 4K EQ core")

# Plug-ins and UIs from different bundles share a host process.  With default
# visibility the dynamic linker can bind suite::Panel/kParamSpecs/Shared to a
# different plug-in's copy (REAPER dlopens with global scope), so hide
# everything except the entry points, which the export macros mark.
function(suite_hide_symbols target)
  set_target_properties(${target} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES)
endfunction()

enable_testing()

set(CLAP_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/clap"
    CACHE PATH "Directory where CLAP bundles are installed")
set(VST3_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/vst3"
    CACHE PATH "Directory where VST3 bundles are installed")
set(AU_DIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/au"
    CACHE PATH "Directory where AU bundles are installed")

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
if(APPLE)
  # The macOS CLAP editor uses Cocoa; LV2 is Linux-only.
  set(SUITE_X11 OFF)
else()
  pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)
  pkg_check_modules(LV2 REQUIRED IMPORTED_TARGET lv2)
  set(SUITE_X11 ON)
endif()

set(SUITE_UI_SOURCES src/ui/panel.cpp)
set(SUITE_DSP_SOURCES third_party/dusk-4k/FourKEQDSP.cpp)
set(SUITE_RESOURCE_FILES
  "${CMAKE_SOURCE_DIR}/assets/fonts/Jost-ExtraBold.ttf"
  "${CMAKE_SOURCE_DIR}/assets/fonts/OFL.txt")

# ---------------------------------------------------------------------------
# CLAP plug-in
# ---------------------------------------------------------------------------
if(APPLE)
enable_language(OBJCXX)
add_library(suite_control MODULE
  src/clap/suite_control_clap.cpp
  ${SUITE_UI_SOURCES}
  ${SUITE_DSP_SOURCES}
  src/ui/cocoa_view.mm)
target_include_directories(suite_control PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}"
  "${CMAKE_SOURCE_DIR}/third_party/clap/include" ${CAIRO_INCLUDE_DIRS})
target_compile_definitions(suite_control PRIVATE SUITE_MACOS_COCOA=1)
target_compile_options(suite_control PRIVATE -fobjc-arc)
target_link_libraries(suite_control PRIVATE
  PkgConfig::CAIRO PkgConfig::FREETYPE
  "-framework Cocoa" "-framework CoreGraphics" "-framework QuartzCore"
  Threads::Threads ${CMAKE_DL_LIBS})
target_compile_features(suite_control PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(suite_control PRIVATE -Wall -Wextra -fvisibility=hidden)
endif()
set_target_properties(suite_control PROPERTIES
  PREFIX ""
  OUTPUT_NAME "SuiteControl"
  SUFFIX ".dylib"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/macos")

set(CLAP_BUNDLE "${CMAKE_BINARY_DIR}/clap/SuiteControl.clap")
find_program(DYLIBBUNDLER dylibbundler)
add_custom_target(suite_control_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E remove_directory "${CLAP_BUNDLE}"
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${CLAP_BUNDLE}/Contents/MacOS"
  COMMAND ${CMAKE_COMMAND} -E copy
          "$<TARGET_FILE:suite_control>"
          "${CLAP_BUNDLE}/Contents/MacOS/SuiteControl"
  COMMAND ${CMAKE_COMMAND} -E copy
          "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist"
          "${CLAP_BUNDLE}/Contents/Info.plist"
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${CLAP_BUNDLE}/Contents/Resources/SuiteControl.resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SUITE_RESOURCE_FILES}
          "${CLAP_BUNDLE}/Contents/Resources/SuiteControl.resources/"
  DEPENDS suite_control ${SUITE_RESOURCE_FILES})
if(DYLIBBUNDLER)
  add_custom_command(TARGET suite_control_bundle POST_BUILD
    COMMAND "${DYLIBBUNDLER}" -od -b
            -x "${CLAP_BUNDLE}/Contents/MacOS/SuiteControl"
            -d "${CLAP_BUNDLE}/Contents/Frameworks"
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
  "${CMAKE_SOURCE_DIR}/third_party/clap-wrapper/src/wrapasvst3.h")
if(EXISTS "${_cw_vst3_header}")
  file(READ "${_cw_vst3_header}" _cw_vst3_text)
  if(_cw_vst3_text MATCHES "iidEqual\\(iid,")
    string(REPLACE "iidEqual(iid," "iidEqual(_iid," _cw_vst3_text "${_cw_vst3_text}")
    file(WRITE "${_cw_vst3_header}" "${_cw_vst3_text}")
    message(STATUS "clap-wrapper: patched wrapasvst3.h for iid lookup")
  endif()
endif()

set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES ON)
add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/clap-wrapper EXCLUDE_FROM_ALL)

set(SUITE_VST3_BUNDLE "${CMAKE_BINARY_DIR}/vst3/SuiteControl.vst3")
set(SUITE_AUV2_BUNDLE "${CMAKE_BINARY_DIR}/au/SuiteControl.component")

add_library(suite_control_vst3 MODULE)
add_dependencies(suite_control_vst3 suite_control_bundle)
target_add_vst3_wrapper(TARGET suite_control_vst3
  OUTPUT_NAME "SuiteControl"
  BUNDLE_IDENTIFIER "com.tylorismusic.suitecontrol"
  BUNDLE_VERSION "${PROJECT_VERSION}"
  ASSET_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/vst3"
  MACOS_EMBEDDED_CLAP_LOCATION "${CLAP_BUNDLE}")

add_library(suite_control_auv2 MODULE)
add_dependencies(suite_control_auv2 suite_control_bundle)
target_add_auv2_wrapper(TARGET suite_control_auv2
  OUTPUT_NAME "SuiteControl"
  BUNDLE_IDENTIFIER "com.tylorismusic.suitecontrol"
  BUNDLE_VERSION "${PROJECT_VERSION}"
  MANUFACTURER_NAME "tylorismusic"
  MANUFACTURER_CODE "Tylr"
  SUBTYPE_CODE "ScCt"
  INSTRUMENT_TYPE "aufx"
  MACOS_EMBEDDED_CLAP_LOCATION "${CLAP_BUNDLE}")
# The AUv2 build helper loads the CLAP bundle to read its metadata, and
# clap-wrapper only orders it after the CLAP library -- not after our bundle
# target, whose POST_BUILD runs dylibbundler over the same bundle.  Without
# this the helper can dlopen a bundle that is being rewritten (SIGSEGV).
add_dependencies(suite_control_auv2-build-helper suite_control_bundle)
set_target_properties(suite_control_auv2 PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/au")

# The wrapper generates Contents/Info.plist with its AudioComponents entry at
# build time and copies it PRE_BUILD, but CMake writes its own default bundle
# plist when the wrapper links -- and only then.  A build where the CLAP
# changed but the wrapper did not relink kept whatever plist happened to be
# there, which is how a component ends up registered nowhere.  An always-run
# target installs the generated plist after every build; the signing targets
# depend on it, so the signature covers it.
add_custom_target(suite_control_auv2_plist ALL
  COMMAND ${CMAKE_COMMAND} -E copy
          "${CMAKE_BINARY_DIR}/suite_control_auv2-build-helper-output/auv2_Info.plist"
          "$<TARGET_BUNDLE_DIR:suite_control_auv2>/Contents/Info.plist"
  COMMENT "Installing the generated AUv2 Info.plist"
  DEPENDS suite_control_auv2)

# Embedding the CLAP happens PRE_BUILD, which invalidates any signature the
# wrapper had, so re-sign the finished bundles.
find_program(CODESIGN codesign)
if(CODESIGN)
  add_custom_target(suite_control_clap_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${CLAP_BUNDLE}"
    COMMENT "Ad-hoc signing ${CLAP_BUNDLE}"
    DEPENDS suite_control_bundle
    VERBATIM)
  add_custom_target(suite_control_vst3_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${SUITE_VST3_BUNDLE}"
    COMMENT "Ad-hoc signing ${SUITE_VST3_BUNDLE}"
    DEPENDS suite_control_vst3
    VERBATIM)
  add_custom_target(suite_control_auv2_sign ALL
    COMMAND "${CODESIGN}" --force --deep --sign - "${SUITE_AUV2_BUNDLE}"
    COMMENT "Ad-hoc signing ${SUITE_AUV2_BUNDLE}"
    DEPENDS suite_control_auv2
    VERBATIM)
  add_dependencies(suite_control_auv2_sign suite_control_auv2_plist)
  # Wrappers embed and inspect the CLAP bundle; make sure our signature has
  # finished before they copy or dlopen it.
  add_dependencies(suite_control_vst3 suite_control_clap_sign)
  add_dependencies(suite_control_auv2 suite_control_clap_sign)
  add_dependencies(suite_control_auv2-build-helper suite_control_clap_sign)
endif()

install(DIRECTORY "${CLAP_BUNDLE}" DESTINATION "${CLAP_DIR}")
install(DIRECTORY "${SUITE_VST3_BUNDLE}" DESTINATION "${VST3_DIR}")
install(DIRECTORY "${SUITE_AUV2_BUNDLE}" DESTINATION "${AU_DIR}")
else()
add_library(suite_control MODULE
  src/clap/suite_control_clap.cpp
  ${SUITE_UI_SOURCES}
  ${SUITE_DSP_SOURCES})
target_include_directories(suite_control PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}"
  "${CMAKE_SOURCE_DIR}/third_party/clap/include")
target_link_libraries(suite_control PRIVATE
  PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11 Threads::Threads
  ${CMAKE_DL_LIBS})
target_compile_features(suite_control PRIVATE cxx_std_17)
target_compile_options(suite_control PRIVATE -Wall -Wextra -fvisibility=hidden)
set_target_properties(suite_control PROPERTIES
  PREFIX ""
  OUTPUT_NAME "SuiteControl")

set(CLAP_BUNDLE "${CMAKE_BINARY_DIR}/clap/SuiteControl.clap")
set(CLAP_RES "${CMAKE_BINARY_DIR}/clap/SuiteControl.resources")
add_custom_target(suite_control_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/clap"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:suite_control>" "${CLAP_BUNDLE}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CLAP_RES}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SUITE_RESOURCE_FILES}
          "${CLAP_RES}/"
  DEPENDS suite_control ${SUITE_RESOURCE_FILES})
endif()  # APPLE

# ---------------------------------------------------------------------------
# LV2 bundle (Linux only; macOS ships CLAP/VST3/AU)
# ---------------------------------------------------------------------------
if(SUITE_X11)
set(SC_LV2_DIR "${CMAKE_BINARY_DIR}/lv2/suite-control.lv2")

add_library(suite_control_lv2 MODULE
  src/suite_control_lv2.cpp
  ${SUITE_DSP_SOURCES})
target_include_directories(suite_control_lv2 PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}")
target_link_libraries(suite_control_lv2 PRIVATE PkgConfig::LV2)
target_compile_features(suite_control_lv2 PRIVATE cxx_std_17)
set_target_properties(suite_control_lv2 PROPERTIES
  PREFIX ""
  OUTPUT_NAME "suite_control"
  LIBRARY_OUTPUT_DIRECTORY "${SC_LV2_DIR}")

add_library(suite_control_lv2_ui MODULE
  src/ui/lv2_ui.cpp
  ${SUITE_UI_SOURCES})
target_include_directories(suite_control_lv2_ui PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}")
target_link_libraries(suite_control_lv2_ui PRIVATE
  PkgConfig::LV2 PkgConfig::CAIRO PkgConfig::FREETYPE PkgConfig::X11)
target_compile_features(suite_control_lv2_ui PRIVATE cxx_std_17)
set_target_properties(suite_control_lv2_ui PROPERTIES
  PREFIX ""
  OUTPUT_NAME "suite_control_ui"
  LIBRARY_OUTPUT_DIRECTORY "${SC_LV2_DIR}")

add_executable(suite_control_ttl_gen tools/gen_ttl.cpp)
target_include_directories(suite_control_ttl_gen PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}")
target_compile_features(suite_control_ttl_gen PRIVATE cxx_std_17)

add_custom_target(suite_control_lv2_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${SC_LV2_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_SOURCE_DIR}/lv2/manifest.ttl"
          "${CMAKE_SOURCE_DIR}/lv2/suite_control.ttl"
          ${SUITE_RESOURCE_FILES}
          "${SC_LV2_DIR}/"
  DEPENDS suite_control_lv2 suite_control_lv2_ui ${SUITE_RESOURCE_FILES})

add_test(NAME suite_control_ttl
  COMMAND suite_control_ttl_gen --check --root "${CMAKE_SOURCE_DIR}")

add_executable(suite_lv2_host_test test/lv2_host_test.cpp)
target_include_directories(suite_lv2_host_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(suite_lv2_host_test PRIVATE
  PkgConfig::LV2 ${CMAKE_DL_LIBS})
target_compile_features(suite_lv2_host_test PRIVATE cxx_std_17)
add_dependencies(suite_lv2_host_test suite_control_lv2_bundle)
add_test(NAME suite_lv2_host
  COMMAND suite_lv2_host_test "${SC_LV2_DIR}/suite_control.so")

add_executable(suite_lv2_ui_host_test test/lv2_ui_host_test.cpp)
target_include_directories(suite_lv2_ui_host_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(suite_lv2_ui_host_test PRIVATE
  PkgConfig::X11 PkgConfig::LV2 PkgConfig::CAIRO PkgConfig::FREETYPE
  ${CMAKE_DL_LIBS})
target_compile_features(suite_lv2_ui_host_test PRIVATE cxx_std_17)
add_dependencies(suite_lv2_ui_host_test suite_control_lv2_bundle)
find_program(XVFB_RUN xvfb-run)
if(XVFB_RUN)
  add_test(NAME suite_lv2_ui_host
    COMMAND "${XVFB_RUN}" -a -s "-screen 0 1600x1200x24"
      "$<TARGET_FILE:suite_lv2_ui_host_test>" "${SC_LV2_DIR}")
else()
  add_test(NAME suite_lv2_ui_host
    COMMAND suite_lv2_ui_host_test "${SC_LV2_DIR}")
endif()
endif()  # SUITE_X11

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
add_executable(suite_control_dsp_test test/test_dsp.cpp ${SUITE_DSP_SOURCES})
target_include_directories(suite_control_dsp_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}")
target_compile_features(suite_control_dsp_test PRIVATE cxx_std_17)
add_test(NAME suite_control_dsp COMMAND suite_control_dsp_test)

add_executable(suite_control_preview test/ui_preview.cpp ${SUITE_UI_SOURCES})
target_include_directories(suite_control_preview PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${HEARTH_DSP_DIR}/include" "${DUSK_EQ_DIR}")
target_link_libraries(suite_control_preview PRIVATE PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(suite_control_preview PRIVATE cxx_std_17)

add_executable(suite_control_panel_test test/test_panel.cpp ${SUITE_UI_SOURCES})
target_include_directories(suite_control_panel_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(suite_control_panel_test PRIVATE
  PkgConfig::CAIRO PkgConfig::FREETYPE)
target_compile_features(suite_control_panel_test PRIVATE cxx_std_17)
if(SUITE_X11)
  # The panel test drives the peer bus, which is a Linux shared-memory feature.
  add_test(NAME suite_control_panel COMMAND suite_control_panel_test)
endif()

add_executable(suite_control_host_test test/clap_host_test.cpp)
target_include_directories(suite_control_host_test PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${CMAKE_SOURCE_DIR}/third_party/clap/include")
target_link_libraries(suite_control_host_test PRIVATE ${CMAKE_DL_LIBS})
target_compile_features(suite_control_host_test PRIVATE cxx_std_17)
add_dependencies(suite_control_host_test suite_control_bundle)
if(APPLE)
  add_test(NAME suite_control_host
    COMMAND suite_control_host_test "${CLAP_BUNDLE}/Contents/MacOS/SuiteControl")
else()
  add_test(NAME suite_control_host
    COMMAND suite_control_host_test "${CLAP_BUNDLE}")
endif()

add_executable(suite_peer_protocol_test test/peer_protocol_test.cpp)
target_include_directories(suite_peer_protocol_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_features(suite_peer_protocol_test PRIVATE cxx_std_17)
if(SUITE_X11)
  add_test(NAME suite_peer_protocol COMMAND suite_peer_protocol_test)
endif()

add_executable(suite_osc_test test/osc_test.cpp)
target_include_directories(suite_osc_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(suite_osc_test PRIVATE Threads::Threads)
target_compile_features(suite_osc_test PRIVATE cxx_std_17)
add_test(NAME suite_osc COMMAND suite_osc_test)

# End-to-end peer test against the Suite Channel Plus binary from this build.
set(PLUS_CLAP "${CMAKE_BINARY_DIR}/clap/SuiteChannelPlus.clap")
add_executable(suite_peer_integration test/integration_test.cpp)
target_include_directories(suite_peer_integration PRIVATE
  "${CMAKE_SOURCE_DIR}/src" "${CMAKE_SOURCE_DIR}/third_party/clap/include")
target_link_libraries(suite_peer_integration PRIVATE ${CMAKE_DL_LIBS})
target_compile_features(suite_peer_integration PRIVATE cxx_std_17)
if(SUITE_X11)
  add_test(NAME suite_peer_integration
    COMMAND suite_peer_integration "${PLUS_CLAP}")
  add_test(NAME suite_peer_integration_focus
    COMMAND suite_peer_integration
            "${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.clap"
            "Suite Channel Focus")
endif()

suite_hide_symbols(suite_control)

if(SUITE_X11)
suite_hide_symbols(suite_control_lv2)

suite_hide_symbols(suite_control_lv2_ui)
endif()

# ---------------------------------------------------------------------------
# Suite Channel Plus (same distribution, separate plug-ins)
# ---------------------------------------------------------------------------
add_subdirectory(channel-plus)
add_subdirectory(channel-focus)

if(SUITE_X11)
# ---------------------------------------------------------------------------
# The installed LV2 bundle: all three plug-ins, one manifest, one set of
# resources.
# ---------------------------------------------------------------------------
set(SUITE_LV2_DIR "${CMAKE_BINARY_DIR}/lv2/suite.lv2")
add_custom_target(suite_lv2_bundle ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${SUITE_LV2_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          $<TARGET_FILE:suite_control_lv2>
          $<TARGET_FILE:suite_control_lv2_ui>
          $<TARGET_FILE:suite_channel_plus_lv2>
          $<TARGET_FILE:suite_channel_plus_lv2_ui>
          $<TARGET_FILE:suite_channel_focus_lv2>
          $<TARGET_FILE:suite_channel_focus_lv2_ui>
          "${CMAKE_SOURCE_DIR}/lv2/suite_control.ttl"
          "${CMAKE_SOURCE_DIR}/channel-plus/lv2/suite_channel_plus.ttl"
          "${CMAKE_SOURCE_DIR}/channel-plus/lv2/presets.ttl"
          "${CMAKE_SOURCE_DIR}/channel-focus/lv2/suite_channel_focus.ttl"
          "${CMAKE_SOURCE_DIR}/channel-focus/lv2/suite_channel_focus_presets.ttl"
          "${CMAKE_SOURCE_DIR}/assets/fonts/Jost-ExtraBold.ttf"
          "${CMAKE_SOURCE_DIR}/assets/fonts/OFL.txt"
          "${SUITE_LV2_DIR}/"
  COMMAND ${CMAKE_COMMAND}
          -DIN1=${CMAKE_SOURCE_DIR}/lv2/manifest.ttl
          -DIN2=${CMAKE_SOURCE_DIR}/channel-plus/lv2/manifest.ttl
          -DIN3=${CMAKE_SOURCE_DIR}/channel-focus/lv2/manifest.ttl
          -DOUT=${SUITE_LV2_DIR}/manifest.ttl
          -P "${CMAKE_SOURCE_DIR}/tools/merge_manifest.cmake"
  DEPENDS suite_control_lv2 suite_control_lv2_ui
          suite_channel_plus_lv2 suite_channel_plus_lv2_ui
          suite_channel_focus_lv2 suite_channel_focus_lv2_ui)

# The installed composition is what users get, so test that exact tree.
add_test(NAME bundle_layout
  COMMAND ${CMAKE_COMMAND} -DBUNDLE=${SUITE_LV2_DIR}
          -P "${CMAKE_SOURCE_DIR}/test/bundle_layout.cmake")
add_test(NAME bundle_lv2_control
  COMMAND suite_lv2_host_test "${SUITE_LV2_DIR}/suite_control.so")
add_test(NAME bundle_lv2_plus
  COMMAND plus_lv2_host_test "${SUITE_LV2_DIR}/suite_channel_plus.so")
add_test(NAME bundle_lv2_focus
  COMMAND focus_lv2_host_test "${SUITE_LV2_DIR}/suite_channel_focus.so")
find_program(XVFB_RUN_BUNDLE xvfb-run)
if(XVFB_RUN_BUNDLE)
  add_test(NAME bundle_ui_control
    COMMAND "${XVFB_RUN_BUNDLE}" -a -s "-screen 0 1600x1200x24"
            "$<TARGET_FILE:suite_lv2_ui_host_test>" "${SUITE_LV2_DIR}")
  add_test(NAME bundle_ui_plus
    COMMAND "${XVFB_RUN_BUNDLE}" -a -s "-screen 0 1600x1200x24"
            "$<TARGET_FILE:plus_lv2_ui_host_test>" "${SUITE_LV2_DIR}")
  add_test(NAME bundle_ui_focus
    COMMAND "${XVFB_RUN_BUNDLE}" -a -s "-screen 0 1600x1200x24"
            "$<TARGET_FILE:focus_lv2_ui_host_test>" "${SUITE_LV2_DIR}")
else()
  add_test(NAME bundle_ui_control
    COMMAND suite_lv2_ui_host_test "${SUITE_LV2_DIR}")
  add_test(NAME bundle_ui_plus
    COMMAND plus_lv2_ui_host_test "${SUITE_LV2_DIR}")
  add_test(NAME bundle_ui_focus
    COMMAND focus_lv2_ui_host_test "${SUITE_LV2_DIR}")
endif()
endif()  # SUITE_X11

message(STATUS "Suite bundle ${PROJECT_VERSION}")
if(SUITE_X11)
message(STATUS "  LV2: ${SUITE_LV2_DIR}")
endif()
message(STATUS "  CLAP: ${CMAKE_BINARY_DIR}/clap/SuiteControl.clap")
message(STATUS "  CLAP: ${CMAKE_BINARY_DIR}/clap/SuiteChannelPlus.clap")
message(STATUS "  CLAP: ${CMAKE_BINARY_DIR}/clap/SuiteChannelFocus.clap")
if(APPLE)
message(STATUS "  VST3: ${CMAKE_BINARY_DIR}/vst3")
message(STATUS "  AU:   ${CMAKE_BINARY_DIR}/au")
endif()
