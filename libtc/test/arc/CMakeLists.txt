add_libtc_test_suite(libtc-arc-tests)

add_libtc_test(
  test_arc_basic
  SUITE
    libtc-arc-tests
  SRCS
    arc_basic.tc
)

add_libtc_test(
  test_arc_weak_upgrade
  SUITE
    libtc-arc-tests
  SRCS
    arc_weak_upgrade.tc
)

add_libtc_test(
  test_arc_drop_once
  SUITE
    libtc-arc-tests
  SRCS
    arc_drop_once.tc
)

add_libtc_test(
  test_arc_guarded_write
  SUITE
    libtc-arc-tests
  SRCS
    arc_guarded_write.tc
)

add_libtc_test(
  test_arc_concurrent
  SUITE
    libtc-arc-tests
  SRCS
    arc_concurrent.tc
)

add_libtc_test(
  test_arc_thread_basic
  SUITE
    libtc-arc-tests
  SRCS
    arc_thread_basic.tc
)
