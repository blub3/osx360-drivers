/*
 * q3scan.c: count AltiVec instruction words in the code files under one folder, read in place,
 * and in the system libraries those files load. Counts and paths only: no instruction text, no
 * symbol names, no bytes of any file are printed.
 *
 * Built on the G5 for ppc with the 10.4u SDK (no AltiVec in it); runs on Tiger (the Xbox) and
 * Leopard (the G5). Byte order is explicit, so it also builds and runs on a little-endian host.
 *
 *   q3scan TABLE --tree DIR [--root R] [--no-closure]
 *       every regular file under DIR (symbolic links not followed); a file whose name contains
 *       "key" in any case is never opened; a file is read whole only when its first 8 bytes are a
 *       Mach-O, fat or PEF header. Then the libraries named by their load commands, and the
 *       libraries those load, under R (default "/"), when the name starts with /System/ or /usr/.
 *   q3scan TABLE --files LIST --root R
 *       the files named in LIST (one path per line, relative to R), no closure: the check against
 *       vecscan.py's counts on the G5.
 *
 * TABLE is altivec/instructions.tsv. A word is AltiVec as in tools/vecscan.py: primary 4 with a
 * form of the table (VA by the low 6 bits, then VXR by the low 10, then VX by the low 11), or
 * primary 31 with one of the table's X-form extended opcodes and bit 31 clear. Mach-O: sections
 * flagged as holding instructions, and every section named __text. PEF: sections of kind 0
 * (code), by PEFBinaryFormat.h of the 10.4u SDK.
 *
 * Output, tab separated, one line per record:
 *   F  path kind slice ftype words av trap22 emu stream moves vrsave op4_other cap_word cap_test
 *      cap_byte ppcf sysctl  then the 22 trapping forms' counts in the order of the T line
 *      (F: a file under DIR, path relative to DIR; L: a library, path relative to R)
 *   D  loader library        (a load command naming /System/... or /usr/...)
 *   U  loader count          (load commands naming anything else; their names are not printed)
 *   M  loader library        (a system library named but not found under R)
 *   K  path                  (not opened: its name contains "key")
 *   N  files bytes           (files read only for their first 8 bytes: not code)
 *   X  path slice cputype    (a fat slice that is not ppc, not read)
 *   E  path reason
 *   T  the 22 forms' names, once at the start
 *   Z  seconds files_read bytes_read
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>

#define MAXFILE (96u << 20)
#define MAXLIBS 2048

static const char *TRAP22[22] = {
    "vmhaddshs", "vmhraddshs", "vmladduhm", "vmsumubm", "vmsummbm", "vmsumuhm", "vmsumuhs",
    "vmsumshm", "vmsumshs", "vmuleub", "vmulesb", "vmuleuh", "vmulesh", "vmuloub", "vmulosb",
    "vmulouh", "vmulosh", "vsum4ubs", "vsum4sbs", "vsum4shs", "vsum2sws", "vsumsws"
};
static const char *EMU35 =
    " dss dst dstst mfvscr mtvscr vaddcuw vmhaddshs vmhraddshs vmladduhm vmsummbm vmsumshm"
    " vmsumshs vmsumubm vmsumuhm vmsumuhs vmulesb vmulesh vmuleub vmuleuh vmulosb vmulosh"
    " vmuloub vmulouh vpkpx vsubcuw vsum2sws vsum4sbs vsum4shs vsum4ubs vsumsws vupkhpx vupklpx ";

/* Per opcode slot: 0 = no form, else 1 + index into the form list. */
#define NFORMS 256
static char form_name[NFORMS][16];
static int form_trap[NFORMS];      /* -1 or index into TRAP22 */
static int form_emu[NFORMS], form_stream[NFORMS], form_move[NFORMS], form_vxor_vor[NFORMS];
static int nforms;
static unsigned short va_t[64], vc_t[1024], vx_t[2048], x31_t[1024];

struct tot {
    unsigned long words, av, trap22, emu, stream, moves, vrsave, op4_other;
    unsigned long cap_word, cap_test, cap_byte, ppcf;
    unsigned long t22[22];
};

