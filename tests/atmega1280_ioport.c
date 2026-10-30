#ifndef F_CPU
#define F_CPU 8000000
#endif
#include <avr/io.h>
#include <stdio.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>

#include "avr_mcu_section.h"
AVR_MCU(F_CPU, "atmega1280");

static int uart_putchar(char c, FILE *stream) {
	if (c == '\n')
		uart_putchar('\r', stream);
	loop_until_bit_is_set(UCSR0A, UDRE0);
	UDR0 = c;
	return 0;
}

static FILE mystdout = FDEV_SETUP_STREAM(uart_putchar, NULL,
                                         _FDEV_SETUP_WRITE);

/* Listen to PORTA for commands from the test harness, that watches
 * the PORTB IRQS. Commands:
 * 0 - do nothing.
 * 1 - invert PORTB;
 * 2 - invert DDRB;
 * 3 - quit.
 * After each command, toggle PC0 to signal the harness.
 */

int main()
{
	stdout = &mystdout;

	/* Set up bit pattern on PB0-4. */

	PORTB = 0xa;	// 1010
	DDRB = 0xc;		// 1100

	for (; PINA < 3;) {
		PINC = 1; // Toggle PC0 to raise "step" IRQ that sets PINA.
		switch (PINA) {
		case 1:
			PORTB = ~PORTB;
			break;
		case 2:
			DDRB = ~DDRB;
			break;
		default:
			break;
		}
	}

	cli();
	sleep_cpu();
}
