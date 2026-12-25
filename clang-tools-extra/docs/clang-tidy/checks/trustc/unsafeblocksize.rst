.. title:: clang-tidy - trustc-unsafeblocksize

trustc-unsafeblocksize
======================

Reports an ``_Unsafe { }`` block inside a ``_Safe`` function whose body has
more than three direct statements. A large unsafe block hides a piece of work
that is not covered by the safe subset, so it is expected to be extracted into
a function of its own that documents its contract.

.. code-block:: c

   _Safe void example(void) {
     _Unsafe {
       int a = 1;
       int b = 2;
       int c = 3;
       int d = 4;                    // the block now holds more than three statements
       (void)(a + b + c + d);
     }                               // warning: large '_Unsafe' block ...
   }

The threshold is fixed at three and counts AST child statements, not source
lines; statements nested deeper inside the block are not counted towards the
limit. The matcher only covers blocks inside a ``_Safe`` function.
