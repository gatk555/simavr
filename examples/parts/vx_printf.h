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

/* This file defines the VF_PRINTF, VM_PRINTF and VS_PRINTF macros, that
 * may be used instead of printf() in firmware for simulation (ELF only).
 * They execute instantaneously (in simulated time) using 4, 2 or 0 bytes
 * of flash per call.  There is no library overhead in flash, but VF_PRINTF
 * may cause noticable slowing of the simulation.
 *
 * The macros may be used like printf(), but firmware need not include
 * the stdio library code (no #include <stdio.h>).  Example:
 *
 *     VF_PRINTF("State is %hd last input %#hhx\n", state, last_byte);
 *
 * There are some restrictions: ELF firmware only; the values to be output must
 * have static locations in data space (IO space and registers are OK); at most
 * 10 substitutions may be included in the format string; "%n", "%.*s" (wants
 * two arguments) and "%2$d" etc. do not work.
 * (It may be possible to add automatic variables, by analysing DWARF
 * sections in the ELF file, but not now.  Format string extensions might
 * allow Flash support.)  The formats are pickier than the real printf()
 * especially for ints and unsigneds: to print a 16-bit int, it must be "%hd",
 * not "%d".  That is because normal C argument conversion and widening
 * are not applied to arguments.  Consecutive calls to VS_PRINTF() do not work,
 * the compiler must produce some code between macro calls.
 *
 * The host program must call setup_vf_printf(avr), setup_vm_printf(avr, file),
 * or setup_vs_printf(avr, file) before simulation begins.
 * VS_PRINTF() slows simulation speed somewhat, VF_PRINTF() hardly does.
 *
 * When firmware is built from two or more source files, both using
 * these macros, "multiply defined symbol" errors may occur.  To fix that
 * redefine macro VP_FTAG (below), with a different value in each
 * affected file.  The value must be an accepable symbol name.
 *
 * These work by moving printf()'s format string and argument list into the
 * .mmcu ELF section.  Details below are not for the squeamish.
 */

/* 	Copyright 2026 Giles Atkinson
 *
 *	This file is part of simavr.
 *
 *	simavr is free software: you can redistribute it and/or modify
 *	it under the terms of the GNU General Public License as published by
 *	the Free Software Foundation, either version 3 of the License, or
 *	(at your option) any later version.
 *
 *	simavr is distributed in the hope that it will be useful,
 *	but WITHOUT ANY WARRANTY; without even the implied warranty of
 *	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *	GNU General Public License for more details.
 *
 *	You should have received a copy of the GNU General Public License
 *	along with simavr.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef __VX_PRINTF_H__
#define __VX_PRINTF_H__

#include "vx_printf_macros.h"

#define VP_FTAG   L // Default label fragment, refine as needed.

#ifdef __SIM_AVR_H__
/* Control program entry points.  Not relevant when compiling firmware. */

void setup_vf_printf(avr_t *avr);
void setup_vm_printf(avr_t *avr, const char *firmware);
void setup_vs_printf(avr_t *avr, const char *firmware);
#endif

/* Structures placed in the .mmcu ELF section. */

struct avr_mmcu_vf_printf {	// Bare argument list, offset in flash.
	uint8_t  tag;
	uint8_t  len;
	uint8_t  subtag;
	void    *symbols[];		// These are AVR void pointers - two bytes.
} __attribute__((__packed__));

struct avr_mmcu_vs_printf {	// Argument list and line number.
	uint8_t  tag;
	uint8_t  len;
	uint8_t  subtag;
	uint32_t line;
	void    *symbols[];		// These are AVR void pointers - two bytes.
} __attribute__((__packed__));

struct avr_mmcu_rt_string {
	uint8_t  tag;
	uint8_t  len;
	uint8_t  subtag;
	char     string[];
} __attribute__((__packed__));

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
 * files but __FILE__ is not reliable token material.  The VF_TAG macro
 * can be used when needed.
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

/* This one generates no in-line code. The implementation might be to make
 * a larger struct containing the current PC value, for matching the address
 * during execution.  The main part might look like this, but gcc thinks
 * &&label is not a constant expression!  There seems no way for a macro
 * to put the current code address into a static variable.

DO_CONCAT(_LBL_, __LINE__): ;												\
static const struct avr_mmcu_vs_printf DO_CONCAT(_VPF_, __LINE__)			\
	asm(XSTRINGIFY(DO_CONCAT(_VPF_, __LINE__))) _MMCU_ =					\
	{ .tag = AVR_MMCU_TAG_KEEP, .subtag = SIMAVR_SUBTYPE_VS_PRINTF,			\
	  .len = 1 + (2 _COUNT(__VA_ARGS__)) * sizeof (void *),					\
	  .pc = (uint32_t)(uintptr_t)&&DO_CONCAT(_LBL_, __LINE__),				\
	  .symbols = { (char *)&DO_CONCAT(_STR_, __LINE__).string,				\
				   _LIST(__VA_ARGS__) (void *)-1}};

 * The only way to do it seems to be to set a label and look it up from
 * the ELF symbol table during initialisation.  Use an assembler label
 * because gcc complains of unused labels, global so the loader will report
 * line number conflicts.
 */

#define VS_PRINTF(format, ...)												\
VX_FORMAT(format)															\
	asm(XSTRINGIFY(DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__))":\n"			\
    "\t.global "XSTRINGIFY(DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__))"\n"); \
static const struct avr_mmcu_vs_printf DO_CONCAT(_VPF_, __LINE__)			\
	asm(XSTRINGIFY(DO_CONCAT(_VPF_, __LINE__))) _MMCU_ =					\
	{ .tag = AVR_MMCU_TAG_KEEP, .subtag = SIMAVR_SUBTYPE_VS_PRINTF,			\
	  .len = 1 + sizeof (uint32_t) +										\
			  (2 _COUNT(__VA_ARGS__)) * sizeof (void *),					\
	  .line = __LINE__,														\
	  .symbols = { (char *)&DO_CONCAT(_STR_, __LINE__).string,				\
				   _LIST(__VA_ARGS__) (void *)-1}};

/* This one mixes the other two methods: like VF_PRINTF, there is no slowing
 * of simulation, and it uses only 2 bytes of flash per call.
 */

#define VM_PRINTF(format, ...)												\
VX_FORMAT(format)															\
	asm(XSTRINGIFY(DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__))":\n"			\
    "\t.global "XSTRINGIFY(DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__))"\n"); \
static const struct avr_mmcu_vs_printf DO_CONCAT(_VPF_, __LINE__)			\
	asm(XSTRINGIFY(DO_CONCAT(_VPF_, __LINE__))) _MMCU_ =					\
	{ .tag = AVR_MMCU_TAG_KEEP, .subtag = SIMAVR_SUBTYPE_VS_PRINTF,			\
	  .len = 1 + sizeof (uint32_t) +										\
			  (2 _COUNT(__VA_ARGS__)) * sizeof (void *),					\
	  .line = __LINE__,														\
	  .symbols = { (char *)&DO_CONCAT(_STR_, __LINE__).string,				\
				   _LIST(__VA_ARGS__) (void *)-1}};                         \
	asm volatile ("\t.word 0xff\n");

#endif // __VX_PRINTF_H__
