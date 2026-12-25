// RUN: %clang_cc1 -triple armv7-ios5.0 -std=c++11 -fobjc-arc -emit-llvm -o - %s | FileCheck %s

template <class T> struct L {};

@interface I
@end

void function(L<I *>);

// CHECK-LABEL: define{{.*}} void @_Z6single1LIU8__strongP1IE
// CHECK: call void @_Z8function1LIU8__strongP1IE
void single(L<I *> x) {
  function(x);
}
