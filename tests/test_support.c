#include "test_support.h"

#include <stdio.h>
#include <string.h>

void test_init(TestContext *ctx, const char *suite)
{
    if (ctx == NULL) {
        return;
    }
    ctx->checks = 0;
    ctx->failures = 0;
    ctx->suite = suite;
}

void test_check(TestContext *ctx, int condition, const char *expression,
                const char *file, int line)
{
    if (ctx == NULL) {
        return;
    }
    ctx->checks += 1;
    if (!condition) {
        ctx->failures += 1;
        (void)printf("  [失败] %s:%d: %s\n", file, line, expression);
    }
}

void test_check_int(TestContext *ctx, int actual, int expected,
                    const char *expression, const char *file, int line)
{
    if (ctx == NULL) {
        return;
    }
    ctx->checks += 1;
    if (actual != expected) {
        ctx->failures += 1;
        (void)printf("  [失败] %s:%d: %s 实际=%d 期望=%d\n",
                     file, line, expression, actual, expected);
    }
}

void test_check_string(TestContext *ctx, const char *actual,
                       const char *expected, const char *expression,
                       const char *file, int line)
{
    const char *left = actual != NULL ? actual : "(null)";
    const char *right = expected != NULL ? expected : "(null)";

    if (ctx == NULL) {
        return;
    }
    ctx->checks += 1;
    if (actual == NULL || expected == NULL || strcmp(actual, expected) != 0) {
        ctx->failures += 1;
        (void)printf("  [失败] %s:%d: %s 实际=\"%s\" 期望=\"%s\"\n",
                     file, line, expression, left, right);
    }
}

int test_finish(TestContext *ctx)
{
    if (ctx == NULL) {
        return 1;
    }
    (void)printf("== %s：共 %d 项检查，%d 项失败 ==\n",
                 ctx->suite, ctx->checks, ctx->failures);
    (void)fflush(stdout);
    return ctx->failures == 0 ? 0 : 1;
}
