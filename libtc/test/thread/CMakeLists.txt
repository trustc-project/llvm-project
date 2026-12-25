add_libtc_test_suite(libtc-thread-tests)

add_libtc_test(
  test_thread_basic
  SUITE
    libtc-thread-tests
  SRCS
    thread_basic.tc
)

add_libtc_test(
  test_mixed_shared_owned
  SUITE
    libtc-thread-tests
  SRCS
    mixed_shared_owned.tc
)
