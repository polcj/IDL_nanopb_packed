/**
 * @file  test_pack_unpack_roundtrip.c
 * @brief Integration tests: Pack → Unpack roundtrip must not corrupt any field.
 *
 * Requirement: 0% data corruption when converting TestMessage ↔ TestMessagePacked.
 *
 * Each test:
 *  1. Fills a TestMessage (nanopb struct) with known values.
 *  2. Calls XxxPack()   → produces a XxxPacked struct.
 *  3. Calls XxxUnpack() → recovers a new TestMessage from the packed form.
 *  4. Asserts every field equals the original.
 */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "unity.h"
#include "your_file.pb.h"
#include "your_file_packed.pb.h"

/* ── Unity required hooks ────────────────────────────────────────────────── */
void setUp(void)    {}
void tearDown(void) {}


/* ═══════════════════════════════════════════════════════════════════════════
 * Helper: fill a Test3 with distinct, non-zero values
 * ═══════════════════════════════════════════════════════════════════════════*/
static void fill_Test3(Test3 *m, int32_t seed)
{
    m->vals1       = seed * 100;
    m->xx          = (seed % 2 == 0);
    m->flags_count = 4;
    for (int i = 0; i < 4; i++)
        m->flags[i] = ((seed + i) % 2 == 0);
    m->x32 = ((seed % 3) == 0);
}

