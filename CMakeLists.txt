cmake_minimum_required(VERSION 3.29)
project(yapl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
#set(CMAKE_CXX_FLAGS_RELEASE "-Ofast -g -march=native -fno-signed-zeros -fno-trapping-math -frename-registers -funroll-loops")
include_directories(${CMAKE_SOURCE_DIR}/includes)
#set(CMAKE_BUILD_TYPE "RelWithDebInfo")
#set(CMAKE_CXX_FLAGS "-g -O0 -fno-omit-frame-pointer -gdwarf-2")
#set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g")
#set(CMAKE_CXX_FLAGS "-O3")

find_package(OpenSSL REQUIRED COMPONENTS Crypto)

file(GLOB VALUES_HDR includes/yapl/values/* CONFIGURE_DEPENDS "*.hpp")
file(GLOB VALUES_SRC src/values/* CONFIGURE_DEPENDS "*.cpp")

add_executable(yapl src/main.cpp
        src/Lexer.cpp
        src/Token.cpp
        src/Parser.cpp
        src/ASTNode.cpp
        src/Variable.cpp
        src/exceptions/SyntaxError.cpp
        src/exceptions/RuntimeError.cpp
        includes/yapl/ByteCode.hpp
        includes/yapl/ByteCodeVM.hpp
        src/ByteCodeVM.cpp
        includes/yapl/ByteCodeVisitor.hpp
        includes/yapl/CodeObject.hpp
        src/ByteCodeVisitor.cpp
        includes/yapl/values/UndefinedValue.hpp
        includes/yapl/values/CodeObjectValue.hpp
        src/CodeObject.cpp
        includes/yapl/Serialization.hpp
        src/Serialization.cpp
        includes/yapl/Hasher.hpp
        includes/yapl/Utils.hpp
        includes/yapl/values/ModuleValue.hpp
        includes/yapl/Resolver.hpp
        src/Resolver.cpp
        src/Module.cpp
        includes/yapl/Module.hpp
        src/DiagnosticsError.cpp
        src/DiagnosticError.cpp
				src/JSON.cpp
				${VALUES_HDR}
				${VALUES_SRC}
)

add_subdirectory(externals/Catch2)


add_executable(tests
				${VALUES_HDR}
				${VALUES_SRC}
				tests/test_lexer.cpp
				tests/test_parser.cpp
				tests/language/functions.cpp
				src/Lexer.cpp
				src/Parser.cpp
				src/ASTNode.cpp
				src/Token.cpp
				src/exceptions/SyntaxError.cpp
				src/JSON.cpp
				src/ByteCodeVisitor.cpp
				src/Serialization.cpp
				src/ByteCodeVM.cpp
				src/Module.cpp
				src/Resolver.cpp
				src/CodeObject.cpp
				src/DiagnosticsError.cpp
				src/DiagnosticError.cpp
#        tests/test_parser.cpp
#
#        src/ByteCodeVM.cpp
#        src/ByteCodeVisitor.cpp
#        src/Lexer.cpp
#        src/Token.cpp
#        src/Parser.cpp
#        src/ASTNode.cpp
#        src/Variable.cpp
#
#        src/exceptions/SyntaxError.cpp
#        src/exceptions/RuntimeError.cpp
#        src/exceptions/StopIteration.cpp
)
target_link_libraries(tests PRIVATE Catch2::Catch2WithMain)
target_link_libraries(yapl PRIVATE OpenSSL::Crypto)
target_precompile_headers(yapl PRIVATE
        <memory> <string> <vector> <utility> <format> <unordered_map> <iostream> <filesystem>
)

# target_compile_options(yapl PRIVATE
# 	$<$<CONFIG:Debug>:-fsanitize=address,undefined>
# 	$<$<CONFIG:Debug>:-fno-omit-frame-pointer>
# )
#
# target_link_options(yapl PRIVATE
# 	$<$<CONFIG:Debug>:-fsanitize=address,undefined>
# )

include(CTest)
include(Catch)
catch_discover_tests(tests ADD_TAGS_AS_LABELS)

#set_target_properties(yapl PROPERTIES UNITY_BUILD ON)
