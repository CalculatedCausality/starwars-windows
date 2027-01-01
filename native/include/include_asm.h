#ifndef INCLUDE_ASM_H
#define INCLUDE_ASM_H

#if !defined(M2CTX) && !defined(PERMUTER) && !defined(TPM_PORT)

#ifndef INCLUDE_ASM
#define INCLUDE_ASM(FOLDER, NAME) \
    __asm__( \
        ".section .text\n" \
        "    .set noat\n" \
        "    .set noreorder\n" \
        "    .include \"" FOLDER "/" #NAME ".s\"\n" \
        "    .set reorder\n" \
        "    .set at\n" \
    )
#endif
#ifndef INCLUDE_RODATA
#define INCLUDE_RODATA(FOLDER, NAME) \
    __asm__( \
        ".section .rodata\n" \
        "    .include \"" FOLDER "/" #NAME ".s\"\n" \
        ".section .text" \
    )
#endif

#if INCLUDE_ASM_USE_MACRO_INC
__asm__(".include \"include/macro.inc\"\n");
#else
__asm__(".include \"include/labels.inc\"\n");
#endif

#else

#ifndef INCLUDE_ASM
#define INCLUDE_ASM(FOLDER, NAME)
#endif
#ifndef INCLUDE_RODATA
#define INCLUDE_RODATA(FOLDER, NAME)
#endif

#endif /* !defined(M2CTX) && !defined(PERMUTER) */

/* Reference comparisons use bridge.h to map function IDs to callbacks. */
#define FN(NAME) ((void*)NAME)

/* Base used by the upstream address macros in game.h and OR_RAM below. */
#ifdef TPM_PORT
extern unsigned char g_ram[];
#endif

/* What the original reads through a null pointer (the start of RAM; the host has nothing at address 0) */
#ifdef TPM_PORT
#define OR_RAM(P) ((P) != NULL ? (void*)(P) : (void*)g_ram)
#else
#define OR_RAM(P) (P)
#endif

/* In a loop that waits for something an interrupt does. The translated game's time passes at the ends of its loops; where
 * nothing that is called has one, C has to say so. */
#ifdef TPM_PORT
void rv_waits(void);
#define WAITS() rv_waits()
#else
#define WAITS() ((void)0)
#endif

/* A local variable whose address somebody still uses when the function is over: in the original an interrupt's stack has
 * it until the next one, the port's stack does not. (The value is set in a statement of its own.) */
#ifdef TPM_PORT
#define KEPT static __attribute__((section(".bss.kept")))
#else
#define KEPT
#endif

#endif /* INCLUDE_ASM_H */
