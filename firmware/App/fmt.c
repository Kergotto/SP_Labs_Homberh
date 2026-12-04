#include "fmt.h"

void (*out_sink)(const char *s, uint32_t n);

typedef struct {
  char *p, *end;
} sink_t;

static void put(sink_t *s, char c)
{
  if (s->p < s->end)
    *s->p++ = c;
}

int fmt_vsn(char *buf, uint32_t n, const char *f, va_list ap)
{
  sink_t s = {buf, buf + n - 1};
  for (; *f; f++) {
    if (*f != '%') {
      put(&s, *f);
      continue;
    }
    char pad = ' ', tmp[11];
    int w = 0, lng = 0, neg = 0, k = 0;
    uint32_t u, base = 10;
    if (*++f == '0')
      pad = *f++;
    while (*f >= '0' && *f <= '9')
      w = w * 10 + *f++ - '0';
    if (*f == 'l') {
      lng = 1;
      f++;
    }
    if (*f == 's') {
      for (const char *x = va_arg(ap, const char *); *x; x++)
        put(&s, *x);
      continue;
    }
    if (*f == 'c') {
      put(&s, (char)va_arg(ap, int));
      continue;
    }
    if (*f == 'd') {
      int32_t v = lng ? (int32_t)va_arg(ap, long) : va_arg(ap, int);
      neg = v < 0;
      u = neg ? 0u - (uint32_t)v : (uint32_t)v;
    } else if (*f == 'u' || *f == 'x' || *f == 'X') {
      u = lng ? (uint32_t)va_arg(ap, unsigned long) : va_arg(ap, unsigned);
      base = *f == 'u' ? 10 : 16;
    } else {
      put(&s, *f ? *f : '%');
      if (!*f)
        break;
      continue;
    }
    do {
      uint32_t d = u % base;
      tmp[k++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
      u /= base;
    } while (u);
    w -= k + neg;
    if (neg && pad == '0')
      put(&s, '-');
    for (; w > 0; w--)
      put(&s, pad);
    if (neg && pad == ' ')
      put(&s, '-');
    while (k)
      put(&s, tmp[--k]);
  }
  *s.p = 0;
  return (int)(s.p - buf);
}

int fmt_sn(char *buf, uint32_t n, const char *f, ...)
{
  va_list ap;
  va_start(ap, f);
  int r = fmt_vsn(buf, n, f, ap);
  va_end(ap);
  return r;
}

void out(const char *f, ...)
{
  char buf[160];
  va_list ap;
  va_start(ap, f);
  int n = fmt_vsn(buf, sizeof buf, f, ap);
  va_end(ap);
  if (out_sink)
    out_sink(buf, (uint32_t)n);
}
