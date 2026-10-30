/*
	avr_ioport.c

	Copyright 2008, 2009 Michel Pollet <buserror@gmail.com>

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
#include "avr_ioport.h"

#define D(_w)

static void
avr_ioport_flag_write(
		struct avr_t * avr,
		avr_io_addr_t addr,
		uint8_t v,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;

	// Clear interrupt if 1 is written to flag.

	if (avr_regbit_from_value(avr, p->pcint.raised, v))
		avr_clear_interrupt(avr, &p->pcint);
}

static int
avr_ioport_flag_bit_write(
		struct avr_t  * avr,
		uint8_t			bit,
		uint8_t			v,
		void		  * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;

	// Clear interrupt if 1 is written to flag.

	if (v)
		avr_clear_interrupt(avr, &p->pcint);
	return 1;
}

static uint8_t
avr_ioport_read(
		struct avr_t * avr,
		avr_io_addr_t addr,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;

	avr_raise_irq(p->io.irq + IOPORT_IRQ_REG_PIN, avr->data[addr]);
	return avr_core_watch_read(avr, addr);	// Trigger potential watchpoints.
}

// Decide IRQ value to be raised on a pin for a PORT or DDR register change.

static uint32_t
avr_ioport_irqval(
   avr_ioport_t * p,
   int            bit)
{
	avr_t * avr = p->io.avr;

	/*printf("Pin %c%d ddr %#x, effective %#x, port %#x, effective %#x\n",
	   p->name, bit, avr->data[p->r_ddr], p->effective_ddr,
	   avr->data[p->r_port], p->effective_port);
	*/
	if (p->effective_ddr & (1 << bit)) {
		// Set the output value if the pin is marked as output.

		return ((p->effective_port >> bit) & 1) |
				AVR_IOPORT_OUTPUT | AVR_IOPORT_LOCAL;
	}
	if (p->external.pull_mask & (1 << bit)) {
		// If there is an 'external' pullup, set it.

		return ((p->external.pull_value >> bit) & 1) |
				AVR_IOPORT_OUTPUT | AVR_IOPORT_WEAK | AVR_IOPORT_LOCAL;
	}
	if (((p->effective_port >> bit) & 1) &&
		(!p->pud.reg || avr_regbit_get(avr, p->pud) == 0)) {
		// GPIO pullup.

		return 1 | AVR_IOPORT_OUTPUT | AVR_IOPORT_WEAK | AVR_IOPORT_LOCAL;
	}
	return ((avr->data[p->r_pin] >> bit) & 1) |
			AVR_IOPORT_OUTPUT | AVR_IOPORT_FLOATING | AVR_IOPORT_LOCAL;
}

// Port DDR or external pull-ups have changed.

static void
avr_ioport_update_irqs(
		avr_ioport_t * p,
		uint8_t        mask)
{
	avr_t    * avr = p->io.avr;

	if (!mask)
		return;
	for (int i = 0; i < 8; i++) {
		// Raise IRQs only for bits that have changed, to avoid overwriting
		// inputs with weak or floating output.

		if (mask & 1)
			avr_raise_irq(p->io.irq + i, avr_ioport_irqval(p, i));
		mask >>= 1;
	}
	avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, avr->data[p->r_pin]);
}

static void
avr_ioport_write(
		struct avr_t * avr,
		avr_io_addr_t addr,
		uint8_t v,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;
	uint8_t        prev;

	prev = avr->data[addr];
	D(if (prev != v) printf("** PORT%c(%02x) = %02x\r\n", p->name, addr, v);)
	avr_core_watch_write(avr, addr, v);
	avr_raise_irq(p->io.irq + IOPORT_IRQ_REG_PORT, v);
	p->effective_port &= p->port_ov;
	p->effective_port |= v & ~p->port_ov;
	avr_ioport_update_irqs(p, v ^ prev);
}

/*
 * This is a reasonably new behaviour for the io-ports.
 * Writing 1's to the PIN register toggles the PORT equivalent bit
 * (regardless of direction).  Single bit writes need special treatment.
 */

static void
avr_ioport_pin_write(
		struct avr_t * avr,
		avr_io_addr_t addr,
		uint8_t v,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;

	avr_ioport_write(avr, p->r_port, avr->data[p->r_port] ^ v, param);
}