static unsigned long files_read, bytes_read, noncode_files;
static unsigned long long noncode_bytes;
static char libs[MAXLIBS][1024];
static int nlibs;
static int errors;

static unsigned int be32(const unsigned char *p)
{
    return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) | ((unsigned int)p[2] << 8) | p[3];
}

static unsigned int be16(const unsigned char *p)
{
    return ((unsigned int)p[0] << 8) | p[1];
}

static int add_form(const char *mn)
{
    int i;
    char pat[40];
    for (i = 0; i < nforms; i++)
        if (strcmp(form_name[i], mn) == 0)
            return i + 1;
    if (nforms >= NFORMS || strlen(mn) >= sizeof(form_name[0]))
        return 0;
    strcpy(form_name[nforms], mn);
    form_trap[nforms] = -1;
    for (i = 0; i < 22; i++)
        if (strcmp(TRAP22[i], mn) == 0)
            form_trap[nforms] = i;
    sprintf(pat, " %s ", mn);
    form_emu[nforms] = strstr(EMU35, pat) != NULL;
    form_stream[nforms] = !strcmp(mn, "dst") || !strcmp(mn, "dstst") || !strcmp(mn, "dss");
    form_move[nforms] = !strcmp(mn, "lvx") || !strcmp(mn, "lvxl") || !strcmp(mn, "stvx") || !strcmp(mn, "stvxl");
    form_vxor_vor[nforms] = !strcmp(mn, "vxor") || !strcmp(mn, "vor");
    nforms++;
    return nforms;
}

/* Columns of the table: mnemonic, form, primary, xo, ... (as vecscan.py's read_table). */
static int read_table(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[2048];
    int n = 0;
    if (!f)
        return -1;
    while (fgets(line, sizeof(line), f)) {
        char *mn, *form, *prim, *xo;
        int p, x, id;
        if (line[0] == '#' || line[0] == '\n')
            continue;
        mn = strtok(line, "\t\n");
        form = strtok(NULL, "\t\n");
        prim = strtok(NULL, "\t\n");
        xo = strtok(NULL, "\t\n");
        if (!mn || !form || !prim || !xo)
            continue;
        p = atoi(prim);
        x = atoi(xo);
        id = add_form(mn);
        if (!id)
            return -2;
        if (p == 31) {
            if (x < 0 || x >= 1024) return -3;
            x31_t[x] = id;
        } else if (strcmp(form, "VA") == 0) {
            if (x < 0 || x >= 64) return -3;
            va_t[x] = id;
        } else if (strcmp(form, "VXR") == 0) {
            if (x < 0 || x >= 1024) return -3;
            vc_t[x] = id;
        } else {
            if (x < 0 || x >= 2048) return -3;
            vx_t[x] = id;
        }
        n++;
    }
    fclose(f);
    return n;
}

