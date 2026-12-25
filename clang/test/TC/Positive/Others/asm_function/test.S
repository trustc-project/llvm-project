// RUN: %clang %s %S/asm_function.tc -o %t.output
// RUN: %t.output
// expected-no-diagnostics

	.text
	.file	"test.c"
	.globl	_asmfunction1                   
#if defined(__x86_64__) || defined(__i386__)
	.p2align	4, 0x90					# -- Begin function _asmfunction1
	.type	_asmfunction1,@function
_asmfunction1:                          # @_asmfunction1
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end0:
	.size	_asmfunction1, .Lfunc_end0-_asmfunction1
	.cfi_endproc
                                        # -- End function
	.ident	"clang version 15.0.4"
	.section	".note.GNU-stack","",@progbits
	.addrsig

#elif defined(__aarch64__)

    .p2align 2
    .type   _asmfunction1, %function

_asmfunction1:
    ret

    .size   _asmfunction1, .-_asmfunction1
    .section .note.GNU-stack,"",%progbits

#else
# error "unsupported architecture for asm_function test"
#endif

// void _asmfunction1(){
//	return;
// }