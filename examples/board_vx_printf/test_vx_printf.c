#include <stdio.h>
#include <string.h>

#include "sim_avr.h"
#include "sim_elf.h"
#include "avr/avr_mcu_section.h"
#include "../parts/vx_printf.h"


int main(int argc, char **argv) {
	avr_t   *avr;

	avr = make_avr_from_file("atmega8_vf_printf.axf");
	setup_vf_printf(avr);

	/* Run ... */

	for (;;) {
		int state = avr_run(avr);
		if (state == cpu_Done || state == cpu_Crashed)
			break;
	}
	return 0;
}
