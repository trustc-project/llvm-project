add_libtc_test_suite(libtc-slice-tests)

add_libtc_test(
  slice_test
  SUITE
    libtc-slice-tests
  SRCS
    slice_test.tc
)
