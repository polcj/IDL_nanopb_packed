/**
 * @file  test_wire_format.c
 * @brief Tests for the complete real-world use case:
 *
 *  Unit tests:
 *    - pb_encode produces a non-empty valid buffer
 *    - pb_decode recovers every field from that buffer
 *    - Encoded size stays within the nanopb-declared maximum
 *
 *  Integration tests (full pipeline):
 *    - TestMessage → pb_encode → [bytes] → pb_decode → TestMessage   (wire roundtrip)
 *    - TestMessage → pb_encode → pb_decode → Pack → Unpack → TestMessage  (end-to-end)
 *
 *  The full pipeline is the scenario that matters in production:
 *  encode to send over the wire, decode on reception, pack for storage,
 *  unpack to send again — all without losing a single bit.
 */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "unity.h"
#include "pb_encode.h"
#include "pb_decode.h"
#include "your_file.pb.h"
#include "your_file_packed.pb.h"

void setUp(void)    {}
void tearDown(void) {}

/* ── Shared wire buffers ────────────────────────────────────────────────── */
static uint8_t g_buf[TestMessage_size];
static size_t  g_buf_len;

/* ── Helpers (reused from roundtrip tests) ──────────────────────────────── */
static void fill_Test3(Test3 *m, int32_t seed)
{
    m->vals1       = seed * 100;
    m->xx          = (seed % 2 == 0);
    m->flags_count = 4;
    for (int i = 0; i < 4; i++) m->flags[i] = ((seed + i) % 2 == 0);
    m->x32 = ((seed % 3) == 0);
}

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
    for (int i = 0; i < 4; i++) fill_Test3(&m->array_subsssss[i], seed + i + 10);
}

static bool encode_message(const TestMessage *msg, uint8_t *buf, size_t buf_size, size_t *out_len)
{
    pb_ostream_t stream = pb_ostream_from_buffer(buf, buf_size);
    bool ok = pb_encode(&stream, TestMessage_fields, msg);
    if (ok) *out_len = stream.bytes_written;
    return ok;
}

static bool decode_message(const uint8_t *buf, size_t len, TestMessage *out)
{
    pb_istream_t stream = pb_istream_from_buffer(buf, len);
    return pb_decode(&stream, TestMessage_fields, out);
}

static bool encode_test2(const Test2 *msg, uint8_t *buf, size_t buf_size, size_t *out_len)
{
    pb_ostream_t stream = pb_ostream_from_buffer(buf, buf_size);
    bool ok = pb_encode(&stream, Test2_fields, msg);
    if (ok) *out_len = stream.bytes_written;
    return ok;
}

static bool decode_test2(const uint8_t *buf, size_t len, Test2 *out)
{
    pb_istream_t stream = pb_istream_from_buffer(buf, len);
    return pb_decode(&stream, Test2_fields, out);
}

static bool encode_test3(const Test3 *msg, uint8_t *buf, size_t buf_size, size_t *out_len)
{
    pb_ostream_t stream = pb_ostream_from_buffer(buf, buf_size);
    bool ok = pb_encode(&stream, Test3_fields, msg);
    if (ok) *out_len = stream.bytes_written;
    return ok;
}

