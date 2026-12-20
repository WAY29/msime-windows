# Only included in the WSL shadow build, never by the product's MSVC project.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS "-fms-extensions -fdelayed-template-parsing -fno-threadsafe-statics -include compat.h -Wno-ignored-attributes -Wno-microsoft-extra-qualification -Wno-pragma-pack -Wno-unknown-pragmas -Wno-macro-redefined -Wno-nonportable-include-path -Wno-unused-value")
add_compile_definitions(UNICODE _UNICODE FMT_HEADER_ONLY _WIN32_WINNT=0x0A00 WINVER=0x0A00)
include_directories("${CACHE_ROOT}/sdk" "${HELPERS}" "${CMAKE_CURRENT_SOURCE_DIR}/..")
include_directories(SYSTEM "${CACHE_ROOT}/deps/usr/include")
add_link_options(-static -Wl,--no-insert-timestamp,--kill-at,--exclude-all-symbols)
