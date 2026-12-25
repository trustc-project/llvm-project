set(LLVM_LINK_COMPONENTS
  support
  FrontendOpenMP
  )

add_clang_library(clangTidyTCModule
  
  AccessSpecificTypeCheck.cpp
  AddNewFieldCheck.cpp
  TCTidyModule.cpp
  ExplicitCastCheck.cpp
  
  LINK_LIBS
  clangTidy
  clangTidyUtils

  DEPENDS
  omp_gen
  )

clang_target_link_libraries(clangTidyTCModule
  PRIVATE
  clangAST
  clangASTMatchers
  clangBasic
  clangLex
  )
