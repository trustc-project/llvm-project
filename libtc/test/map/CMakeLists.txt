add_libtc_test_suite(libtc-map-tests)

add_libtc_test(
  test_map
  SUITE
    libtc-map-tests
  SRCS
    test_map.tc
)