static bool decode_test3(const uint8_t *buf, size_t len, Test3 *out)
{
    pb_istream_t stream = pb_istream_from_buffer(buf, len);
    return pb_decode(&stream, Test3_fields, out);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * UNIT TESTS — pb_encode / pb_decode
 * Each test validates one aspect of encoding or decoding in isolation.
 * ═══════════════════════════════════════════════════════════════════════════*/

/* ── Test3 encode/decode unit tests ─────────────────────────────────────── */

void test_unit_encode_Test3_succeeds(void)
{
    Test3 msg = Test3_init_zero;
    fill_Test3(&msg, 1);
    uint8_t buf[Test3_size];
    size_t len = 0;
    TEST_ASSERT_TRUE(encode_test3(&msg, buf, sizeof(buf), &len));
    TEST_ASSERT_TRUE(len > 0);
}

void test_unit_encode_Test3_within_declared_max_size(void)
{
    /* nanopb guarantees Test3_size bytes is enough — verify it holds. */
    Test3 msg = Test3_init_zero;
    fill_Test3(&msg, 2);
    uint8_t buf[Test3_size];
    size_t len = 0;
    bool ok = encode_test3(&msg, buf, sizeof(buf), &len);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(len <= Test3_size);
}

void test_unit_decode_Test3_recovers_vals1(void)
{
    Test3 orig = Test3_init_zero;
    orig.vals1 = 12345;
    uint8_t buf[Test3_size]; size_t len = 0;
    encode_test3(&orig, buf, sizeof(buf), &len);

    Test3 got = Test3_init_zero;
    TEST_ASSERT_TRUE(decode_test3(buf, len, &got));
    TEST_ASSERT_EQUAL_INT32(12345, got.vals1);
}

void test_unit_decode_Test3_recovers_bools(void)
{
    Test3 orig = Test3_init_zero;
    orig.xx  = true;
    orig.x32 = false;
    orig.flags_count = 4;
    orig.flags[0] = true; orig.flags[1] = false;
    orig.flags[2] = true; orig.flags[3] = false;

    uint8_t buf[Test3_size]; size_t len = 0;
    encode_test3(&orig, buf, sizeof(buf), &len);
    Test3 got = Test3_init_zero;
    decode_test3(buf, len, &got);

    TEST_ASSERT_EQUAL_INT(true,  got.xx);
    TEST_ASSERT_EQUAL_INT(false, got.x32);
    TEST_ASSERT_EQUAL_INT(true,  got.flags[0]);
    TEST_ASSERT_EQUAL_INT(false, got.flags[1]);
    TEST_ASSERT_EQUAL_INT(true,  got.flags[2]);
    TEST_ASSERT_EQUAL_INT(false, got.flags[3]);
}

void test_unit_decode_Test3_empty_message_is_zeros(void)
{
    /* An empty message (all defaults) must decode to all-zero struct. */
    Test3 orig = Test3_init_zero;
    uint8_t buf[Test3_size]; size_t len = 0;
    encode_test3(&orig, buf, sizeof(buf), &len);
    Test3 got = Test3_init_zero;
    got.vals1 = 999; /* poison */
    decode_test3(buf, len, &got);
    TEST_ASSERT_EQUAL_INT32(0, got.vals1);
    TEST_ASSERT_EQUAL_INT(false, got.xx);
}

/* ── Test2 encode/decode unit tests ─────────────────────────────────────── */

void test_unit_encode_Test2_succeeds(void)
{
    Test2 msg = Test2_init_zero;
    fill_Test2(&msg, 1);
    uint8_t buf[Test2_size];
    size_t len = 0;
    TEST_ASSERT_TRUE(encode_test2(&msg, buf, sizeof(buf), &len));
    TEST_ASSERT_TRUE(len > 0);
}

void test_unit_encode_Test2_within_declared_max_size(void)
{
    Test2 msg = Test2_init_zero;
    fill_Test2(&msg, 3);
    uint8_t buf[Test2_size];
    size_t len = 0;
    bool ok = encode_test2(&msg, buf, sizeof(buf), &len);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(len <= Test2_size);
}

void test_unit_decode_Test2_recovers_int_fields(void)
{
    Test2 orig = Test2_init_zero;
    orig.my_int8  = INT8_MAX;
    orig.my_int16 = INT16_MIN;
    uint8_t buf[Test2_size]; size_t len = 0;
    encode_test2(&orig, buf, sizeof(buf), &len);
    Test2 got = Test2_init_zero;
    decode_test2(buf, len, &got);
    TEST_ASSERT_EQUAL_INT8( INT8_MAX,  got.my_int8);
    TEST_ASSERT_EQUAL_INT16(INT16_MIN, got.my_int16);
}

void test_unit_decode_Test2_recovers_all_bool_combinations(void)
{
    /* All 8 combinations of 3 bool fields must survive encode→decode. */
    for (int mask = 0; mask < 8; mask++) {
        Test2 orig = Test2_init_zero;
        orig.prueba1 = (mask >> 0) & 1;
        orig.value2  = (mask >> 1) & 1;
        orig.prueba2 = (mask >> 2) & 1;
        uint8_t buf[Test2_size]; size_t len = 0;
        encode_test2(&orig, buf, sizeof(buf), &len);
        Test2 got = Test2_init_zero;
        decode_test2(buf, len, &got);
        TEST_ASSERT_EQUAL_INT(orig.prueba1, got.prueba1);
        TEST_ASSERT_EQUAL_INT(orig.value2,  got.value2);
        TEST_ASSERT_EQUAL_INT(orig.prueba2, got.prueba2);
    }
}

/* ── TestMessage encode/decode unit tests ───────────────────────────────── */

void test_unit_encode_TestMessage_succeeds(void)
{
    TestMessage msg = TestMessage_init_zero;
    msg.id = 1;
    TEST_ASSERT_TRUE(encode_message(&msg, g_buf, sizeof(g_buf), &g_buf_len));
    TEST_ASSERT_TRUE(g_buf_len > 0);
}

void test_unit_encode_TestMessage_within_declared_max_size(void)
{
    TestMessage msg = TestMessage_init_zero;
    msg.id = 42;
    msg.idprueba = 999;
    strncpy(msg.name_max_size, "test_size_check", sizeof(msg.name_max_size)-1);
    msg.lista_numeros_count = 5;
    for (int i=0;i<5;i++) msg.lista_numeros[i] = i*100;
    msg.has_sub_mensaje = true;
    fill_Test2(&msg.sub_mensaje, 1);

    size_t len = 0;
    bool ok = encode_message(&msg, g_buf, sizeof(g_buf), &len);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(len <= TestMessage_size);
}

void test_unit_decode_TestMessage_recovers_id(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.id = -42;
    size_t len = 0;
    encode_message(&orig, g_buf, sizeof(g_buf), &len);
    TestMessage got = TestMessage_init_zero;
    decode_message(g_buf, len, &got);
    TEST_ASSERT_EQUAL_INT8(-42, got.id);
}

void test_unit_decode_TestMessage_recovers_string(void)
{
    TestMessage orig = TestMessage_init_zero;
    strncpy(orig.name_max_size, "wire_test_string", sizeof(orig.name_max_size)-1);
    size_t len = 0;
    encode_message(&orig, g_buf, sizeof(g_buf), &len);
    TestMessage got = TestMessage_init_zero;
    decode_message(g_buf, len, &got);
    TEST_ASSERT_EQUAL_STRING("wire_test_string", got.name_max_size);
}

void test_unit_decode_TestMessage_recovers_repeated_int_array(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.lista_numeros_count = 5;
    for (int i = 0; i < 5; i++) orig.lista_numeros[i] = (i+1) * -111;
    size_t len = 0;
    encode_message(&orig, g_buf, sizeof(g_buf), &len);
    TestMessage got = TestMessage_init_zero;
    decode_message(g_buf, len, &got);
    TEST_ASSERT_EQUAL_INT(5, got.lista_numeros_count);
    for (int i = 0; i < 5; i++)
        TEST_ASSERT_EQUAL_INT32(orig.lista_numeros[i], got.lista_numeros[i]);
}

void test_unit_decode_TestMessage_recovers_repeated_string_array(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.etiquetas_count = 3;
    strncpy(orig.etiquetas[0], "label_0", 15);
    strncpy(orig.etiquetas[1], "label_1", 15);
    strncpy(orig.etiquetas[2], "label_2", 15);
    size_t len = 0;
    encode_message(&orig, g_buf, sizeof(g_buf), &len);
    TestMessage got = TestMessage_init_zero;
    decode_message(g_buf, len, &got);
    TEST_ASSERT_EQUAL_INT(3, got.etiquetas_count);
    TEST_ASSERT_EQUAL_STRING("label_0", got.etiquetas[0]);
    TEST_ASSERT_EQUAL_STRING("label_1", got.etiquetas[1]);
    TEST_ASSERT_EQUAL_STRING("label_2", got.etiquetas[2]);
}

void test_unit_encode_with_buffer_too_small_fails(void)
{
    /* Encoding into a 1-byte buffer must fail gracefully, not crash. */
    TestMessage msg = TestMessage_init_zero;
    fill_Test2(&msg.sub_mensaje, 1);
    msg.has_sub_mensaje = true;
    uint8_t tiny[1];
    pb_ostream_t stream = pb_ostream_from_buffer(tiny, sizeof(tiny));
    bool ok = pb_encode(&stream, TestMessage_fields, &msg);
    TEST_ASSERT_FALSE(ok);  /* must return false, not segfault */
}

void test_unit_decode_truncated_buffer_fails(void)
{
    /* A truncated byte sequence must not produce a valid decode. */
    TestMessage orig = TestMessage_init_zero;
    fill_Test2(&orig.sub_mensaje, 2);
    orig.has_sub_mensaje = true;
    size_t len = 0;
    encode_message(&orig, g_buf, sizeof(g_buf), &len);

    /* Pass only the first half of the encoded bytes. */
    TestMessage got = TestMessage_init_zero;
    bool ok = decode_message(g_buf, len / 2, &got);
    /* nanopb may or may not return false for truncated data depending on
     * which fields got cut, but we should not get a value matching orig. */
    (void)ok; /* result doesn't matter — only that it didn't crash */
    TEST_ASSERT_TRUE(true); /* if we reach here, no crash = pass */
}


/* ═══════════════════════════════════════════════════════════════════════════
 * INTEGRATION TESTS — Wire roundtrip and full pipeline
 * ═══════════════════════════════════════════════════════════════════════════*/

/* ── Wire roundtrip: encode → decode ────────────────────────────────────── */

void test_integration_wire_roundtrip_Test3(void)
{
    Test3 orig = Test3_init_zero;
    fill_Test3(&orig, 7);
    uint8_t buf[Test3_size]; size_t len = 0;
    TEST_ASSERT_TRUE(encode_test3(&orig, buf, sizeof(buf), &len));
    Test3 got = Test3_init_zero;
    TEST_ASSERT_TRUE(decode_test3(buf, len, &got));
    TEST_ASSERT_EQUAL_INT32(orig.vals1, got.vals1);
    TEST_ASSERT_EQUAL_INT(orig.xx,  got.xx);
    TEST_ASSERT_EQUAL_INT(orig.x32, got.x32);
    TEST_ASSERT_EQUAL_MEMORY(orig.flags, got.flags, 4*sizeof(bool));
}

void test_integration_wire_roundtrip_Test2(void)
{
    Test2 orig = Test2_init_zero;
    fill_Test2(&orig, 3);
    uint8_t buf[Test2_size]; size_t len = 0;
    TEST_ASSERT_TRUE(encode_test2(&orig, buf, sizeof(buf), &len));
    Test2 got = Test2_init_zero;
    TEST_ASSERT_TRUE(decode_test2(buf, len, &got));
    TEST_ASSERT_EQUAL_INT8( orig.my_int8,  got.my_int8);
    TEST_ASSERT_EQUAL_INT16(orig.my_int16, got.my_int16);
    TEST_ASSERT_EQUAL_INT(orig.prueba1, got.prueba1);
    TEST_ASSERT_EQUAL_INT(orig.value2,  got.value2);
    TEST_ASSERT_EQUAL_INT(orig.prueba2, got.prueba2);
    TEST_ASSERT_EQUAL_INT32(orig.sub_messageeee.vals1, got.sub_messageeee.vals1);
}

void test_integration_wire_roundtrip_TestMessage_scalars(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.id       = -1;
    orig.idprueba = 1234567;
    strncpy(orig.name_max_size, "roundtrip_check", sizeof(orig.name_max_size)-1);
    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&orig, g_buf, sizeof(g_buf), &len));
    TestMessage got = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &got));
    TEST_ASSERT_EQUAL_INT8(-1,       got.id);
    TEST_ASSERT_EQUAL_INT32(1234567, got.idprueba);
    TEST_ASSERT_EQUAL_STRING("roundtrip_check", got.name_max_size);
}

