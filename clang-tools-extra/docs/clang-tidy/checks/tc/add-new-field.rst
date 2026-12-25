.. title:: clang-tidy - tc-add-new-field

tc-add-new-field
================

Reports a record field of a configured type that has no companion
``__<field>_DBID`` field, and offers a fix-it that inserts one. The companion
field is expected by the debug-info tooling that walks these records.

.. code-block:: c

   /* with TargetStructs = S */
   struct Holder {
     S s;    // warning: insert __DBID field
   };

   struct HolderWithDBID {
     S s;
     void *__s_DBID;   // accepted
   };

.. option:: TargetStructs

   Comma separated list of field type names that require a companion
   ``__<field>_DBID`` field. Default value is ``TEMP_FAILURE_RETRY``.

Limitations: the insertion point is computed from the end of the field
declaration, so the fix-it lands after the field on the same line and the
formatting of the inserted field is not adapted to the surrounding style.
