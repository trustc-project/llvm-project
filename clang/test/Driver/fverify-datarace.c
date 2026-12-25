// REQUIRES: tc
//
// -fverify=datarace creates a RaceChecker verifier branch alongside normal
// TrustC compilation.
//
// RUN: %clang -fverify=datarace -ccc-print-phases -c -x tc %s 2>&1 \
// RUN:   | FileCheck --check-prefix=PHASES %s
// PHASES: compiler, {{.*}}, ir
// PHASES: backend, {{.*}}, assembler
// PHASES: preprocessor, {{.*}}, tc-cpp-output
// PHASES: compiler, {{.*}}, rewritten-tc
// PHASES: datarace-analyzer, {{.*}}, none
//
// TrustC is rewritten to C and RaceChecker receives only its internal default
// options. The unwind bound is fixed at 2.
//
// RUN: %clang -fverify=datarace -### -c -x tc %s 2>&1 \
// RUN:   | FileCheck --check-prefix=COMMAND %s
// COMMAND: "-cc1"{{.*}} "-rewrite-tc"
// COMMAND: dranalysis" "--unwind" "2" "{{.*}}.c"
//
// IKOS interval mode remains independent from data-race mode.
//
// RUN: %clang -fverify=interval -ccc-print-phases -c -x tc %s 2>&1 \
// RUN:   | FileCheck --check-prefix=INTERVAL %s
// INTERVAL: ikos-analyzer
// INTERVAL-NOT: datarace-analyzer
//
// The former public spelling is no longer accepted.
//
// RUN: not %clang -fverify=concurrency -c -x tc %s 2>&1 \
// RUN:   | FileCheck --check-prefix=OLD-MODE %s
// OLD-MODE: invalid value 'concurrency' in '-fverify'

int main(void) { return 0; }
