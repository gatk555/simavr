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

#ifdef HAVE_LIBELF
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>

#include "sim_avr.h"
#include "sim_irq.h"
#include "sim_elf.h"
#include "avr/avr_mcu_section.h"
#include "vx_printf.h"

#include <libelf.h>
#include <gelf.h>

#ifndef O_BINARY
#define O_BINARY 0
#endif

// Data for VX_PRINTF.

struct prentry {
	uint32_t pc;
	uint32_t data_offset;
};

struct prlist {
	struct avr_userdata  head;
	uint32_t			 count;
	struct prentry 		 list[];
};

// Structure for ELF scan results.

struct vx_label {
	unsigned int    line;
	avr_flashaddr_t pc;
};

static struct mmcu_data *find_mmcu(avr_t *avr);
static void vf_jsys_handler(struct avr_irq_t *, uint32_t, void *);
static void vm_jsys_handler(struct avr_irq_t *, uint32_t, void *);
static void avr_run_slow(avr_t *avr);

#define FORMAT "_VPF_LB%*[^_]_%u"

int scan_elf_firmware(const char *file, struct vx_label **tablep)
{
	Elf32_Ehdr   elf_header;				/* ELF header */
	Elf         *elf = NULL;				/* Our Elf pointer for libelf */
	Elf_Scn     *scn = NULL;				/* Section Descriptor */
	int          fd, count;

	if ((fd = open(file, O_RDONLY | O_BINARY)) == -1 ||
			(read(fd, &elf_header, sizeof(elf_header))) < sizeof(elf_header)) {
		fprintf(stderr, "Could not read %s\n", file);
		perror(file);
		close(fd);
		return 0;
	}

	/* This is actually mandatory !! otherwise elf_begin() fails. */

	if (elf_version(EV_CURRENT) == EV_NONE) {
		/* library out of date - recover from error */
		return 0;
	}
	elf = elf_begin(fd, ELF_C_READ, NULL);
	if (!elf)
		return 0;
	if (elf_kind(elf) != ELF_K_ELF) {
		fprintf(stderr, "Unexpected ELF file type\n");
		return 0;
	}
	count = 0;

	/* Scan the section table for symbols. */

	while ((scn = elf_nextscn(elf, scn)) != NULL) {
		GElf_Shdr     shdr;    /* Section Header */
		const char   *name;

		gelf_getshdr(scn, &shdr);
		name = elf_strptr(elf, elf_header.e_shstrndx, shdr.sh_name);

		// When we find a section header marked SHT_SYMTAB stop and get symbols

		if (shdr.sh_type == SHT_SYMTAB) {
			GElf_Sym      sym;
			Elf_Data     *edata;
			unsigned int  line;
			int           symbol_count, i, j;

			edata = elf_getdata(scn, NULL);  // symbol table
			symbol_count = shdr.sh_size / shdr.sh_entsize;

			// Loop through to examine all symbols.

			for (i = 0; i < symbol_count; i++) {
				gelf_getsym(edata, i, &sym);
				if (ELF32_ST_BIND(sym.st_info) == STB_GLOBAL ||
					ELF32_ST_TYPE(sym.st_info) == STT_FUNC ||
					ELF32_ST_TYPE(sym.st_info) == STT_OBJECT) {
					if (sym.st_value >= 0x100000) // Not flash
						continue;
					name = elf_strptr(elf, shdr.sh_link, sym.st_name);
					if (sscanf(name, FORMAT, &line))
						++count;
				}

			}
			if (!count)
				break;

			// Allocate results table.

			*tablep = malloc(count * sizeof **tablep);
			if (!*tablep) {
				fprintf(stderr, "No memory!\n");
				count = 0;
				break;
			}

			// Get the results.

			for (i = 0, j = 0; i < symbol_count && j < count; i++) {
				gelf_getsym(edata, i, &sym);
				if (ELF32_ST_BIND(sym.st_info) == STB_GLOBAL ||
					ELF32_ST_TYPE(sym.st_info) == STT_FUNC ||
					ELF32_ST_TYPE(sym.st_info) == STT_OBJECT) {
					name = elf_strptr(elf, shdr.sh_link, sym.st_name);
					if (sym.st_value >= 0x100000) // Not flash
						continue;
					if (sscanf(name, FORMAT, &line)) {
						(*tablep)[j].line = line;
						(*tablep)[j++].pc = sym.st_value;
					}
				}
			}
			break;
		}
	}
	elf_end(elf);
	close(fd);
	return count;
}

