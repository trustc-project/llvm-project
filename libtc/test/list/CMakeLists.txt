add_libtc_test_suite(libtc-list-tests)

add_libtc_test(
  test_list
  SUITE
    libtc-list-tests
  SRCS
    test_list.tc
)

add_libtc_test(
  list_list
  SUITE
    libtc-list-tests
  SRCS
    list_list.tc
)
