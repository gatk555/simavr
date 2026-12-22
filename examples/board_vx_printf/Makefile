#
# 	Copyright 2008-2011 Michel Pollet <buserror@gmail.com>
# 	Copyright 2016 Giles Atkinson
#
#	This file is part of simavr.
#
#	simavr is free software: you can redistribute it and/or modify
#	it under the terms of the GNU General Public License as published by
#	the Free Software Foundation, either version 3 of the License, or
#	(at your option) any later version.
#
#	simavr is distributed in the hope that it will be useful,
#	but WITHOUT ANY WARRANTY; without even the implied warranty of
#	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#	GNU General Public License for more details.
#
#	You should have received a copy of the GNU General Public License
#	along with simavr.  If not, see <http://www.gnu.org/licenses/>.

target=	test_vx_printf
firm_src =  ${wildcard at*.c}
cfirmware =  ${firm_src:.c=.axf}
firm_asrc = ${wildcard at*.S}
afirmware = ${firm_asrc:.S=.axf}
firmware =   ${cfirmware} ${afirmware}
simavr = ../../

IPATH = .
IPATH += ../parts
IPATH += ${simavr}/include
IPATH += ${simavr}/simavr/sim

VPATH = .
VPATH += ../parts

all: obj ${target} ${firmware}

${cfirmware}: ../parts/vx_printf.h
${afirmware}: ../parts/vx_printf_asm.h

# This is hideous.  There should be a better way ...
%.o: %.S
	avr-gcc -E -I../parts $< | tr $$ \\n | avr-as -mmcu=atmega8 -D -g -o $@

%.axf: %.o
	avr-ld --undefined=_mmcu --section-start=.mmcu=0x910000 -o $@ $<

include ${simavr}/Makefile.common

board = ${OBJ}/${target}.elf

${board} : ${OBJ}/${target}.o ${OBJ}/vx_printf.o ${firmware}

${target}: ${board}
	@echo $@ done

clean: clean-${OBJ}
	rm -rf *.hex *.o *.a *.axf ${target} *.vcd *~
