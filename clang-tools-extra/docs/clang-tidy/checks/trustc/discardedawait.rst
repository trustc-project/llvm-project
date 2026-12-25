.. title:: clang-tidy - trustc-discardedawait

trustc-discardedawait
=====================

Reports an ``_Await`` expression used as a standalone statement, so that the
result is discarded. Awaiting has a purpose only when the result is used, and a
discarded result usually means the expression was written for its side effect
or by mistake.

Both an ``_Await`` placed directly in a compound statement and one wrapped by
temporary cleanups are matched.

.. code-block:: c

   #include "future.th"

   _Async int fetch(void) { return 42; }

   _Async void example(void) {
     _Await fetch();   // warning: result of '_Await' expression is discarded
   }

Limitations: the check does not verify that the awaited type is ``void``; it
reports every standalone ``_Await``. The registered name is
``trustc-discardedawait`` (no dash between the two words).
