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

/* The VX_FORMAT and VF_FORMAT macros from vx_printf.h, for use with avr-as
 * with CPP pre-processing.
 */

#include "vx_printf_macros.h"

#define VP_FTAG   L // Default label fragment, refine as needed.

#define DO_CONCAT2(_a, _b) _a##_b
#define DO_CONCAT(_a, _b) DO_CONCAT2(_a,_b)

	.equ AVR_MMCU_TAG_KEEP, 21
	.equ SIMAVR_SUBTYPE_STRING, 0
	.equ SIMAVR_SUBTYPE_VF_PRINTF, 1
	.equ SIMAVR_SUBTYPE_VS_PRINTF, 2

/* The avr-as documentation says that '$' terminates a statement,
 * but I see errors. A pipeline with tr works.
 */

#define VX_FORMAT(format)													 \
	.section .mmcu															$\
	.byte AVR_MMCU_TAG_KEEP, 1f - . - 1, SIMAVR_SUBTYPE_STRING				$\
DO_CONCAT(_STR_, __LINE__):													$\
	.asciz format															$\
1:	.section .text

#define VF_PRINTF(format, ...)												 \
VX_FORMAT(format)															$\
	.section .mmcu															$\
	.byte AVR_MMCU_TAG_KEEP													$\
	.byte 1 + (2 _COUNT(__VA_ARGS__)) * 2									$\
	.byte SIMAVR_SUBTYPE_VF_PRINTF											$\
DO_CONCAT(_VPF_, __LINE__):													$\
	.word DO_CONCAT(_STR_, __LINE__)										$\
	.word _ASM_LIST(__VA_ARGS__) -1											$\
	.section .text															$\
	.word 0xff, DO_CONCAT(_VPF_, __LINE__)

#define VS_PRINTF(format, ...)												 \
VX_FORMAT(format)															$\
DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__):									$\
    .global DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__)						$\
	.section .mmcu															$\
	.byte AVR_MMCU_TAG_KEEP													$\
	.byte 5 + (2 _COUNT(__VA_ARGS__)) * 2									$\
	.byte SIMAVR_SUBTYPE_VS_PRINTF											$\
	.int  __LINE__															$\
	.word DO_CONCAT(_STR_, __LINE__)										$\
	.word _ASM_LIST(__VA_ARGS__) -1											$\
	.section .text

#define VM_PRINTF(format, ...)												 \
VX_FORMAT(format)															$\
DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__):									$\
    .global DO_CONCAT4(_VPF_LB, VP_FTAG, _, __LINE__)						$\
	.section .mmcu															$\
	.byte AVR_MMCU_TAG_KEEP													$\
	.byte 5 + (2 _COUNT(__VA_ARGS__)) * 2									$\
	.byte SIMAVR_SUBTYPE_VS_PRINTF											$\
	.int  __LINE__															$\
	.word DO_CONCAT(_STR_, __LINE__)										$\
	.word _ASM_LIST(__VA_ARGS__) -1											$\
	.section .text															$\
	.word 0xff
