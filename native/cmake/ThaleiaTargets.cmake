# thaleia_add_unit(<name> SOURCES … [LINK …])       静的ライブラリ thaleia_<name> (src/<name>)
# thaleia_add_test(<unit> <name> [LINK …])          tests/<unit>/test_<name>.cpp を ctest の <unit>.<name> にする
# thaleia_embed_text(<target> <symbol> <file>)      ファイルの中身を thaleia::screens::<symbol> (string_view) にする
include_guard(GLOBAL)

function(thaleia_configure target)
  target_link_libraries(${target} PUBLIC ludiars_cxx_usage PRIVATE ludiars_cxx_warnings Lorica::boundary)
  target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}/src")
  ludiars_cxx_mark_warnings_compliant(${target})
  lorica_harden_target(${target})
endfunction()

function(thaleia_add_unit name)
  cmake_parse_arguments(PARSE_ARGV 1 unit "" "" "SOURCES;LINK")
  list(TRANSFORM unit_SOURCES PREPEND "${name}/")
  add_library(thaleia_${name} STATIC ${unit_SOURCES})
  thaleia_configure(thaleia_${name})
  target_link_libraries(thaleia_${name} PUBLIC ${unit_LINK})
endfunction()

function(thaleia_add_test unit name)
  cmake_parse_arguments(PARSE_ARGV 2 test "" "" "LINK")
  set(target "thaleia_test_${unit}_${name}")
  add_executable(${target} "${unit}/test_${name}.cpp")
  thaleia_configure(${target})
  target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
  target_compile_definitions(${target} PRIVATE THALEIA_TESTS_DIR="${PROJECT_SOURCE_DIR}/tests")
  target_link_libraries(${target} PRIVATE thaleia_${unit} Lapilli::test_main ${test_LINK})
  add_test(NAME ${unit}.${name} COMMAND ${target})
  set_tests_properties(${unit}.${name} PROPERTIES LABELS "${unit}" TIMEOUT 120)
endfunction()

# MSVC は長い文字列リテラルを 1 つで書けない (16 KB まで) ので、超えるファイルは configure で止める
function(thaleia_embed_text target symbol file)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
  file(READ "${file}" text)
  string(LENGTH "${text}" length)
  if(length GREATER 15000)
    message(FATAL_ERROR "${file} が長すぎて埋め込めません (${length} 文字)")
  endif()
  set(generated "${CMAKE_CURRENT_BINARY_DIR}/embedded_${symbol}.cpp")
  file(CONFIGURE OUTPUT "${generated}" @ONLY CONTENT [==[
// 生成物 (thaleia_embed_text)。直すのは元のファイル
#include "screens/embedded.h"

namespace thaleia::screens {
const std::string_view @symbol@ = R"embed(@text@)embed";
}
]==])
  target_sources(${target} PRIVATE "${generated}")
endfunction()