static int
avr_ioport_pin_bit_write(struct avr_t *avr,
						 uint8_t       bit,
						 uint8_t	   v,
						 void         *param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;

	if (v)
		avr_ioport_write(avr, p->r_port,
						 avr->data[p->r_port] ^ (1 << bit), param);
	return 1; // Done it.
}

/*
 * This is a the callback for the DDR register. There is nothing much to do here, apart
 * from triggering an IRQ in case any 'client' code is interested in the information,
 * and restoring all PIN bits marked as output to PORT values.
 */
static void
avr_ioport_ddr_write(
		struct avr_t * avr,
		avr_io_addr_t addr,
		uint8_t v,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;
	uint8_t        prev;

	prev = avr->data[addr];
	D(if (prev != v) printf("** DDR%c(%02x) = %02x\r\n", p->name, addr, v);)
	avr_raise_irq(p->io.irq + IOPORT_IRQ_DIRECTION_ALL, v);
	avr_core_watch_write(avr, addr, v);
	p->effective_ddr &= p->ddr_ov;
	p->effective_ddr |= v & ~p->ddr_ov;
	avr_ioport_update_irqs(p, v ^ prev);
}

/* Byte-wide input callback for IOPORT_IRQ_PIN_ALL_IN. */

void
avr_ioport_input_notify(
		struct avr_irq_t * irq,
		uint32_t value,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;
	avr_t        * avr = p->io.avr;
	uint8_t        mask;

	mask = 1;
	for (int i = 0; i < 8; ++i) {
		if (!(p->effective_ddr & mask))
			avr_raise_irq(p->io.irq + i,
						  ((value >> i) & 1) | AVR_IOPORT_LOCAL);
		mask <<= 1;
	}
	avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, avr->data[p->r_pin]);
}

/* The pin change callback: it can be triggered by either the
 * AVR code, or any external piece of code that sees fit.
 * Either way, it maintains the correct PIN register contents and
 * will raise pin change interrupts, if needed.
 */
