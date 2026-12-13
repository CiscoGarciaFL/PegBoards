add_library(pegboards_runtime STATIC
    src/pegboards_runtime.c
)

set_target_properties(pegboards_runtime PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
)

target_include_directories(pegboards_runtime
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(pegboards_runtime PRIVATE /W4 /permissive-)
else()
    target_compile_options(pegboards_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
