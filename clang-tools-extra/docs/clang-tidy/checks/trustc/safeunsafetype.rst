.. title:: clang-tidy - trustc-safeunsafetype

trustc-safeunsafetype
=====================

Reports a ``_Safe`` function whose signature exposes an unsafe type: a raw
pointer that is neither ``_Owned`` nor ``_Borrow``, or a union. The safe
subset requires ownership and borrowing to be visible in the signature.

.. code-block:: c

   _Safe int *get_raw(void);              // warning: return type is unsafe
   _Safe void use_raw(int *p);            // warning: parameter has unsafe type
   _Safe void use_borrow(int *_Borrow p); // accepted

When the return type is unsafe the check reports it and stops, so the
parameters of that function are not reported individually.

A record is considered unsafe when one of its fields is unsafe, and the rule is
applied recursively (up to a small depth, with cycles broken), so a struct that
stores a raw pointer cannot appear in a ``_Safe`` signature either.

Limitations: only the signature types are inspected. The check does not prove
memory safety; it rejects signatures that hide unsafe types.