void
avr_ioport_irq_notify(
		struct avr_irq_t * irq,
		uint32_t value,
		void * param)
{
	avr_ioport_t * p = (avr_ioport_t *)param;
	avr_t        * avr = p->io.avr;
	uint32_t       mval, nv;
	uint8_t        mask, emask, old_pin, new_pin;

	mval = value & 0xff;
	mask = (1 << irq->irq);
	if (mval)
		mval = mask;

	/* Handle pin override flags. */

	if (value & AVR_IOPORT_PORT_OV) {
		p->port_ov |= mask;
		if (mval)
			p->effective_port |= mask;
		else
			p->effective_port &= ~mask;
	}
	if (value & AVR_IOPORT_DDR_OV) {
		p->ddr_ov |= mask;
		if (value & AVR_IOPORT_FORCE)
			p->effective_ddr |= mask;
		else
			p->effective_ddr &= ~mask;

		if (!(value & AVR_IOPORT_NO_OV)) {
			// Continue with internally-generated value.

			nv = avr_ioport_irqval(p, irq->irq);
			if (nv & AVR_IOPORT_FLOATING) { // Ignore previous PIN bit.
				if (mval)
					nv |= 1;
				else
					nv &= ~1;
			}
			avr_ioport_irq_notify(irq, nv, p);
			avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, avr->data[p->r_pin]);
			return;
		}
	}
	if (value & AVR_IOPORT_NO_OV) {
		// Peripheral (partially) releases pin.

		if (!(value & AVR_IOPORT_PORT_OV)) {
			p->port_ov &= ~mask;
			p->effective_port &= ~mask;
			p->effective_port |= (avr->data[p->r_port] & mask);
		}
		if (!(value & AVR_IOPORT_DDR_OV)) {
			p->ddr_ov &= ~mask;
			p->effective_ddr &= ~mask;
			p->effective_ddr |= (avr->data[p->r_ddr] & mask);
		}

		// Continue with internally-generated value.

		nv = avr_ioport_irqval(p, irq->irq);

		// FIXME: if the existing value was the result of input, and nv is
		// weak or floating, do nothing.  That requires tracking the origin
		// of the current value for each pin.

		if (!(value & AVR_IOPORT_OUTPUT) &&
			(nv & (AVR_IOPORT_WEAK | AVR_IOPORT_FLOATING))) {
			// New input overrides, FORCE ensures use of IRQ_FLAG_CHANGE.

			nv = (value & 0xff) | AVR_IOPORT_FORCE;
		}
		avr_ioport_irq_notify(irq, nv, param);
		avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, avr->data[p->r_pin]);
		return;
	}

	if (!((value ^ irq->value) & ~AVR_IOPORT_IFLAGS)) {
		// Different only in internal flags - filter out.

		irq->flags |= IRQ_FLAG_NTF_STOP; // Stop further processing of IRQ.
		//printf("IRQ %c%d val %#x filtered\n", p->name, irq->irq, value);
		return;
	}

	if (value & AVR_IOPORT_OUTPUT) {
		emask = p->effective_ddr;
		if (!(p->port_ov & mask) && !(value & AVR_IOPORT_LOCAL))
			emask = 0; // No port seize.
		else if (value & (AVR_IOPORT_WEAK | AVR_IOPORT_FLOATING))
			emask |= mask;
	} else {
		if (value & (AVR_IOPORT_FLOATING |
					 AVR_IOPORT_PORT_OV | AVR_IOPORT_DDR_OV))
			emask = 0;	// Sanity check, allow FORCE and LOCAL.
		else
			emask = ~p->effective_ddr;
	}
	emask = emask & mask;
	if (!emask) {
		// Ineffective IRQ.

		irq->flags |= IRQ_FLAG_NTF_STOP; // Stop further processing of IRQ.
		//printf("IRQ %c%d val %#x ineffective\n", p->name, irq->irq, value);
		return;
	}
	old_pin = avr->data[p->r_pin];
	new_pin = (old_pin & ~emask) | (mval & emask);
	/*printf("IRQ %c%d val %#x PIN %#x -> %#x\n",
		   p->name, irq->irq, value, old_pin, new_pin);
	 */
	avr_core_watch_write(avr, p->r_pin, new_pin);
	if (!(value & AVR_IOPORT_LOCAL))
		avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, new_pin);

	// Pin change interrupt?

	if (p->r_pcint) {
		// if the pcint bit is on, try to raise it

		int raisedata = avr->data[p->r_pcint];
		uint8_t uiRegMask = p->mask;
		int8_t iShift = p->shift;

		if (uiRegMask) // If mask is 0, do nothing (backwards compat)
			raisedata &= uiRegMask; // Mask off

		if (iShift > 0) // Shift data if necessary for alignment.
			raisedata <<= iShift;
		else if (iShift < 0)
			raisedata >>= -iShift;

		if (raisedata & mask & (old_pin ^ new_pin))
			avr_raise_interrupt(avr, &p->pcint);
	}

	// Hide the internal flags.

	if (value & AVR_IOPORT_IFLAGS) {
		irq->value = value & ~AVR_IOPORT_IFLAGS;	// New IRQ value.
		irq->flags |= IRQ_FLAG_CHANGE;				// Force it.
	}
}

static int
avr_ioport_ioctl(
		struct avr_io_t * port,
		uint32_t ctl,
		void * io_param)
{
	avr_ioport_t * p = (avr_ioport_t *)port;
	avr_t * avr = p->io.avr;

	// all IOCTls require some sort of valid parameter, bail if not
	if (!io_param)
		return -1;

	if (ctl == AVR_IOCTL_IOPORT_GETIRQ_REGBIT) {
		avr_ioport_getirq_t * r = (avr_ioport_getirq_t*)io_param;

		if (r->bit.reg == p->r_port || r->bit.reg == p->r_pin ||
			r->bit.reg == p->r_ddr) {
			int o = 0;

			// It's us! Check whether the "all pins" irq is requested.

			if (r->bit.mask == 0xff)
				r->irq[o++] = &p->io.irq[IOPORT_IRQ_PIN_ALL];
			else {
				// otherwise fill up the ones needed
				for (int bi = 0; bi < 8; bi++)
					if (r->bit.mask & (1 << bi))
						r->irq[o++] = &p->io.irq[r->bit.bit + bi];
			}
			if (o < 8)
				r->irq[o] = NULL;
			return o;
		}
	} else if (ctl == AVR_IOCTL_IOPORT_GETSTATE(p->name)) {
		avr_ioport_state_t state = {
			.name = p->name,
			.port = avr->data[p->r_port],
			.ddr = avr->data[p->r_ddr],
			.pin = avr->data[p->r_pin],
		};

		// The IOCTL matches us, return the port state.

		if (io_param)
			*((avr_ioport_state_t*)io_param) = state;
		return 0;
	} else if (ctl == AVR_IOCTL_IOPORT_SET_EXTERNAL(p->name)) {
		avr_ioport_external_t * m = (avr_ioport_external_t*)io_param;
		uint8_t					c_mask;

		// Set the default weak IRQ values when pin is set as input.

		c_mask = p->external.pull_value ^ m->value;
		c_mask &= p->external.pull_mask & m->mask;
		c_mask |= p->external.pull_mask ^ m->mask;
		p->external.pull_mask = m->mask;
		p->external.pull_value = m->value;
		avr_ioport_update_irqs(p, c_mask);
		return 0;
	}
	return -1;
}

