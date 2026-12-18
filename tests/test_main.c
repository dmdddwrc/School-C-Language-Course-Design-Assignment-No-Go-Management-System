#include <stdio.h>

#include "test_suites.h"

int main(void)
{
    TestContext ctx;

    test_init(&ctx, "不围棋课程设计自动化测试");
    test_model_suite(&ctx);
    test_manager_suite(&ctx);
    test_storage_suite(&ctx);
    test_index_suite(&ctx);
    test_ui_suite(&ctx);
    return test_finish(&ctx);
}
