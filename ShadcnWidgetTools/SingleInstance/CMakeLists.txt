set(SHADCN_SINGLE_INSTANCE_TARGET ShadcnWidgetToolsSingleInstance)

if (EMSCRIPTEN OR ANDROID OR IOS)
    message(FATAL_ERROR "重复运行检测只支持 Windows、macOS 与 Linux，请关闭 SHADCN_BUILD_SINGLE_INSTANCE")
endif ()

find_package(Qt6 REQUIRED COMPONENTS Network)

qt_add_library(${SHADCN_SINGLE_INSTANCE_TARGET} STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/ShadSingleInstance.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/ShadSingleInstance.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/private/ShadSingleInstancePrivate.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/private/ShadSingleInstancePrivate.cpp"
)
add_library(ShadcnWidgetTools::ShadcnWidgetToolsSingleInstance ALIAS ${SHADCN_SINGLE_INSTANCE_TARGET})

target_compile_options(${SHADCN_SINGLE_INSTANCE_TARGET} PRIVATE ${SHADCN_UTF8_COMPILE_OPTIONS})

target_include_directories(${SHADCN_SINGLE_INSTANCE_TARGET}
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/private
)

target_link_libraries(${SHADCN_SINGLE_INSTANCE_TARGET} PUBLIC ShadcnWidgetTools::ShadcnWidgetTools Qt6::Widgets)
target_link_libraries(${SHADCN_SINGLE_INSTANCE_TARGET} PRIVATE Qt6::Network)
if (WIN32)
    target_link_libraries(${SHADCN_SINGLE_INSTANCE_TARGET} PRIVATE user32)
endif ()

set_target_properties(${SHADCN_SINGLE_INSTANCE_TARGET} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    DEBUG_POSTFIX "d"
)
