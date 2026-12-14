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
