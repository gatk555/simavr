/*	vx_printf.c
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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "sim_avr.h"
#include "sim_irq.h"
#include "sim_elf.h"
#include "avr/avr_mcu_section.h"
#include "vx_printf.h"

static struct mmcu_data *find_mmcu(avr_t *avr);
static void vf_jsys_handler(struct avr_irq_t *, uint32_t, void *);

void setup_vf_printf(avr_t *avr)
{
	avr_irq_register_notify(avr_get_core_irq(avr, AVR_CORE_BAD_OPCODE),
							vf_jsys_handler, avr);
}

/* Start of execution-time code. */

static struct mmcu_data *find_mmcu(avr_t *avr)
{
	struct mmcu_data *mdp;

	// Find the MMCU section.

	for (mdp = (struct mmcu_data *)avr->userdata;
		 mdp;
		 mdp = (struct mmcu_data *)mdp->head.next) {
		if (mdp->head.tag == SIMAVR_MMCU_COPY)
			break;
	}
	return mdp;
}

#ifndef SIZEOF_AVR_DOUBLE // Define if your avr-gcc has 8-byte doubles.
#define SIZEOF_AVR_DOUBLE 4
#endif

#define BSIZE (sizeof (void *) > SIZEOF_AVR_DOUBLE ? \
			   sizeof (void *) : SIZEOF_AVR_DOUBLE)

union arg {
	uint8_t	  bytes[BSIZE];
	unsigned  u;
	float     f;
	double    d;
	uint8_t	 *p;
};

enum Conversion {Unsigned, Float, Pointer, String};

#define FLETTERS "aAcdeEfFgGiopPsuxX" // printf conversions.

static void call_printf(avr_t *avr, uint16_t offset)
{
	struct mmcu_data *mdp;
	uint8_t			 *sp, *cp;
	uint16_t		 *ap;
	enum Conversion   conv;
	int				  csize, fsize, n;
	union arg		  buf;
	uint8_t			  fl;

	mdp = find_mmcu(avr);
	if (!mdp)
		return;
	ap = (uint16_t *)(mdp->data + offset);	// Point at arguments.
	cp = mdp->data + *ap++;				    // Format pointer.
	//fprintf(stderr, "Got"Scanning format at offset %u:\n%s\n", ap[-1], cp);
	for (sp = cp ; *ap != (uint16_t)-1; ap++) {
		// Find a leading substring with a single substitution.

		fl = 0;
		do {
			while (*cp && *cp != '%')
				++cp;
			if (!*cp)
				break;
			if (*++cp == '%') {
				++cp;
				continue;
			}
			cp += strcspn((const char *)cp, FLETTERS);
			fl = *cp++;
		} while (*cp && !fl);
		//fprintf(stderr, "Got pre-fragment %.*s\n", (int)(cp - sp), sp);
		if (!*cp)
			break;

		// This assumes host's sizeof (x) at least AVR's sizeof (x).

		switch (fl) {
		case 'a':
		case 'A':
		case 'e':
		case 'E':
		case 'f':
		case 'F':
		case 'g':
		case 'G':
			conv = Float;
			csize = SIZEOF_AVR_DOUBLE;
			fsize = SIZEOF_AVR_DOUBLE;
			break;
		case 'c':
			conv = Unsigned;
			csize = 1;
			fsize = 1;
			break;
		case 'p':
			conv = Pointer;
			csize = 2;	// AVR data pointer.
			fsize = sizeof (void *);
			break;
		case 's':
			conv = String;
			break;
		default:
			 // For integers rely on length modifiers.

			conv = Unsigned;
			csize = sizeof (unsigned int);
			fsize = sizeof (unsigned int);
			break;
		}

		// Terminate the current fragment.

		fl = *cp;
		*cp = 0;
		//fprintf(stderr, "Got fragment %s conv %d copy %d fill %d\n",
		//		  sp, conv, csize, fsize);
		// Pull the data.

		if (conv != String) {
#if defined (__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
			for (n = 0; n < csize; ++n)
				buf.bytes[csize - (n + 1)] = avr->data[*ap + n];
#else
			for (n = 0; n < csize; ++n)
				buf.bytes[n] = avr->data[*ap + n];
#endif
			for (; n < fsize; ++n)
				buf.bytes[n] = 0;
		}

		// Print the formatted fragment.

		switch (conv) {
		case Unsigned:
			printf((const char *)sp, buf.u);
			break;
		case Float:
			if (SIZEOF_AVR_DOUBLE == sizeof (double))
				printf((const char *)sp, buf.d);
			else
				printf((const char *)sp, buf.f);
			break;
		case Pointer:
			printf((const char *)sp, buf.p);
			break;
		case String:
			// String in AVR memory.

			printf((const char *)sp, avr->data + *ap);
			break;
		}
		*cp = fl; // Was fragment terminator.
		sp = cp;
	}
	if (*sp)
		fputs((const char *)sp, stdout);
}

static void vf_jsys_handler(struct avr_irq_t *irq, uint32_t value, void *param)
{
	avr_t			 *avr = (avr_t *)param;
	uint8_t			 *pc;
	uint16_t		  instruction;

	pc = avr->flash + avr->pc;
	instruction = *(uint16_t *)pc;
	if (instruction != 0xff) {
		fprintf(stderr, "Instruction %02x is not JSYS at PC %02x\n",
				instruction, avr->pc);
		return;
	}
	pc += 2;	// Skip over JSYS
	avr->pc += 4;
	avr->state = cpu_StepDone; // Reassure sim_core.c.
	call_printf(avr, *(uint16_t *)pc);
}
