// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#ifndef _GNU_SOURCE
#define _GNU_SOURCE  // fopencookie() on a PC
#endif
#include "sx_files.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "sx_platform.h"

// The pack

typedef struct {
    const char* name;
    uint32_t    at;  // of the file's own header
    uint32_t    size;
} entry_t;

static FILE*    pack;
static entry_t* entries;
static size_t   entry_count;

static uint32_t le16(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8;
}

static uint32_t le32(const uint8_t* p) {
    return le16(p) | le16(p + 2) << 16;
}

static int by_name(const void* a, const void* b) {
    return strcasecmp(((const entry_t*)a)->name, ((const entry_t*)b)->name);
}

static bool read_directory(FILE* f) {
    // The end record: 22 bytes, and this pack has no comment behind it.
    uint8_t end[22];
    if (fseek(f, -22, SEEK_END) != 0 || fread(end, 1, 22, f) != 22 || le32(end) != 0x06054b50) {
        return false;
    }
    const uint32_t count = le16(end + 10), size = le32(end + 12), at = le32(end + 16);
    if (count == 0 || size > 1024 * 1024 || fseek(f, (long)at, SEEK_SET) != 0) {
        return false;
    }
    uint8_t* dir = malloc(size + 1);  // stays: the names are in it
    entries      = malloc(count * sizeof(*entries));
    if (dir == NULL || entries == NULL || fread(dir, 1, size, f) != size) {
        free(dir);
        free(entries);
        return false;
    }
    dir[size]   = 0;
    uint32_t p  = 0;
    entry_count = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (p + 46 > size || le32(dir + p) != 0x02014b50) {
            return false;
        }
        const uint32_t name = le16(dir + p + 28), next = p + 46 + name + le16(dir + p + 30) + le16(dir + p + 32);
        if (next > size || le16(dir + p + 10) != 0) {  // compressed
            return false;
        }
        const entry_t e = {(const char*)dir + p + 46, le32(dir + p + 42), le32(dir + p + 24)};
        dir[p]          = 0;  // ends the name before this one
        if (name > 0 && dir[p + 46 + name - 1] != '/') {
            entries[entry_count++] = e;
        }
        p = next;
    }
    // A name runs up to the next header, whose first byte is 0 by now. This
    // pack has no extra fields and no comments (tools/make-pack.py).
    qsort(entries, entry_count, sizeof(*entries), by_name);
    return true;
}

bool sx_pack_open(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    if (!read_directory(f)) {
        fclose(f);
        return false;
    }
    pack = f;
    return true;
}

static const entry_t* find(const char* name) {
    const entry_t key = {name, 0, 0};
    return entry_count == 0 ? NULL : bsearch(&key, entries, entry_count, sizeof(*entries), by_name);
}

// "data//levels/x" as the engine writes it to "levels/x". NULL: not the pack.
static const char* in_pack(const char* name, char* clean, size_t size) {
    const size_t n = strlen(SX_DATA);
    if (strncmp(name, SX_DATA, n) != 0 || name[n] != '/') {
        return NULL;
    }
    size_t used = 0;
    for (const char* p = name + n; *p != '\0' && used + 1 < size; p++) {
        if (*p == '/' && (used == 0 || p[1] == '/' || p[1] == '\0')) {
            continue;
        }
        clean[used++] = *p;
    }
    clean[used] = '\0';
    return clean;
}

