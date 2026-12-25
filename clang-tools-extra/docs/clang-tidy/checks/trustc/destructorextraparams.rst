.. title:: clang-tidy - trustc-destructorextraparams

trustc-destructorextraparams
============================

Reports a destructor that declares parameters other than the ``this``
parameter. A destructor is invoked implicitly, so an extra parameter can
never be supplied by a caller.

Only methods that the front end marks as destructors are inspected; a function
that merely has a destructor-like name is not.

.. code-block:: c

   struct Buffer { int *data; };

   void struct Buffer::free(struct Buffer this, int flags) {   // target of the check
     (void)flags;
     (void)this;
   }

Limitations: the branch exists but the current sample does not trigger it,
because the function above is not recognized as a destructor. The check should
be validated with a sample that the front end actually marks as a destructor.
