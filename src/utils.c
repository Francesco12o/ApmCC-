/*
 * utils.c â ApmCC+ Utilities
 * Terminal output, prompts, string helpers, Levenshtein, filesystem ops.
 */
#include "apm.h"
#include <sys/ioctl.h>
#include <termios.h>

/* Global config / colour flag â defined here, declared extern in apm.h */
ApmCfg g_cfg = {0};
bool   g_color = true;

/* ââ Internal helpers âââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
static void vprint_tag(const char *tag, const char *colour,
                       const char *fmt, va_list ap) {
    if (g_color)
        fprintf(stderr, "%s%s%s ", colour, tag, A_RESET);
    else
        fprintf(stderr, "%s ", tag);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
}

static void vprint_out(const char *colour, const char *fmt, va_list ap) {
    if (g_color) fputs(colour, stdout);
    vprintf(fmt, ap);
    if (g_color) fputs(A_RESET, stdout);
    putchar('\n');
}

/* ââ Public print functions âââââââââââââââââââââââââââââââââââââââââââââââââ */
void apm_ok(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vprint_tag("[ OK ]", A_GREEN, fmt, ap);
    va_end(ap);
}
void apm_warn(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vprint_tag("[WARN]", A_YELLOW, fmt, ap);
    va_end(ap);
}
void apm_err(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vprint_tag("[ERR ]", A_RED, fmt, ap);
    va_end(ap);
}
void apm_info(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vprint_tag("[INFO]", A_CYAN, fmt, ap);
    va_end(ap);
}

/* ââ Banner (shown when `apm` is called with no arguments) ââââââââââââââââââ */
void apm_banner(void) {
    bool c = g_color;
    printf("\n");
    if (c) printf(A_BOLD A_CYAN);
    printf("  APM (AUR Package Manager)\n");
    if (c) printf(A_RESET);
    printf(
        "  APM is a smart tool-like package manager coded in C and Ruby\n"
        "  That scans the User Repository of Arch Linux and installs\n"
        "  based on them and their name. Basically this is built for\n"
        "  Arch Linux which is a Simple Distribution that is minimal\n"
        "  by Default. Type "
    );
    if (c) printf(A_YELLOW A_BOLD);
    printf("apm -H");
    if (c) printf(A_RESET);
    printf(" to see the guide\n\n");
    if (c) printf(A_YELLOW A_BOLD);
    printf("  !!!: ");
    if (c) printf(A_RESET A_YELLOW);
    printf("if you're not using Arch Linux this may not work\n");
    if (c) printf(A_RESET A_DIM);
    printf("  !: made by Francesco12o on Github\n\n");
    if (c) printf(A_RESET);
}

/* ââ Version ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void apm_version(void) {
    if (g_color)
        printf(A_BOLD A_GREEN "%s" A_RESET "\n", APM_VERSION_STR);
    else
        printf("%s\n", APM_VERSION_STR);
}

/* ââ Help / manual ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void apm_help(void) {
    printf("\n");
    if (g_color) printf(A_BOLD A_CYAN);
    printf("  APM â AUR Package Manager  |  ApmCC+ %s\n", APM_VERSION_STR);
    if (g_color) printf(A_RESET);
    printf("\n");
    if (g_color) printf(A_BOLD);
    printf("  USAGE\n");
    if (g_color) printf(A_RESET);
    printf(
        "    apm                     Show this info banner\n"
        "    apm install <pkg>       Search AUR and install a package\n"
        "    apm update              Update all packages (native + AUR)\n"
        "    apm remove  <pkg>       Remove an installed package\n"
        "    apm search  <query>     Search AUR for packages\n"
        "    apm info    <pkg>       Show detailed info about a package\n"
        "    apm list                List AUR packages installed by APM\n"
        "    apm clean               Clean build cache at /tmp/apm-build\n"
        "    apm -V                  Print version string\n"
        "    apm -H                  Show this help page\n"
    );
    printf("\n");
    if (g_color) printf(A_BOLD);
    printf("  OPTIONS\n");
    if (g_color) printf(A_RESET);
    printf(
        "    --noconfirm             Skip all yes/no prompts\n"
        "    --verbose               Print extra diagnostic output\n"
        "    --quiet                 Suppress non-essential output\n"
        "    --dry-run               Show what would happen, do nothing\n"
        "    --aur-only              Restrict to AUR packages only\n"
        "    --force                 Force reinstall even if up to date\n"
        "    --skippgpcheck          Pass --skippgpcheck to makepkg\n"
        "    --nocolor               Disable ANSI colour output\n"
    );
    printf("\n");
    if (g_color) printf(A_BOLD);
    printf("  EXAMPLES\n");
    if (g_color) printf(A_RESET);
    printf(
        "    apm install yay\n"
        "    apm install google-chrome --noconfirm\n"
        "    apm update\n"
        "    apm search visual-studio-code\n"
        "    apm info spotify\n"
        "    apm remove spotify\n"
    );
    printf("\n");
    if (g_color) printf(A_DIM);
    printf("  NOTE: APM uses makepkg to build AUR packages.\n"
           "  Do NOT run APM as root â sudo will be invoked when needed.\n");
    if (g_color) printf(A_RESET);
    printf("\n");
    if (g_color) printf(A_DIM);
    printf("  Author : %s   Github : %s\n"
           "  License: %s\n\n", APM_AUTHOR, APM_GITHUB, APM_LICENSE);
    if (g_color) printf(A_RESET);
}

/* ââ String helpers âââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
char *apm_trim(char *s) {
    if (!s) return s;
    while (isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)*(end-1))) end--;
    *end = '\0';
    return s;
}

/* ââ Levenshtein distance (for "did you mean") ââââââââââââââââââââââââââââââ */
int apm_levenshtein(const char *a, const char *b) {
    int la = (int)strlen(a), lb = (int)strlen(b);
    /* Allocate matrix on stack for short strings */
    if (la > 128 || lb > 128) return abs(la - lb);
    int dp[129][129];
    for (int i = 0; i <= la; i++) dp[i][0] = i;
    for (int j = 0; j <= lb; j++) dp[0][j] = j;
    for (int i = 1; i <= la; i++) {
        for (int j = 1; j <= lb; j++) {
            int cost = (tolower((unsigned char)a[i-1]) ==
                        tolower((unsigned char)b[j-1])) ? 0 : 1;
            int del = dp[i-1][j] + 1;
            int ins = dp[i][j-1] + 1;
            int sub = dp[i-1][j-1] + cost;
            dp[i][j] = del < ins ? (del < sub ? del : sub)
                                 : (ins < sub ? ins : sub);
        }
    }
    return dp[la][lb];
}

