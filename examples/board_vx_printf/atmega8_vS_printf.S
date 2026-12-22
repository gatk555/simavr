	/* Test VS_PRINTF from assembler. */

#include "vx_printf_asm.h"

	.data
word:	.word
	.text
	.org 0
	ldi  r16, 42
	sts  word, r16
	VS_PRINTF("From VS_PRINTF: the answer is %hd.\n", word)
	sleep
