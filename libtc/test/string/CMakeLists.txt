add_libtc_test_suite(libtc-string-tests)

add_libtc_test(
  test_string
  SUITE
    libtc-string-tests
  SRCS
    string_test.tc
)
