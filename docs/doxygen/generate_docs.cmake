# generate_docs.cmake — Doxygen documentation generation for yytools
#
# Called from root CMakeLists.txt when YYTOOLS_BUILD_DOC=ON.
# If Doxygen is not found, this script silently returns (no error).
# Set YYTOOLS_BUILD_DOC_PDF=ON to also generate PDF (requires LaTeX).

# ---------------------------------------------------------------------------
# Find Doxygen
# ---------------------------------------------------------------------------
find_package(Doxygen QUIET)

if(NOT DOXYGEN_FOUND)
    message(STATUS "Doxygen not found — documentation will not be built. "
                   "Install Doxygen (https://www.doxygen.nl/) and re-configure "
                   "with -DYYTOOLS_BUILD_DOC=ON to enable.")
    return()
endif()

message(STATUS "Doxygen found: ${DOXYGEN_EXECUTABLE}")

# ---------------------------------------------------------------------------
# Locate Doxyfile
# ---------------------------------------------------------------------------
set(YYTOOLS_DOXYFILE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/docs/doxygen")
set(YYTOOLS_DOXYFILE "${YYTOOLS_DOXYFILE_DIR}/Doxyfile")

if(NOT EXISTS "${YYTOOLS_DOXYFILE}")
    message(WARNING "Doxyfile not found at ${YYTOOLS_DOXYFILE} — skipping documentation.")
    return()
endif()

# ---------------------------------------------------------------------------
# PDF option
# ---------------------------------------------------------------------------
option(YYTOOLS_BUILD_DOC_PDF "Also generate PDF documentation (requires LaTeX)" OFF)

if(YYTOOLS_BUILD_DOC_PDF)
    set(YYTOOLS_GENERATE_LATEX "YES")
    find_program(YYTOOLS_PDFLATEX pdflatex)
    if(YYTOOLS_PDFLATEX)
        set(YYTOOLS_LATEX_CMD "${YYTOOLS_PDFLATEX}")
        set(YYTOOLS_LATEX_ARGS "-interaction=nonstopmode -halt-on-error")
    else()
        find_program(YYTOOLS_TECTONIC tectonic)
        if(YYTOOLS_TECTONIC)
            set(YYTOOLS_LATEX_CMD "${YYTOOLS_TECTONIC}")
            set(YYTOOLS_LATEX_ARGS "")
        else()
            message(WARNING "Neither pdflatex nor tectonic found — PDF generation disabled. "
                           "Install texlive or tectonic to enable PDF output.")
            set(YYTOOLS_GENERATE_LATEX "NO")
        endif()
    endif()
else()
    set(YYTOOLS_GENERATE_LATEX "NO")
endif()

# ---------------------------------------------------------------------------
# Configure Doxyfile (substitute @VAR@ placeholders)
# ---------------------------------------------------------------------------
set(YYTOOLS_DOXYFILE_OUT "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.configured")

file(READ "${YYTOOLS_DOXYFILE}" YYTOOLS_DOXYFILE_CONTENT)

string(REPLACE "@PROJECT_VERSION@" "${PROJECT_VERSION}"
       YYTOOLS_DOXYFILE_CONTENT "${YYTOOLS_DOXYFILE_CONTENT}")
string(REPLACE "@yytools_SOURCE_DIR@" "${yytools_SOURCE_DIR}"
       YYTOOLS_DOXYFILE_CONTENT "${YYTOOLS_DOXYFILE_CONTENT}")
string(REPLACE "@CMAKE_CURRENT_BINARY_DIR@" "${CMAKE_CURRENT_BINARY_DIR}"
       YYTOOLS_DOXYFILE_CONTENT "${YYTOOLS_DOXYFILE_CONTENT}")
string(REPLACE "@GENERATE_LATEX@" "${YYTOOLS_GENERATE_LATEX}"
       YYTOOLS_DOXYFILE_CONTENT "${YYTOOLS_DOXYFILE_CONTENT}")

file(WRITE "${YYTOOLS_DOXYFILE_OUT}" "${YYTOOLS_DOXYFILE_CONTENT}")

# ---------------------------------------------------------------------------
# Custom target: docs
# ---------------------------------------------------------------------------
set(YYTOOLS_DOC_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/doxygen/html")

add_custom_target(
    docs
    COMMAND ${DOXYGEN_EXECUTABLE} "${YYTOOLS_DOXYFILE_OUT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    COMMENT "Generating Doxygen documentation (output: ${YYTOOLS_DOC_OUT_DIR})"
    VERBATIM
)

# ---------------------------------------------------------------------------
# PDF compilation (POST_BUILD)
# ---------------------------------------------------------------------------
if(YYTOOLS_GENERATE_LATEX STREQUAL "YES")
    set(YYTOOLS_LATEX_DIR "${CMAKE_CURRENT_BINARY_DIR}/doxygen/latex")
    set(YYTOOLS_PDF_OUT "${YYTOOLS_LATEX_DIR}/refman.pdf")

    add_custom_command(
        TARGET docs POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Compiling PDF documentation..."
        COMMAND ${YYTOOLS_LATEX_CMD} ${YYTOOLS_LATEX_ARGS} refman.tex
        WORKING_DIRECTORY "${YYTOOLS_LATEX_DIR}"
        COMMENT "Compiling PDF (output: ${YYTOOLS_PDF_OUT})"
        VERBATIM
    )
endif()

# Install docs (optional — only if DESTDIR or CMAKE_INSTALL_PREFIX is set)
install(
    DIRECTORY "${YYTOOLS_DOC_OUT_DIR}/"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/doxygen/html"
    OPTIONAL
    COMPONENT documentation
)