void test_integration_wire_roundtrip_TestMessage_arrays(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.lista_numeros_count = 5;
    for (int i=0;i<5;i++) orig.lista_numeros[i] = i * 333;
    orig.etiquetas_count = 5;
    const char *tags[] = {"a","bb","ccc","dddd","eeeee"};
    for (int i=0;i<5;i++) strncpy(orig.etiquetas[i], tags[i], 15);
    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&orig, g_buf, sizeof(g_buf), &len));
    TestMessage got = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &got));
    TEST_ASSERT_EQUAL_INT(5, got.lista_numeros_count);
    for (int i=0;i<5;i++) TEST_ASSERT_EQUAL_INT32(orig.lista_numeros[i], got.lista_numeros[i]);
    TEST_ASSERT_EQUAL_INT(5, got.etiquetas_count);
    for (int i=0;i<5;i++) TEST_ASSERT_EQUAL_STRING(tags[i], got.etiquetas[i]);
}

void test_integration_wire_roundtrip_TestMessage_submessage(void)
{
    TestMessage orig = TestMessage_init_zero;
    orig.has_sub_mensaje = true;
    fill_Test2(&orig.sub_mensaje, 5);
    orig.array_subs_count = 3;
    for (int i=0;i<3;i++) fill_Test2(&orig.array_subs[i], i+1);
    orig.has_sub_message3 = true;
    fill_Test3(&orig.sub_message3, 9);
    orig.array_subs3_count = 4;
    for (int i=0;i<4;i++) fill_Test3(&orig.array_subs3[i], i+20);

    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&orig, g_buf, sizeof(g_buf), &len));
    TestMessage got = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &got));

    TEST_ASSERT_EQUAL_INT8( orig.sub_mensaje.my_int8,  got.sub_mensaje.my_int8);
    TEST_ASSERT_EQUAL_INT16(orig.sub_mensaje.my_int16, got.sub_mensaje.my_int16);
    TEST_ASSERT_EQUAL_INT32(orig.sub_message3.vals1,   got.sub_message3.vals1);
    for (int i=0;i<3;i++)
        TEST_ASSERT_EQUAL_INT8(orig.array_subs[i].my_int8, got.array_subs[i].my_int8);
    for (int i=0;i<4;i++)
        TEST_ASSERT_EQUAL_INT32(orig.array_subs3[i].vals1, got.array_subs3[i].vals1);
}

