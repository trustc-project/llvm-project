.. title:: clang-tidy - trustc-saferecursion

trustc-saferecursion
====================

Reports a ``_Safe`` function that calls itself. The safe subset bounds stack
usage, and direct recursion makes that bound impossible to state from the
signature alone.

Only function definitions are inspected; a declaration alone is not reported.

.. code-block:: c

   _Safe int count_down(int value) {
     if (value <= 0)
       return 0;
     return count_down(value - 1);   // warning: recursion in '_Safe' function may cause stack overflow
   }

Limitations: only direct self-recursion is found. Mutual recursion and
recursion performed through a function pointer are not detected, and no call
graph is built. Nested ``_Unsafe { }`` blocks are not exempted from the
traversal.
