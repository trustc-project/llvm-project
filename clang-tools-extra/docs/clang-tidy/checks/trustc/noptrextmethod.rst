.. title:: clang-tidy - trustc-noptrextmethod

trustc-noptrextmethod
=====================

Reports a member function defined for a pointer type. Typedefs and other
aliases are resolved first, so a member function of a typedef that names a
pointer is reported as well.

A pointer type cannot carry the ``this`` value of an instance method in a way
the ownership rules can follow; the safe subset therefore keeps member
functions on value types.

.. code-block:: c

   struct Data { int value; };
   typedef struct Data *DataPtr;

   void DataPtr::update(This this) {   // warning: member function cannot be defined for pointer type
     this->value = 1;
   }

Limitations: the check inspects the type being extended, not the parameters of
the function. An ordinary struct member function whose ``this`` parameter is a
pointer does not violate this rule.
