cmake_minimum_required(VERSION 3.21)

project(TuxKit VERSION 0.1.0 LANGUAGES CXX)

include(CMakePackageConfigHelpers)

option(TUXKIT_BUILD_CLI "Build the tuxkitctl command line utility" ON)
option(TUXKIT_BUILD_TESTS "Build TuxKit tests" ON)

add_library(tuxkit STATIC
    src/TuxKit.cpp
)
add_library(TuxKit::tuxkit ALIAS tuxkit)

target_include_directories(tuxkit
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)
target_compile_features(tuxkit PUBLIC cxx_std_20)
target_compile_definitions(tuxkit
    PUBLIC
        TUXKIT_VERSION="${PROJECT_VERSION}"
)

if(UNIX)
    target_compile_definitions(tuxkit PRIVATE TUXKIT_UNIX=1)
endif()

if(TUXKIT_BUILD_CLI)
    add_executable(tuxkitctl
        apps/tuxkitctl/main.cpp
    )
    target_link_libraries(tuxkitctl PRIVATE TuxKit::tuxkit)
endif()

if(TUXKIT_BUILD_TESTS AND (CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME OR BUILD_TESTING))
    include(CTest)
    if(BUILD_TESTING)
        add_executable(tuxkit_tests
            tests/TuxKitTests.cpp
        )
        target_link_libraries(tuxkit_tests PRIVATE TuxKit::tuxkit)
        add_test(NAME TuxKitTests COMMAND tuxkit_tests)
    endif()
endif()

install(TARGETS tuxkit
    EXPORT TuxKitTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT TuxKitTargets
    NAMESPACE TuxKit::
    DESTINATION lib/cmake/TuxKit
)
configure_package_config_file(
    cmake/TuxKitConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/TuxKitConfig.cmake"
    INSTALL_DESTINATION lib/cmake/TuxKit
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/TuxKitConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/TuxKitConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/TuxKitConfigVersion.cmake"
    DESTINATION lib/cmake/TuxKit
)
if(TUXKIT_BUILD_CLI)
    install(TARGETS tuxkitctl RUNTIME DESTINATION bin)
endif()
install(DIRECTORY extensions/ DESTINATION share/tuxkit/extensions)
install(DIRECTORY share/ DESTINATION share)
