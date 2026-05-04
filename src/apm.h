/*
 * apm.h â ApmCC+ Main Header
 * APM (AUR Package Manager) | ApmCC+ Project
 * Author: Francesco12o  License: MIT
 *
 * Central header: constants, types, structs, and all function prototypes.
 * Target: Arch Linux x86_64 / aarch64  |  C17  |  GCC 13+ / Clang 16+
 */
#ifndef APM_H
#define APM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/utsname.h>
#include <fcntl.h>
#include <dirent.h>
#include <time.h>
#include <signal.h>
#include <limits.h>
#include <ctype.h>
#include <locale.h>
#include <curl/curl.h>

/* ââ Identity âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define APM_NAME            "APM"
#define APM_FULL_NAME       "ApmCC+"
#define APM_VERSION_STR     "ApmCC+ Letsmake Version-0120.0.09.1-SDK-18+"
#define APM_AUTHOR          "Francesco12o"
#define APM_GITHUB          "https://github.com/Francesco12o"
#define APM_LICENSE         "MIT"

/* ââ AUR endpoints ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define AUR_RPC_BASE        "https://aur.archlinux.org/rpc/"
#define AUR_RPC_VER         "5"
#define AUR_SEARCH_URL      "https://aur.archlinux.org/rpc/?v=5&type=search&arg=%s"
#define AUR_INFO_URL        "https://aur.archlinux.org/rpc/?v=5&type=info&arg[]=%s"
#define AUR_GIT_URL         "https://aur.archlinux.org/%s.git"

/* ââ System binaries ââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define PACMAN_BIN          "/usr/bin/pacman"
#define MAKEPKG_BIN         "/usr/bin/makepkg"
#define GIT_BIN             "/usr/bin/git"
#define RUBY_BIN            "/usr/bin/ruby"

/* ââ Paths ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define APM_BUILD_DIR       "/tmp/apm-build"
#define APM_DB_FILE         "/var/lib/apm/installed.db"
#define APM_DB_DIR          "/var/lib/apm"
#define APM_LOG_FILE        "/var/log/apm.log"
#define APM_LOCK_FILE       "/tmp/apm.lock"

/* ââ Limits âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define APM_MAX_PKG         256
#define APM_MAX_VER         64
#define APM_MAX_DESC        512
#define APM_MAX_URL         1024
#define APM_MAX_RESULTS     100
#define APM_MAX_DEPS        32
#define APM_BUF_S           512
#define APM_BUF_M           4096
#define APM_BUF_L           65536
#define APM_HTTP_TIMEOUT    30L

/* ââ Exit codes âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define APM_OK              0
#define APM_ERR             1
#define APM_NOTFOUND        2
#define APM_ABORT           3
#define APM_BADARGS         4
#define APM_NETFAIL         5
#define APM_BUILDFAIL       6

/* ââ ANSI colours âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define A_RESET     "\033[0m"
#define A_BOLD      "\033[1m"
#define A_DIM       "\033[2m"
#define A_RED       "\033[1;91m"
#define A_GREEN     "\033[1;92m"
#define A_YELLOW    "\033[1;93m"
#define A_BLUE      "\033[1;94m"
#define A_MAGENTA   "\033[1;95m"
#define A_CYAN      "\033[1;96m"
#define A_WHITE     "\033[1;97m"

/* ââ Macros âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
#define FREE(p)      do { if(p){ free(p);(p)=NULL; } } while(0)
#define UNUSED(x)    ((void)(x))
#define ARRLEN(a)    (sizeof(a)/sizeof((a)[0]))

/* ââ Types ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
typedef struct {
    char   *data;
    size_t  len;
    size_t  cap;
} Buf;

typedef struct {
    char   name[APM_MAX_PKG];
    char   version[APM_MAX_VER];
    char   description[APM_MAX_DESC];
    char   url[APM_MAX_URL];
    char   maintainer[APM_MAX_PKG];
    int    num_votes;
    double popularity;
    int    out_of_date;
    /* dependency lists â heap, NULL-terminated */
    char **depends;
    int    ndepends;
    char **makedepends;
    int    nmakedepends;
} ApmPkg;

typedef struct {
    ApmPkg *pkgs;
    int     count;
    int     total;
} ApmResult;

typedef struct {
    bool no_confirm;
    bool verbose;
    bool quiet;
    bool dry_run;
    bool skip_pgp;
    bool aur_only;
    bool force;
} ApmCfg;

/* ââ Global config (defined in main.c) âââââââââââââââââââââââââââââââââââââ */
extern ApmCfg   g_cfg;
extern bool     g_color;

/* ââ utils.c ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void  apm_banner(void);
void  apm_help(void);
void  apm_version(void);
void  apm_ok(const char *fmt, ...)    __attribute__((format(printf,1,2)));
void  apm_warn(const char *fmt, ...)  __attribute__((format(printf,1,2)));
void  apm_err(const char *fmt, ...)   __attribute__((format(printf,1,2)));
void  apm_info(const char *fmt, ...)  __attribute__((format(printf,1,2)));
char *apm_trim(char *s);
int   apm_levenshtein(const char *a, const char *b);
int   apm_best_match(const char *q, const char **cands, int n);
bool  apm_confirm(const char *q, bool def);
int   apm_select(int max, int def);
bool  apm_is_arch(void);
bool  apm_has_bin(const char *b);
int   apm_mkdir_p(const char *p);
int   apm_rmrf(const char *p);
int   apm_runcmd(const char *cmd);
int   apm_runv(const char **argv);
void  apm_sep(void);
void  apm_print_pkg(const ApmPkg *p, int idx);
void  apm_print_pkg_full(const ApmPkg *p);

/* ââ aur.c ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void      buf_init(Buf *b);
void      buf_free(Buf *b);
int       buf_append(Buf *b, const char *d, size_t n);
int       apm_http_get(const char *url, Buf *out);
ApmResult apm_aur_search(const char *query);
ApmPkg   *apm_aur_info(const char *name);
void      apm_result_free(ApmResult *r);
void      apm_pkg_free(ApmPkg *p);
ApmPkg   *apm_pkg_alloc(void);
int       json_parse_search(const char *json, ApmResult *out);
int       json_parse_info(const char *json, ApmPkg *out);
char     *json_str_field(const char *json, const char *key, char *out, size_t outsz);
int       json_int_field(const char *json, const char *key, int def);
double    json_dbl_field(const char *json, const char *key, double def);
char     *url_encode(const char *s);

/* ââ install.c ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_install(const char *pkg);
int apm_install_aur(const ApmPkg *p);
int apm_install_native(const char *pkg);
int apm_clone_aur(const char *name, const char *dest);
int apm_makepkg(const char *dir);
int apm_resolve_deps(const ApmPkg *p);
int apm_record(const ApmPkg *p);
bool apm_installed(const char *name);
int apm_pick_and_install(ApmResult *r, const char *query);

/* ââ update.c âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_update(void);
int apm_update_native(void);
int apm_update_aur(void);
int apm_read_db(ApmPkg **out, int *n);
int apm_ver_cmp(const char *a, const char *b);
bool apm_newer(const char *cand, const char *cur);
void apm_free_pkglist(ApmPkg *list, int n);

#endif /* APM_H */
