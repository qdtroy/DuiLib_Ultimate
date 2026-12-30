cmake_minimum_required(VERSION 3.20)
project(MarkdownDemo LANGUAGES C CXX)
option(MARKDOWN_ENABLED "Build the Markdown extension and demo" ON)
set(DUI "${CMAKE_CURRENT_SOURCE_DIR}/../../DuiLib")
file(GLOB sources CONFIGURE_DEPENDS "${DUI}/Control/*.cpp" "${DUI}/Core/*.cpp"
     "${DUI}/Layout/*.cpp" "${DUI}/Utils/*.cpp")
add_library(duilib_native STATIC ${sources})
target_compile_definitions(duilib_native PUBLIC UILIB_STATIC UNICODE _UNICODE)
target_include_directories(duilib_native SYSTEM PUBLIC "${DUI}")
# The original DuiLib sources use code page 936. The extension and demo use UTF-8.
target_compile_options(duilib_native PRIVATE /source-charset:.936 /MP4)
target_link_libraries(duilib_native PUBLIC gdiplus comctl32 shlwapi xmllite ole32
    oleaut32 imm32 winmm msimg32 uuid windowscodecs)
if(MARKDOWN_ENABLED)
    set(MARKDOWN_DUILIB_TARGET duilib_native)
    add_subdirectory(../../Extensions/Markdown markdown)
    include(CTest)
    include(Targets.cmake)
endif()