/* Return index of best matching candidate. Returns -1 if none is close. */
int apm_best_match(const char *q, const char **cands, int n) {
    int best_i = -1, best_d = INT_MAX;
    for (int i = 0; i < n; i++) {
        int d = apm_levenshtein(q, cands[i]);
        if (d < best_d) { best_d = d; best_i = i; }
    }
    return (best_d <= 5) ? best_i : -1;
}

/* ââ Interactive prompts ââââââââââââââââââââââââââââââââââââââââââââââââââââ */
bool apm_confirm(const char *q, bool def) {
    if (g_cfg.no_confirm) return def;
    if (g_color) printf(A_CYAN A_BOLD);
    printf("%s (%s): ", q, def ? "Y/n" : "y/N");
    if (g_color) printf(A_RESET);
    fflush(stdout);
    char line[16] = {0};
    if (!fgets(line, sizeof(line), stdin)) return def;
    char c = tolower((unsigned char)apm_trim(line)[0]);
    if (c == '\0') return def;
    return c == 'y';
}

int apm_select(int max, int def) {
    if (g_cfg.no_confirm) return def;
    if (g_color) printf(A_BLUE A_BOLD);
    printf("Select (Default=%d): ", def);
    if (g_color) printf(A_RESET);
    fflush(stdout);
    char line[32] = {0};
    if (!fgets(line, sizeof(line), stdin)) return def;
    char *t = apm_trim(line);
    if (*t == '\0') return def;
    int v = atoi(t);
    if (v < 1 || v > max) {
        apm_warn("Invalid selection â using default %d", def);
        return def;
    }
    return v;
}

/* ââ Arch Linux detection âââââââââââââââââââââââââââââââââââââââââââââââââââ */
bool apm_is_arch(void) {
    return access("/etc/arch-release", F_OK) == 0;
}

/* Check if a binary exists and is executable */
bool apm_has_bin(const char *b) {
    return access(b, X_OK) == 0;
}

/* ââ Filesystem helpers âââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_mkdir_p(const char *path) {
    char tmp[APM_BUF_S];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (tmp[len-1] == '/') tmp[--len] = '\0';
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    return mkdir(tmp, 0755);
}

int apm_rmrf(const char *path) {
    char cmd[APM_BUF_S];
    snprintf(cmd, sizeof(cmd), "rm -rf -- %s", path);
    return system(cmd);
}

/* ââ Command execution ââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_runcmd(const char *cmd) {
    if (g_cfg.verbose) apm_info("Running: %s", cmd);
    if (g_cfg.dry_run) { apm_info("[dry-run] would run: %s", cmd); return 0; }
    int r = system(cmd);
    if (r != 0) { apm_err("Command failed (exit %d): %s", r, cmd); }
    return r;
}

int apm_runv(const char **argv) {
    pid_t pid = fork();
    if (pid < 0) { apm_err("fork: %s", strerror(errno)); return -1; }
    if (pid == 0) {
        execvp(argv[0], (char *const *)argv);
        _exit(127);
    }
    int status;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* ââ UI helpers âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void apm_sep(void) {
    if (g_color) printf(A_DIM);
    printf("ââââââââââââââââââââââââââââââââââââââââââââââââââââââââ\n");
    if (g_color) printf(A_RESET);
}

void apm_print_pkg(const ApmPkg *p, int idx) {
    if (g_color) {
        printf(A_BOLD "[%d]" A_RESET " " A_WHITE "%s" A_RESET
               "  " A_GREEN "%s" A_RESET
               "  " A_DIM "(%d votes, %.2f pop)" A_RESET "\n",
               idx, p->name, p->version, p->num_votes, p->popularity);
        if (p->description[0])
            printf("     " A_DIM "%s" A_RESET "\n", p->description);
    } else {
        printf("[%d] %s  %s  (%d votes)\n", idx, p->name, p->version, p->num_votes);
        if (p->description[0]) printf("     %s\n", p->description);
    }
}

void apm_print_pkg_full(const ApmPkg *p) {
    apm_sep();
    if (g_color) printf(A_BOLD A_WHITE);
    printf("  Name        : %s\n", p->name);
    if (g_color) printf(A_RESET);
    printf("  Version     : %s\n", p->version);
    printf("  Description : %s\n", p->description);
    printf("  URL         : %s\n", p->url);
    printf("  Maintainer  : %s\n", p->maintainer);
    printf("  Votes       : %d\n", p->num_votes);
    printf("  Popularity  : %.4f\n", p->popularity);
    if (p->out_of_date)
        printf("  Out-of-date : " A_RED "YES" A_RESET "\n");
    if (p->ndepends > 0) {
        printf("  Depends     :");
        for (int i = 0; i < p->ndepends; i++) printf(" %s", p->depends[i]);
        printf("\n");
    }
    apm_sep();
}
