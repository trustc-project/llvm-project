.. title:: clang-tidy - trustc-genericnaming

trustc-genericnaming
====================

Suggests giving a generic type parameter a meaningful name. A single-character
name such as ``T`` says nothing about the role of the parameter, and generic
records are instantiated with many different types.

The check inspects the template parameter list of the template that a generic
record specialisation was created from.

.. code-block:: c

   struct Vec<T> { T *data; };

   void example(void) {
     struct Vec<int> value;   // warning: generic type parameter 'T' should have a meaningful name
     value.data = 0;
   }

Limitations: the rule is a length heuristic on the name, not a judgement about
its meaning. Because the implementation starts from a specialisation, generic
records that are never instantiated are not guaranteed to be reported.
