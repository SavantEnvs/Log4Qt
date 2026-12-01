# CMAKE_PROJECT_Log4Qt_INCLUDE hook: runs right after upstream's project();
# defer the harness definitions to the end of the top-level directory.
enable_language(C)
set(LOG4QT_FUZZ_TARGETS_FILE "${CMAKE_CURRENT_LIST_DIR}/fuzz_targets.cmake")
cmake_language(EVAL CODE "cmake_language(DEFER DIRECTORY [[${CMAKE_SOURCE_DIR}]] CALL include [[${LOG4QT_FUZZ_TARGETS_FILE}]])")
