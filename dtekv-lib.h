#ifndef DTEKV_LIB_H
#define DTEKV_LIB_H

/* dtekv-lib.h - course library: text output over the JTAG UART (shown in
 * the terminal running dtekv-run) and the exception handler. */
void printc(char s);                /* one character                     */
void print(char *s);                /* a '\0'-terminated string          */
void print_dec(unsigned int x);     /* unsigned decimal, no leading zeros */
void print_hex32(unsigned int x);   /* "0x" + exactly 8 hex digits       */
void handle_exception(unsigned arg0, unsigned arg1, unsigned arg2,
                      unsigned arg3, unsigned arg4, unsigned arg5,
                      unsigned mcause, unsigned syscall_num);   /* called by boot.S */
int nextprime(int inval);           /* smallest prime > inval (lab code, unused) */

#endif
