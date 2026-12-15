// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define load(path) LoadLibraryExA(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)
#define symbol(lib, name) ((void (*)(void))GetProcAddress(lib, name))
#define unload FreeLibrary
#else
#include <dlfcn.h>
#define load(path) dlopen(path, RTLD_NOW | RTLD_LOCAL)
#define symbol dlsym
#define unload dlclose
#endif

typedef int (*uov_verify_fn)(const unsigned char *, size_t, const unsigned char *, size_t,
                             const unsigned char *, size_t);
typedef int (*sqi_validate_fn)(const unsigned char *);
typedef int (*sqi_verify_fn)(const unsigned char *, unsigned long long, const unsigned char *,
                             unsigned long long, const unsigned char *);

static void read_vector(const char *dir, const char *file, void *data, size_t size)
{
    char path[4096];
    int length = snprintf(path, sizeof(path), "%s/%s", dir, file);
    FILE *input = length >= 0 && (size_t)length < sizeof(path) ? fopen(path, "rb") : NULL;
    if (!input) {
        fprintf(stderr, "Cannot open %s in %s\n", file, dir);
        exit(EXIT_FAILURE);
    }
    int valid = fread(data, 1, size, input) == size && fgetc(input) == EOF && !ferror(input);
    if (fclose(input) != 0 || !valid) {
        fprintf(stderr, "Expected exactly %zu bytes in %s\n", size, path);
        exit(EXIT_FAILURE);
    }
}

static void expect(const char *test, int actual, int expected)
{
    if (actual != expected) {
        fprintf(stderr, "%s returned %d, expected %d\n", test, actual, expected);
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <uov-library> <sqisign-library> <tests-directory>\n", argv[0]);
        return EXIT_FAILURE;
    }

    void *uov = load(argv[1]);
    void *sqi = load(argv[2]);
    if (!uov || !sqi) {
        fprintf(stderr, "Cannot load %s\n", !uov ? argv[1] : argv[2]);
        return EXIT_FAILURE;
    }
    uov_verify_fn verify_uov = (uov_verify_fn)symbol(uov, "uov_is_pkc_verify");
    sqi_validate_fn validate = (sqi_validate_fn)symbol(sqi, "neo_sqisign_validate");
    sqi_verify_fn verify_sqi = (sqi_verify_fn)symbol(sqi, "sqisign_p324_3_ref_sqisign_verify");
    if (!verify_uov || !validate || !verify_sqi) {
        fputs("Missing UOV or SQIsign verification export\n", stderr);
        return EXIT_FAILURE;
    }

    enum { digest_size = 32, curve_size = 82 };
    struct { unsigned char digest[digest_size], key[66576], sig[96]; } u;
    struct { unsigned char digest[digest_size], key[curve_size + 1], sig[200]; } s;
    _Static_assert(sizeof(u) == 66704 && sizeof(s) == 315, "Unexpected vector padding");
    read_vector(argv[3], "uov.bin", &u, sizeof(u));
    read_vector(argv[3], "sqisign.bin", &s, sizeof(s));

    expect("UOV signature", verify_uov(u.digest, digest_size, u.key, sizeof(u.key), u.sig, sizeof(u.sig)), 0);
    expect("UOV short key", verify_uov(u.digest, digest_size, u.key, sizeof(u.key) - 1, u.sig, sizeof(u.sig)), -2);
    u.digest[0] ^= 1;
    expect("UOV wrong digest", verify_uov(u.digest, digest_size, u.key, sizeof(u.key), u.sig, sizeof(u.sig)), -1);

    expect("SQIsign key", validate(s.key), 1);
    expect("SQIsign signature", verify_sqi(s.sig, sizeof(s.sig), s.digest, digest_size, s.key), 0);
    expect("SQIsign short signature", verify_sqi(s.sig, sizeof(s.sig) - 1, s.digest, digest_size, s.key), -1);
    s.digest[0] ^= 1;
    expect("SQIsign wrong digest", verify_sqi(s.sig, sizeof(s.sig), s.digest, digest_size, s.key), -1);
    s.key[curve_size] ^= 1;
    expect("SQIsign wrong square class", validate(s.key), 0);
    s.key[curve_size] ^= 1;
    memset(s.key, 0, curve_size);
    expect("SQIsign A = 0", validate(s.key), 0);
    // Both coefficients below are squares in the quadratic extension.
    s.key[curve_size] |= 1;
    s.key[0] = 1;
    expect("SQIsign wrong basis order", validate(s.key), 0);
    s.key[0] = 2;
    expect("SQIsign A = 2", validate(s.key), 0);

    unload(sqi);
    unload(uov);
    puts("UOV-Is-pkc and SQIsign-I passed");
    return EXIT_SUCCESS;
}
