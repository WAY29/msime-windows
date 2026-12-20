set_target_properties(MetasequoiaImeTsf PROPERTIES PREFIX "")
target_sources(MetasequoiaImeTsf PRIVATE ../ids.cpp)
target_link_libraries(MetasequoiaImeTsf PRIVATE psapi shlwapi version)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    add_custom_command(OUTPUT guard.obj
        COMMAND "${CACHE_ROOT}/llvm/bin/clang" --target=i686-pc-windows-msvc -fms-extensions -O2
                -c "${HELPERS}/guard.c" -o guard.obj DEPENDS "${HELPERS}/guard.c" VERBATIM)
    target_sources(MetasequoiaImeTsf PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/guard.obj")
    add_executable(test_guard "${HELPERS}/test-guard.cpp" "${CMAKE_CURRENT_BINARY_DIR}/guard.obj")
    add_test(NAME x86_exception_guard COMMAND test_guard)
endif()
add_executable(test_load "${HELPERS}/test-load.cpp" ../ids.cpp)
add_test(NAME tsf_load COMMAND test_load)
