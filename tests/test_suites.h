#ifndef NOGO_TEST_SUITES_H
#define NOGO_TEST_SUITES_H

#include "test_support.h"

void test_model_suite(TestContext *ctx);
void test_manager_suite(TestContext *ctx);
void test_storage_suite(TestContext *ctx);
void test_index_suite(TestContext *ctx);
void test_ui_suite(TestContext *ctx);

#endif
