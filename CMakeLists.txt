# Copyright (C) 2026 Push X! <pushx.br@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.21)

project(Railtune VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Options ----
# On desktop, use -DPKTRACKS_MOBILE_UI=ON to build the QML UI (target
# RailtuneMobile) and test the phone layout without an Android kit.
option(PKTRACKS_MOBILE_UI "Build mobile QML UI (also available on desktop for testing)" OFF)
if(ANDROID OR EMSCRIPTEN)
    set(PKTRACKS_MOBILE_UI ON CACHE BOOL "Build mobile QML UI" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia LinguistTools)
if(NOT EMSCRIPTEN)
    find_package(Qt6 COMPONENTS Test)
endif()
if(PKTRACKS_MOBILE_UI)
    # 6.9: safe areas (system bars and display cutouts)
    find_package(Qt6 6.9 REQUIRED COMPONENTS Quick QuickControls2)
endif()

qt_standard_project_setup()
if(PKTRACKS_MOBILE_UI)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

# ---- midifile (Standard MIDI File reader, BSD-2) ----
# SOURCE_SUBDIR points to a non-existent directory on purpose: midifile ships a
# legacy CMakeLists, so we build the library ourselves.
include(FetchContent)
FetchContent_Declare(midifile
    URL https://github.com/craigsapp/midifile/archive/98917df5b1bf0d6e8d4c0e5fff86d6b05343e793.zip
    URL_HASH SHA256=005cab033b5d224c26e9e093af382371acf6c0010c5caca5ed497dd8f3a6e833
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR do-not-add
)
FetchContent_MakeAvailable(midifile)

add_library(midifile_lib STATIC
    ${midifile_SOURCE_DIR}/src/Binasc.cpp
    ${midifile_SOURCE_DIR}/src/MidiEvent.cpp
    ${midifile_SOURCE_DIR}/src/MidiEventList.cpp
    ${midifile_SOURCE_DIR}/src/MidiFile.cpp
    ${midifile_SOURCE_DIR}/src/MidiMessage.cpp
)
target_include_directories(midifile_lib PUBLIC ${midifile_SOURCE_DIR}/include)
if(MSVC)
    target_compile_definitions(midifile_lib PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# ---- sharing by link and QR code ----
# Only the web apps offer it; elsewhere it is built for the tests.
if(EMSCRIPTEN OR (NOT ANDROID AND Qt6Test_FOUND))
    set(PKTRACKS_SHARE ON)
    # QR Code generator (MIT). The C version, as the C++ one reports a text that
    # does not fit with an exception, which the WebAssembly build cannot catch.
    FetchContent_Declare(qrcodegen
        URL https://github.com/nayuki/QR-Code-generator/archive/7ad95cedd8464a87f82221283612732ae4f3f305.zip
        URL_HASH SHA256=eb96d12754fdcdfea669cf60ccffe8a8e26f681228ff7566246efe2feec74ff5
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR do-not-add
    )
    FetchContent_MakeAvailable(qrcodegen)
    add_library(qrcodegen_lib STATIC ${qrcodegen_SOURCE_DIR}/c/qrcodegen.c)
    target_include_directories(qrcodegen_lib PUBLIC ${qrcodegen_SOURCE_DIR}/c)
endif()

# ---- shared core (model, serialization, simulation, rendering) ----
qt_add_library(pktracks_core STATIC
    src/AboutInfo.cpp
    src/AboutInfo.h
    src/AppConstants.h
    src/BuildProgress.cpp
    src/BuildProgress.h
    src/GridModel.cpp
    src/GridModel.h
    src/ItemTypes.cpp
    src/ItemTypes.h
    src/LaserUtils.cpp
    src/LaserUtils.h
    src/LayoutCodec.cpp
    src/LayoutCodec.h
    src/LayoutSerializer.cpp
    src/LayoutSerializer.h
    src/LayoutSimulator.cpp
    src/LayoutSimulator.h
    src/MapRenderer.cpp
    src/MapRenderer.h
    src/Materials.cpp
    src/Materials.h
    src/QrCodePainter.cpp
    src/QrCodePainter.h
    src/ShareLink.cpp
    src/ShareLink.h
    src/Translations.cpp
    src/Translations.h
)
target_include_directories(pktracks_core PUBLIC src)
target_link_libraries(pktracks_core PUBLIC Qt6::Core Qt6::Gui)
set_source_files_properties(src/AboutInfo.cpp PROPERTIES
    COMPILE_DEFINITIONS "RAILTUNE_VERSION=\"${PROJECT_VERSION}\""
)

# Shown by the about screens. Embedded, so that every package carries them.
set_source_files_properties(LICENSE PROPERTIES QT_RESOURCE_ALIAS GPL-3.0.txt)
qt_add_resources(pktracks_core "licenses"
    PREFIX /licenses
    BASE licenses
    FILES
        LICENSE
        licenses/Apache-2.0.txt
        licenses/LGPL-2.1.txt
        licenses/LGPL-3.0.txt
        licenses/emscripten.txt
        licenses/libcxx.txt
        licenses/midifile.txt
        licenses/qr-code-generator.txt
        licenses/qt-third-party.txt
)
set(_pktracks_about_icon packaging/icons/hicolor/256x256/apps/io.github.xiluembo.Railtune.png)
set_source_files_properties(${_pktracks_about_icon} PROPERTIES QT_RESOURCE_ALIAS railtune.png)
qt_add_resources(pktracks_core "about_icon"
    PREFIX /icons
    FILES ${_pktracks_about_icon}
)

# ---- MIDI pipeline + track generators ----
qt_add_library(pktracks_midigen STATIC
    src/midi/MidiSong.cpp
    src/midi/MidiSong.h
    src/generator/ImportProfile.h
    src/generator/NoteMapping.cpp
    src/generator/NoteMapping.h
    src/generator/TrackGenerator.cpp
    src/generator/TrackGenerator.h
)
target_link_libraries(pktracks_midigen PUBLIC pktracks_core PRIVATE midifile_lib)

# ---- planner session (audio + editing + playback; no Widgets) ----
qt_add_library(pktracks_session STATIC
    src/AudioEngine.cpp
    src/AudioEngine.h
    src/KeepScreenOn.cpp
    src/KeepScreenOn.h
    src/PlannerSession.cpp
    src/PlannerSession.h
)
target_link_libraries(pktracks_session PUBLIC pktracks_core Qt6::Multimedia)

# ---- QR codes, and the share dialog of the Widgets UI ----
if(PKTRACKS_SHARE)
    qt_add_library(pktracks_qr STATIC
        src/share/QrCode.cpp
        src/share/QrCode.h
    )
    target_link_libraries(pktracks_qr PUBLIC pktracks_core PRIVATE qrcodegen_lib)

    qt_add_library(pktracks_share_ui STATIC
        src/share/ShareDialog.cpp
        src/share/ShareDialog.h
    )
    target_link_libraries(pktracks_share_ui PUBLIC pktracks_qr Qt6::Widgets)
endif()

# ---- browser files and address (WebAssembly only) ----
if(EMSCRIPTEN)
    qt_add_library(pktracks_web STATIC
        src/web/WebFiles.cpp
        src/web/WebFiles.h
        src/web/WebPage.cpp
        src/web/WebPage.h
    )
    target_include_directories(pktracks_web PUBLIC src)
    target_link_libraries(pktracks_web PUBLIC Qt6::Core)
endif()

# ---- shared Widgets UI (desktop canvas) ----
qt_add_library(pktracks_ui STATIC
    src/AboutDialogs.cpp
    src/AboutDialogs.h
    src/GridCanvas.cpp
    src/GridCanvas.h
    src/MapRuler.cpp
    src/MapRuler.h
    src/MaterialsPanel.cpp
    src/MaterialsPanel.h
)
target_link_libraries(pktracks_ui PUBLIC pktracks_session Qt6::Widgets)

# ---- MIDI import wizard (Widgets UI) ----
qt_add_library(pktracks_wizard STATIC
    src/wizard/MidiImportWizard.cpp
    src/wizard/MidiImportWizard.h
    src/wizard/QuantizationPreviewWidget.cpp
    src/wizard/QuantizationPreviewWidget.h
)
target_link_libraries(pktracks_wizard PUBLIC pktracks_ui pktracks_midigen)

# ---- desktop planner (Widgets) — not built on Android ----
if(NOT ANDROID)
    set(_pktracks_win32_flag)
    if(WIN32)
        set(_pktracks_win32_flag WIN32)
    endif()

    qt_add_executable(Railtune
        ${_pktracks_win32_flag}
        src/MainWindow.cpp
        src/MainWindow.h
        src/main.cpp
    )
    target_link_libraries(Railtune PRIVATE pktracks_wizard)
endif()

# ---- mobile UI (QML): always on Android; on desktop with -DPKTRACKS_MOBILE_UI=ON ----
if(PKTRACKS_MOBILE_UI)
    set(_pktracks_mobile_win32_flag)
    if(WIN32 AND NOT ANDROID)
        set(_pktracks_mobile_win32_flag WIN32)
    endif()

    if(ANDROID)
        set(_pktracks_mobile_target Railtune)
    else()
        set(_pktracks_mobile_target RailtuneMobile)
    endif()

    qt_add_executable(${_pktracks_mobile_target}
        ${_pktracks_mobile_win32_flag}
        src/mobile/main.cpp
        src/mobile/GridCanvasItem.cpp
        src/mobile/GridCanvasItem.h
        src/mobile/ItemIcon.cpp
        src/mobile/ItemIcon.h
        src/mobile/MidiImportController.cpp
        src/mobile/MidiImportController.h
        src/mobile/QrCodeItem.cpp
        src/mobile/QrCodeItem.h
    )
    target_link_libraries(${_pktracks_mobile_target} PRIVATE
        pktracks_session
        pktracks_midigen
        Qt6::Quick
        Qt6::QuickControls2
    )
    target_include_directories(${_pktracks_mobile_target} PRIVATE src src/mobile)

    set_source_files_properties(
        src/mobile/qml/Icons.qml
        src/mobile/qml/Theme.qml
        PROPERTIES QT_QML_SINGLETON_TYPE TRUE
    )
    qt_add_qml_module(${_pktracks_mobile_target}
        URI RailtuneUi
        VERSION 1.0
        QML_FILES
            src/mobile/qml/AboutPage.qml
            src/mobile/qml/AppIcon.qml
            src/mobile/qml/AppMenuItem.qml
            src/mobile/qml/BuildBar.qml
            src/mobile/qml/EditorPage.qml
            src/mobile/qml/EmptyState.qml
            src/mobile/qml/FloatingPanel.qml
            src/mobile/qml/FormPage.qml
            src/mobile/qml/IconButton.qml
            src/mobile/qml/Icons.qml
            src/mobile/qml/LayerControl.qml
            src/mobile/qml/LicensePage.qml
            src/mobile/qml/LinkButton.qml
            src/mobile/qml/Main.qml
            src/mobile/qml/MaterialsPage.qml
            src/mobile/qml/MidiImportPage.qml
            src/mobile/qml/NoticeDialog.qml
            src/mobile/qml/PageHeader.qml
            src/mobile/qml/PaletteBar.qml
            src/mobile/qml/PlaybackControls.qml
            src/mobile/qml/PrimaryButton.qml
            src/mobile/qml/SectionCard.qml
            src/mobile/qml/SegmentedControl.qml
            src/mobile/qml/SelectionBar.qml
            src/mobile/qml/SettingRow.qml
            src/mobile/qml/SettingsSheet.qml
            src/mobile/qml/SharePage.qml
            src/mobile/qml/Snackbar.qml
            src/mobile/qml/StepIndicator.qml
            src/mobile/qml/Theme.qml
            src/mobile/qml/ThirdPartyPage.qml
        NO_PLUGIN
    )

    if(ANDROID)
        set_target_properties(${_pktracks_mobile_target} PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_PACKAGE_NAME "com.pktracks.planner"
            QT_ANDROID_APP_NAME "Railtune"
        )
    endif()
endif()

# ---- WebAssembly (multi-threaded kit, required by Qt Multimedia) ----
if(EMSCRIPTEN)
    target_link_libraries(pktracks_wizard PUBLIC pktracks_web pktracks_share_ui)
    target_link_libraries(RailtuneMobile PRIVATE pktracks_web pktracks_qr)
    target_sources(RailtuneMobile PRIVATE
        src/mobile/ShareController.cpp
        src/mobile/ShareController.h
        src/mobile/WebFileBridge.cpp
        src/mobile/WebFileBridge.h
    )
    set_target_properties(Railtune RailtuneMobile PROPERTIES
        QT_WASM_PTHREAD_POOL_SIZE 4
        QT_WASM_INITIAL_MEMORY 64MB
    )
    # The Widgets UI relies on nested event loops (modal dialogs, busy
    # indicator), which the browser only allows with Asyncify. Its default 4 KB
    # stack overflows ("unreachable") on a dialog opened from the wizard.
    target_link_options(Railtune PRIVATE -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 -Os)
endif()

# ---- translations (source language: English) ----
set(PKTRACKS_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/pktracks_pt_BR.ts)
qt_add_lrelease(pktracks_core
    TS_FILES ${PKTRACKS_TS_FILES}
    QM_FILES_OUTPUT_VARIABLE PKTRACKS_QM_FILES
)
# Which of these exist depends on the platform and on PKTRACKS_MOBILE_UI.
foreach(app_target Railtune RailtuneMobile)
    if(TARGET ${app_target})
        qt_add_resources(${app_target} "translations"
            PREFIX /i18n
            BASE ${CMAKE_CURRENT_BINARY_DIR}
            FILES ${PKTRACKS_QM_FILES}
        )
        if(EMSCRIPTEN)
            set(_qt_translations ${QT6_INSTALL_PREFIX}/${QT6_INSTALL_TRANSLATIONS})
            qt_add_resources(${app_target} "qt_translations"
                PREFIX /i18n
                BASE ${_qt_translations}
                FILES ${_qt_translations}/qtbase_pt_BR.qm
            )
        endif()
    endif()
endforeach()

# Refresh the .ts files from the sources: cmake --build <dir> --target update_translations
# (all of src/ is scanned because most strings live in the static libraries)
add_custom_target(update_translations
    COMMAND Qt6::lupdate ${CMAKE_CURRENT_SOURCE_DIR}/src -locations none -ts ${PKTRACKS_TS_FILES}
    VERBATIM
)

# ---- icons and install/deploy (desktop) ----
# Base of the packages built by CI. On Windows and macOS the Qt deployment
# happens here; on Linux linuxdeploy takes care of it (AppImage and Flatpak).
if(NOT ANDROID AND NOT EMSCRIPTEN)
    set(_pktracks_apps Railtune)
    if(PKTRACKS_MOBILE_UI)
        list(APPEND _pktracks_apps RailtuneMobile)
    endif()

    set(_pktracks_icons ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons)
    foreach(_app IN LISTS _pktracks_apps)
        if(WIN32)
            target_sources(${_app} PRIVATE packaging/windows/app.rc)
        elseif(APPLE)
            target_sources(${_app} PRIVATE ${_pktracks_icons}/app.icns)
            set_source_files_properties(${_pktracks_icons}/app.icns
                PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        endif()

        set_target_properties(${_app} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_ICON_FILE app.icns
            MACOSX_BUNDLE_BUNDLE_NAME ${_app}
            MACOSX_BUNDLE_GUI_IDENTIFIER io.github.xiluembo.${_app}
            MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
            MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        )
        install(TARGETS ${_app}
            BUNDLE DESTINATION .
            RUNTIME DESTINATION bin
        )

        if(WIN32 OR APPLE)
            if(_app STREQUAL "RailtuneMobile")
                qt_generate_deploy_qml_app_script(TARGET ${_app} OUTPUT_SCRIPT _deploy_script)
            else()
                qt_generate_deploy_app_script(TARGET ${_app} OUTPUT_SCRIPT _deploy_script)
            endif()
            install(SCRIPT ${_deploy_script})
        endif()
    endforeach()

    if(MSVC)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION bin)
        include(InstallRequiredSystemLibraries)
    endif()
endif()

# Each test also writes its log to test-logs/: ctest sometimes gets no output
# from a failed test on Windows, and CI keeps these files.
function(pktracks_add_test name)
    set(logs "${CMAKE_BINARY_DIR}/test-logs")
    file(MAKE_DIRECTORY "${logs}")
    add_test(NAME ${name} COMMAND ${name} -v1 -o -,txt -o "${logs}/${name}.txt,txt")
endfunction()

# ---- wizard tests (desktop) ----
if(NOT ANDROID AND Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(pktracks_wizard_tests
        tests/tst_midi_import_wizard.cpp
    )
    target_link_libraries(pktracks_wizard_tests PRIVATE pktracks_wizard midifile_lib Qt6::Test)
    pktracks_add_test(pktracks_wizard_tests)
    set_tests_properties(pktracks_wizard_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# ---- tests (desktop) ----
if(NOT ANDROID AND Qt6Test_FOUND)
    enable_testing()

    qt_add_executable(pktracks_import_tests
        tests/tst_midi_import_controller.cpp
        src/mobile/MidiImportController.cpp
        src/mobile/MidiImportController.h
    )
    target_include_directories(pktracks_import_tests PRIVATE src src/mobile)
    target_link_libraries(pktracks_import_tests PRIVATE
        pktracks_session pktracks_midigen midifile_lib Qt6::Test)
    pktracks_add_test(pktracks_import_tests)

    qt_add_executable(pktracks_tests
        tests/tst_pktracks.cpp
    )
    target_link_libraries(pktracks_tests PRIVATE pktracks_midigen midifile_lib Qt6::Test)
    target_compile_definitions(pktracks_tests PRIVATE PKTRACKS_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
    pktracks_add_test(pktracks_tests)

    qt_add_executable(pktracks_session_tests
        tests/tst_planner_session.cpp
    )
    target_link_libraries(pktracks_session_tests PRIVATE pktracks_session Qt6::Test)
    pktracks_add_test(pktracks_session_tests)

    qt_add_executable(pktracks_share_tests
        tests/tst_share.cpp
    )
    target_link_libraries(pktracks_share_tests PRIVATE pktracks_share_ui pktracks_midigen Qt6::Test)
    pktracks_add_test(pktracks_share_tests)
    set_tests_properties(pktracks_share_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# ---- mobile canvas tests (desktop, with -DPKTRACKS_MOBILE_UI=ON) ----
if(PKTRACKS_MOBILE_UI AND NOT ANDROID AND Qt6Test_FOUND)
    qt_add_executable(pktracks_canvas_tests
        tests/tst_grid_canvas_item.cpp
        src/mobile/GridCanvasItem.cpp
        src/mobile/GridCanvasItem.h
    )
    target_include_directories(pktracks_canvas_tests PRIVATE src src/mobile)
    target_link_libraries(pktracks_canvas_tests PRIVATE pktracks_session Qt6::Quick Qt6::Test)
    pktracks_add_test(pktracks_canvas_tests)
    set_tests_properties(pktracks_canvas_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# ---- mobile QML tests (desktop, with -DPKTRACKS_MOBILE_UI=ON) ----
if(PKTRACKS_MOBILE_UI AND NOT ANDROID AND Qt6Test_FOUND)
    qt_add_executable(pktracks_qml_tests
        tests/tst_mobile_qml.cpp
        src/mobile/ItemIcon.cpp
        src/mobile/ItemIcon.h
        src/mobile/MidiImportController.cpp
        src/mobile/MidiImportController.h
        src/mobile/QrCodeItem.cpp
        src/mobile/QrCodeItem.h
        src/mobile/ShareController.cpp
        src/mobile/ShareController.h
    )
    target_include_directories(pktracks_qml_tests PRIVATE src src/mobile)
    target_link_libraries(pktracks_qml_tests PRIVATE
        pktracks_qr pktracks_session pktracks_midigen midifile_lib Qt6::Quick Qt6::QuickControls2 Qt6::Test)
    target_compile_definitions(pktracks_qml_tests PRIVATE PKTRACKS_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
    pktracks_add_test(pktracks_qml_tests)
    set_tests_properties(pktracks_qml_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# ---- main window tests (desktop) ----
if(NOT ANDROID AND Qt6Test_FOUND)
    qt_add_executable(pktracks_window_tests
        tests/tst_main_window.cpp
        src/MainWindow.cpp
        src/MainWindow.h
    )
    target_link_libraries(pktracks_window_tests PRIVATE pktracks_wizard Qt6::Test)
    pktracks_add_test(pktracks_window_tests)
    set_tests_properties(pktracks_window_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
