#ifndef NOGO_TEST_SUPPORT_H
#define NOGO_TEST_SUPPORT_H

typedef struct {
    int checks;
    int failures;
    const char *suite;
} TestContext;

void test_init(TestContext *ctx, const char *suite);
void test_check(TestContext *ctx, int condition, const char *expression,
                const char *file, int line);
void test_check_int(TestContext *ctx, int actual, int expected,
                    const char *expression, const char *file, int line);
void test_check_string(TestContext *ctx, const char *actual,
                       const char *expected, const char *expression,
                       const char *file, int line);
int test_finish(TestContext *ctx);

#define TEST_CHECK(ctx, condition) \
    test_check((ctx), (condition) ? 1 : 0, #condition, __FILE__, __LINE__)

#define TEST_CHECK_INT(ctx, actual, expected) \
    test_check_int((ctx), (actual), (expected), #actual, __FILE__, __LINE__)

#define TEST_CHECK_STRING(ctx, actual, expected) \
    test_check_string((ctx), (actual), (expected), #actual, \
                      __FILE__, __LINE__)

#endif
