/* Macros for defining Vx_PRINTF() macros. */

#define MAX_ARGS 10 // Expansion needs new macros below.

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

#define _LIST(...)               __VA_OPT__(_ALIST(__VA_ARGS__))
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

/* Variant for assembler files. */

#define _ASM_LIST(...)              __VA_OPT__(_AASM_LIST(__VA_ARGS__))
#define _AASM_LIST(item, ...) item, __VA_OPT__(_BASM_LIST(__VA_ARGS__))
#define _BASM_LIST(item, ...) item, __VA_OPT__(_CASM_LIST(__VA_ARGS__))
#define _CASM_LIST(item, ...) item, __VA_OPT__(_DASM_LIST(__VA_ARGS__))
#define _DASM_LIST(item, ...) item, __VA_OPT__(_EASM_LIST(__VA_ARGS__))
#define _EASM_LIST(item, ...) item, __VA_OPT__(_FASM_LIST(__VA_ARGS__))
#define _FASM_LIST(item, ...) item, __VA_OPT__(_GASM_LIST(__VA_ARGS__))
#define _GASM_LIST(item, ...) item, __VA_OPT__(_HASM_LIST(__VA_ARGS__))
#define _HASM_LIST(item, ...) item, __VA_OPT__(_IASM_LIST(__VA_ARGS__))
#define _IASM_LIST(item, ...) item, __VA_OPT__(_JASM_LIST(__VA_ARGS__))
#define _JASM_LIST(item, ...) item  __VA_OPT__(Too_many_arguments)


/* Stringified arguments are not expanded by CPP ... */

#define XSTRINGIFY(_a) STRINGIFY(_a)
#define DO_CONCAT3(_a, _b, _c) DO_CONCAT(DO_CONCAT(_a, _b), _c)
#define DO_CONCAT4(_a, _b, _c, _d) DO_CONCAT(DO_CONCAT3(_a, _b, _c), _d)
