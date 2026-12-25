.. title:: clang-tidy - trustc-genericunusedparam

trustc-genericunusedparam
=========================

Reports a generic type parameter that never appears in the signature of a
generic function or in the fields of a generic record. A parameter the
signature never mentions cannot affect the result of an instantiation, so it is
either a leftover or a sign that the implementation uses the wrong type.

The check inspects the written types: typedefs and elaborated types are looked
through, and template arguments of a specialization such as ``Box<T>`` count as
a use.

.. code-block:: c

   int take<T>(int x) { return x; }   // warning: 'T' is not used in the function signature

   struct Box<T> { int v; };          // warning: 'T' is not used in the record definition

   T identity<T>(T value) { return value; }   // accepted
   struct Holder<T> { T value; };             // accepted

Limitations: only the signature and the record fields are inspected. A type
parameter that is used exclusively inside a function body still counts as
unused, because a body use cannot justify the parameter in the signature.