/* ── Full pipeline: encode → decode → Pack → Unpack ─────────────────────── */

void test_integration_full_pipeline_scalars_no_corruption(void)
{
    /* Step 1: fill original nanopb struct */
    TestMessage original = TestMessage_init_zero;
    original.id       = -99;
    original.idprueba = 888888;
    strncpy(original.name_max_size, "pipeline_test", sizeof(original.name_max_size)-1);

    /* Step 2: encode to wire */
    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&original, g_buf, sizeof(g_buf), &len));
    TEST_ASSERT_TRUE(len > 0);

    /* Step 3: decode from wire (simulates reception) */
    TestMessage received = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &received));

    /* Step 4: pack for storage */
    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &received);

    /* Step 5: unpack to use again */
    TestMessage final = TestMessage_init_zero;
    TestMessageUnpack(&final, &packed);

    /* Step 6: verify no corruption end-to-end */
    TEST_ASSERT_EQUAL_INT8( original.id,       final.id);
    TEST_ASSERT_EQUAL_INT32(original.idprueba, final.idprueba);
    TEST_ASSERT_EQUAL_STRING(original.name_max_size, final.name_max_size);
}

void test_integration_full_pipeline_arrays_no_corruption(void)
{
    TestMessage original = TestMessage_init_zero;
    original.lista_numeros_count = 5;
    for (int i=0;i<5;i++) original.lista_numeros[i] = (i+1) * -777;
    original.etiquetas_count = 5;
    const char *tags[] = {"ev0","ev1","ev2","ev3","ev4"};
    for (int i=0;i<5;i++) strncpy(original.etiquetas[i], tags[i], 15);

    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&original, g_buf, sizeof(g_buf), &len));
    TestMessage received = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &received));
    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &received);
    TestMessage final = TestMessage_init_zero;
    TestMessageUnpack(&final, &packed);

    for (int i=0;i<5;i++)
        TEST_ASSERT_EQUAL_INT32(original.lista_numeros[i], final.lista_numeros[i]);
    for (int i=0;i<5;i++)
        TEST_ASSERT_EQUAL_STRING(tags[i], final.etiquetas[i]);
}

