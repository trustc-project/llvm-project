.. title:: clang-tidy - trustc-safeinitvar

trustc-safeinitvar
==================

Reports a variable declared without an initializer inside a safe region.
``_Safe`` functions and ``_Safe { }`` blocks are the regions in which TrustC
requires every variable to be initialized where it is declared.

Function parameters, variables with external storage and static local
variables are not reported. An explicit ``_Unsafe { }`` block ends the safe
region, so declarations inside it are ignored.

.. code-block:: c

   _Safe void example(void) {
     int value;   // warning: variable 'value' is not initialized in safe zone
     value = 1;   // a later assignment does not remove the warning
     (void)value;
   }

Initializing the variable in its declaration satisfies the check.

This is a check on the declaration, not a data-flow analysis of uninitialized
uses.
