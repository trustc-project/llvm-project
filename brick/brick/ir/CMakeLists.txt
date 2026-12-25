aux_source_directory(types TYPES_SRC)
aux_source_directory(literals LITERALS_SRC)
aux_source_directory(exprs EXPRS_SRC)

add_library(ir builtins.cc global_variable.cc basic_block.cc function.cc program.cc expr.cc ir_visitor.cc
        ${EXPRS_SRC} ${TYPES_SRC} ${LITERALS_SRC})

target_link_libraries(ir PUBLIC absl::node_hash_map absl::flat_hash_map fmt::fmt)
target_link_libraries(ir PRIVATE absl::strings)

