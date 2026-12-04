#include <string.h>
#include "unity.h"
#include "mock_i2c.h"

#define MAX_EXP 24
#define MAX_LEN 132

typedef struct {
  char op;
  uint8_t addr;
  uint8_t d[MAX_LEN];
  uint16_t n;
  status_t ret;
} exp_t;

static exp_t q[MAX_EXP];
static int n_exp, pos;

static void push(char op, uint8_t addr, const uint8_t *d, uint16_t n, status_t ret)
{
  TEST_ASSERT_TRUE_MESSAGE(n_exp < MAX_EXP && n <= MAX_LEN, "mock_i2c: забагато очікувань");
  q[n_exp] = (exp_t){op, addr, {0}, n, ret};
  if (d)
    memcpy(q[n_exp].d, d, n);
  n_exp++;
}

static exp_t *next(char op, uint8_t addr, uint16_t n)
{
  TEST_ASSERT_TRUE_MESSAGE(pos < n_exp, "mock_i2c: неочікувана транзакція");
  exp_t *e = &q[pos++];
  TEST_ASSERT_EQUAL_CHAR_MESSAGE(e->op, op, "mock_i2c: не той тип транзакції");
  TEST_ASSERT_EQUAL_HEX8_MESSAGE(e->addr, addr, "mock_i2c: не та адреса");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(e->n, n, "mock_i2c: не та довжина");
  return e;
}

static status_t w(void *ctx, uint8_t addr, const uint8_t *d, uint16_t n)
{
  (void)ctx;
  exp_t *e = next('W', addr, n);
  if (n)
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(e->d, d, n, "mock_i2c: не ті байти");
  return e->ret;
}

static status_t r(void *ctx, uint8_t addr, uint8_t *d, uint16_t n)
{
  (void)ctx;
  exp_t *e = next('R', addr, n);
  memcpy(d, e->d, n);
  return e->ret;
}

i2c_bus_t mock_i2c = {w, r, 0};

void mock_i2c_reset(void)
{
  n_exp = pos = 0;
}

void mock_i2c_expect_write(uint8_t addr, const uint8_t *d, uint16_t n, status_t ret)
{
  push('W', addr, d, n, ret);
}

void mock_i2c_expect_read(uint8_t addr, const uint8_t *d, uint16_t n, status_t ret)
{
  push('R', addr, d, n, ret);
}

void mock_i2c_verify(void)
{
  TEST_ASSERT_EQUAL_INT_MESSAGE(n_exp, pos, "mock_i2c: не всі очікувані транзакції виконано");
}
