// REQUIRES: tc
// Test that -fverify builds TrustC verification branches (front-end lowering of
// the ACSL contract comments -> IR with IKOS flags -> IKOS and/or BRICK)
// alongside the normal compile/link pipeline for a .tc input.

// Phase pipeline: a verify branch terminating in ikos-analyzer plus the normal
// link branch. The original source feeds the compiler directly.
// RUN: %clang -fverify=interval -ccc-print-phases -x tc %s 2>&1 | FileCheck --check-prefix=PHASES %s
//
// PHASES: input, "{{.*}}", acsl-parsed
// PHASES: compiler, {{.*}}, ir
// PHASES: backend, {{.*}}, ir
// PHASES: ikos-analyzer, {{.*}}, none
// PHASES: preprocessor, {{.*}}, tc-cpp-output
// PHASES: linker, {{.*}}, image
//
// RUN: %clang -fverify=bmc -ccc-print-phases -x tc %s 2>&1 | FileCheck --check-prefix=PHASES-BMC %s
//
// PHASES-BMC: input, "{{.*}}", acsl-parsed
// PHASES-BMC: compiler, {{.*}}, ir
// PHASES-BMC: backend, {{.*}}, ir
// PHASES-BMC: brick-analyzer, {{.*}}, none
// PHASES-BMC: preprocessor, {{.*}}, tc-cpp-output
// PHASES-BMC: linker, {{.*}}, image
//
// RUN: %clang -fverify=all -ccc-print-phases -x tc %s 2>&1 | FileCheck --check-prefix=PHASES-ALL %s
//
// PHASES-ALL: [[VERIFY_IR:[0-9]+]]: backend, {{.*}}, ir
// PHASES-ALL-DAG: ikos-analyzer, {[[VERIFY_IR]]}, none
// PHASES-ALL-DAG: brick-analyzer, {[[VERIFY_IR]]}, none
// PHASES-ALL: preprocessor, {{.*}}, tc-cpp-output
// PHASES-ALL: linker, {{.*}}, image

// Command lines: the verify-branch cc1 lowers the ACSL annotations and gets the
// IKOS flags, and the analyzer runs on the emitted IR.
// RUN: %clang -fverify=interval -### -x tc %s 2>&1 | FileCheck --check-prefix=CMDS %s
//
// CMDS: "-cc1"{{.*}} "-emit-llvm"{{.*}} "-fverify-acsl"{{.*}} "-D__IKOS__"{{.*}} "-no-opaque-pointers"
// CMDS: "-isystem" "{{.*}}bin{{/|\\\\}}..{{/|\\\\}}include"
// CMDS: "-include" "ikos/analyzer/intrinsic.h"
// CMDS: ikos{{.*}} "--rm-db" "-q" "--format" "text" "-o" "{{.*}}.db" "{{.*}}.ll"
// CMDS: "-cc1"{{.*}} "-emit-obj"{{.*}} "-isystem" "{{.*}}bin{{/|\\\\}}..{{/|\\\\}}include"
//
// The verification branch is always compiled at -O0, so that the contract
// checks survive to the analyzer; the normal branch keeps the requested level.
// RUN: %clang -O2 -fverify=interval -### -x tc %s 2>&1 | FileCheck --check-prefix=OPT %s
//
// OPT: "-cc1"{{.*}} "-emit-llvm"{{.*}} "-O0"{{.*}} "-fverify-acsl"
// OPT: "-cc1"{{.*}} "-emit-obj"{{.*}} "-O2"
//
// RUN: %clang -fverify=bmc -### -x tc %s 2>&1 | FileCheck --check-prefix=CMDS-BMC %s
//
// CMDS-BMC: "-cc1"{{.*}} "-emit-llvm"{{.*}} "-fverify-acsl"{{.*}} "-D__IKOS__"{{.*}} "-no-opaque-pointers"
// CMDS-BMC: brick{{.*}} "-l" "llvm" "-f" "{{.*}}" "-a" "assert"

// Both spellings emit the verification IR just once, and the normal compile
// branch does not lower the annotations.
// RUN: %clang -fverify=all -### -x tc %s 2>&1 | FileCheck %s --check-prefix=CMDS-ALL \
// RUN:   --implicit-check-not=ikos-acsl-parser --implicit-check-not='"-emit-llvm"'
// RUN: %clang -fverify -### -x tc %s 2>&1 | FileCheck %s --check-prefix=CMDS-ALL \
// RUN:   --implicit-check-not=ikos-acsl-parser --implicit-check-not='"-emit-llvm"'
//
// CMDS-ALL: "-cc1"{{.*}} "-emit-llvm"{{.*}} "-fverify-acsl"{{.*}} "-o" "[[IR:[^"]+\.ll]]" "-x" "tc" "[[SOURCE:[^"]+]]"
// CMDS-ALL-DAG: ikos{{.*}} "--rm-db" "-q" "--format" "text" "-o" "{{.*}}.db" "[[IR]]"
// CMDS-ALL-DAG: brick{{.*}} "-l" "llvm" "-f" "[[IR]]" "-a" "assert"

// Without -fverify there is no verify branch.
// RUN: %clang -### -x tc %s 2>&1 | FileCheck %s --check-prefix=NO-VERIFY \
// RUN:   --implicit-check-not=ikos --implicit-check-not=brick \
// RUN:   --implicit-check-not='"-emit-llvm"' --implicit-check-not='"-fverify-acsl"'
//
// NO-VERIFY: "-cc1"{{.*}} "-emit-obj"
// NO-VERIFY: ld
