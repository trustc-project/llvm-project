add_libtc_test_suite(libtc-scheduler-tests)

add_libtc_test(
  test_scheduler
  SUITE
    libtc-scheduler-tests
  SRCS
    scheduler_test.tc
)
