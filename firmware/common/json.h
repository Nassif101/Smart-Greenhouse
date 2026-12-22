/*
 * json.h - Reads values from one JSON object. Used by the STM32 and the ESP32.
 *
 * jsmn does the hard part. It does not copy anything: it fills a list of tokens that
 * say where each piece of the text starts and ends. {"id":55,"on":true} becomes
 *
 *     0: object   1: string "id"   2: number 55   3: string "on"   4: true
 *
 * so a key is always followed by its value.
 */
#ifndef JSON_H
#define JSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JSMN_STATIC
#define JSMN_STRICT
#include "jsmn.h"

typedef struct {
    const char *text;
    jsmntok_t tok[32];
    int count;
} json_t;

/* From the key at i to the next key. A value can be an object with tokens of its
 * own, so skip everything that starts before the value ends. */
static inline int json_next(const json_t *j, int i)
{
    int end = j->tok[i + 1].end;
    i += 2;
    while (i < j->count && j->tok[i].start < end) {
        i++;
    }
    return i;
}

/* True for one object in which every key has one value. jsmn lets some mistakes pass.
 * Those that could change the meaning, such as {"a" "b"} or two objects in a row, are
 * refused here. Harmless ones, such as an extra comma, are not. */
static inline bool json_parse(json_t *j, const char *text, size_t len)
{
    jsmn_parser parser;
    jsmn_init(&parser);
    j->text = text;
    j->count = jsmn_parse(&parser, text, len, j->tok, sizeof j->tok / sizeof j->tok[0]);
    if (j->count < 1 || j->tok[0].type != JSMN_OBJECT) {
        return false;
    }
    for (size_t i = (size_t)j->tok[0].end; i < len; i++) {
        if ((unsigned char)text[i] > ' ') {
            return false;       /* more than spaces and line ends follow */
        }
    }
    for (int i = 1; i < j->count; i = json_next(j, i)) {
        if (j->tok[i].type != JSMN_STRING || j->tok[i].size != 1) {
            return false;       /* not a key with exactly one value */
        }
    }
    return true;
}

/* The value of a key at the top level, or NULL. The first one counts. */
static inline const jsmntok_t *json_find(const json_t *j, const char *key)
{
    size_t len = strlen(key);
    for (int i = 1; i < j->count; i = json_next(j, i)) {
        const jsmntok_t *t = &j->tok[i];
        if ((size_t)(t->end - t->start) == len && memcmp(j->text + t->start, key, len) == 0) {
            return t + 1;
        }
    }
    return NULL;
}

/* Copies a string. One that is too long is cut off. */
static inline bool json_string(const json_t *j, const char *key, char *out, size_t size)
{
    const jsmntok_t *t = json_find(j, key);
    if (t == NULL || t->type != JSMN_STRING) {
        return false;
    }
    snprintf(out, size, "%.*s", t->end - t->start, j->text + t->start);
    return true;
}

/* Whole numbers from min to max only. */
static inline bool json_number(const json_t *j, const char *key, long long min, long long max,
                               long long *out)
{
    const jsmntok_t *t = json_find(j, key);
    if (t == NULL || t->type != JSMN_PRIMITIVE) {
        return false;
    }
    char *end;
    *out = strtoll(j->text + t->start, &end, 10);
    return end == j->text + t->end && *out >= min && *out <= max;
}

static inline bool json_int(const json_t *j, const char *key, int32_t *out)
{
    long long value;
    if (!json_number(j, key, INT32_MIN, INT32_MAX, &value)) {
        return false;
    }
    *out = (int32_t)value;
    return true;
}

static inline bool json_uint(const json_t *j, const char *key, uint32_t *out)
{
    long long value;
    if (!json_number(j, key, 0, UINT32_MAX, &value)) {
        return false;
    }
    *out = (uint32_t)value;
    return true;
}

#endif /* JSON_H */
