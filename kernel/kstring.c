#include "kstring.h"
#include "heap.h"

u32 kstrlen(const char *s) {
    u32 n = 0;
    if (s == NULL) {
        return 0;
    }
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

int kstrcmp(const char *a, const char *b) {
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return (int)(u8)*a - (int)(u8)*b;
}

int kstrncmp(const char *a, const char *b, u32 n) {
    u32 i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return (int)(u8)a[i] - (int)(u8)b[i];
        }
        if (a[i] == '\0') {
            return 0;
        }
    }
    return 0;
}

char *kstrcpy(char *dst, const char *src) {
    char *out = dst;
    while ((*dst++ = *src++) != '\0') {
    }
    return out;
}

char *kstrncpy(char *dst, const char *src, u32 n) {
    u32 i = 0;
    while (i < n && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    while (i < n) {
        dst[i] = '\0';
        i++;
    }
    return dst;
}

char *kstrcat(char *dst, const char *src) {
    char *out = dst;
    while (*dst != '\0') {
        dst++;
    }
    while ((*dst++ = *src++) != '\0') {
    }
    return out;
}

void *kmemcpy(void *dst, const void *src, u32 n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    u32 i;
    for (i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

void *kmemset(void *dst, int value, u32 n) {
    u8 *d = (u8 *)dst;
    u32 i;
    for (i = 0; i < n; i++) {
        d[i] = (u8)value;
    }
    return dst;
}

void *kmemmove(void *dst, const void *src, u32 n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    if (d < s) {
        u32 i;
        for (i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if (d > s) {
        u32 i = n;
        while (i > 0) {
            i--;
            d[i] = s[i];
        }
    }
    return dst;
}

char *kstrchr(const char *s, int c) {
    while (*s != '\0') {
        if (*s == (char)c) {
            return (char *)s;
        }
        s++;
    }
    if (c == '\0') {
        return (char *)s;
    }
    return NULL;
}

char *kstrdup(const char *s) {
    u32 len;
    char *copy;
    if (s == NULL) {
        return NULL;
    }
    len = kstrlen(s);
    copy = (char *)kmalloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }
    kmemcpy(copy, s, len + 1);
    return copy;
}

int katoi(const char *s) {
    int sign = 1;
    int value = 0;
    int digits = 0;

    while (*s == ' ' || *s == '\t') {
        s++;
    }
    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s - '0');
        s++;
        digits++;
    }
    return digits == 0 ? 0 : value * sign;
}

void ktrim(char *s) {
    u32 len;
    u32 start = 0;
    u32 i;

    if (s == NULL) {
        return;
    }
    len = kstrlen(s);
    while (start < len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
        start++;
    }
    if (start > 0) {
        for (i = 0; i + start <= len; i++) {
            s[i] = s[i + start];
        }
    }
    len = kstrlen(s);
    while (len > 0) {
        char c = s[len - 1];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            s[len - 1] = '\0';
            len--;
        } else {
            break;
        }
    }
}

int kstarts_with(const char *s, const char *prefix) {
    while (*prefix != '\0') {
        if (*s != *prefix) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

int kcontains(const char *s, const char *needle) {
    u32 nlen;
    if (needle == NULL || *needle == '\0') {
        return 1;
    }
    nlen = kstrlen(needle);
    while (*s != '\0') {
        if (kstrncmp(s, needle, nlen) == 0) {
            return 1;
        }
        s++;
    }
    return 0;
}
