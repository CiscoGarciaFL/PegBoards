add_library(pegboards_designer_core STATIC
    BoardCatalogModel.cpp
    BoardCatalogModel.hpp
    PlaytestModel.cpp
    PlaytestModel.hpp
    TargetProfileModel.cpp
    TargetProfileModel.hpp
    TargetPreviewModel.cpp
    TargetPreviewModel.hpp
    TileSetModel.cpp
    TileSetModel.hpp
)

target_include_directories(pegboards_designer_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pegboards_designer_core
    PUBLIC
        pegboards_runtime
        Qt6::Concurrent
        Qt6::Core
        Qt6::Gui
)
target_compile_features(pegboards_designer_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(pegboards_designer_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(pegboards_designer_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

qt_add_executable(PegBoardsDesigner
    main.cpp
)

set_target_properties(PegBoardsDesigner PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

qt_add_qml_module(PegBoardsDesigner
    URI PegBoards.Designer
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

target_link_libraries(PegBoardsDesigner
    PRIVATE
        pegboards_runtime
        pegboards_designer_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
)

target_compile_definitions(PegBoardsDesigner PRIVATE
    PEGBOARDS_DEFAULT_CATALOG_PATH="${CMAKE_SOURCE_DIR}/../boards/boards.json"
    PEGBOARDS_DISPLAY_PROFILE_ROOT="${CMAKE_SOURCE_DIR}/../targets"
    PEGBOARDS_DEFAULT_TILESET_PATH="${CMAKE_SOURCE_DIR}/../targets/ti994a/skins/board-sources.json"
)

if(WIN32)
    get_target_property(QT_QMAKE_EXECUTABLE Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(QT_BINARY_DIRECTORY "${QT_QMAKE_EXECUTABLE}" DIRECTORY)
    find_program(QT_WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt
        HINTS "${QT_BINARY_DIRECTORY}"
        NO_DEFAULT_PATH
        REQUIRED
    )

    add_custom_command(TARGET PegBoardsDesigner POST_BUILD
        COMMAND "${QT_WINDEPLOYQT_EXECUTABLE}"
            --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml"
            "$<TARGET_FILE:PegBoardsDesigner>"
        COMMENT "Deploying Qt runtime and QML modules for PegBoardsDesigner"
        VERBATIM
    )
endif()
