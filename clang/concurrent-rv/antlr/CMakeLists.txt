# ANTLR4-based aspect parser, LOCAL MODE: no ExternalProject, no Java at build time.
# - ANTLR4 C++ runtime is vendored under thirdparty/antlr4-runtime/runtime/src.
# - Grammar Lexer/Parser/Visitor are pre-generated under generated/ (regen is a
#   maintainer action, see ANTLR_REGENERATE below).
cmake_minimum_required(VERSION 3.7)
project(antlr_aspect CXX)

set(ANTLR4_RT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/antlr4-runtime/runtime/src)
file(GLOB_RECURSE ANTLR4_RUNTIME_SRC CONFIGURE_DEPENDS ${ANTLR4_RT_DIR}/*.cpp)

set(GENERATED_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectLexer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectParser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectParserBaseVisitor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectParserVisitor.cpp)

add_library(crv_antlr STATIC
    ${ANTLR4_RUNTIME_SRC}
    ${GENERATED_SRC}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/antlr.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/aspectVistor.cpp)

target_compile_definitions(crv_antlr PUBLIC ANTLR4CPP_STATIC)
target_include_directories(crv_antlr PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
    ${ANTLR4_RT_DIR})
set_target_properties(crv_antlr PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Optional maintainer path: regenerate grammar from .g4 using the bundled jar.
option(ANTLR_REGENERATE "Rebuild aspect{Lexer,Parser} from .g4 (needs Java)" OFF)
if(ANTLR_REGENERATE)
  find_package(Java REQUIRED COMPONENTS Runtime)
  set(_JAR ${CMAKE_CURRENT_SOURCE_DIR}/tool/antlr-4.9.3-complete.jar)
  add_custom_command(
    OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectLexer.cpp
           ${CMAKE_CURRENT_SOURCE_DIR}/generated/aspectParser.cpp
    COMMAND ${Java_JAVA_EXECUTABLE} -jar ${_JAR}
            ${CMAKE_CURRENT_SOURCE_DIR}/aspectLexer.g4 -o ${CMAKE_CURRENT_SOURCE_DIR}/generated -no-listener -Dlanguage=Cpp
    COMMAND ${Java_JAVA_EXECUTABLE} -jar ${_JAR}
            ${CMAKE_CURRENT_SOURCE_DIR}/aspectParser.g4 -visitor -o ${CMAKE_CURRENT_SOURCE_DIR}/generated -no-listener -Dlanguage=Cpp
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/aspectLexer.g4 ${CMAKE_CURRENT_SOURCE_DIR}/aspectParser.g4
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Regenerating ANTLR grammar (maintainer mode)")
endif()
