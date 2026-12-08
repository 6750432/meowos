#ifndef MEOW_KSTRING_H
#define MEOW_KSTRING_H

#include "types.h"

u32 kstrlen(const char *s);
int kstrcmp(const char *a, const char *b);
int kstrncmp(const char *a, const char *b, u32 n);
char *kstrcpy(char *dst, const char *src);
char *kstrncpy(char *dst, const char *src, u32 n);
char *kstrcat(char *dst, const char *src);
void *kmemcpy(void *dst, const void *src, u32 n);
void *kmemset(void *dst, int value, u32 n);
void *kmemmove(void *dst, const void *src, u32 n);
char *kstrchr(const char *s, int c);
char *kstrdup(const char *s);
int katoi(const char *s);
void ktrim(char *s);
int kstarts_with(const char *s, const char *prefix);
int kcontains(const char *s, const char *needle);

#endif