static void scan_words(const unsigned char *p, unsigned long n, struct tot *t)
{
    unsigned long i, k;
    for (i = 0; i < n; i++) {
        unsigned int w = be32(p + 4 * i), top = w >> 26;
        int id = 0;
        if (top == 4) {
            id = va_t[w & 0x3f];
            if (!id) id = vc_t[w & 0x3ff];
            if (!id) id = vx_t[w & 0x7ff];
            if (!id) { t->op4_other++; continue; }
        } else if (top == 31) {
            unsigned int x;
            if (w & 1) continue;
            x = (w >> 1) & 0x3ff;
            id = x31_t[x];
            if (!id) {
                if ((x == 339 || x == 467) && ((w >> 11) & 0x3ff) == 8)
                    t->vrsave++;
                continue;
            }
        } else if (top == 32) {
            if ((w & 0x1fffff) == 0x8020) {
                unsigned int rd = (w >> 21) & 31;
                t->cap_word++;
                for (k = i + 1; k < n && k < i + 9; k++) {
                    unsigned int v = be32(p + 4 * k);
                    if (((v >> 26) == 28 && ((v >> 21) & 31) == rd && (v & 0xffff) == 1) ||
                        ((v >> 26) == 21 && ((v >> 21) & 31) == rd && (v & 0xffff) == 0x07ff)) {
                        t->cap_test++;
                        break;
                    }
                }
            }
            continue;
        } else if (top == 34) {
            if ((w & 0x1fffff) == 0x8024)
                t->cap_byte++;
            continue;
        } else if (top == 15) {
            if ((w & 0x1fffff) == 0x7070) {
                unsigned int rd = (w >> 21) & 31;
                for (k = i + 1; k < n && k < i + 5; k++) {
                    unsigned int v = be32(p + 4 * k);
                    if (((v >> 26) == 24 || (v >> 26) == 14) && ((v >> 16) & 31) == rd && (v & 0xffff) == 0x6366) {
                        t->ppcf++;
                        break;
                    }
                }
            }
            continue;
        } else {
            continue;
        }
        id--;
        t->av++;
        if (form_trap[id] >= 0) { t->trap22++; t->t22[form_trap[id]]++; }
        if (form_emu[id]) t->emu++;
        if (form_stream[id]) t->stream++;
        if (form_move[id] || (form_vxor_vor[id] && ((w >> 16) & 31) == ((w >> 11) & 31)))
            t->moves++;
    }
}

static int has_str(const unsigned char *d, unsigned long n, const char *s)
{
    unsigned long m = strlen(s), i;
    if (n < m) return 0;
    for (i = 0; i + m <= n; i++)
        if (d[i] == (unsigned char)s[0] && memcmp(d + i, s, m) == 0)
            return 1;
    return 0;
}

static void print_tot(char tag, const char *path, const char *kind, const char *slice, unsigned int ftype,
                      const struct tot *t, const char *sysc)
{
    int i;
    printf("%c\t%s\t%s\t%s\t%u\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%s",
           tag, path, kind, slice, ftype, t->words, t->av, t->trap22, t->emu, t->stream, t->moves,
           t->vrsave, t->op4_other, t->cap_word, t->cap_test, t->cap_byte, t->ppcf, sysc);
    for (i = 0; i < 22; i++)
        printf("\t%lu", t->t22[i]);
    printf("\n");
}

static void add_lib(const char *name)
{
    int i;
    for (i = 0; i < nlibs; i++)
        if (strcmp(libs[i], name) == 0)
            return;
    if (nlibs < MAXLIBS && strlen(name) < sizeof(libs[0]))
        strcpy(libs[nlibs++], name);
}

#define LC_SEGMENT 0x1
#define LC_LOAD_DYLIB 0xc
#define LC_LOAD_DYLINKER 0xe
#define LC_SEGMENT_64 0x19
#define LC_LOAD_WEAK_DYLIB 0x80000018
#define LC_REEXPORT_DYLIB 0x8000001f
#define LC_LAZY_LOAD_DYLIB 0x20