static void make_list(avr_t *avr, const char *firmware)
{
	struct vx_label           *ll;
	struct mmcu_data		  *mdp;
	struct prlist			  *list;
	struct avr_mmcu_vs_printf *ip;
	unsigned int			   labels, count, i, j;

	mdp = find_mmcu(avr);
	if (!mdp)
		return;

	// VM_PRINTF and VS_PRINTF must look up the locations of labels.

	labels = scan_elf_firmware(firmware, &ll);
	if (!labels) {
		fprintf(stderr, "No VS_PRINTF symbols found in flash symbol table,\n"
				"as required for VM_PRINTF and VS_PRINTF.\n");
		return;
	}

	// Look through the MMCU section for VX_PRINTFs.

	ip = (struct avr_mmcu_vs_printf *)mdp->data;
	for (count = 0; (uint8_t *)ip < mdp->data + mdp->count; ) {
		if (ip->tag == AVR_MMCU_TAG_KEEP &&
			ip->subtag == SIMAVR_SUBTYPE_VS_PRINTF) {
			++count;
		}
		ip = (struct avr_mmcu_vs_printf *)((uint8_t *)ip + ip->len + 2);
	}
	if (!count)
		goto failed;
	list =
		(struct prlist *)malloc(sizeof *list + count * sizeof list->list[0]);
	if (!list)
		goto failed;
	list->count = count;
	for (ip = (struct avr_mmcu_vs_printf *)mdp->data, i = 0;
		 i < count;
		 ip = (struct avr_mmcu_vs_printf *)((uint8_t *)ip + ip->len + 2)) {
		if (ip->tag == AVR_MMCU_TAG_KEEP &&
			ip->subtag == SIMAVR_SUBTYPE_VS_PRINTF) {
			// Try to find this VX_PRINTF's label among the flash symbols.

			for (j = 0; j < labels; ++j) {
				if (ip->line == ll[j].line)
					break;
			}
			if (j >= labels) {
				fprintf(stderr, "VX_PRINTF label for line %d not found\n",
						ip->line);
				--list->count;
				--count;
				continue;
			}
			list->list[i].pc = ll[j].pc;
			list->list[i].data_offset =     // Offset to argument list.
				(uint32_t)((uint8_t *)&ip->symbols - mdp->data);
			++i;
		}
	}

	// Hang it on the AVR.

	list->head.next = avr->userdata;
	list->head.tag = VS_PRINTF_TABLE;
	avr->userdata = &list->head;
 failed:
	free(ll);
}

void setup_vf_printf(avr_t *avr)
{
	avr_irq_register_notify(avr_get_core_irq(avr, AVR_CORE_BAD_OPCODE),
							vf_jsys_handler, avr);
}

void setup_vm_printf(avr_t *avr, const char *firmware)
{
	make_list(avr, firmware);
	avr_irq_register_notify(avr_get_core_irq(avr, AVR_CORE_BAD_OPCODE),
							vm_jsys_handler, avr);
}

void setup_vs_printf(avr_t *avr, const char *firmware)
{
	make_list(avr, firmware);
	avr->run = avr_run_slow;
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

/* Look-up the current PC in the translation table. */

static struct prentry *find_pe(avr_t *avr)
{
	struct prlist	*list;
	int				 i;

	// Find the VS_PRINTF_TABLE.

	for (list = (struct prlist *)avr->userdata;
		 list;
		 list = (struct prlist *)list->head.next) {
		if (list->head.tag == VS_PRINTF_TABLE)
			break;
	}
	if (!list)
		return NULL;

	// Linear search for now ...

	for (i = 0; i < list->count; ++i) {
		if (list->list[i].pc == avr->pc)
			return list->list + i;
	}
	return NULL;
}

static void vm_jsys_handler(struct avr_irq_t *irq, uint32_t value, void *param)
{
	avr_t			 *avr = (avr_t *)param;
	struct prentry   *pe;
	uint16_t		  instruction;

	instruction = *(uint16_t *)(avr->flash + avr->pc);
	if (instruction != 0xff) {
		fprintf(stderr, "Instruction %02x is not JSYS at PC %02x\n",
				instruction, avr->pc);
		return;
	}
	pe = find_pe(avr);
	if (pe)
		call_printf(avr, pe->data_offset);
	avr->pc += 2;				// Skip over JSYS
	avr->state = cpu_StepDone;  // Reassure sim_core.c.
}

/* This is the alternate run function for VS_PRINTF. */

static void avr_run_slow(avr_t *avr)
{
	struct prentry   *pe;

	if (avr->state == cpu_Running) {
		pe = find_pe(avr);
		if (pe)
			call_printf(avr, pe->data_offset);
	}
	avr_callback_run_raw(avr);
}
#endif // HAVE_LIBELF
