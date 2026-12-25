.. title:: clang-tidy - trustc-safenomutateglobal

trustc-safenomutateglobal
=========================

Reports modification of a variable with global storage from inside a safe
region: plain assignment, compound assignment and increment/decrement are all
matched. The safe subset forbids hidden state changes, and a global variable
is state that no caller can see in the signature.

Static local variables share the same storage class and are reported as well.

.. code-block:: c

   int counter = 0;

   _Safe void example(void) {
     counter = 1;    // warning: modifying global variable is not allowed in safe zone
     counter += 1;   // warning: modifying global variable is not allowed in safe zone
   }

Limitations: the left-hand side is matched through a direct variable
reference, so indirect modifications through a pointer, a struct member or a
called function are not detected. The compiler may also reject the same code,
in which case the diagnostic list contains a compiler error next to this
warning.
