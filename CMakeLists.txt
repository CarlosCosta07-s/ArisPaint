cmake_minimum_required(VERSION 3.21)
project(ArisPaint VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Gui Widgets Network Multimedia)

add_library(arispaint_lib STATIC
    src/core/AutoSave.cpp
    src/core/Balloon.cpp
    src/core/Comic.cpp
    src/core/DrawingRuler.cpp
    src/core/Document.cpp
    src/core/Brush.cpp
    src/core/BrushPreset.cpp
    src/core/OpenBrushes.cpp
    src/core/BrushDynamics.cpp
    src/core/StrokeDynamics.cpp
    src/core/ColorPalette.cpp
    src/core/ColorSampling.cpp
    src/core/Filters.cpp
    src/core/FilterLibrary.cpp
    src/core/Smudge.cpp
    src/core/SmartShape.cpp
    src/core/FloodFill.cpp
    src/core/Materials.cpp
    src/core/Liquify.cpp
    src/core/Psd.cpp
    src/core/LayerObject.cpp
    src/core/Animation.cpp
    src/core/Manga.cpp
    src/core/Tile.cpp
    src/core/AnimationExport.cpp
    src/core/AutoAction.cpp
    src/core/Pages.cpp
    src/core/SvgExport.cpp
    src/core/VectorLayer.cpp
    src/core/Gif.cpp
    src/core/ProcessRecorder.cpp
    src/core/FileIO.cpp
    src/ui/Canvas.cpp
    src/ui/ColorPicker.cpp
    src/ui/CurveEditor.cpp
    src/ui/Icons.cpp
    resources/arispaint_icon.qrc
    src/ui/LayerPanel.cpp
    src/ui/MainWindow.cpp
    src/ui/UpdateManager.cpp
    src/ui/Navigator.cpp
    src/ui/ReferencePanel.cpp
    src/ui/ColorSliders.cpp
    src/ui/ViewOptionsPopup.cpp
    src/ui/CommandPalette.cpp
    src/ui/MangaDialogs.cpp
    src/ui/TileDialogs.cpp
    src/ui/LibraryWindow.cpp
    src/ui/ArtworkViewerDialog.cpp
    src/ui/NewCanvasDialog.cpp
    src/ui/QuickToolWheel.cpp
    src/ui/SpeedpaintDialog.cpp
    src/ui/VideoExportDialog.cpp
    src/ui/AnimatedToolButton.cpp
    src/ui/LiquifyDialog.cpp
    src/ui/Timeline.cpp
    src/ui/PageDialog.cpp
    src/ui/VectorDialog.cpp
    src/ui/UiKit.cpp
)
target_include_directories(arispaint_lib PUBLIC src)
target_link_libraries(arispaint_lib PUBLIC Qt6::Widgets Qt6::Network Qt6::Multimedia)
target_compile_definitions(arispaint_lib PUBLIC ARISPAINT_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(arispaint_lib PUBLIC /utf-8 /W3)
else()
    target_compile_options(arispaint_lib PRIVATE -Wall -Wextra)
endif()

add_executable(ArisPaint WIN32 src/main.cpp)
target_link_libraries(ArisPaint PRIVATE arispaint_lib)

# A mesma arte incorporada ao aplicativo é rasterizada em várias resoluções
# e incorporada como recurso nativo ao executável Windows.
if(WIN32)
    add_executable(ArisPaintIconGenerator
        src/icon_generator.cpp
        src/ui/Icons.cpp
        resources/arispaint_icon.qrc
    )
    target_include_directories(ArisPaintIconGenerator PRIVATE src)
    target_link_libraries(ArisPaintIconGenerator PRIVATE Qt6::Gui)

    set(ARISPAINT_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
    set(ARISPAINT_ICON_FILE "${ARISPAINT_GENERATED_DIR}/arispaint.ico")
    set(ARISPAINT_ICON_FILE_RC "${ARISPAINT_ICON_FILE}")
    file(MAKE_DIRECTORY "${ARISPAINT_GENERATED_DIR}")
    configure_file(resources/arispaint.rc.in
                   "${ARISPAINT_GENERATED_DIR}/arispaint.rc" @ONLY)

    add_custom_command(
        OUTPUT "${ARISPAINT_ICON_FILE}"
        COMMAND $<TARGET_FILE:ArisPaintIconGenerator> "${ARISPAINT_ICON_FILE}"
        DEPENDS ArisPaintIconGenerator
        VERBATIM
    )
    add_custom_target(ArisPaintNativeIcon DEPENDS "${ARISPAINT_ICON_FILE}")
    target_sources(ArisPaint PRIVATE "${ARISPAINT_GENERATED_DIR}/arispaint.rc")
    set_source_files_properties("${ARISPAINT_GENERATED_DIR}/arispaint.rc"
                                PROPERTIES GENERATED TRUE
                                           OBJECT_DEPENDS "${ARISPAINT_ICON_FILE}")
    add_dependencies(ArisPaint ArisPaintNativeIcon)
endif()

include(GNUInstallDirs)
install(TARGETS ArisPaint RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(name test_core test_ui test_library test_updater)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE arispaint_lib Qt6::Test)
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()
endif()
