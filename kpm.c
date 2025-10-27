#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <unistd.h>
#include <ctype.h>

#define die(msg) do { perror(msg); exit(1); } while (0)

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static void ensure_dir(const char *path) {
    if (mkdir(path, 0755) == -1 && errno != EEXIST)
        die("mkdir");
}

static char *joinpath(const char *a, const char *b) {
    size_t len = strlen(a) + strlen(b) + 2;
    char *res = malloc(len);
    snprintf(res, len, "%s/%s", a, b);
    return res;
}

static void read_kpm_manifest(const char *path, char *name_out, size_t name_sz, char *ver_out, size_t ver_sz) {
    FILE *f = fopen(path, "r");
    if (!f) die("open manifest");

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    rewind(f);

    char *buf = malloc(len + 1);
    fread(buf, 1, len, f);
    buf[len] = 0;
    fclose(f);

    // Basic JSON extraction (simple, no dependencies)
    char *n = strstr(buf, "\"name\"");
    char *v = strstr(buf, "\"version\"");
    if (n) sscanf(n, "\"name\"%*[^:\"]:\"%[^\"]\"", name_out);
    else strcpy(name_out, "unknown");
    if (v) sscanf(v, "\"version\"%*[^:\"]:\"%[^\"]\"", ver_out);
    else strcpy(ver_out, "0.0.0");

    free(buf);
}

static void cmd_pack(const char *dir) {
    char manifest[256];
    snprintf(manifest, sizeof(manifest), "%s/kpm.json", dir);

    char name[64], ver[32];
    read_kpm_manifest(manifest, name, sizeof(name), ver, sizeof(ver));

    char out[256];
    snprintf(out, sizeof(out), "%s-%s.tgz", name, ver);

    char cmd[512];
    snprintf(cmd, sizeof(cmd), "tar -czf %s -C %s .", out, dir);
    printf("Packing %s -> %s\n", dir, out);

    if (system(cmd) != 0) die("tar");
}

static void registry_init(const char *reg) {
    ensure_dir(reg);
    char *pkgdir = joinpath(reg, "packages");
    ensure_dir(pkgdir);
    free(pkgdir);

    char *index = joinpath(reg, "index.txt");
    if (!file_exists(index)) {
        FILE *f = fopen(index, "w");
        if (!f) die("index");
        fclose(f);
    }
    free(index);
}

static void cmd_publish(const char *reg, const char *pkg) {
    registry_init(reg);

    // Extract metadata
    char tmpdir[] = "/tmp/kpmXXXXXX";
    if (!mkdtemp(tmpdir)) die("mkdtemp");

    char extract_cmd[512];
    snprintf(extract_cmd, sizeof(extract_cmd), "tar -xzf %s -C %s", pkg, tmpdir);
    if (system(extract_cmd) != 0) die("tar extract");

    char name[64], ver[32];
    char manifest[256];
    snprintf(manifest, sizeof(manifest), "%s/kpm.json", tmpdir);
    read_kpm_manifest(manifest, name, sizeof(name), ver, sizeof(ver));

    char *pkgdir = joinpath(reg, "packages");
    char *dest = joinpath(pkgdir, pkg);
    char cp[512];
    snprintf(cp, sizeof(cp), "cp %s %s/%s-%s.tgz", pkg, pkgdir, name, ver);
    if (system(cp) != 0) die("cp");

    char *index = joinpath(reg, "index.txt");
    FILE *f = fopen(index, "a");
    fprintf(f, "%s@%s %s-%s.tgz\n", name, ver, name, ver);
    fclose(f);

    printf("Published: %s@%s\n", name, ver);

    free(pkgdir);
    free(dest);
    free(index);
}

static void cmd_list(const char *reg) {
    char *idx = joinpath(reg, "index.txt");
    if (!file_exists(idx)) {
        printf("(no registry found)\n");
        free(idx);
        return;
    }
    FILE *f = fopen(idx, "r");
    char line[256];
    while (fgets(line, sizeof(line), f))
        printf("%s", line);
    fclose(f);
    free(idx);
}

static void cmd_search(const char *reg, const char *term) {
    char *idx = joinpath(reg, "index.txt");
    if (!file_exists(idx)) {
        printf("(no registry)\n");
        free(idx);
        return;
    }

    FILE *f = fopen(idx, "r");
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (strcasestr(line, term))
            printf("%s", line);
    }
    fclose(f);
    free(idx);
}

static void cmd_install(const char *reg, const char *pkgname, const char *dest) {
    char *idx = joinpath(reg, "index.txt");
    FILE *f = fopen(idx, "r");
    if (!f) die("open registry");

    char line[256], tarfile[128] = "";
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, pkgname, strlen(pkgname)) == 0) {
            sscanf(line, "%*s %127s", tarfile);
            break;
        }
    }
    fclose(f);
    free(idx);

    if (!*tarfile) {
        fprintf(stderr, "package not found: %s\n", pkgname);
        exit(1);
    }

    char *pkgdir = joinpath(reg, "packages");
    char fulltar[512];
    snprintf(fulltar, sizeof(fulltar), "%s/%s", pkgdir, tarfile);

    printf("Installing %s -> %s\n", pkgname, dest);
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mkdir -p %s && tar -xzf %s -C %s", dest, fulltar, dest);
    if (system(cmd) != 0) die("extract");

    free(pkgdir);
}

static void usage() {
    printf("Kaze Package Manager (KPM)\n");
    printf("Usage:\n");
    printf("  kpm -p <dir>                Pack directory into .tgz\n");
    printf("  kpm -u <registry> <file>    Publish package to registry\n");
    printf("  kpm -l <registry>           List registry packages\n");
    printf("  kpm -s <registry> <term>    Search registry\n");
    printf("  kpm -i <registry> <pkg> <dest> Install package\n");
}

int main(int argc, char **argv) {
    if (argc < 2) { usage(); return 1; }

    if (strcmp(argv[1], "-p") == 0 && argc >= 3)
        cmd_pack(argv[2]);
    else if (strcmp(argv[1], "-u") == 0 && argc >= 4)
        cmd_publish(argv[2], argv[3]);
    else if (strcmp(argv[1], "-l") == 0 && argc >= 3)
        cmd_list(argv[2]);
    else if (strcmp(argv[1], "-s") == 0 && argc >= 4)
        cmd_search(argv[2], argv[3]);
    else if (strcmp(argv[1], "-i") == 0 && argc >= 5)
        cmd_install(argv[2], argv[3], argv[4]);
    else
        usage();

    return 0;
}
