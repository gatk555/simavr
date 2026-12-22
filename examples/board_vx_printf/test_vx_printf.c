#include <stdio.h>
#include <string.h>

#include "sim_avr.h"
#include "sim_elf.h"
#include "avr/avr_mcu_section.h"
#include "../parts/vx_printf.h"


int main(int argc, char **argv) {
	avr_t   *avr;
	char     c, buff[32];

	/* The first letter of the argument selects the firmware, and so
	 * the specific mechanism.
	 */

	if (argc >= 2 && argv[1][0])
		c = argv[1][0];
	else
		c = 'f';
	snprintf(buff, sizeof buff, "atmega8_v%c_printf.axf", c);
	avr = make_avr_from_file(buff);
	if (!avr)
		return 1;
	switch (c) {
	case 'F':
	case 'f':
		setup_vf_printf(avr);
		break;
	case 'M':
	case 'm':
		setup_vm_printf(avr, buff);
		break;
	case 'S':
	case 's':
		setup_vs_printf(avr, buff);
		break;
	default:
		fprintf(stderr, "VX_PRINTF variant '%c' does not exist!\n", c);
		return 1;
	}

	/* Run ... */

	for (;;) {
		int state = avr_run(avr);
		if (state == cpu_Done || state == cpu_Crashed)
			break;
	}
	return 0;
}
