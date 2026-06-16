#ifndef UNITY_H
#define UNITY_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int _unity_failures = 0;
static int _unity_tests = 0;
static const char* _unity_current_test = "";

#define UNITY_BEGIN() do { _unity_failures = 0; _unity_tests = 0; } while(0)

#define UNITY_END() do { \
    printf("\n-----------------------\n"); \
    printf("%d Tests %d Failures 0 Ignored\n", _unity_tests, _unity_failures); \
    if(_unity_failures > 0) { printf("FAIL\n"); exit(1); } \
    else { printf("OK\n"); exit(0); } \
} while(0)

#define RUN_TEST(f) do { \
    _unity_tests++; \
    _unity_current_test = #f; \
    f(); \
} while(0)

#define TEST_ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        printf("FAIL at %s:%d in %s: expected TRUE\n", __FILE__, __LINE__, _unity_current_test); \
        _unity_failures++; \
    } \
} while(0)

#define TEST_ASSERT_FALSE(cond) TEST_ASSERT_TRUE(!(cond))

#define TEST_ASSERT_EQUAL_INT(exp, got) do { \
    if ((exp) != (got)) { \
        printf("FAIL at %s:%d in %s: expected %d got %d\n", __FILE__, __LINE__, _unity_current_test, (int)(exp), (int)(got)); \
        _unity_failures++; \
    } \
} while(0)

#define TEST_ASSERT_EQUAL_INT32(exp, got) TEST_ASSERT_EQUAL_INT(exp, got)
#define TEST_ASSERT_EQUAL_INT8(exp, got)  TEST_ASSERT_EQUAL_INT(exp, got)
#define TEST_ASSERT_EQUAL_INT16(exp, got) TEST_ASSERT_EQUAL_INT(exp, got)

#define TEST_ASSERT_EQUAL_STRING(exp, got) do { \
    if (strcmp((exp), (got)) != 0) { \
        printf("FAIL at %s:%d in %s: expected '%s' got '%s'\n", __FILE__, __LINE__, _unity_current_test, (exp), (got)); \
        _unity_failures++; \
    } \
} while(0)

#define TEST_ASSERT_EQUAL_MEMORY(exp, got, len) do { \
    if (memcmp((exp), (got), (len)) != 0) { \
        printf("FAIL at %s:%d in %s: memory mismatch\n", __FILE__, __LINE__, _unity_current_test); \
        _unity_failures++; \
    } \
} while(0)

#define TEST_MESSAGE(msg) printf("  [MSG] %s\n", (msg))
#endif /* UNITY_H */
