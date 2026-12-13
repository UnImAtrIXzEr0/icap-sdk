/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Freestanding odds and ends for FDV.APP: codec2 and newlib's libm expect these. */
#include <stddef.h>
static int fdv_errno;
int *__errno(void) { return &fdv_errno; }
void __assert_func(const char *f, int l, const char *fn, const char *e) { (void)f; (void)l; (void)fn; (void)e; for (;;) ; }
void abort(void) { for (;;) ; }
struct _reent; struct __sFILE;
int fprintf(void *f, const char *fmt, ...) { (void)f; (void)fmt; return 0; }
int printf(const char *fmt, ...) { (void)fmt; return 0; }
int fputs(const char *s, void *f) { (void)s; (void)f; return 0; }
int puts(const char *s) { (void)s; return 0; }
int putchar(int c) { return c; }
/* codec2.c keeps optional debug-dump code (fopen/fwrite/stderr); none of it runs here */
static long fdv_reent_dummy[300];                    /* zeroed stand-in for newlib's struct _reent */
void *_impure_ptr = fdv_reent_dummy;
void *fopen(const char *n, const char *m) { (void)n; (void)m; return 0; }
int fclose(void *f) { (void)f; return 0; }
size_t fwrite(const void *p, size_t s, size_t n, void *f) { (void)p; (void)s; (void)f; return n; }
size_t fread(void *p, size_t s, size_t n, void *f) { (void)p; (void)s; (void)n; (void)f; return 0; }
int fflush(void *f) { (void)f; return 0; }
int fputc(int c, void *f) { (void)f; return c; }
void exit(int c) { (void)c; for (;;) ; }
