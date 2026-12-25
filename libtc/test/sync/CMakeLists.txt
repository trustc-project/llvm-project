add_libtc_test_suite(libtc-sync-tests)

add_libtc_test(
  test_mutex_concurrent
  SUITE
    libtc-sync-tests
  SRCS
    mutex_concurrent.tc
)

add_libtc_test(
  test_spinlock_concurrent
  SUITE
    libtc-sync-tests
  SRCS
    spinlock_concurrent.tc
)

add_libtc_test(
  test_rwlock_concurrent
  SUITE
    libtc-sync-tests
  SRCS
    rwlock_concurrent.tc
)

add_libtc_test(
  test_atomic_concurrent
  SUITE
    libtc-sync-tests
  SRCS
    atomic_concurrent.tc
)

add_libtc_test(
  test_send_sync_matrix
  SUITE
    libtc-sync-tests
  SRCS
    send_sync_matrix_test.tc
)

add_libtc_test(
  test_mutex_global_concurrent
  SUITE
    libtc-sync-tests
  SRCS
    mutex_global_concurrent.tc
)

add_libtc_test(
  test_tsa_annotations
  SUITE
    libtc-sync-tests
  SRCS
    tsa_annotations.tc
)
