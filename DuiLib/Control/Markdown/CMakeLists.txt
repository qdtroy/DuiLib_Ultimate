# The host provides its own compatible Unicode DuiLib target.
if(NOT TARGET "${MARKDOWN_DUILIB_TARGET}")
    message(FATAL_ERROR "Set MARKDOWN_DUILIB_TARGET to a Unicode DuiLib target first")
endif()
enable_language(C)
set(markdown_deps "${CMAKE_CURRENT_SOURCE_DIR}/../../../3rd")
add_library(duilib_markdown STATIC UIMarkdown.cpp MarkdownParser.cpp MarkdownStyle.cpp
    "${markdown_deps}/md4c/md4c.c")
target_compile_definitions(duilib_markdown PRIVATE MD4C_USE_UTF16)
target_include_directories(duilib_markdown PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${markdown_deps}")
target_link_libraries(duilib_markdown PUBLIC ${MARKDOWN_DUILIB_TARGET} gdiplus)
if(MSVC)
    target_compile_options(duilib_markdown PRIVATE /Gy)
    if(MSVC_VERSION GREATER_EQUAL 1900)
        target_compile_options(duilib_markdown PRIVATE /utf-8 /Gw)
    endif()
endif()