static void assert_Test3_equal(const Test3 *expected, const Test3 *actual, const char *label)
{
    char msg[128];
    snprintf(msg, sizeof(msg), "%s: vals1", label);
    TEST_ASSERT_EQUAL_INT32(expected->vals1, actual->vals1);
    TEST_ASSERT_EQUAL_INT(expected->xx,  actual->xx);
    TEST_ASSERT_EQUAL_INT(expected->x32, actual->x32);
    TEST_ASSERT_EQUAL_MEMORY(expected->flags, actual->flags, 4 * sizeof(bool));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Helper: fill a Test2 with distinct values
 * ═══════════════════════════════════════════════════════════════════════════*/
static void fill_Test2(Test2 *m, int seed)
{
    m->my_int8  = (int8_t)(seed * 7);
    m->my_int16 = (int16_t)(seed * 300);
    m->prueba1  = (seed % 2 == 0);
    m->value2   = (seed % 3 == 0);
    m->prueba2  = (seed % 5 == 0);

    m->has_sub_messageeee = true;
    fill_Test3(&m->sub_messageeee, seed + 1);

    m->array_subsssss_count = 4;
    for (int i = 0; i < 4; i++)
        fill_Test3(&m->array_subsssss[i], seed + i + 10);
}

static void assert_Test2_equal(const Test2 *e, const Test2 *a, const char *label)
{
    TEST_ASSERT_EQUAL_INT8(e->my_int8,  a->my_int8);
    TEST_ASSERT_EQUAL_INT16(e->my_int16, a->my_int16);
    TEST_ASSERT_EQUAL_INT(e->prueba1, a->prueba1);
    TEST_ASSERT_EQUAL_INT(e->value2,  a->value2);
    TEST_ASSERT_EQUAL_INT(e->prueba2, a->prueba2);
    assert_Test3_equal(&e->sub_messageeee, &a->sub_messageeee, "Test2.sub_messageeee");
    for (int i = 0; i < 4; i++) {
        char sub[64];
        snprintf(sub, sizeof(sub), "%s.array_subsssss[%d]", label, i);
        assert_Test3_equal(&e->array_subsssss[i], &a->array_subsssss[i], sub);
    }
}


/* ═══════════════════════════════════════════════════════════════════════════
 * TEST GROUP A – Test3 (leaf message, simplest)
 * ═══════════════════════════════════════════════════════════════════════════*/

void test_Test3_roundtrip_basic_values(void)
{
    Test3 original = Test3_init_zero;
    fill_Test3(&original, 1);

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    assert_Test3_equal(&original, &recovered, "Test3 basic");
}

void test_Test3_roundtrip_all_bools_true(void)
{
    Test3 original = Test3_init_zero;
    original.vals1 = 42;
    original.xx    = true;
    original.x32   = true;
    original.flags_count = 4;
    for (int i = 0; i < 4; i++) original.flags[i] = true;

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    assert_Test3_equal(&original, &recovered, "Test3 all-bools-true");
}

void test_Test3_roundtrip_all_bools_false(void)
{
    Test3 original = Test3_init_zero;
    original.vals1 = -99;
    original.xx    = false;
    original.x32   = false;
    original.flags_count = 4;
    for (int i = 0; i < 4; i++) original.flags[i] = false;

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    assert_Test3_equal(&original, &recovered, "Test3 all-bools-false");
}

void test_Test3_roundtrip_alternating_bools(void)
{
    Test3 original = Test3_init_zero;
    original.vals1 = 1234567;
    original.xx    = true;
    original.x32   = false;
    original.flags_count = 4;
    original.flags[0] = true;
    original.flags[1] = false;
    original.flags[2] = true;
    original.flags[3] = false;

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    assert_Test3_equal(&original, &recovered, "Test3 alternating bools");
}

void test_Test3_roundtrip_extreme_int(void)
{
    Test3 original = Test3_init_zero;
    original.vals1 = INT32_MAX;

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_INT32(INT32_MAX, recovered.vals1);
}

void test_Test3_roundtrip_negative_int(void)
{
    Test3 original = Test3_init_zero;
    original.vals1 = INT32_MIN;

    Test3Packed packed = {0};
    Test3Pack(&packed, &original);

    Test3 recovered = Test3_init_zero;
    Test3Unpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_INT32(INT32_MIN, recovered.vals1);
}

void test_Test3_packed_size_smaller_than_nanopb(void)
{
    /* The packed struct must be ≤ the nanopb struct in size. */
    TEST_ASSERT_TRUE(sizeof(Test3Packed) <= sizeof(Test3));
}


/* ═══════════════════════════════════════════════════════════════════════════
 * TEST GROUP B – Test2 (intermediate nesting)
 * ═══════════════════════════════════════════════════════════════════════════*/

void test_Test2_roundtrip_basic(void)
{
    Test2 original = Test2_init_zero;
    fill_Test2(&original, 1);

    Test2Packed packed = {0};
    Test2Pack(&packed, &original);

    Test2 recovered = Test2_init_zero;
    Test2Unpack(&recovered, &packed);

    assert_Test2_equal(&original, &recovered, "Test2 basic");
}

void test_Test2_roundtrip_int8_boundary_values(void)
{
    Test2 original = Test2_init_zero;
    original.my_int8  = INT8_MAX;
    original.my_int16 = INT16_MAX;

    Test2Packed packed = {0};
    Test2Pack(&packed, &original);

    Test2 recovered = Test2_init_zero;
    Test2Unpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_INT8( INT8_MAX,  recovered.my_int8);
    TEST_ASSERT_EQUAL_INT16(INT16_MAX, recovered.my_int16);
}

void test_Test2_roundtrip_negative_integers(void)
{
    Test2 original = Test2_init_zero;
    original.my_int8  = INT8_MIN;
    original.my_int16 = INT16_MIN;

    Test2Packed packed = {0};
    Test2Pack(&packed, &original);

    Test2 recovered = Test2_init_zero;
    Test2Unpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_INT8( INT8_MIN,  recovered.my_int8);
    TEST_ASSERT_EQUAL_INT16(INT16_MIN, recovered.my_int16);
}

void test_Test2_roundtrip_all_bools_combinations(void)
{
    /* Exhaustive: all 8 combinations of 3 bool fields */
    for (int mask = 0; mask < 8; mask++) {
        Test2 original = Test2_init_zero;
        original.prueba1 = (mask >> 0) & 1;
        original.value2  = (mask >> 1) & 1;
        original.prueba2 = (mask >> 2) & 1;

        Test2Packed packed = {0};
        Test2Pack(&packed, &original);

        Test2 recovered = Test2_init_zero;
        Test2Unpack(&recovered, &packed);

        TEST_ASSERT_EQUAL_INT(original.prueba1, recovered.prueba1);
        TEST_ASSERT_EQUAL_INT(original.value2,  recovered.value2);
        TEST_ASSERT_EQUAL_INT(original.prueba2, recovered.prueba2);
    }
}

void test_Test2_roundtrip_submessage_preserved(void)
{
    Test2 original = Test2_init_zero;
    original.has_sub_messageeee = true;
    fill_Test3(&original.sub_messageeee, 77);

    Test2Packed packed = {0};
    Test2Pack(&packed, &original);

    Test2 recovered = Test2_init_zero;
    Test2Unpack(&recovered, &packed);

    assert_Test3_equal(&original.sub_messageeee, &recovered.sub_messageeee, "sub_messageeee");
}

void test_Test2_roundtrip_array_of_submessages(void)
{
    Test2 original = Test2_init_zero;
    original.array_subsssss_count = 4;
    for (int i = 0; i < 4; i++)
        fill_Test3(&original.array_subsssss[i], i * 3);

    Test2Packed packed = {0};
    Test2Pack(&packed, &original);

    Test2 recovered = Test2_init_zero;
    Test2Unpack(&recovered, &packed);

    for (int i = 0; i < 4; i++) {
        char label[32];
        snprintf(label, sizeof(label), "array_subsssss[%d]", i);
        assert_Test3_equal(&original.array_subsssss[i], &recovered.array_subsssss[i], label);
    }
}

void test_Test2_packed_size_smaller_than_nanopb(void)
{
    TEST_ASSERT_TRUE(sizeof(Test2Packed) <= sizeof(Test2));
}


/* ═══════════════════════════════════════════════════════════════════════════
 * TEST GROUP C – TestMessage (top-level, full complexity)
 * ═══════════════════════════════════════════════════════════════════════════*/

void test_TestMessage_roundtrip_scalar_fields(void)
{
    TestMessage original = TestMessage_init_zero;
    original.id       = 42;
    original.idprueba = 987654;

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_INT8( 42,      recovered.id);
    TEST_ASSERT_EQUAL_INT32(987654,  recovered.idprueba);
}

void test_TestMessage_roundtrip_string_field(void)
{
    TestMessage original = TestMessage_init_zero;
    strncpy(original.name_max_size, "hello_nanopb_packed", sizeof(original.name_max_size) - 1);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_STRING("hello_nanopb_packed", recovered.name_max_size);
}

void test_TestMessage_roundtrip_string_max_length(void)
{
    TestMessage original = TestMessage_init_zero;
    /* 22 chars max per proto definition */
    strncpy(original.name_max_size, "0123456789abcdefghijkl", sizeof(original.name_max_size) - 1);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    TEST_ASSERT_EQUAL_STRING("0123456789abcdefghijkl", recovered.name_max_size);
}

void test_TestMessage_roundtrip_repeated_int_array(void)
{
    TestMessage original = TestMessage_init_zero;
    original.lista_numeros_count = 5;
    for (int i = 0; i < 5; i++)
        original.lista_numeros[i] = (i + 1) * 111;

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    for (int i = 0; i < 5; i++)
        TEST_ASSERT_EQUAL_INT32(original.lista_numeros[i], recovered.lista_numeros[i]);
}

void test_TestMessage_roundtrip_repeated_string_array(void)
{
    TestMessage original = TestMessage_init_zero;
    original.etiquetas_count = 5;
    const char *labels[] = {"alpha", "beta", "gamma", "delta", "epsilon"};
    for (int i = 0; i < 5; i++)
        strncpy(original.etiquetas[i], labels[i], 15);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    for (int i = 0; i < 5; i++)
        TEST_ASSERT_EQUAL_STRING(labels[i], recovered.etiquetas[i]);
}

void test_TestMessage_roundtrip_optional_submessage_present(void)
{
    TestMessage original = TestMessage_init_zero;
    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 5);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    assert_Test2_equal(&original.sub_mensaje, &recovered.sub_mensaje, "sub_mensaje");
}

