.. title:: clang-tidy - trustc-thisparamname

trustc-thisparamname
====================

Suggests naming the first parameter ``this`` when its type matches the type a
member function extends. A parameter of the extended type is the instance
receiver, and naming it ``this`` makes the function an instance method instead
of a free function that happens to take a receiver.

Both value matching and pointer matching (pointer to the extended type, or to
its const version) are accepted.

.. code-block:: c

   struct Data { int value; };

   void struct Data::update(struct Data *self) {   // warning: consider naming it 'this'
     self->value = 1;
   }

No warning is produced when the function has no parameters, when the first
parameter does not match the extended type, or when a ``this`` parameter has
already been recognized.

Limitations: this is a naming suggestion based on the first parameter type; it
does not forbid static member functions in general.
