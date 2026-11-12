/*
 * Pfadbudget (//libs/pIO-IDF:sdk_headers_smoke): bindet den Header mit dem laengsten
 * Pfad unter libs/pIO-IDF/include ein (97 Zeichen relativ zu libs/pIO-IDF). Der
 * Xtensa-gcc ist nicht longPathAware, der Rohpfad muss unter 260 Zeichen bleiben.
 */
#include "sodium/crypto_box_curve25519xchacha20poly1305.h"

int sdk_longest_header(void)
{
    return (int)crypto_box_curve25519xchacha20poly1305_SEEDBYTES;
}
