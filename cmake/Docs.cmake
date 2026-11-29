############################################################################
#
# File: Docs.cmake
# Description: CMake build script for generating documentation using Doxygen
#
############################################################################

if(NOT BUILD_DOCS)
    return()
endif()

find_package(Doxygen OPTIONAL_COMPONENTS dot)

if(NOT DOXYGEN_FOUND)
    message(WARNING "Error: Doxygen not found - the 'docs' target is unavailable")
    return()
endif()

# Values substituted into docs/Doxyfile.in
get_property(_ftpIncludeDirs GLOBAL PROPERTY COMPONENT_INCLUDE_DIRS)
list(APPEND _ftpIncludeDirs ${GENERATED_INCLUDE_DIR})
list(JOIN _ftpIncludeDirs " " DOXYGEN_INCLUDE_DIRS)

if(DOXYGEN_DOT_FOUND)
    set(DOXYGEN_HAVE_DOT "YES")
else()
    set(DOXYGEN_HAVE_DOT "NO")
endif()

if(WARNINGS_AS_ERRORS)
    set(DOXYGEN_WARN_AS_ERROR "FAIL_ON_WARNINGS")
else()
    set(DOXYGEN_WARN_AS_ERROR "NO")
endif()

configure_file(
    ${PROJECT_SOURCE_DIR}/docs/Doxyfile.in
    ${PROJECT_BINARY_DIR}/Doxyfile
    @ONLY
)

add_custom_target(docs
    COMMAND Doxygen::doxygen ${PROJECT_BINARY_DIR}/Doxyfile
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Generating API documentation -> ${PROJECT_BINARY_DIR}/docs/html/index.html"
    VERBATIM
)