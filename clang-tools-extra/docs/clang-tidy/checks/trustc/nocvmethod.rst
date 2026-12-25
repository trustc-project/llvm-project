.. title:: clang-tidy - trustc-nocvmethod

trustc-nocvmethod
=================

Reports a member function whose extended type is still const- or
volatile-qualified in the AST. Extending a cv-qualified type cannot be written
consistently, because the qualifier belongs to an object, not to a type
definition.

.. code-block:: c

   void const int::inspect(int *this) {   // target of the check
     (void)this;
   }

Limitations: the branch exists but no sample in the test suite triggers it.
Whether the diagnostic appears depends on how the front end records the
qualifier of the extended type, so the check should be validated on real code
before being relied on.
