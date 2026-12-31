# native/ の依存。リポの submodule (lib/*) と、Lapilli がハッシュを決めて取得する nlohmann_json だけ
include_guard(GLOBAL)
include(FetchContent)

get_filename_component(thaleia_lib "${CMAKE_CURRENT_LIST_DIR}/../../lib" ABSOLUTE)
foreach(check IN ITEMS lorica/CMakeLists.txt portus/cpp/CMakeLists.txt lapilli/native/CMakeLists.txt)
  if(NOT EXISTS "${thaleia_lib}/${check}")
    message(FATAL_ERROR "lib/${check} がありません。`git submodule update --init lib/portus lib/lapilli lib/lorica` を実行してください")
  endif()
endforeach()

# --- Lorica ------------------------------------------------------------------------------------
# Portus と Lapilli は find_package(Lorica) で探すので、submodule を指す FetchContent で答える
set(LORICA_BUILD_PROTECTION OFF CACHE BOOL "" FORCE)
set(LORICA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(Lorica SOURCE_DIR "${thaleia_lib}/lorica" OVERRIDE_FIND_PACKAGE)
FetchContent_MakeAvailable(Lorica)

# --- Lapilli native ----------------------------------------------------------------------------
# claude -p と Augur の起動、ファイルの読み書き、JS と同じ数の丸め。通信と暗号は Portus のものを使う
set(LAPILLI_NATIVE_NET OFF CACHE BOOL "" FORCE)
set(LAPILLI_NATIVE_CRYPTO OFF CACHE BOOL "" FORCE)
set(LAPILLI_NATIVE_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${thaleia_lib}/lapilli/native" "${CMAKE_BINARY_DIR}/_deps/lapilli_native" EXCLUDE_FROM_ALL)

# --- Portus ------------------------------------------------------------------------------------
if(WIN32)
  # OpenSSL の DLL は OS に無いので、実行ファイルに含める
  set(OPENSSL_USE_STATIC_LIBS ON)
endif()
find_package(OpenSSL 3.0 REQUIRED)
set(PORTUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PORTUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(PORTUS_WITH_POSTGRES OFF CACHE STRING "" FORCE)
set(PORTUS_BUILD_WEB ON CACHE BOOL "" FORCE)
add_subdirectory("${thaleia_lib}/portus/cpp" "${CMAKE_BINARY_DIR}/_deps/portus" EXCLUDE_FROM_ALL)
# 値を渡さない html() で GCC 13 が出す警告 (unused-but-set-variable) は Portus のヘッダの中のものなので、
# 使う側では見ない
get_target_property(thaleia_portus_includes portus INTERFACE_INCLUDE_DIRECTORIES)
set_target_properties(portus PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${thaleia_portus_includes}")
