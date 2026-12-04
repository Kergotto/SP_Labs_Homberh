#ifndef FMT_H
#define FMT_H

#include <stdarg.h>
#include <stdint.h>

/* замість printf з newlib (~6 КБ Flash): %s %c %d %u %x %X, ширина, нулі, модифікатор l */
int fmt_vsn(char *buf, uint32_t n, const char *f, va_list ap);
int fmt_sn(char *buf, uint32_t n, const char *f, ...);
/* рядок у UART через board->write */
void out(const char *f, ...);
extern void (*out_sink)(const char *s, uint32_t n);

#endif