void test_TestMessage_roundtrip_optional_submessage_absent(void)
{
    /* When has_sub_mensaje=false, Pack must skip it; result must be zeroed. */
    TestMessage original = TestMessage_init_zero;
    original.has_sub_mensaje = false;
    /* Write poison values that must NOT appear in recovered if skipped */
    original.sub_mensaje.my_int8 = 99;

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    /* After Unpack, has_sub_mensaje is set true (always unpacked), but
     * because Pack skipped it, the packed bytes are zero → recovered = 0 */
    TEST_ASSERT_EQUAL_INT8(0, recovered.sub_mensaje.my_int8);
}

void test_TestMessage_roundtrip_array_of_submessages(void)
{
    TestMessage original = TestMessage_init_zero;
    original.array_subs_count = 3;
    for (int i = 0; i < 3; i++)
        fill_Test2(&original.array_subs[i], i * 2 + 1);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    for (int i = 0; i < 3; i++) {
        char label[32];
        snprintf(label, sizeof(label), "array_subs[%d]", i);
        assert_Test2_equal(&original.array_subs[i], &recovered.array_subs[i], label);
    }
}

void test_TestMessage_roundtrip_full_message(void)
{
    /* All fields populated simultaneously */
    TestMessage original = TestMessage_init_zero;
    original.id       = -1;
    original.idprueba = 1000000;
    strncpy(original.name_max_size, "full_test_msg", sizeof(original.name_max_size) - 1);

    original.lista_numeros_count = 5;
    for (int i = 0; i < 5; i++) original.lista_numeros[i] = i * -10;

    original.etiquetas_count = 5;
    const char *tags[] = {"t0", "t1", "t2", "t3", "t4"};
    for (int i = 0; i < 5; i++) strncpy(original.etiquetas[i], tags[i], 15);

    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 3);

    original.array_subs_count = 3;
    for (int i = 0; i < 3; i++) fill_Test2(&original.array_subs[i], i + 7);

    original.has_sub_message3 = true;
    fill_Test3(&original.sub_message3, 9);

    original.array_subs3_count = 4;
    for (int i = 0; i < 4; i++) fill_Test3(&original.array_subs3[i], i + 20);

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &original);

    TestMessage recovered = TestMessage_init_zero;
    TestMessageUnpack(&recovered, &packed);

    /* ── Scalar assertions ── */
    TEST_ASSERT_EQUAL_INT8( original.id,       recovered.id);
    TEST_ASSERT_EQUAL_INT32(original.idprueba, recovered.idprueba);
    TEST_ASSERT_EQUAL_STRING(original.name_max_size, recovered.name_max_size);

    /* ── Array assertions ── */
    for (int i = 0; i < 5; i++)
        TEST_ASSERT_EQUAL_INT32(original.lista_numeros[i], recovered.lista_numeros[i]);
    for (int i = 0; i < 5; i++)
        TEST_ASSERT_EQUAL_STRING(original.etiquetas[i], recovered.etiquetas[i]);

    /* ── Submessage assertions ── */
    assert_Test2_equal(&original.sub_mensaje, &recovered.sub_mensaje, "sub_mensaje");
    for (int i = 0; i < 3; i++) {
        char label[32];
        snprintf(label, sizeof(label), "array_subs[%d]", i);
        assert_Test2_equal(&original.array_subs[i], &recovered.array_subs[i], label);
    }
    assert_Test3_equal(&original.sub_message3, &recovered.sub_message3, "sub_message3");
    for (int i = 0; i < 4; i++) {
        char label[32];
        snprintf(label, sizeof(label), "array_subs3[%d]", i);
        assert_Test3_equal(&original.array_subs3[i], &recovered.array_subs3[i], label);
    }
}