/* One Mach-O image at d[off..off+size). Returns 0, or -1 when it is not one. */
static int scan_macho(const unsigned char *d, unsigned long len, unsigned long off, unsigned long size,
                      char tag, const char *path, const char *slice, const char *sysc)
{
    unsigned int magic, ftype, ncmds, i, j, sizeofcmds;
    unsigned long p, end;
    int is64;
    struct tot t;
    unsigned long other = 0;
    const char *kind;

    if (off + 32 > len || size < 32 || off + size > len)
        return -1;
    magic = be32(d + off);
    if (magic != 0xfeedface && magic != 0xfeedfacf)
        return -1;
    is64 = magic == 0xfeedfacf;
    ftype = be32(d + off + 12);
    ncmds = be32(d + off + 16);
    sizeofcmds = be32(d + off + 20);
    p = off + (is64 ? 32 : 28);
    end = p + sizeofcmds;
    if (end > off + size)
        return -1;
    memset(&t, 0, sizeof(t));
    for (i = 0; i < ncmds; i++) {
        unsigned int cmd, csz;
        if (p + 8 > end) break;
        cmd = be32(d + p);
        csz = be32(d + p + 4);
        if (csz < 8 || p + csz > end) break;
        if (cmd == LC_SEGMENT || cmd == LC_SEGMENT_64) {
            unsigned int nsects = be32(d + p + (is64 ? 64 : 48));
            unsigned long q = p + (is64 ? 72 : 56);
            for (j = 0; j < nsects && q + (is64 ? 80 : 68) <= p + csz; j++) {
                char sect[17];
                unsigned long sz, soff;
                unsigned int flags;
                memcpy(sect, d + q, 16);
                sect[16] = 0;
                if (is64) {
                    sz = be32(d + q + 44);          /* low word of the 64-bit size */
                    soff = be32(d + q + 48);
                    flags = be32(d + q + 64);
                    q += 80;
                } else {
                    sz = be32(d + q + 36);
                    soff = be32(d + q + 40);
                    flags = be32(d + q + 56);
                    q += 68;
                }
                if (!(flags & (0x80000000u | 0x400u)) && strcmp(sect, "__text") != 0)
                    continue;
                if (soff == 0 || sz == 0)
                    continue;
                if (off + soff + sz > len) { printf("E\t%s\tsection past the end\n", path); errors++; continue; }
                t.words += sz / 4;
                scan_words(d + off + soff, sz / 4, &t);
            }
        } else if (cmd == LC_LOAD_DYLIB || cmd == LC_LOAD_WEAK_DYLIB || cmd == LC_REEXPORT_DYLIB ||
                   cmd == LC_LAZY_LOAD_DYLIB || cmd == LC_LOAD_DYLINKER) {
            unsigned int so = be32(d + p + 8);
            char name[1024];
            unsigned long k, m = 0;
            for (k = p + so; k < p + csz && d[k] && m < sizeof(name) - 1; k++)
                name[m++] = (char)d[k];
            name[m] = 0;
            if (strncmp(name, "/System/", 8) == 0 || strncmp(name, "/usr/", 5) == 0) {
                printf("D\t%s\t%s\n", path, name);
                add_lib(name);
            } else {
                other++;
            }
        }
        p += csz;
    }
    if (other)
        printf("U\t%s\t%lu\n", path, other);
    switch (ftype) {
    case 2: kind = "prog"; break;
    case 6: kind = "lib"; break;
    case 7: kind = "dyld"; break;
    case 8: kind = "bundle"; break;
    case 11: kind = "kext"; break;
    default: kind = "other"; break;
    }
    print_tot(tag, path, kind, slice, ftype, &t, sysc);
    return 0;
}

static void scan_pef(const unsigned char *d, unsigned long len, char tag, const char *path, const char *sysc)
{
    unsigned int n, i;
    struct tot t;
    memset(&t, 0, sizeof(t));
    if (len < 40 || be32(d + 8) != 0x70777063) {        /* 'pwpc' */
        printf("E\t%s\tPEF not for PowerPC\n", path);
        errors++;
        return;
    }
    n = be16(d + 32);
    for (i = 0; i < n; i++) {
        const unsigned char *s = d + 40 + 28 * i;
        unsigned long clen, coff;
        if (40 + 28 * (i + 1) > len) { printf("E\t%s\tPEF section table past the end\n", path); errors++; break; }
        clen = be32(s + 16);
        coff = be32(s + 20);
        if (s[24] != 0)                                   /* kPEFCodeSection */
            continue;
        if (coff + clen > len) { printf("E\t%s\tPEF section past the end\n", path); errors++; continue; }
        t.words += clen / 4;
        scan_words(d + coff, clen / 4, &t);
    }
    print_tot(tag, path, "pef", "ppc", 0, &t, sysc);
}

