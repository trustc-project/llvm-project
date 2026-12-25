// RUN: cp %s %t.tc
// RUN: %clang -### -fsyntax-only %t.tc 2>&1 | FileCheck %s
// RUN: %clang -fsyntax-only %t.tc
// RUN: cp %s %t.th
// RUN: %clang -### -fsyntax-only %t.th 2>&1 | FileCheck %s --check-prefix=TC-HEADER

// CHECK: "-x" "tc" "{{.*}}.tc"
// TC-HEADER: "-x" "tc-header" "{{.*}}.th"
_Safe int identity(int x) { return x; }
