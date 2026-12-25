add_libtc_test_suite(libtc-option-result-tests)

add_libtc_test(
  test_payload_alignment
  SUITE
    libtc-option-result-tests
  SRCS
    payload_alignment.tc
)
