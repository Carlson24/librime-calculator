project(rime-calculator)
cmake_minimum_required(VERSION 3.10)

aux_source_directory(src calculator_src)

add_library(rime-calculator-objs OBJECT ${calculator_src})
target_include_directories(rime-calculator-objs PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/exprtk)
if(BUILD_SHARED_LIBS)
  set_target_properties(rime-calculator-objs
    PROPERTIES
    POSITION_INDEPENDENT_CODE ON)
endif()

# Keep ExprTk/std template symbols internal. The plugin is loaded through its
# module constructor, so it does not need to export implementation symbols.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(rime-calculator-objs PRIVATE
    -fvisibility=hidden
    -fvisibility-inlines-hidden)
endif()

if(MSVC)
  # The help catalogue contains UTF-8 Chinese descriptions.
  target_compile_options(rime-calculator-objs PRIVATE /utf-8)
endif()

# build-profile leaves CMAKE_BUILD_TYPE empty; use a size-first optimization
# level in that case as well.
if(NOT CMAKE_BUILD_TYPE)
  target_compile_options(rime-calculator-objs PRIVATE -Os)
  target_compile_definitions(rime-calculator-objs PRIVATE NDEBUG)
endif()

# The calculator only supports scalar expressions. Disable ExprTk features
# that its validator already rejects or that it never registers.
target_compile_definitions(rime-calculator-objs PRIVATE
  exprtk_disable_string_capabilities
  exprtk_disable_rtl_io
  exprtk_disable_rtl_io_file
  exprtk_disable_rtl_vecops
  exprtk_disable_comments
  exprtk_disable_break_continue
  exprtk_disable_return_statement
  exprtk_disable_enhanced_features
  exprtk_disable_superscalar_unroll)

set(plugin_name rime-calculator PARENT_SCOPE)
set(plugin_objs $<TARGET_OBJECTS:rime-calculator-objs> PARENT_SCOPE)
set(plugin_deps ${rime_library} PARENT_SCOPE)
set(plugin_modules "calculator" PARENT_SCOPE)
