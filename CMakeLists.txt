cmake_minimum_required(VERSION 3.24)
if(NOT DEFINED VCPKG_TARGET_TRIPLET)
    set(VCPKG_TARGET_TRIPLET "x64-windows-static-md" CACHE STRING "")
endif()

set(VXT_RELEASE_VERSION "" CACHE STRING "Release version")
set(VXT_PROJECT_VERSION "0.1.0")
if(VXT_RELEASE_VERSION)
    set(VXT_PROJECT_VERSION "${VXT_RELEASE_VERSION}")
endif()
project(VariousBookTags VERSION "${VXT_PROJECT_VERSION}" LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VXT_DEVELOPMENT_LOGGING "Enable development log verbosity" OFF)
if(DEFINED ENV{VXT_DEVELOPMENT_LOGGING})
    set(VXT_DEVELOPMENT_LOGGING "$ENV{VXT_DEVELOPMENT_LOGGING}" CACHE BOOL
        "Enable development log verbosity" FORCE)
endif()

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(COMMONLIB_PREBUILT_MULTICONFIG ON CACHE BOOL "" FORCE)
add_subdirectory(lib/commonlibsse-ng EXCLUDE_FROM_ALL)
if(NOT COMMAND add_commonlibsse_plugin)
    include(lib/commonlibsse-ng/cmake/CommonLibSSE.cmake)
endif()

find_package(tomlplusplus CONFIG REQUIRED)
find_program(POWERSHELL_EXECUTABLE NAMES pwsh powershell REQUIRED)

set(VXT_TAG_DECK_REPOSITORY_URL
    "https://github.com/RumCoy/VxT-Tag-Deck.git" CACHE STRING "")
set(VXT_TAG_DECK_REF "main" CACHE STRING "")
set(VXT_TAG_DECK_SOURCE_DIR "" CACHE PATH "")

set(VBT_TAG_DECK_WORK_DIR "${CMAKE_CURRENT_BINARY_DIR}/VxTTagDeck")
set(VBT_TAG_DECK_PATH "${VBT_TAG_DECK_WORK_DIR}/TagDeck.toml")
set(VBT_OFFICIAL_TAG_DECK_PATH "${VBT_TAG_DECK_WORK_DIR}/TagDeck_OfficialPlugins.toml")
set(VBT_TAG_ALIASES_PATH "${VBT_TAG_DECK_WORK_DIR}/TagAliases.toml")
set(VBT_TAG_DECK_SHA_PATH "${VBT_TAG_DECK_WORK_DIR}/TagDeck.sha")
set(VBT_TAG_DECK_SHA_HEADER_PATH "${VBT_TAG_DECK_WORK_DIR}/VxTTagDeckVersion.h")
set(VBT_TAG_DECK_REFRESH_SCRIPT_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/Refresh-VxTTagDeck.ps1")

set(VBT_TAG_DECK_REFRESH_COMMAND
    "${POWERSHELL_EXECUTABLE}"
    -NoProfile
    -ExecutionPolicy Bypass
    -File "${VBT_TAG_DECK_REFRESH_SCRIPT_PATH}"
    -RepositoryUrl "${VXT_TAG_DECK_REPOSITORY_URL}"
    -Ref "${VXT_TAG_DECK_REF}"
    -WorkDir "${VBT_TAG_DECK_WORK_DIR}"
    -ShaHeaderPath "${VBT_TAG_DECK_SHA_HEADER_PATH}"
    -ShaPath "${VBT_TAG_DECK_SHA_PATH}"
)
if(VXT_TAG_DECK_SOURCE_DIR)
    list(APPEND VBT_TAG_DECK_REFRESH_COMMAND
        -SourceDir "${VXT_TAG_DECK_SOURCE_DIR}")
endif()

add_custom_target(vxt_tag_deck_refresh ALL
    COMMAND ${VBT_TAG_DECK_REFRESH_COMMAND}
    BYPRODUCTS
        "${VBT_TAG_DECK_PATH}"
        "${VBT_OFFICIAL_TAG_DECK_PATH}"
        "${VBT_TAG_ALIASES_PATH}"
        "${VBT_TAG_DECK_SHA_PATH}"
        "${VBT_TAG_DECK_SHA_HEADER_PATH}"
    COMMENT "Refreshing VxT Tag Deck (${VXT_TAG_DECK_REF})"
    VERBATIM
)

set(VBT_RESOURCE_HEADER_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/Resource.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${VBT_TAG_DECK_REFRESH_SCRIPT_PATH}"
)

configure_file(
    src/VariousBookTags.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/VariousBookTags.rc"
    @ONLY
)
set_source_files_properties(
    "${CMAKE_CURRENT_BINARY_DIR}/VariousBookTags.rc"
    PROPERTIES OBJECT_DEPENDS "${VBT_TAG_DECK_PATH};${VBT_OFFICIAL_TAG_DECK_PATH}"
)

add_commonlibsse_plugin(${PROJECT_NAME}
    NAME "VariousBookTags"
    AUTHOR "RumCoy"
    SOURCES
        src/main.cpp
        src/PCH.h
        src/BookProcessor.cpp
        src/BookProcessor.h
        src/Config.cpp
        src/Config.h
        src/TomlConfig.cpp
        src/ConfigFile.h
        src/LegacyIni.h
        src/TagDeck.cpp
        src/TagDeck.h
        src/VxTResource.h
        src/Menu.cpp
        src/Menu.h
        src/EmbeddedData.cpp
        src/EmbeddedData.h
        src/FormOrigin.cpp
        src/FormOrigin.h
        src/Resource.h
        src/TagText.h
        "${CMAKE_CURRENT_BINARY_DIR}/VariousBookTags.rc"
)
add_dependencies(${PROJECT_NAME} vxt_tag_deck_refresh)

target_link_libraries(${PROJECT_NAME} PRIVATE tomlplusplus::tomlplusplus)

if(VXT_DEVELOPMENT_LOGGING)
    target_compile_definitions(${PROJECT_NAME} PRIVATE VXT_DEVELOPMENT_LOGGING=1)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "VariousBookTags")

target_include_directories(${PROJECT_NAME} PRIVATE
    "${VBT_TAG_DECK_WORK_DIR}"
)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/skse-menu-framework/resources"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
option(VBT_PRECOMPILE_HEADERS "Use precompiled headers" ON)
if(VBT_PRECOMPILE_HEADERS)
    target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
elseif(MSVC)
    set(VBT_COMMONLIB_PLUGIN_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/__${PROJECT_NAME}Plugin.cpp")
    set_property(SOURCE "${VBT_COMMONLIB_PLUGIN_SOURCE}" APPEND PROPERTY
        COMPILE_OPTIONS "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/PCH.h")
endif()
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive- /EHsc /utf-8)
endif()

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION "SKSE/Plugins"
    LIBRARY DESTINATION "SKSE/Plugins"
)
install(FILES
    resources/VariousBookTags_UserConfig.toml
    resources/VxT_TagDeck_DynamicExampleVBT.toml
    DESTINATION "SKSE/Plugins"
)

include(cmake/VxTLegal.cmake)
vxt_install_legal_bundle(
    PRODUCT_NAME "Various Book Tags"
    SOURCE_URL "https://github.com/RumCoy/Various-Book-Tags"
)
