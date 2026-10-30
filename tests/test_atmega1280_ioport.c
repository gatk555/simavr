/*
	test_atmega1280_ioport.c

	Copyright 2026 Giles Atkinson

	This file is part of simavr.

	simavr is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	simavr is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with simavr.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <stdlib.h>
#include "tests.h"
#include "avr_ioport.h"

/* Defines used in table of test steps, below. */

#define COLS 7

/* Commands define end-of-step actions. */

#define NO   ((uint32_t)-1)
#define PORT 1
#define DDR  2
#define STOP 3
#define	PU0  4
#define	PU1  5

/* Values in outward (from AVR) IRQS. */

#define W0   AVR_IOPORT_WEAK
#define W1   (AVR_IOPORT_WEAK | 1)
#define F0   AVR_IOPORT_FLOATING
#define F1   (AVR_IOPORT_FLOATING | 1)

/* Values in inward IRQS, simulating internal peripherals. */

#define O0	  AVR_IOPORT_OUTPUT
#define FD0   (AVR_IOPORT_OUTPUT | AVR_IOPORT_DDR_OV | AVR_IOPORT_FORCE)
#define FP0	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV)
#define FP1	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV | 1)
#define FB0   (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV | AVR_IOPORT_DDR_OV | \
			   AVR_IOPORT_FORCE)
#define FB1	  (FB0 | 1)
#define FND	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_DDR_OV)
#define FF0	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV | AVR_IOPORT_DDR_OV)
#define REL0  (AVR_IOPORT_OUTPUT | AVR_IOPORT_NO_OV)
#define REL1  (AVR_IOPORT_NO_OV | 1)
#define RPD01 (AVR_IOPORT_OUTPUT | AVR_IOPORT_DDR_OV | AVR_IOPORT_NO_OV | 1)
#define RPD11 (RPD01 | AVR_IOPORT_FORCE)
#define RD0	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV | AVR_IOPORT_NO_OV)
#define RD1	  (AVR_IOPORT_OUTPUT | AVR_IOPORT_PORT_OV | AVR_IOPORT_NO_OV | 1)
#define FWF	  0x1000000	// Flag bit indicates full-width input of low byte.

/* This table drives the test.  The columns are:
 *  1: IRQ value to send to the four test pins;
 *  2-5: expected value for the pin IRQs;
 *  6: expected value for IOPORT_IRQ_PIN_ALL;
 *  7: command byte, sent to firmware.
 */

static const uint32_t  table[] = {
//	In		PB0     PB1		PB2		PB3		Port B

	// Start.
	NO,		NO,		W1,		0,		1,		0xa,	PORT,		// Step 0
	// Changed PORT
	NO,		W1,		F1,		1,		0,		0xf7,	DDR,
	// Changed DDR
	NO,		1,		0,		W1,		F0,		0xf5,	0,
	// Force direction to 1, ineffective output 0.
	FD0,	NO,		NO,		1,		0,		NO,		PORT,
	// Force to 1, but flipping port flips all bits first.
	FP1,	1,		1,      1,		1,		0xf,	DDR,
	// Now simple output works, data and direction still forced.
	O0,		0,		0,		0,		0,		0,		0,			// Step 5
	// Normal input does nothing.
	0,		NO,		NO,		NO,		NO,		NO,		0,
	// Release, back to initial state.
	REL0,	F0,		W1,		NO,		1,		0xa,	0,
	// Normal input.
	0,		0,		0,		NO,		NO,		0x8,	0,
	1,		1,		1,		NO,		NO,		0xb,	0,
	// Force output
	FP0,	NO,		NO,		NO,		0,		0x3,	0,			// Step 10
	// Normal input.
	0,		0,		0,		NO,		NO,		0,		0,
	1,		1,		1,		NO,		NO,		0x3,	DDR,
	// Inverted DDR.
	NO,		0,		0,		F0,		F0,		0,		0,
	// Release, back to initial state.
	REL1,	NO,		1,		1,		1,		0xe,	DDR,
	NO,		F0,		W1,		0,		NO,		0xa,	0,			// Step 15
	// Turn drivers off.
	FF0,    NO,		F0,		F0,		F0,		0,		0,
	1,		1,		1,		1,		1,		0xf,	0,
	0,		0,		0,		0,		0,		0,		0,
	// Release PORT only, asserting port high.
	RPD01,	F0,		W1,		F0,		W1,		0xa,	0,
	// Release PORT only, asserting port low->high.
	FB0,	0,		0,		0,		0,		0,		0,			// Step 20
	RPD11,	NO,		1,		NO,		1,		0xa,	0,
	// Release DDR only, setting port high.
	FB1,	1,		NO,		1,		NO,		0xf,	0,
	RD1,	W1,		W1,		NO,		NO,		NO,		0,
	// Release DDR only, setting port high->low.
	FB1,	1,		1,		NO,		NO,		NO,		0,
	RD0,	F1,		F1,		0,		0,		0x3,	PU0,		// Step 25
	// Pull-downs.
	NO,		W0,		W0,		NO,		NO,		0,		0,
	REL0,   NO,     NO,     NO,		1,		0x8,	0,
	// Pull-ups.
	0,		0,		0,		NO,		NO,		NO,		PU1,
	NO,		W1,		W1,		NO,		NO,		0xfb,	DDR,
	NO,		0,		1,		W1,		W1,		0xe,	0,			// Step 30
	// Drivers off.
	FND,	W1,		W1,		NO,		NO,		0xf,	PU0,
	NO,		W0,		W0,		W0,		W0,		0,		0,
	0,		0,		0,		0,		0,		NO,		0,
	FWF|0xf,1,		1,		1,		1,		0xf,	0,
	// Release, DDRB still inverted.
	REL0,	0,		NO,		W0,		W0,		0x2,	0,			// Step 35
	FWF,	NO,		NO,		0,		0,		NO,		STOP
};

