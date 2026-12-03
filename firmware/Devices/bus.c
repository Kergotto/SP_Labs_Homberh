#include "bus.h"

const char *status_str(status_t s)
{
  static const char *n[] = {"OK", "NACK", "TIMEOUT", "BUS", "ID", "RESP", "DATA"};
  return (s <= 0 && s >= ST_DATA) ? n[-s] : "?";
}