void test_TestMessage_packed_size_smaller_than_nanopb(void)
{
    TEST_ASSERT_TRUE(sizeof(TestMessagePacked) <= sizeof(TestMessage));
}

void test_TestMessage_double_roundtrip_no_drift(void)
{
    /* Pack → Unpack → Pack → Unpack: result must still match original */
    TestMessage original = TestMessage_init_zero;
    original.id = 7;
    strncpy(original.name_max_size, "drift_check", sizeof(original.name_max_size) - 1);
    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 2);

    TestMessagePacked p1 = {0}, p2 = {0};
    TestMessage m1 = TestMessage_init_zero, m2 = TestMessage_init_zero;

    TestMessagePack(&p1, &original);
    TestMessageUnpack(&m1, &p1);
    TestMessagePack(&p2, &m1);
    TestMessageUnpack(&m2, &p2);

    TEST_ASSERT_EQUAL_INT8(original.id, m2.id);
    TEST_ASSERT_EQUAL_STRING(original.name_max_size, m2.name_max_size);
    assert_Test2_equal(&original.sub_mensaje, &m2.sub_mensaje, "double_roundtrip.sub_mensaje");
}


/* ═══════════════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════════════*/

int main(void)
{
    UNITY_BEGIN();

    /* Test3 */
    RUN_TEST(test_Test3_roundtrip_basic_values);
    RUN_TEST(test_Test3_roundtrip_all_bools_true);
    RUN_TEST(test_Test3_roundtrip_all_bools_false);
    RUN_TEST(test_Test3_roundtrip_alternating_bools);
    RUN_TEST(test_Test3_roundtrip_extreme_int);
    RUN_TEST(test_Test3_roundtrip_negative_int);
    RUN_TEST(test_Test3_packed_size_smaller_than_nanopb);

    /* Test2 */
    RUN_TEST(test_Test2_roundtrip_basic);
    RUN_TEST(test_Test2_roundtrip_int8_boundary_values);
    RUN_TEST(test_Test2_roundtrip_negative_integers);
    RUN_TEST(test_Test2_roundtrip_all_bools_combinations);
    RUN_TEST(test_Test2_roundtrip_submessage_preserved);
    RUN_TEST(test_Test2_roundtrip_array_of_submessages);
    RUN_TEST(test_Test2_packed_size_smaller_than_nanopb);

    /* TestMessage */
    RUN_TEST(test_TestMessage_roundtrip_scalar_fields);
    RUN_TEST(test_TestMessage_roundtrip_string_field);
    RUN_TEST(test_TestMessage_roundtrip_string_max_length);
    RUN_TEST(test_TestMessage_roundtrip_repeated_int_array);
    RUN_TEST(test_TestMessage_roundtrip_repeated_string_array);
    RUN_TEST(test_TestMessage_roundtrip_optional_submessage_present);
    RUN_TEST(test_TestMessage_roundtrip_optional_submessage_absent);
    RUN_TEST(test_TestMessage_roundtrip_array_of_submessages);
    RUN_TEST(test_TestMessage_roundtrip_full_message);
    RUN_TEST(test_TestMessage_packed_size_smaller_than_nanopb);
    RUN_TEST(test_TestMessage_double_roundtrip_no_drift);

    UNITY_END();
}
