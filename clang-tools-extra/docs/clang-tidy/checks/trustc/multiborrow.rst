.. title:: clang-tidy - trustc-multiborrow

trustc-multiborrow
==================

Reports a pointer declaration whose type carries more than one level of
``_Borrow``, for example ``int *_Borrow *_Borrow``. Multiple borrow levels
make the lifetime relationships between the two pointees ambiguous, which the
borrow rules of the safe subset do not allow.

Both parameters and local variables are matched.

.. code-block:: c

   void example(int *_Borrow *_Borrow pp) {   // warning: multi-level '_Borrow' pointer is not allowed
     (void)pp;
   }

   void single(int *_Borrow p) { (void)p; }   // accepted

Limitations: this is not a lifetime validation. The entry point is a variable
declaration, so a function whose return type is a multi-level borrow, without
a matching parameter or variable, is not reported.