/* Reads the whole file when its header is code; returns 1 when it was code. */
static int scan_file(const char *full, const char *shown, char tag)
{
    int fd = open(full, O_RDONLY);
    unsigned char h[8], *d;
    struct stat st;
    unsigned int m;
    unsigned long len, got;
    char sysc[64];

    if (fd < 0) { printf("E\t%s\topen %d\n", shown, errno); errors++; return 0; }
    if (fstat(fd, &st) != 0) { printf("E\t%s\tfstat %d\n", shown, errno); errors++; close(fd); return 0; }
    if (read(fd, h, 8) != 8) {
        close(fd);
        noncode_files++;
        noncode_bytes += (unsigned long long)st.st_size;
        return 0;
    }
    m = be32(h);
    if (!(m == 0xfeedface || m == 0xfeedfacf || (m == 0xcafebabe && be32(h + 4) > 0 && be32(h + 4) < 20) ||
          (m == 0x4a6f7921 && be32(h + 4) == 0x70656666))) {
        close(fd);
        noncode_files++;
        noncode_bytes += (unsigned long long)st.st_size;
        return 0;
    }
    if ((unsigned long long)st.st_size > MAXFILE) {
        printf("E\t%s\ttoo big %llu\n", shown, (unsigned long long)st.st_size);
        errors++;
        close(fd);
        return 0;
    }
    len = (unsigned long)st.st_size;
    d = malloc(len ? len : 1);
    if (!d) { printf("E\t%s\tno memory\n", shown); errors++; close(fd); return 0; }
    if (lseek(fd, 0, SEEK_SET) != 0) { printf("E\t%s\tseek\n", shown); errors++; free(d); close(fd); return 0; }
    for (got = 0; got < len;) {
        ssize_t r = read(fd, d + got, len - got);
        if (r <= 0) break;
        got += (unsigned long)r;
    }
    close(fd);
    if (got != len) { printf("E\t%s\tshort read\n", shown); errors++; free(d); return 0; }
    files_read++;
    bytes_read += len;
    sysc[0] = 0;
    if (has_str(d, len, "hw.optional.altivec")) strcat(sysc, "hw.optional.altivec");
    if (has_str(d, len, "hw.vectorunit")) strcat(sysc, sysc[0] ? ",hw.vectorunit" : "hw.vectorunit");
    if (!sysc[0]) strcpy(sysc, "-");

    if (m == 0xcafebabe) {
        unsigned int n = be32(d + 4), i;
        for (i = 0; i < n && 8 + 20 * (i + 1) <= len; i++) {
            const unsigned char *a = d + 8 + 20 * i;
            unsigned int ct = be32(a), off = be32(a + 8), size = be32(a + 12);
            if (ct == 18) {
                char sl[32];
                sprintf(sl, "ppc:%u", be32(a + 4) & 0xffffff);
                if (scan_macho(d, len, off, size, tag, shown, sl, sysc) != 0) {
                    printf("E\t%s\tppc slice not Mach-O\n", shown);
                    errors++;
                }
            } else {
                printf("X\t%s\t%u\t%u\n", shown, i, ct);
            }
        }
    } else if (m == 0x4a6f7921) {
        scan_pef(d, len, tag, shown, sysc);
    } else {
        unsigned int ct = be32(d + 4);
        if (ct == 18) {
            char sl[32];
            sprintf(sl, "ppc:%u", be32(d + 8) & 0xffffff);
            if (scan_macho(d, len, 0, len, tag, shown, sl, sysc) != 0) { printf("E\t%s\tnot Mach-O\n", shown); errors++; }
        } else {
            printf("X\t%s\t0\t%u\n", shown, ct);
        }
    }
    free(d);
    return 1;
}