static void
avr_ioport_reset(
		avr_io_t * port)
{
	avr_ioport_t * p = (avr_ioport_t *)port;

	p->port_ov = 0;
	p->effective_port = 0;
	p->ddr_ov = 0;
	p->effective_ddr = 0;

	if (!p->io.irq)
		return;		// PORTA is dummy in atmega8 and 48.
	for (int i = 0; i < IOPORT_IRQ_PIN_ALL; i++) {
		avr_irq_register_notify(p->io.irq + i, avr_ioport_irq_notify, p);
		avr_raise_irq(p->io.irq + i, AVR_IOPORT_FLOATING | AVR_IOPORT_LOCAL);
	}
	avr_raise_irq(p->io.irq + IOPORT_IRQ_PIN_ALL, 0);
	avr_irq_register_notify(p->io.irq + IOPORT_IRQ_PIN_ALL_IN,
					avr_ioport_input_notify, p);
}

static const char * irq_names[IOPORT_IRQ_COUNT] = {
	[IOPORT_IRQ_PIN0] = "=pin0",
	[IOPORT_IRQ_PIN1] = "=pin1",
	[IOPORT_IRQ_PIN2] = "=pin2",
	[IOPORT_IRQ_PIN3] = "=pin3",
	[IOPORT_IRQ_PIN4] = "=pin4",
	[IOPORT_IRQ_PIN5] = "=pin5",
	[IOPORT_IRQ_PIN6] = "=pin6",
	[IOPORT_IRQ_PIN7] = "=pin7",
	[IOPORT_IRQ_PIN_ALL] = "8>all",
	[IOPORT_IRQ_PIN_ALL_IN] = "8<all_in",
	[IOPORT_IRQ_DIRECTION_ALL] = "8>ddr",
	[IOPORT_IRQ_REG_PORT] = "8>port",
	[IOPORT_IRQ_REG_PIN] = "8>pin",
};

static	avr_io_t	_io = {
	.kind = "port",
	.reset = avr_ioport_reset,
	.ioctl = avr_ioport_ioctl,
	.irq_names = irq_names,
};

void avr_ioport_init(avr_t * avr, avr_ioport_t * p)
{
	if (!p->r_port) {
		AVR_LOG(avr, LOG_TRACE, "Skipping PORT%c for core %s.\n",
				p->name, avr->mmcu);
		return;
	}
	p->io = _io;
	avr_register_io(avr, &p->io);
	avr_register_vector(avr, &p->pcint);
	// allocate this module's IRQ
	avr_io_setirqs(&p->io, AVR_IOCTL_IOPORT_GETIRQ(p->name), IOPORT_IRQ_COUNT, NULL);

	for (int i = 0; i < IOPORT_IRQ_REG_PIN; i++) {
		p->io.irq[i].flags |= IRQ_FLAG_FILTERED;
		if (i < IOPORT_IRQ_PIN_ALL) {
			p->io.irq[i].flags &= ~IRQ_FLAG_INIT;
			p->io.irq[i].value = AVR_IOPORT_FLOATING;
		}
	}
	avr_register_io_write(avr, p->r_port, avr_ioport_write, p);
	avr_register_io_read(avr, p->r_pin, avr_ioport_read, p);
	avr_register_io_write(avr, p->r_pin, avr_ioport_pin_write, p);
	if (p->r_pin < 64) // FIX ME
		avr_register_io_bit_write(avr, p->r_pin, avr_ioport_pin_bit_write, p);
	avr_register_io_write(avr, p->r_ddr, avr_ioport_ddr_write, p);
	if (p->pcint.raised.reg) {
		if (p->pcint.raised.reg < 64) {
			avr_register_single_io_bit_write(avr, p->pcint.raised.reg,
											 p->pcint.raised.bit,
											 avr_ioport_flag_bit_write, p);
		}
		avr_register_io_write(avr, p->pcint.raised.reg,
							  avr_ioport_flag_write, p);
	}
}
