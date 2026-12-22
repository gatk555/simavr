The files in this directory demonstrate the "virtual printf" options
described in ../parts/vx_printf.h.  Run the generated test_vx_printf.elf
program with single letter arguments to see the results:

f - VF_PRINTF() from C;
F - VF_PRINTF() from an assembly program;
m - VM_PRINTF() from C;
M - VM_PRINTF() from an assembly program;
s - VS_PRINTF() from C;
S - VS_PRINTF() from an assembly program;

For example: ./obj-x86_64-linux-gnu/test_vx_printf.elf s