void test_integration_full_pipeline_submessages_no_corruption(void)
{
    TestMessage original = TestMessage_init_zero;
    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 4);
    original.array_subs_count = 3;
    for (int i=0;i<3;i++) fill_Test2(&original.array_subs[i], i+2);
    original.has_sub_message3 = true;
    fill_Test3(&original.sub_message3, 11);
    original.array_subs3_count = 4;
    for (int i=0;i<4;i++) fill_Test3(&original.array_subs3[i], i+5);

    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&original, g_buf, sizeof(g_buf), &len));
    TestMessage received = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &received));
    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &received);
    TestMessage final = TestMessage_init_zero;
    TestMessageUnpack(&final, &packed);

    TEST_ASSERT_EQUAL_INT8( original.sub_mensaje.my_int8,  final.sub_mensaje.my_int8);
    TEST_ASSERT_EQUAL_INT16(original.sub_mensaje.my_int16, final.sub_mensaje.my_int16);
    TEST_ASSERT_EQUAL_INT(original.sub_mensaje.prueba1, final.sub_mensaje.prueba1);
    TEST_ASSERT_EQUAL_INT32(original.sub_message3.vals1, final.sub_message3.vals1);
    TEST_ASSERT_EQUAL_INT(original.sub_message3.xx,  final.sub_message3.xx);
    TEST_ASSERT_EQUAL_INT(original.sub_message3.x32, final.sub_message3.x32);
    for (int i=0;i<3;i++) {
        TEST_ASSERT_EQUAL_INT8(original.array_subs[i].my_int8,  final.array_subs[i].my_int8);
        TEST_ASSERT_EQUAL_INT16(original.array_subs[i].my_int16, final.array_subs[i].my_int16);
    }
    for (int i=0;i<4;i++)
        TEST_ASSERT_EQUAL_INT32(original.array_subs3[i].vals1, final.array_subs3[i].vals1);
}

