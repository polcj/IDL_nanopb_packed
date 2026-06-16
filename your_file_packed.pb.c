#include "your_file_packed.pb.h"
#include <string.h> 

#define LISTA_NUMEROS_MAX_COUNT 5
#define ETIQUETAS_MAX_COUNT 5
#define ARRAY_SUBS_MAX_COUNT 3
#define ARRAY_SUBS3_MAX_COUNT 4
#define ARRAY_SUBSSSSS_MAX_COUNT 4
#define FLAGS_MAX_COUNT 4

void TestMessagePack(TestMessagePacked * dest, TestMessage const * src)
{
    memset(dest, 0, sizeof(TestMessagePacked));
    dest->id = src->id;
    memcpy(dest->name_max_size, src->name_max_size, sizeof(dest->name_max_size));
    memcpy(dest->lista_numeros, src->lista_numeros, src->lista_numeros_count * sizeof(src->lista_numeros[0]));
    memcpy(dest->etiquetas, src->etiquetas, src->etiquetas_count * sizeof(src->etiquetas[0]));
    if(src->has_sub_mensaje) {
        Test2Pack(&dest->sub_mensaje, &src->sub_mensaje);
    }
    for(pb_size_t i = 0; i < src->array_subs_count; i++) {
        Test2Pack(&dest->array_subs[i], &src->array_subs[i]);
    }
    if(src->has_sub_message3) {
        Test3Pack(&dest->sub_message3, &src->sub_message3);
    }
    for(pb_size_t i = 0; i < src->array_subs3_count; i++) {
        Test3Pack(&dest->array_subs3[i], &src->array_subs3[i]);
    }
    dest->idprueba = src->idprueba;
}

void TestMessageUnpack(TestMessage * dest, TestMessagePacked const * src)
{
    memset(dest, 0, sizeof(TestMessage));
    dest->id = src->id;
    memcpy(dest->name_max_size, src->name_max_size, sizeof(dest->name_max_size));
    dest->lista_numeros_count = LISTA_NUMEROS_MAX_COUNT;
    memcpy(dest->lista_numeros, src->lista_numeros, sizeof(dest->lista_numeros));
    dest->etiquetas_count = ETIQUETAS_MAX_COUNT;
    memcpy(dest->etiquetas, src->etiquetas, sizeof(dest->etiquetas));
    Test2Unpack(&dest->sub_mensaje, &src->sub_mensaje);
    dest->has_sub_mensaje = true;
    dest->array_subs_count = ARRAY_SUBS_MAX_COUNT;
    for(pb_size_t i = 0; i < ARRAY_SUBS_MAX_COUNT; i++) {
        Test2Unpack(&dest->array_subs[i], &src->array_subs[i]);
    }
    Test3Unpack(&dest->sub_message3, &src->sub_message3);
    dest->has_sub_message3 = true;
    dest->array_subs3_count = ARRAY_SUBS3_MAX_COUNT;
    for(pb_size_t i = 0; i < ARRAY_SUBS3_MAX_COUNT; i++) {
        Test3Unpack(&dest->array_subs3[i], &src->array_subs3[i]);
    }
    dest->idprueba = src->idprueba;
}

void Test2Pack(Test2Packed * dest, Test2 const * src)
{
    memset(dest, 0, sizeof(Test2Packed));
    dest->my_int8 = src->my_int8;
    dest->my_int16 = src->my_int16;
    dest->prueba1 = src->prueba1;
    dest->value2 = src->value2;
    dest->prueba2 = src->prueba2;
    if(src->has_sub_messageeee) {
        Test3Pack(&dest->sub_messageeee, &src->sub_messageeee);
    }
    for(pb_size_t i = 0; i < src->array_subsssss_count; i++) {
        Test3Pack(&dest->array_subsssss[i], &src->array_subsssss[i]);
    }
}

void Test2Unpack(Test2 * dest, Test2Packed const * src)
{
    memset(dest, 0, sizeof(Test2));
    dest->my_int8 = src->my_int8;
    dest->my_int16 = src->my_int16;
    dest->prueba1 = src->prueba1;
    dest->value2 = src->value2;
    dest->prueba2 = src->prueba2;
    Test3Unpack(&dest->sub_messageeee, &src->sub_messageeee);
    dest->has_sub_messageeee = true;
    dest->array_subsssss_count = ARRAY_SUBSSSSS_MAX_COUNT;
    for(pb_size_t i = 0; i < ARRAY_SUBSSSSS_MAX_COUNT; i++) {
        Test3Unpack(&dest->array_subsssss[i], &src->array_subsssss[i]);
    }
}

void Test3Pack(Test3Packed * dest, Test3 const * src)
{
    memset(dest, 0, sizeof(Test3Packed));
    dest->vals1 = src->vals1;
    dest->xx = src->xx;
    memcpy(dest->flags, src->flags, src->flags_count * sizeof(src->flags[0]));
    dest->x32 = src->x32;
}

void Test3Unpack(Test3 * dest, Test3Packed const * src)
{
    memset(dest, 0, sizeof(Test3));
    dest->vals1 = src->vals1;
    dest->xx = src->xx;
    dest->flags_count = FLAGS_MAX_COUNT;
    memcpy(dest->flags, src->flags, sizeof(dest->flags));
    dest->x32 = src->x32;
}