static const uint32_t *tp = table;
static int			   step;
static avr_t		  *avr;
static avr_irq_t	  *irqa, *irqb;
static uint32_t		   pins[4] = {NO, NO, NO, NO}, port = NO;

static void pin_write(struct avr_irq_t *irq, uint32_t value, void *param)
{
	// Save the value for checking later,

	printf("Pin PB%d is %02x at step %d\n", irq->irq, value, step);
	pins[irq->irq] = value;
}

static void reg_val(struct avr_irq_t *irq, uint32_t value, void *param)
{
	// IRQ may fire 4 times during a single cycle.

	printf("Port %02x at step %d\n", value, step);
	port = value;
}

/* The test is driven by this IRQ callback, executed on a signal from
 * the firmware.
 */

static void do_step(struct avr_irq_t *irq, uint32_t value, void *param)
{
	static avr_ioport_external_t pu = { .mask = 0xff };
	uint32_t					 expected;

	printf("Step %d, IRQ %#x\n", step, tp[0]);
	if (!(tp[0] & FWF)) {
		// Send the PIN IRQs.

		for (int i = 0; i < 4; ++i)
			avr_raise_irq(irqb + i, tp[0]);
	} else if (tp[0] != NO) {
		/* Byte-wide input. */

		avr_raise_irq(irqb + IOPORT_IRQ_PIN_ALL_IN, tp[0] & 0xff);
	}


	// Check IRQs received.

	for (int i = 0; i < 4; ++i) {
		expected = tp[i + 1];

		if (pins[i] != expected) {
			fail("Pin PB%d IRQ value was %#02x when %#02x expected "
				 "at step %d\n",
				 i, pins[i], expected, step);
		}
		pins[i] = NO;
	}
	expected = tp[5];
	if (port != expected) {
		fail("Port B IRQ value was %#02x when %#02x expected at step %d\n",
			 port, expected, step);
	}
	port = NO;

	// Send/do the next command and advance.

	if (tp[6] <= STOP) {
		avr_raise_irq(irqa, tp[6]);
	} else {
		/* Enable pull-up/downs. */

		pu.value = (tp[6] == PU1) ? 0xff : 0;
		avr_ioctl(avr, AVR_IOCTL_IOPORT_SET_EXTERNAL('B'), &pu);
		avr_raise_irq(irqa, 0);
	}
	tp += COLS;
	++step;
}

int main(int argc, char **argv) {
	tests_init(argc, argv);
	avr = tests_init_avr("atmega1280_ioport.axf");

	/* Request callbacks, PORT B is the target, monitor first 4 pins
	 * and parallel pin values.
	 */

	irqb = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), 0);
	for (int i = 0; i < 4; ++i)
		avr_irq_register_notify(irqb + i, pin_write, NULL);
	avr_irq_register_notify(irqb + IOPORT_IRQ_PIN_ALL, reg_val, NULL);

	/* Monitor pin PC0 to run in step with the firmware. */

	irqa = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), 0);
	avr_irq_register_notify(irqa, do_step, NULL);

	/* IRQ to send command to firmware. */

	irqa = avr_io_getirq(avr,
						 AVR_IOCTL_IOPORT_GETIRQ('A'), IOPORT_IRQ_PIN_ALL_IN);

	/* Run program and check results. */

	tests_assert_register_receive_avr(avr, 100000, "",
									  (avr_io_addr_t)0x2f /* &USIDR */);
	tests_success();
	return 0;
}
