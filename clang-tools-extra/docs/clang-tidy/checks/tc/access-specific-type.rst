.. title:: clang-tidy - tc-access-specific-type

tc-access-specific-type
=======================

Reports accesses to fields whose type is listed in the configuration. It is
used to track a set of types (for example a status or handle type) whose values
must not be read or written freely.

The check recognises four situations and can be told to ignore some of them:
plain access, access on the left-hand side of an assignment, access inside a
call to a function listed in ``AvoidCalls``, and access inside a function
listed in ``AvoidFuncs``. Accesses compared against ``NULL`` through a
``(void *)`` cast inside an ``if`` statement are also treated as avoided
accesses.

.. code-block:: c

   /* with TargetTypes = S */
   struct Holder { S s; };

   int read(struct Holder *h) {
     return h->s.value;   // warning: Found access to a field with target type : S
   }

.. option:: TargetTypes

   Comma separated list of field type names to watch. Default value is
   ``TEMP_FAILURE_RETRY``.

.. option:: AvoidCalls

   Comma separated list of callee names whose arguments are not reported.
   Default value is ``TEMP_FAILURE_RETRY``.

.. option:: AvoidFuncs

   Comma separated list of function names in which no access is reported.
   Default value is ``TEMP_FAILURE_RETRY``.

.. option:: CheckLoadOnly

   When ``true``, only reads are reported and accesses that are the target of
   an assignment are ignored. Default is ``false``.

Limitations: the check compares type names as they are spelled in the
configuration, and it collects the "avoid" situations in a container that is
filled by separate matchers. Because matcher callbacks fire from the innermost
node outwards, a member expression may be reported before the assignment or
call that should suppress it has been recorded.
