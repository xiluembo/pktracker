cmake_minimum_required(VERSION 3.21)

project(PokopiaTrackPlanner VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia LinguistTools)
find_package(Qt6 COMPONENTS Test)

qt_standard_project_setup()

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

# ---- shared core (model, serialization, simulation) ----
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
)
target_include_directories(pktracks_core PUBLIC src)
target_link_libraries(pktracks_core PUBLIC Qt6::Core Qt6::Gui)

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

# ---- shared UI (canvas, audio) ----
qt_add_library(pktracks_ui STATIC
    src/AudioEngine.cpp
    src/AudioEngine.h
    src/GridCanvas.cpp
    src/GridCanvas.h
    src/Translations.cpp
    src/Translations.h
)
target_link_libraries(pktracks_ui PUBLIC pktracks_core Qt6::Widgets Qt6::Multimedia)

# ---- MIDI import wizard (UI) ----
qt_add_library(pktracks_wizard STATIC
    src/wizard/MidiImportWizard.cpp
    src/wizard/MidiImportWizard.h
    src/wizard/QuantizationPreviewWidget.cpp
    src/wizard/QuantizationPreviewWidget.h
)
target_link_libraries(pktracks_wizard PUBLIC pktracks_ui pktracks_midigen)

# ---- planner ----
qt_add_executable(PokopiaTrackPlanner
    WIN32
    src/MainWindow.cpp
    src/MainWindow.h
    src/main.cpp
)
target_link_libraries(PokopiaTrackPlanner PRIVATE pktracks_wizard)

# ---- standalone wizard ----
qt_add_executable(PokopiaMidiWizard
    WIN32
    src/wizard/WizardMain.cpp
)
target_link_libraries(PokopiaMidiWizard PRIVATE pktracks_wizard)

# ---- translations (source language: English) ----
set(PKTRACKS_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/pktracks_pt_BR.ts)
qt_add_lrelease(pktracks_ui
    TS_FILES ${PKTRACKS_TS_FILES}
    QM_FILES_OUTPUT_VARIABLE PKTRACKS_QM_FILES
)
foreach(app_target PokopiaTrackPlanner PokopiaMidiWizard)
    qt_add_resources(${app_target} "translations"
        PREFIX /i18n
        BASE ${CMAKE_CURRENT_BINARY_DIR}
        FILES ${PKTRACKS_QM_FILES}
    )
endforeach()

# Refresh the .ts files from the sources: cmake --build <dir> --target update_translations
# (all of src/ is scanned because most strings live in the static libraries)
add_custom_target(update_translations
    COMMAND Qt6::lupdate ${CMAKE_CURRENT_SOURCE_DIR}/src -locations none -ts ${PKTRACKS_TS_FILES}
    VERBATIM
)

# ---- tests ----
if(Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(pktracks_tests
        tests/tst_pktracks.cpp
    )
    target_link_libraries(pktracks_tests PRIVATE pktracks_midigen midifile_lib Qt6::Test)
    target_compile_definitions(pktracks_tests PRIVATE PKTRACKS_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME pktracks_tests COMMAND pktracks_tests)
endif()
