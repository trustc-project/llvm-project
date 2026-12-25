.. title:: clang-tidy - trustc-safevolatile

trustc-safevolatile
===================

Reports a ``volatile`` variable declared inside a safe region. Volatile
accesses escape the value model of the safe subset, so their presence has to
be justified explicitly.

Function parameters are skipped because they are declared by the caller.

.. code-block:: c

   _Safe void example(void) {
     volatile int status = 0;   // warning: 'volatile' variable in safe zone should be documented
     (void)status;
   }

Limitations: the check reports the declaration and does not read the
surrounding comments, so adding a comment does not silence it. Its
safe-region detection uses two ancestor matchers rather than the level-by-level
lookup used by the other safe rules; deeply nested code should be checked
separately.