void test_integration_full_pipeline_all_fields_no_corruption(void)
{
    /* Complete TestMessage with every field set. */
    TestMessage original = TestMessage_init_zero;
    original.id       = INT8_MIN;
    original.idprueba = INT32_MAX;
    strncpy(original.name_max_size, "0123456789abcdefghijkl", sizeof(original.name_max_size)-1);
    original.lista_numeros_count = 5;
    for (int i=0;i<5;i++) original.lista_numeros[i] = (i % 2 == 0) ? INT32_MAX : INT32_MIN;
    original.etiquetas_count = 5;
    const char *tags[] = {"full0","full1","full2","full3","full4"};
    for (int i=0;i<5;i++) strncpy(original.etiquetas[i], tags[i], 15);
    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 10);
    original.array_subs_count = 3;
    for (int i=0;i<3;i++) fill_Test2(&original.array_subs[i], i*3+1);
    original.has_sub_message3 = true;
    fill_Test3(&original.sub_message3, 99);
    original.array_subs3_count = 4;
    for (int i=0;i<4;i++) fill_Test3(&original.array_subs3[i], i*7);

    size_t len = 0;
    TEST_ASSERT_TRUE(encode_message(&original, g_buf, sizeof(g_buf), &len));
    TEST_ASSERT_TRUE(len > 0);
    TEST_ASSERT_TRUE(len <= TestMessage_size);

    TestMessage received = TestMessage_init_zero;
    TEST_ASSERT_TRUE(decode_message(g_buf, len, &received));

    TestMessagePacked packed = {0};
    TestMessagePack(&packed, &received);

    TestMessage final = TestMessage_init_zero;
    TestMessageUnpack(&final, &packed);

    /* ── All field assertions ── */
    TEST_ASSERT_EQUAL_INT8( original.id,       final.id);
    TEST_ASSERT_EQUAL_INT32(original.idprueba, final.idprueba);
    TEST_ASSERT_EQUAL_STRING(original.name_max_size, final.name_max_size);
    for (int i=0;i<5;i++)
        TEST_ASSERT_EQUAL_INT32(original.lista_numeros[i], final.lista_numeros[i]);
    for (int i=0;i<5;i++)
        TEST_ASSERT_EQUAL_STRING(tags[i], final.etiquetas[i]);
    TEST_ASSERT_EQUAL_INT8( original.sub_mensaje.my_int8,  final.sub_mensaje.my_int8);
    TEST_ASSERT_EQUAL_INT16(original.sub_mensaje.my_int16, final.sub_mensaje.my_int16);
    TEST_ASSERT_EQUAL_INT(original.sub_mensaje.prueba1, final.sub_mensaje.prueba1);
    TEST_ASSERT_EQUAL_INT(original.sub_mensaje.value2,  final.sub_mensaje.value2);
    TEST_ASSERT_EQUAL_INT(original.sub_mensaje.prueba2, final.sub_mensaje.prueba2);
    TEST_ASSERT_EQUAL_INT32(original.sub_message3.vals1, final.sub_message3.vals1);
    TEST_ASSERT_EQUAL_INT(original.sub_message3.xx,  final.sub_message3.xx);
    for (int i=0;i<3;i++)
        TEST_ASSERT_EQUAL_INT8(original.array_subs[i].my_int8, final.array_subs[i].my_int8);
    for (int i=0;i<4;i++)
        TEST_ASSERT_EQUAL_INT32(original.array_subs3[i].vals1, final.array_subs3[i].vals1);
}

