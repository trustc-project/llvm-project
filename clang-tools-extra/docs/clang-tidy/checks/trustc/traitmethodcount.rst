.. title:: clang-tidy - trustc-traitmethodcount

trustc-traitmethodcount
=======================

Suggests splitting a ``_Trait`` that declares more than five methods. A trait
is a behavioral contract; the more methods it declares, the harder it is for a
type to implement it, and the more likely the trait mixes unrelated
responsibilities.

.. code-block:: c

   _Trait Many {
     int a(This *this);
     int b(This *this);
     int c(This *this);
     int d(This *this);
     int e(This *this);
     int f(This *this);   // warning: _Trait has 6 methods; consider splitting into smaller traits
   };

The threshold is fixed at five and is applied per trait declaration; methods
are not accumulated across traits.
