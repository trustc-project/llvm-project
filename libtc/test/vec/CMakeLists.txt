add_libtc_test_suite(libtc-vec-tests)

add_libtc_test(
  test_vec
  SUITE
    libtc-vec-tests
  SRCS
    vec_test.tc
)

add_libtc_test(
  test_destructor-nested-templates-with-vec
  SUITE
    libtc-vec-tests
  SRCS
    destructor-nested-templates-with-vec.tc
)
