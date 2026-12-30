if(BUILD_TESTING)
    add_executable(FactoryCheck FactoryCheck.cpp)
    if(DUILIB_USE_MARKDOWN)
        target_sources(FactoryCheck PRIVATE NoticeWindow.cpp)
    endif()
    target_link_libraries(FactoryCheck PRIVATE duilib_native)
    add_test(NAME factory COMMAND FactoryCheck)
    set_tests_properties(factory PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:FactoryCheck>")
endif()
if(NOT DUILIB_USE_MARKDOWN)
    return()
endif()

add_executable(MarkdownDemo WIN32 Demo.cpp NoticeWindow.cpp)
target_link_libraries(MarkdownDemo PRIVATE duilib_native)

add_custom_command(TARGET MarkdownDemo POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/theme.json" "$<TARGET_FILE_DIR:MarkdownDemo>/theme.json"
    VERBATIM)
if(BUILD_TESTING)
    add_test(NAME demo-smoke COMMAND MarkdownDemo --smoke)
    add_test(NAME notice-demo COMMAND MarkdownDemo --check-notices)
    add_executable(MarkdownCheck Check.cpp)
    target_link_libraries(MarkdownCheck PRIVATE duilib_native)

    add_test(NAME markdown COMMAND MarkdownCheck "${CMAKE_CURRENT_SOURCE_DIR}/theme.json")
    foreach(probe IN ITEMS Baseline Core Full)
        add_executable(Size${probe} Size.cpp)
        target_link_libraries(Size${probe} PRIVATE duilib_native)
        target_compile_definitions(Size${probe} PRIVATE PROBE_${probe})

    endforeach()
endif()
