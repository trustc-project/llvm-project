add_libtc_test_suite(libtc-safety-tests)

add_libtc_test(
  test_safety
  SUITE
    libtc-safety-tests
  SRCS
    trustc_safety_test.tc
)
