.. title:: clang-tidy - trustc-safenogoto

trustc-safenogoto
=================

Reports ``goto`` statements and labels inside a safe region. Both are
forbidden by the safe subset because they make control flow hard to follow and
can bypass resource cleanup.

The two constructs are matched independently, so one function may produce the
warning for the ``goto`` and another one for the label it targets. Explicit
``_Unsafe { }`` blocks are not treated as safe regions.

.. code-block:: c

   _Safe void example(void) {
     goto end;   // warning: 'goto' is not allowed in safe zone
   end:          // warning: label is not allowed in safe zone
     return;
   }

Limitations: only ``goto`` and labels are matched. ``break``, ``continue`` and
``switch`` cases are not affected by this check.
