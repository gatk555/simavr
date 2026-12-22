	/* Test VM_PRINTF from assembler. */

#include "vx_printf_asm.h"
#undef  VP_FTAG
#define VP_FTAG   xyzzy

	.data
byte:	.byte
	.text
	.org 0
	ldi  r16, 42
	sts  byte, r16
	VM_PRINTF("From VM_PRINTF: the answer is %hhu.\n", byte)
	sleep
