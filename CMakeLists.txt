cmake_minimum_required(VERSION 3.21)

project(PokopiaTrackPlanner VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Opções ----
# No desktop, use -DPKTRACKS_MOBILE_UI=ON para construir a UI QML (alvo
# PokopiaTrackPlannerMobile) e testar o layout de telefone sem kit Android.
option(PKTRACKS_MOBILE_UI "Build mobile QML UI (also available on desktop for testing)" OFF)
if(ANDROID)
    set(PKTRACKS_MOBILE_UI ON CACHE BOOL "Build mobile QML UI" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)
find_package(Qt6 COMPONENTS Test)
if(PKTRACKS_MOBILE_UI)
    find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2)
endif()

qt_standard_project_setup()
if(PKTRACKS_MOBILE_UI)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

# ---- midifile (leitor de Standard MIDI Files, BSD-2) ----
# SOURCE_SUBDIR aponta para um diretório inexistente de propósito: o CMakeLists
# do midifile é legado, então compilamos a biblioteca nós mesmos.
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

# ---- núcleo compartilhado (modelo, serialização, simulação, render) ----
qt_add_library(pktracks_core STATIC
    src/AppConstants.h
    src/GridModel.cpp
    src/GridModel.h
    src/ItemTypes.cpp
    src/ItemTypes.h
    src/LaserUtils.cpp
    src/LaserUtils.h
    src/LayoutSerializer.cpp
    src/LayoutSerializer.h
    src/LayoutSimulator.cpp
    src/LayoutSimulator.h
    src/MapRenderer.cpp
    src/MapRenderer.h
)
target_include_directories(pktracks_core PUBLIC src)
target_link_libraries(pktracks_core PUBLIC Qt6::Core Qt6::Gui)

# ---- pipeline MIDI + geradores de pista ----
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

# ---- sessão do planner (áudio + edição + playback; sem Widgets) ----
qt_add_library(pktracks_session STATIC
    src/AudioEngine.cpp
    src/AudioEngine.h
    src/KeepScreenOn.cpp
    src/KeepScreenOn.h
    src/PlannerSession.cpp
    src/PlannerSession.h
)
target_link_libraries(pktracks_session PUBLIC pktracks_core Qt6::Multimedia)

# ---- UI Widgets compartilhada (canvas desktop) ----
qt_add_library(pktracks_ui STATIC
    src/GridCanvas.cpp
    src/GridCanvas.h
)
target_link_libraries(pktracks_ui PUBLIC pktracks_session Qt6::Widgets)

# ---- wizard de importação MIDI (UI Widgets) ----
qt_add_library(pktracks_wizard STATIC
    src/wizard/MidiImportWizard.cpp
    src/wizard/MidiImportWizard.h
    src/wizard/QuantizationPreviewWidget.cpp
    src/wizard/QuantizationPreviewWidget.h
)
target_link_libraries(pktracks_wizard PUBLIC pktracks_ui pktracks_midigen)

# ---- planner desktop (Widgets) — não construído no Android ----
if(NOT ANDROID)
    set(_pktracks_win32_flag)
    if(WIN32)
        set(_pktracks_win32_flag WIN32)
    endif()

    qt_add_executable(PokopiaTrackPlanner
        ${_pktracks_win32_flag}
        src/MainWindow.cpp
        src/MainWindow.h
        src/main.cpp
    )
    target_link_libraries(PokopiaTrackPlanner PRIVATE pktracks_wizard)

    qt_add_executable(PokopiaMidiWizard
        ${_pktracks_win32_flag}
        src/wizard/WizardMain.cpp
    )
    target_link_libraries(PokopiaMidiWizard PRIVATE pktracks_wizard)
endif()

# ---- UI mobile (QML): Android sempre; desktop com -DPKTRACKS_MOBILE_UI=ON ----
if(PKTRACKS_MOBILE_UI)
    set(_pktracks_mobile_win32_flag)
    if(WIN32 AND NOT ANDROID)
        set(_pktracks_mobile_win32_flag WIN32)
    endif()

    if(ANDROID)
        set(_pktracks_mobile_target PokopiaTrackPlanner)
    else()
        set(_pktracks_mobile_target PokopiaTrackPlannerMobile)
    endif()

    qt_add_executable(${_pktracks_mobile_target}
        ${_pktracks_mobile_win32_flag}
        src/mobile/main.cpp
        src/mobile/GridCanvasItem.cpp
        src/mobile/GridCanvasItem.h
        src/mobile/MidiImportController.cpp
        src/mobile/MidiImportController.h
    )
    target_link_libraries(${_pktracks_mobile_target} PRIVATE
        pktracks_session
        pktracks_midigen
        Qt6::Quick
        Qt6::QuickControls2
    )
    target_include_directories(${_pktracks_mobile_target} PRIVATE src src/mobile)

    qt_add_qml_module(${_pktracks_mobile_target}
        URI PokopiaMobile
        VERSION 1.0
        QML_FILES
            src/mobile/qml/Main.qml
            src/mobile/qml/MidiImportPage.qml
        NO_PLUGIN
    )

    if(ANDROID)
        set_target_properties(${_pktracks_mobile_target} PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_PACKAGE_NAME "com.pktracks.planner"
            QT_ANDROID_APP_NAME "Pokopia Track Planner"
        )
    endif()
endif()

# ---- testes (desktop) ----
if(NOT ANDROID AND Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(pktracks_tests
        tests/tst_pktracks.cpp
    )
    target_link_libraries(pktracks_tests PRIVATE pktracks_midigen midifile_lib Qt6::Test)
    target_compile_definitions(pktracks_tests PRIVATE PKTRACKS_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME pktracks_tests COMMAND pktracks_tests)
endif()