static bool regular(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

// The player's own file for a name of the pack.
static bool own(const char* clean, char* path, size_t size) {
    if (strncmp(clean, "levels/", 7) != 0) {
        return false;
    }
    snprintf(path, size, "%s/%s", sxp_save_dir(), clean);
    return regular(path);
}

static uint8_t* read_plain(const char* path, size_t* size) {
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    struct stat st;
    uint8_t*    data = NULL;
    if (fstat(fileno(f), &st) == 0 && st.st_size >= 0 && (data = malloc((size_t)st.st_size + 1)) != NULL) {
        *size       = fread(data, 1, (size_t)st.st_size, f);
        data[*size] = 0;
    }
    fclose(f);
    return data;
}

uint8_t* sx_file_read(const char* name, size_t* size) {
    char        clean[200], path[300];
    size_t      n = 0;
    const char* c = in_pack(name, clean, sizeof(clean));
    if (size == NULL) {
        size = &n;
    }
    if (c == NULL) {
        return read_plain(name, size);
    }
    if (own(c, path, sizeof(path))) {
        return read_plain(path, size);
    }
    const entry_t* e = find(c);
    if (e == NULL) {
        return NULL;
    }
    uint8_t* data = malloc(e->size + 1);
    if (data == NULL) {
        sxp_log(true, "No memory for a file");
        return NULL;
    }
    // In pieces: the other thread may want one in between.
    size_t   done = 0;
    uint32_t at   = 0;
    bool     ok   = true;
    while (ok && (done < e->size || at == 0)) {
        sxp_file_lock();
        if (at == 0) {
            uint8_t head[30];
            ok = fseek(pack, (long)e->at, SEEK_SET) == 0 && fread(head, 1, 30, pack) == 30 && le32(head) == 0x04034b50;
            at = e->at + 30 + le16(head + 26) + le16(head + 28);
        }
        const size_t part = e->size - done < 65536 ? e->size - done : 65536;
        ok = ok && fseek(pack, (long)(at + done), SEEK_SET) == 0 && fread(data + done, 1, part, pack) == part;
        done += part;
        sxp_file_unlock();
    }
    if (!ok) {
        sxp_log(true, "The pack could not be read");
        free(data);
        return NULL;
    }
    data[e->size] = 0;
    *size         = e->size;
    return data;
}

bool sx_file_there(const char* name) {
    char        clean[200], path[300];
    const char* c = in_pack(name, clean, sizeof(clean));
    if (c == NULL) {
        return regular(name);
    }
    return own(c, path, sizeof(path)) || find(c) != NULL;
}

typedef struct {
    char** names;
    size_t count;
    void (*found)(const char* name, void* ctx);
    void* ctx;
} seen_t;

static void once(seen_t* s, const char* name) {
    for (size_t i = 0; i < s->count; i++) {
        if (strcasecmp(s->names[i], name) == 0) {
            return;
        }
    }
    char** more = realloc(s->names, (s->count + 1) * sizeof(char*));
    if (more == NULL) {
        return;
    }
    s->names = more;
    if ((s->names[s->count] = strdup(name)) != NULL) {
        s->count++;
        s->found(name, s->ctx);
    }
}

void sx_file_list(const char* folder, bool folders, const char* with, void (*found)(const char* name, void* ctx),
                  void* ctx) {
    char   clean[200], path[600];
    seen_t seen = {NULL, 0, found, ctx};
    snprintf(path, sizeof(path), SX_DATA "/%s", folder);
    in_pack(path, clean, sizeof(clean));
    const size_t n = strlen(clean);
    for (size_t i = 0; i < entry_count; i++) {
        const char* name = entries[i].name;
        if (strncasecmp(name, clean, n) != 0 || name[n] != '/') {
            continue;
        }
        name += n + 1;
        const char* slash = strchr(name, '/');
        if (!folders && slash == NULL) {
            once(&seen, name);
        } else if (folders && slash != NULL && strcasecmp(slash + 1, with) == 0) {
            char one[100];
            snprintf(one, sizeof(one), "%.*s", (int)(slash - name), name);
            once(&seen, one);
        }
    }
    snprintf(path, sizeof(path), "%s/%s", sxp_save_dir(), clean);
    DIR* dir = opendir(path);
    if (dir != NULL) {
        const struct dirent* d;
        while ((d = readdir(dir)) != NULL) {
            if (d->d_name[0] == '.') {
                continue;
            }
            snprintf(path, sizeof(path), "%s/%s/%s%s%s", sxp_save_dir(), clean, d->d_name, folders ? "/" : "",
                     folders ? with : "");
            if (regular(path)) {
                once(&seen, d->d_name);
            }
        }
        closedir(dir);
    }
    for (size_t i = 0; i < seen.count; i++) {
        free(seen.names[i]);
    }
    free(seen.names);
}

// Files of the engine

typedef struct {
    uint8_t* data;
    size_t   size, at;
} memory_t;

#ifdef __GLIBC__
static ssize_t memory_read(void* cookie, char* to, size_t wanted) {
#else
static int memory_read(void* cookie, char* to, int wanted) {
#endif
    memory_t*    m    = cookie;
    const size_t left = m->size - m->at;
    const size_t n    = (size_t)wanted < left ? (size_t)wanted : left;
    memcpy(to, m->data + m->at, n);
    m->at += n;
    return (int)n;
}

static int memory_close(void* cookie) {
    memory_t* m = cookie;
    free(m->data);
    free(m);
    return 0;
}

// The one file that is being written.
static FILE* writing;
static char  writing_name[300];

#define END_MARK ";; EOF ;;"

FILE* sx_fopen(const char* name, const char* mode) {
    if (mode[0] == 'w') {
        char temp[310];
        if (writing != NULL) {
            return NULL;
        }
        snprintf(writing_name, sizeof(writing_name), "%s", name);
        snprintf(temp, sizeof(temp), "%s.new", name);
        writing = fopen(temp, "w");
        if (writing == NULL) {
            sxp_log(true, "A file could not be made on the SD card");
        }
        return writing;
    }
    memory_t* m = calloc(1, sizeof(*m));
    if (m == NULL) {
        return NULL;
    }
    m->data = sx_file_read(name, &m->size);
    FILE* f = NULL;
    if (m->data != NULL) {
#ifdef __GLIBC__
        f = fopencookie(m, "r", (cookie_io_functions_t){.read = memory_read, .close = memory_close});
#else
        f = funopen(m, memory_read, NULL, NULL, memory_close);
#endif
    }
    if (f == NULL) {
        memory_close(m);
    }
    return f;
}

int sx_fclose(FILE* f) {
    if (f == NULL) {
        return EOF;
    }
    if (f != writing) {
        return fclose(f);
    }
    char temp[310];
    snprintf(temp, sizeof(temp), "%s.new", writing_name);
    fputs(END_MARK "\n", f);
    bool ok = fflush(f) == 0 && ferror(f) == 0;
    ok      = fsync(fileno(f)) == 0 && ok;
    ok      = fclose(f) == 0 && ok;
    writing = NULL;
    if (ok) {
        // FAT does not rename over a file that is there.
        unlink(writing_name);
        ok = rename(temp, writing_name) == 0;
    } else {
        unlink(temp);
    }
    if (!ok) {
        sxp_log(true, "A file could not be saved: is the SD card full?");
    }
    return ok ? 0 : EOF;
}

void sx_file_recover(const char* path) {
    char temp[310];
    snprintf(temp, sizeof(temp), "%s.new", path);
    if (!regular(temp)) {
        return;
    }
    if (!regular(path)) {
        size_t     size  = 0;
        uint8_t*   data  = read_plain(temp, &size);
        const bool whole = data != NULL && size > 10 && strcmp((char*)data + size - 10, END_MARK "\n") == 0;
        free(data);
        if (whole && rename(temp, path) == 0) {
            sxp_log(false, "A saved file is whole again after a power cut");
            return;
        }
    }
    unlink(temp);
}
