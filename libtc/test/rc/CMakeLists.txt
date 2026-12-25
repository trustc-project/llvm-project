add_libtc_test_suite(libtc-rc-tests)

add_libtc_test(
  test_rc_deref
  SUITE
    libtc-rc-tests
  SRCS
    rc_deref.tc
)

add_libtc_test(
  test_rc_or_weak_is_field_in_struct
  SUITE
    libtc-rc-tests
  SRCS
    rc_or_weak_is_field_in_struct.tc
)

add_libtc_test(
  test_ref_count_check
  SUITE
    libtc-rc-tests
  SRCS
    ref_count_check.tc
)

add_libtc_test(
  test_weak_upgrade
  SUITE
    libtc-rc-tests
  SRCS
    weak_upgrade.tc
)

add_libtc_test(
  test_weak_tree
  SUITE
    libtc-rc-tests
  SRCS
    weak_tree.tc
)

add_libtc_test(
  test_weak_circular_reference
  SUITE
    libtc-rc-tests
  SRCS
    weak_circular_reference.tc
)