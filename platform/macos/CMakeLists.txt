enable_language(OBJCXX)

add_library(viet_macos_router STATIC
    src/key_router.cpp
)
target_include_directories(viet_macos_router
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(viet_macos_router
    PUBLIC
        viet_core
)
target_compile_features(viet_macos_router PUBLIC cxx_std_20)

add_executable(OSVNKey MACOSX_BUNDLE
    src/ax_surrounding.mm
    src/event_tap.mm
    src/app_delegate.mm
    src/main.mm
)
target_link_libraries(OSVNKey
    PRIVATE
        viet_macos_router
        viet_core
        "-framework Cocoa"
        "-framework ApplicationServices"
)
target_compile_features(OSVNKey PRIVATE cxx_std_20)
set_target_properties(OSVNKey PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
    OBJCXX_STANDARD 20
    OBJCXX_STANDARD_REQUIRED ON
)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(viet_macos_router PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(OSVNKey PRIVATE -Wall -Wextra -Wpedantic -fobjc-arc)
endif()
