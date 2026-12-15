# Third-party dependencies, pinned. Fetched with CPM into .cache/cpm (or $CPM_SOURCE_CACHE).
if(NOT DEFINED ENV{CPM_SOURCE_CACHE} AND NOT DEFINED CPM_SOURCE_CACHE)
    set(CPM_SOURCE_CACHE "${CMAKE_SOURCE_DIR}/.cache/cpm" CACHE PATH "CPM download cache")
endif()
include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

# JUCE 9 (AGPLv3)
CPMAddPackage(
    NAME JUCE
    GITHUB_REPOSITORY juce-framework/JUCE
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)

if(SYNTRA_BUILD_TESTS)
    # Catch2 v3 (BSL-1.0)
    CPMAddPackage(
        NAME Catch2
        GITHUB_REPOSITORY catchorg/Catch2
        VERSION 3.16.1
        GIT_SHALLOW TRUE
        OPTIONS "CATCH_INSTALL_DOCS OFF" "CATCH_INSTALL_EXTRAS OFF")
endif()
