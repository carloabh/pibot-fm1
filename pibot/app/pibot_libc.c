/* (πbot, hito 5) Lo poco de la biblioteca de C que usa πbot y que el firmware de Skiff no trae: su libc.c tiene
 * memset, memcpy y memcmp. En el simulador vienen del sistema (tests/hostsim.c incluye <string.h>); en el aparato,
 * de aquí. Se incluye en firmware/src/felucca.c antes que el resto de πbot. size_t y offsetof son del compilador
 * (<stddef.h>, que existe también sin biblioteca). Sin static: el compilador puede llamarlas por su nombre. */
#include <stddef.h>

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}

char *strcpy(char *d, const char *s)
{
    char *p = d;
    while ((*p++ = *s++) != 0)
        ;
    return d;
}

char *strcat(char *d, const char *s)
{
    strcpy(d + strlen(d), s);
    return d;
}

char *strncpy(char *d, const char *s, size_t n)      /* como la de C: rellena con ceros hasta n */
{
    size_t i = 0;
    for (; i < n && s[i]; i++)
        d[i] = s[i];
    for (; i < n; i++)
        d[i] = 0;
    return d;
}

char *strncat(char *d, const char *s, size_t n)      /* como la de C: hasta n letras y siempre el cero final */
{
    char *p = d + strlen(d);
    while (n-- && *s)
        *p++ = *s++;
    *p = 0;
    return d;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        if (*a != *b)
            return (unsigned char)*a - (unsigned char)*b;
        if (!*a)
            return 0;
    }
    return 0;
}

void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    if (p < q)
        while (n--)
            *p++ = *q++;
    else if (p > q)
        while (n--)
            p[n] = q[n];
    return d;
}

/* La división de 64 bits (a / b de uint64_t): el compilador la pide como __udivdi3 y la biblioteca de Skiff no la
 * trae (πbot la usa en el LFO, pibot_app.c, y en la rueda del loop). Resta y desplaza, bit a bit: sin '/' de 64 bits
 * aquí, que se llamaría a sí misma. weak: si la biblioteca del compilador trae la suya, no chocan. */
typedef unsigned long long pb_u64;
typedef long long pb_s64;

static pb_u64 pb_udivmod64(pb_u64 n, pb_u64 d, pb_u64 *rem)
{
    pb_u64 q = 0, r = 0;
    int i;
    if (d == 0) {                                   /* como el hardware de 32 bits: sin trampa */
        *rem = n;
        return ~(pb_u64)0;
    }
    if ((n >> 32) == 0 && (d >> 32) == 0) {         /* lo común: cabe en 32 bits */
        unsigned int a = (unsigned int)n, b = (unsigned int)d;
        *rem = a % b;
        return a / b;
    }
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) {
            r -= d;
            q |= (pb_u64)1 << i;
        }
    }
    *rem = r;
    return q;
}

__attribute__((weak)) pb_u64 __udivdi3(pb_u64 n, pb_u64 d)
{
    pb_u64 r;
    return pb_udivmod64(n, d, &r);
}

__attribute__((weak)) pb_u64 __umoddi3(pb_u64 n, pb_u64 d)
{
    pb_u64 r;
    pb_udivmod64(n, d, &r);
    return r;
}

__attribute__((weak)) pb_s64 __divdi3(pb_s64 n, pb_s64 d)
{
    pb_u64 r, q = pb_udivmod64(n < 0 ? 0u - (pb_u64)n : (pb_u64)n, d < 0 ? 0u - (pb_u64)d : (pb_u64)d, &r);
    return (n < 0) != (d < 0) ? (pb_s64)(0u - q) : (pb_s64)q;
}

__attribute__((weak)) pb_s64 __moddi3(pb_s64 n, pb_s64 d)
{
    pb_u64 r;
    pb_udivmod64(n < 0 ? 0u - (pb_u64)n : (pb_u64)n, d < 0 ? 0u - (pb_u64)d : (pb_u64)d, &r);
    return n < 0 ? (pb_s64)(0u - r) : (pb_s64)r;
}
