add_libtc_test_suite(libtc-cell-tests)

add_libtc_test(
  test_cell_for_copy_type
  SUITE
    libtc-cell-tests
  SRCS
    cell_for_copy_type.tc
)

add_libtc_test(
  test_refcell_deref
  SUITE
    libtc-cell-tests
  SRCS
    refcell_deref.tc
)

add_libtc_test(
  test_refcell_try_borrow
  SUITE
    libtc-cell-tests
  SRCS
    refcell_try_borrow.tc
)