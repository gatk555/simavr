/*
	vx_printf.h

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

/* This file define the V_PRINTF macro, that may be used
 * in place of printf() in firmware for simulation (ELF only). It executes
 * instantaneously (in simulated time) using 4 bytes of flash per call.
 */

#ifndef __VX_PRINTF_H__
#define __VX_PRINTF_H__

#define MAX_ARGS 10 // Expansion needs new macros below.

#ifdef __SIM_AVR_H__
/* Control program entry points.  Not relevant when compiling firmware. */

void setup_vf_printf(avr_t *avr);
void setup_vs_printf(avr_t *avr);
#endif

/* Structures placed in the .mmcu ELF section. */

struct avr_mmcu_vf_printf {	// Bare argument list, offset in flash.
	uint8_t  tag;
	uint8_t  len;
	uint8_t  subtag;
	void    *symbols[];		// These are AVR void pointers - two bytes.
} __attribute__((__packed__));

struct avr_mmcu_rt_string {
	uint8_t  tag;
	uint8_t  len;
	uint8_t  subtag;
	char     string[];
} __attribute__((__packed__));

/* The _COUNT() macro counts up to 10 entries in a variable argument list. */

#define _COUNT(item, ...)  +1 __VA_OPT__(_ACOUNT(__VA_ARGS__))
#define _ACOUNT(item, ...) +1 __VA_OPT__(_BCOUNT(__VA_ARGS__))
#define _BCOUNT(item, ...) +1 __VA_OPT__(_CCOUNT(__VA_ARGS__))
#define _CCOUNT(item, ...) +1 __VA_OPT__(_DCOUNT(__VA_ARGS__))
#define _DCOUNT(item, ...) +1 __VA_OPT__(_ECOUNT(__VA_ARGS__))
#define _ECOUNT(item, ...) +1 __VA_OPT__(_FCOUNT(__VA_ARGS__))
#define _FCOUNT(item, ...) +1 __VA_OPT__(_GCOUNT(__VA_ARGS__))
#define _GCOUNT(item, ...) +1 __VA_OPT__(_HCOUNT(__VA_ARGS__))
#define _HCOUNT(item, ...) +1 __VA_OPT__(_ICOUNT(__VA_ARGS__))
#define _ICOUNT(item, ...) +1 __VA_OPT__(Too_many_arguments)

/* The _LIST() macro takes a list of up to 10 symbol names and makes
 * an initialiser for a void * array.
 */

#define _LIST(...)				 __VA_OPT__(_ALIST(__VA_ARGS__))
#define _ALIST(item, ...) &item, __VA_OPT__(_BLIST(__VA_ARGS__))
#define _BLIST(item, ...) &item, __VA_OPT__(_CLIST(__VA_ARGS__))
#define _CLIST(item, ...) &item, __VA_OPT__(_DLIST(__VA_ARGS__))
#define _DLIST(item, ...) &item, __VA_OPT__(_ELIST(__VA_ARGS__))
#define _ELIST(item, ...) &item, __VA_OPT__(_FLIST(__VA_ARGS__))
#define _FLIST(item, ...) &item, __VA_OPT__(_GLIST(__VA_ARGS__))
#define _GLIST(item, ...) &item, __VA_OPT__(_HLIST(__VA_ARGS__))
#define _HLIST(item, ...) &item, __VA_OPT__(_ILIST(__VA_ARGS__))
#define _ILIST(item, ...) &item, __VA_OPT__(_JLIST(__VA_ARGS__))
#define _JLIST(item, ...) &item  __VA_OPT__(Too_many_arguments)

/* Stringified arguments are not expanded by CPP ... */

#define XSTRINGIFY(_a) STRINGIFY(_a)

/* VF_PRINTF() generates a tagged argument list in the .mmcu section and
 * an illegal opcode that will be trapped by an IRQ, passing control
 * to code that will call printf().  The two are linked by a generated symbol.
 *
 * The following black magic is in three parts: the first stores the format
 * string in its own block in .mmcu; the second stores the argument list
 * in another such block. The asm() directive sets the true name of
 * the variable, because otherwise gcc adds a suffix for uniqueness.
 * The final parts put 4 bytes of data into the instruction stream:
 * an illegal instruction will fire an IRQ; with the address of the
 * argument list as an in-line parameter.
 *
 * Symbol names come from the line number: not unique with multiple source
 * files but __FILE__ is not reliable token material.  What can you do?
 * In case of clashes, add blank lines!
 */

#define VX_FORMAT(format)													\
static const struct avr_mmcu_rt_string DO_CONCAT(_STR_, __LINE__) _MMCU_ =	\
	{ .tag = AVR_MMCU_TAG_KEEP, .subtag = SIMAVR_SUBTYPE_STRING,			\
	  .len = 1 + sizeof format, .string = format };

#define VF_PRINTF(format, ...)												\
VX_FORMAT(format)															\
static const struct avr_mmcu_vf_printf DO_CONCAT(_VPF_, __LINE__)			\
	asm(XSTRINGIFY(DO_CONCAT(_VPF_, __LINE__))) _MMCU_ =					\
	{ .tag = AVR_MMCU_TAG_KEEP, .subtag = SIMAVR_SUBTYPE_VF_PRINTF,			\
	  .len = 1 + (2 _COUNT(__VA_ARGS__)) * sizeof (void *),					\
	  .symbols = { (char *)&DO_CONCAT(_STR_, __LINE__).string,				\
					_LIST(__VA_ARGS__) (void *)-1}};						\
asm volatile ("\t.word 0xff\n"												\
			  "\t.word " XSTRINGIFY(DO_CONCAT(_VPF_, __LINE__)) "+ 3\n");
#endif // __VX_PRINTF_H__
