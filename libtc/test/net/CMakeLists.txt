add_libtc_test_suite(libtc-net-tests)

add_libtc_test(
  test_net
  SUITE
    libtc-net-tests
  SRCS
    test_net.tc
)
