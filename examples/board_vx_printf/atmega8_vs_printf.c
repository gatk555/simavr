/* Test the VS_PRINTF() macro. */

#include <avr/io.h>
#include <stdio.h>
#include <stdint.h>

#include "avr_mcu_section.h"
#include "../parts/vx_printf.h"

static int uart_putchar(char c, FILE *stream) {
	if (c == '\n')
		uart_putchar('\r', stream);
	loop_until_bit_is_set(UCSRA, UDRE);
	UDR = c;
	return 0;
}

static FILE mystdout = FDEV_SETUP_STREAM(uart_putchar, NULL,
                                         _FDEV_SETUP_WRITE);

char hello[] = "Hello Sailor!";
void f(void) {}
void (*fp)(void) = f;
int8_t   m1 = -1;
int32_t  i = 42, *pi = &i;
uint16_t usht = 0x202;
int16_t  ssht = -43;
double   e = 2.718;

int main()
{
	static char c = 'h';

	stdout = &mystdout;
	VS_PRINTF("Hello from VS_PRINTF.\n");
	printf("Sizes c = %d, m1 = %d, i = %d, p = %d, "
		   "usht = %d, ssht = %d, e = %d, fp = %d hello = %d\n",
		   sizeof c, sizeof m1, sizeof i, sizeof pi, sizeof usht,
               sizeof ssht, sizeof e, sizeof fp, sizeof hello);
	printf("Have c = '%c', m1 = %hhd, i = %02ld, p = %p, "
		   "usht = %#hX, ssht = %hd, e = %g,\n    fp=%p hello = \"%s\"\n",
		   c, m1, i, pi, usht, ssht, e, fp, hello);
	VS_PRINTF("Have c = '%c', m1 = %hhd, i = %02d, p = %p, "
			  "usht = %#hX, ssht = %hd, e = %g\n    fp = %p hello = \"%s\".\n",
			  c, m1, i, pi, usht, ssht, e, fp, hello);

	// Consecutive calls at the same location do not work!

	PORTB = 0;
	VS_PRINTF("There is no argument widening: \"m1 = %%d\" gives: m1 = %d!\n",
			  m1);
	return 0;
}
