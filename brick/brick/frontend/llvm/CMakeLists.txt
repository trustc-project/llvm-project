add_library(frontend-llvm llvm_frontend.cc function_translator.cc instr_translator.cc utils.cc converter.cc)

target_link_libraries(frontend-llvm PRIVATE ir)

find_package(LLVM 15.0.4 REQUIRED CONFIG)
target_include_directories(frontend-llvm PRIVATE ${LLVM_INCLUDE_DIRS})
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
target_compile_definitions(frontend-llvm PRIVATE ${LLVM_DEFINITIONS_LIST})

llvm_map_components_to_libnames(LLVM_LIBS support core irreader passes)
target_link_libraries(frontend-llvm PRIVATE ${LLVM_LIBS})


target_link_libraries(frontend-llvm PUBLIC absl::flat_hash_map absl::flat_hash_set)
