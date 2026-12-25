.. title:: clang-tidy - trustc-nonnullcompare

trustc-nonnullcompare
=====================

Reports a pointer declared ``_Nonnull`` that is compared against null. The
comparison is always false (for ``==``) or always true (for ``!=``), so it
is dead logic: either the pointer is not actually non-null, or the check is a
leftover.

.. code-block:: c

   void compare(int *_Nonnull p) {
     if (p == nullptr) {   // warning: the comparison is always false
     }
     if (p != nullptr) {   // warning: the comparison is always true
     }
   }

A nullable pointer compared against null is the intended way to test for null
and is not reported.

Limitations: only ``==`` and ``!=`` with a null pointer constant are matched.
Using a non-null pointer directly as a condition (``if (p)``) is not reported
by this check.