static int has_key(const char *name)
{
    const char *s;
    for (s = name; *s; s++)
        if (tolower((unsigned char)s[0]) == 'k' && tolower((unsigned char)s[1]) == 'e' &&
            tolower((unsigned char)s[2]) == 'y')
            return 1;
    return 0;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Depth first, names in byte order, symbolic links not followed. rel is the path below the top. */
static void walk(const char *top, const char *rel)
{
    char dirpath[2048];
    DIR *dp;
    struct dirent *de;
    char **names = NULL;
    int n = 0, cap = 0, i;

    snprintf(dirpath, sizeof(dirpath), "%s%s%s", top, rel[0] ? "/" : "", rel);
    dp = opendir(dirpath);
    if (!dp) { printf("E\t%s\topendir %d\n", rel[0] ? rel : ".", errno); errors++; return; }
    while ((de = readdir(dp)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
            continue;
        if (n == cap) {
            char **nn;
            cap = cap ? 2 * cap : 64;
            nn = realloc(names, cap * sizeof(char *));
            if (!nn) break;
            names = nn;
        }
        names[n] = strdup(de->d_name);
        if (!names[n]) break;
        n++;
    }
    closedir(dp);
    if (n > 1)
        qsort(names, n, sizeof(char *), cmp_str);
    for (i = 0; i < n; i++) {
        char r[2048], full[4096];
        struct stat st;
        snprintf(r, sizeof(r), "%s%s%s", rel, rel[0] ? "/" : "", names[i]);
        snprintf(full, sizeof(full), "%s/%s", top, r);
        if (has_key(names[i])) {
            printf("K\t%s\n", r);
        } else if (lstat(full, &st) == 0) {
            if (S_ISDIR(st.st_mode))
                walk(top, r);
            else if (S_ISREG(st.st_mode))
                scan_file(full, r, 'F');
        }
        free(names[i]);
    }
    free(names);
}

static double now(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1e6;
}

int main(int argc, char **argv)
{
    const char *table, *tree = NULL, *list = NULL, *root = "/";
    int closure = 1, i, n, done;
    double t0 = now();

    if (argc < 4) {
        fprintf(stderr, "usage: q3scan TABLE --tree DIR [--root R] [--no-closure] | TABLE --files LIST --root R\n");
        return 2;
    }
    table = argv[1];
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--tree") && i + 1 < argc) tree = argv[++i];
        else if (!strcmp(argv[i], "--files") && i + 1 < argc) list = argv[++i];
        else if (!strcmp(argv[i], "--root") && i + 1 < argc) root = argv[++i];
        else if (!strcmp(argv[i], "--no-closure")) closure = 0;
        else { fprintf(stderr, "q3scan: unknown argument %s\n", argv[i]); return 2; }
    }
    n = read_table(table);
    if (n != 159) {     /* 159 pages: the 175 forms with record and T variants under their base form */
        fprintf(stderr, "q3scan: the table gave %d lines, expected 159\n", n);
        return 2;
    }
    printf("T");
    for (i = 0; i < 22; i++)
        printf("\t%s", TRAP22[i]);
    printf("\n");
    for (i = 0; i < 22; i++) {
        int j, found = 0;
        for (j = 0; j < nforms; j++)
            if (form_trap[j] == i) found = 1;
        if (!found) { fprintf(stderr, "q3scan: %s not in the table\n", TRAP22[i]); return 2; }
    }
    if (tree) {
        walk(tree, "");
        printf("N\t%lu\t%llu\n", noncode_files, noncode_bytes);
    } else if (list) {
        FILE *f = fopen(list, "r");
        char line[1024];
        if (!f) { fprintf(stderr, "q3scan: %s\n", list); return 2; }
        while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (line[0])
                add_lib(line);
        }
        fclose(f);
        closure = 1;
    } else {
        return 2;
    }
    if (closure) {
        for (done = 0; done < nlibs; done++) {
            char full[4096];
            struct stat st;
            snprintf(full, sizeof(full), "%s%s", strcmp(root, "/") ? root : "", libs[done]);
            if (lstat(full, &st) != 0 && stat(full, &st) != 0) {
                printf("M\t%s\n", libs[done]);
                continue;
            }
            if (list && !tree) {
                /* the check mode: the named files only */
                int keep = nlibs;
                scan_file(full, libs[done], 'L');
                nlibs = keep;
            } else {
                scan_file(full, libs[done], 'L');
            }
        }
    }
    printf("Z\t%.2f\t%lu\t%lu\terrors=%d\n", now() - t0, files_read, bytes_read, errors);
    return errors ? 1 : 0;
}