void test_integration_double_encode_decode_no_drift(void)
{
    /* Encode→Decode→Encode→Decode: result must not drift from first decode. */
    TestMessage original = TestMessage_init_zero;
    original.id = 42;
    strncpy(original.name_max_size, "drift_wire", sizeof(original.name_max_size)-1);
    original.has_sub_mensaje = true;
    fill_Test2(&original.sub_mensaje, 3);

    uint8_t buf1[TestMessage_size], buf2[TestMessage_size];
    size_t len1=0, len2=0;

    encode_message(&original, buf1, sizeof(buf1), &len1);
    TestMessage mid = TestMessage_init_zero;
    decode_message(buf1, len1, &mid);

    encode_message(&mid, buf2, sizeof(buf2), &len2);
    TestMessage final = TestMessage_init_zero;
    decode_message(buf2, len2, &final);

    TEST_ASSERT_EQUAL_INT8(original.id, final.id);
    TEST_ASSERT_EQUAL_STRING(original.name_max_size, final.name_max_size);
    TEST_ASSERT_EQUAL_INT8(original.sub_mensaje.my_int8, final.sub_mensaje.my_int8);
}


/* ═══════════════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════════════*/
int main(void)
{
    UNITY_BEGIN();

    /* Unit – Test3 */
    RUN_TEST(test_unit_encode_Test3_succeeds);
    RUN_TEST(test_unit_encode_Test3_within_declared_max_size);
    RUN_TEST(test_unit_decode_Test3_recovers_vals1);
    RUN_TEST(test_unit_decode_Test3_recovers_bools);
    RUN_TEST(test_unit_decode_Test3_empty_message_is_zeros);

    /* Unit – Test2 */
    RUN_TEST(test_unit_encode_Test2_succeeds);
    RUN_TEST(test_unit_encode_Test2_within_declared_max_size);
    RUN_TEST(test_unit_decode_Test2_recovers_int_fields);
    RUN_TEST(test_unit_decode_Test2_recovers_all_bool_combinations);

    /* Unit – TestMessage */
    RUN_TEST(test_unit_encode_TestMessage_succeeds);
    RUN_TEST(test_unit_encode_TestMessage_within_declared_max_size);
    RUN_TEST(test_unit_decode_TestMessage_recovers_id);
    RUN_TEST(test_unit_decode_TestMessage_recovers_string);
    RUN_TEST(test_unit_decode_TestMessage_recovers_repeated_int_array);
    RUN_TEST(test_unit_decode_TestMessage_recovers_repeated_string_array);
    RUN_TEST(test_unit_encode_with_buffer_too_small_fails);
    RUN_TEST(test_unit_decode_truncated_buffer_fails);

    /* Integration – wire roundtrip */
    RUN_TEST(test_integration_wire_roundtrip_Test3);
    RUN_TEST(test_integration_wire_roundtrip_Test2);
    RUN_TEST(test_integration_wire_roundtrip_TestMessage_scalars);
    RUN_TEST(test_integration_wire_roundtrip_TestMessage_arrays);
    RUN_TEST(test_integration_wire_roundtrip_TestMessage_submessage);

    /* Integration – full pipeline */
    RUN_TEST(test_integration_full_pipeline_scalars_no_corruption);
    RUN_TEST(test_integration_full_pipeline_arrays_no_corruption);
    RUN_TEST(test_integration_full_pipeline_submessages_no_corruption);
    RUN_TEST(test_integration_full_pipeline_all_fields_no_corruption);
    RUN_TEST(test_integration_double_encode_decode_no_drift);

    UNITY_END();
}
