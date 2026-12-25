.. title:: clang-tidy - trustc-basictypeextmethod

trustc-basictypeextmethod
=========================

Suggests organizing member functions of builtin types into a ``_Trait``.
Extending ``int``, ``float`` or ``char`` directly spreads behavior over the
global namespace; a ``_Trait`` gives the group of functions a name and one
declaration site.

The canonical type of the extended type is inspected, so aliases of builtin
types are reported as well.

.. code-block:: c

   void int::increase(int *this) {   // warning: consider organizing basic type member functions into a _Trait
     *this = *this + 1;
   }

The check counts the extensions per builtin type in one translation unit and
only reports when a type has at least three of them, so a single helper on a
builtin type stays quiet.

Limitations: the count is per translation unit, not per project, and the check
does not verify whether the methods are already organized by a trait.
