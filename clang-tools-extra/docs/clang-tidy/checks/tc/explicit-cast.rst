.. title:: clang-tidy - tc-explicit-cast

tc-explicit-cast
================

Reports explicit C-style casts that convert a value to a configured struct
type or from one. C-style casts hide which conversion is applied, which the
coding rules for these types do not allow.

.. code-block:: c

   /* with TargetStructs = S */
   int from(S s) {
     return (int)s;   // warning: Find explicit cast from target type: S
   }

   S to(struct Other o) {
     return (S)o;     // warning: Find explicit cast to target type: S
   }

.. option:: TargetStructs

   Comma separated list of struct type names involved in casts to report.
   Default value is ``TEMP_FAILURE_RETRY``.

A cast whose source and destination are both the configured type is reported
once.
