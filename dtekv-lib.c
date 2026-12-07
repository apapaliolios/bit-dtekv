/* dtekv-lib.c - course library: text output over the JTAG UART and the
 * exception handler called by boot.S. */
#include "dtekv-lib.h"

/* JTAG UART registers (Intel JTAG UART core): */
#define JTAG_UART ((volatile unsigned int*) 0x04000040)   /* +0 data: write a
                                                             character here    */
#define JTAG_CTRL ((volatile unsigned int*) 0x04000044)   /* +4 control: bits
                                                             31..16 = WSPACE   */

/* Send one character over the JTAG UART. */
void printc(char s) {
    /* Bits 31..16 of the control register (WSPACE) = how many characters
     * still fit in the UART's send FIFO (buffer). & 0xffff0000 keeps only
     * those bits; while they are 0 the FIFO is full and a new character
     * would be lost, so wait until the PC has read some. */
    while (((*JTAG_CTRL) & 0xffff0000) == 0)
        ;
    *JTAG_UART = s;                 /* the low 8 bits are the character */
}

/* Send a '\0'-terminated string, one character at a time. */
void print(char *s) {
    while (*s != '\0') {
        printc(*s);
        s++;
    }
}

/* Print x in decimal without leading zeros, using no buffer: go from the
 * largest place value down to 1. 10^9 is the largest power of ten a
 * 32-bit number can contain (max 4 294 967 295). At each place,
 * x / place is the digit there, and subtracting digit * place removes
 * it from x. Example x = 507: places 10^9..1000 give digit 0 (not
 * printed yet), 100 -> 5 (x = 7), 10 -> 0 (printed, since a non-zero
 * digit came before), 1 -> 7. */
void print_dec(unsigned int x) {
    unsigned divident = 1000000000;     /* current place value, 10^9 .. 1 */
    char first = 0;                 /* 1 once a non-zero digit was printed:
                                       zeros before that are leading zeros */
    do {
        int dv = x / divident;      /* digit at this place, 0..9 (0..4 at 10^9) */
        if (dv != 0) first = 1;
        if (first != 0)
            printc(48 + dv);        /* 48 = ASCII '0', so 48 + 7 = '7' */
        x -= dv * divident;
        divident /= 10;             /* next place to the right */
    } while (divident != 0);
    if (first == 0)                 /* nothing printed: x was 0, print "0" */
        printc(48);
}

/* Print x as "0x" + exactly 8 hex digits, most significant first. */
void print_hex32(unsigned int x) {
    printc('0');
    printc('x');
    for (int i = 7; i >= 0; i--) {
        /* One hex digit = 4 bits. Digit i occupies bits 4i+3 .. 4i:
         * shift right by i * 4 to move it to bits 3..0, & 0xf to drop
         * everything above. */
        char hd = (char)((x >> (i * 4)) & 0xf);
        if (hd < 10)
            hd += '0';              /* 0-9  -> '0'-'9' */
        else
            hd += ('A' - 10);       /* 10-15 -> 'A'-'F' (10 + 'A' - 10 = 'A') */
        printc(hd);
    }
}

/* Called by boot.S for every exception (trap that is not an interrupt).
 * The arguments are the registers a0..a7 at the time of the trap; boot.S
 * puts mcause in a6 and, except for ecall, mepc (the faulting address)
 * in a0. mcause says what happened: cause 11 (ecall) is a system call
 * used for printing and returns normally; anything else is a program
 * error, which is reported and stops the program. */
void handle_exception(unsigned arg0, unsigned arg1, unsigned arg2,
                      unsigned arg3, unsigned arg4, unsigned arg5,
                      unsigned mcause, unsigned syscall_num) {
    switch (mcause) {
    case 0:                         /* jump/branch to an address that is not
                                       a multiple of 4 */
        print("\n[EXCEPTION] Instruction address misalignment. ");
        break;
    case 2:                         /* the bits at that address are not a
                                       valid instruction (e.g. a jump into
                                       data) */
        print("\n[EXCEPTION] Illegal instruction. ");
        break;
    case 11:                        /* ecall from machine mode = system call.
                                       a7 (syscall_num) selects the service */
        if (syscall_num == 4)       /* 4: print the string at address a0 */
            print((char *)arg0);
        if (syscall_num == 11)      /* 11: print the character in a0 */
            printc(arg0);
        return;                     /* boot.S then skips the ecall (mepc + 4) */
    default:
        print("\n[EXCEPTION] Unknown error. ");
        break;
    }

    print("Exception Address: ");
    print_hex32(arg0);              /* arg0 = mepc for errors (see boot.S) */
    printc('\n');
    /* Debug help (game project): boot.S also passes the program's ra
     * (arg1) and sp (arg2) at the time of the error. ra usually points
     * just after the last function call, and the stack holds the return
     * addresses of the callers: look them up in main.elf.txt. */
    print("  ra = "); print_hex32(arg1); printc('\n');
    print("  sp = "); print_hex32(arg2); printc('\n');
    if (arg2 >= 0x100 && arg2 < 0x02000000 && (arg2 & 3) == 0) {
        unsigned *sp = (unsigned *)arg2;
        int i;
        print("  stack (sp + 0 .. sp + 60):\n");
        for (i = 0; i < 16; i++) {
            print("    "); print_hex32(sp[i]);
            if (i % 4 == 3) printc('\n');
        }
    }
    while (1)                       /* halt: the program cannot safely go on */
        ;
}

/* nextprime - return the first prime number larger than the integer
 * given as a parameter. The integer must be positive. (Lab exercise code
 * from the course library; not used by the game.) */
#define PRIME_FALSE   0
#define PRIME_TRUE    1
int nextprime(int inval) {
    /* "register" is an old hint to keep these in CPU registers; modern
     * compilers decide that themselves and ignore it. */
    register int perhapsprime = 0;  /* candidate being tested */
    register int testfactor;        /* possible divisor of the candidate */
    register int found;             /* PRIME_TRUE once a prime is found */

    if (inval < 3) {
        if (inval <= 0) return 1;   /* zero or negative input */
        if (inval == 1) return 2;
        if (inval == 2) return 3;
    } else {
        /* Testing an even number for primeness is pointless, since
         * all even numbers are divisible by 2. Therefore, we make sure
         * that perhapsprime is larger than the parameter, and odd:
         * (inval + 1) is larger, and | 1 sets the lowest bit, which
         * turns an even number into the next odd one (odd stays odd). */
        perhapsprime = (inval + 1) | 1;
    }
    /* try odd candidates one after another: += 2 skips the even ones */
    for (found = PRIME_FALSE; found != PRIME_TRUE; perhapsprime += 2) {
        /* Check factors from 3 up to perhapsprime / 2 + 1 (>> 1 = / 2):
         * no factor other than the number itself can be larger than half
         * of it. (Checking up to the square root would be enough, but this
         * is the original lab code.) */
        for (testfactor = 3; testfactor <= (perhapsprime >> 1) + 1; testfactor += 1) {
            found = PRIME_TRUE;
            if ((perhapsprime % testfactor) == 0) {     /* remainder 0: testfactor divides it */
                found = PRIME_FALSE;
                goto check_next_prime;  /* not prime: leave the inner loop */
            }
        }
    check_next_prime:;
        if (found == PRIME_TRUE)
            return perhapsprime;
    }
    return perhapsprime;            /* not reached: the loop only ends by return */
}
