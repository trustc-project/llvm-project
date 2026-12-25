.. title:: clang-tidy - trustc-asyncnoawait

trustc-asyncnoawait
===================

Reports a call to an ``_Async`` function whose result is not consumed with
``_Await``. The compiler rewrites an ``_Async`` function into a function that
returns a pointer to a generated ``_Future...`` record; calling it without
``_Await`` starts the work but silently drops the handle.

The check recognises such a call by inspecting its return type and skips calls
that occur inside the generated future helper methods.

.. code-block:: c

   #include "future.th"

   _Async int fetch(void) { return 42; }

   void example(void) {
     fetch();   // warning: calling '_Async' function without '_Await' may discard the return value
   }

A call whose result is stored in a variable is reported as well, because
storing the future without awaiting it is still a call the program cannot
observe the result of.

Limitations: the check depends on the ``_Future...`` naming convention of the
current front end and needs the async runtime headers (``future.th``) on the
include path.
