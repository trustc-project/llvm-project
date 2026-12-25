.. title:: clang-tidy - trustc-safenoincdec

trustc-safenoincdec
===================

Reports prefix and postfix ``++`` and ``--`` operators inside a safe region.
The safe subset requires explicit assignment instead, so that every value
change is visible in the source.

The enclosing region is resolved level by level, so operators inside an
explicit ``_Unsafe { }`` block are not reported.

.. code-block:: c

   _Safe void example(void) {
     int value = 0;
     value++;   // warning: '++' operator is not allowed in safe zone
     --value;   // warning: '--' operator is not allowed in safe zone
   }

Limitations: only the unary operators are matched. ``value = value + 1`` and
``value += 1`` are not reported by this check.
