# Configure the owning DuiLib target to avoid duplicate factories and MD4C symbols.
option(DUILIB_USE_MARKDOWN "Build and register CMarkdownUI" ON)
if(DUILIB_USE_MARKDOWN)
    enable_language(C)
endif()

function(duilib_configure_markdown target dui)
    if(NOT DUILIB_USE_MARKDOWN)
        target_compile_definitions(${target} PUBLIC DUILIB_USE_MARKDOWN=0)
        return()
    endif()
    set(md "${dui}/Control/Markdown")
    set(parser "${md}/MarkdownParser.cpp")
    set(md4c "${dui}/../3rd/md4c/md4c.c")
    target_sources(${target} PRIVATE "${dui}/Control/UIMarkdown.cpp"
        "${md}/MarkdownStyle.cpp" "${parser}" "${md4c}")
    target_compile_definitions(${target} PUBLIC DUILIB_USE_MARKDOWN=1)
    target_include_directories(${target} PRIVATE "${dui}/../3rd")
    set_source_files_properties("${parser}" "${md4c}" PROPERTIES
        COMPILE_DEFINITIONS "MD4C_USE_UTF16;md_parse=duilib_md4c_parse_utf16")
endfunction()
