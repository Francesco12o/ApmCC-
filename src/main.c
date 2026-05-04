/*
 * main.c â ApmCC+ Entry Point
 * APM (AUR Package Manager) | ApmCC+ Project
 * Author: Francesco12o  License: MIT
 *
 * Argument parsing, command dispatch, lifecycle management.
 */
#include "apm.h"
#include <getopt.h>

/* ââ Global (defined here, extern in apm.h) ââââââââââââââââââââââââââââââââ */
/* g_cfg and g_color are defined in utils.c */

/* ââ Signal handler ââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
static void handle_sig(int sig) {
    UNUSED(sig);
    write(STDOUT_FILENO, "\n", 1);
    unlink(APM_LOCK_FILE);
    _exit(APM_ABORT);
}

/* ââ Lock helpers ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
static int lock_acquire(void) {
    int fd = open(APM_LOCK_FILE, O_CREAT | O_EXCL | O_WRONLY, 0644);
    if (fd < 0) return -1;
    char buf[32]; snprintf(buf, sizeof(buf), "%d\n", (int)getpid());
    write(fd, buf, strlen(buf));
    close(fd);
    return 0;
}
static void lock_release(void) { unlink(APM_LOCK_FILE); }

/* ââ Print short usage ââââââââââââââââââââââââââââââââââââââââââââââââââââ */
static void usage_short(void) {
    fprintf(stderr,
        "Usage: apm <command> [options]\n"
        "Commands: install, update, remove, search, info, list, clean\n"
        "Flags:    -H (help)  -V (version)\n"
        "Run 'apm -H' for full documentation.\n");
}

/* âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int main(int argc, char **argv) {
    setlocale(LC_ALL, "");
    curl_global_init(CURL_GLOBAL_ALL);

    /* Detect colour support */
    g_color = isatty(STDOUT_FILENO);

    /* No arguments â banner */
    if (argc == 1) {
        apm_banner();
        curl_global_cleanup();
        return APM_OK;
    }

    /* Signal handlers */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sig;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    /* ââ Parse global flags that can appear anywhere ââââââââââââââââââââ */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--noconfirm")   == 0) g_cfg.no_confirm = true;
        if (strcmp(argv[i], "--verbose")     == 0) g_cfg.verbose    = true;
        if (strcmp(argv[i], "--quiet")       == 0) g_cfg.quiet      = true;
        if (strcmp(argv[i], "--dry-run")     == 0) g_cfg.dry_run    = true;
        if (strcmp(argv[i], "--aur-only")    == 0) g_cfg.aur_only   = true;
        if (strcmp(argv[i], "--force")       == 0) g_cfg.force      = true;
        if (strcmp(argv[i], "--skippgpcheck")== 0) g_cfg.skip_pgp   = true;
        if (strcmp(argv[i], "--nocolor")     == 0) g_color          = false;
    }

    /* ââ Subcommand dispatch ââââââââââââââââââââââââââââââââââââââââââââ */
    const char *sub = argv[1];
    int ret = APM_OK;

    /* -V / --version */
    if (strcmp(sub, "-V") == 0 || strcmp(sub, "--version") == 0) {
        apm_version();
        goto done;
    }

    /* -H / --help */
    if (strcmp(sub, "-H") == 0 || strcmp(sub, "--help") == 0) {
        apm_help();
        goto done;
    }

    /* install */
    if (strcmp(sub, "install") == 0) {
        if (argc < 3) { apm_err("'install' requires a package name."); usage_short(); ret = APM_BADARGS; goto done; }
        if (!apm_is_arch()) apm_warn("Not Arch Linux â this may not work.");
        if (lock_acquire() != 0) { apm_err("Another APM instance is running."); ret = APM_ERR; goto done; }
        apm_mkdir_p(APM_BUILD_DIR);
        apm_mkdir_p(APM_DB_DIR);
        for (int i = 2; i < argc; i++) {
            if (argv[i][0] == '-') continue;
            int r = apm_install(argv[i]);
            if (r != APM_OK && r != APM_ABORT) ret = r;
        }
        lock_release();
        goto done;
    }

    /* update / upgrade */
    if (strcmp(sub, "update") == 0 || strcmp(sub, "upgrade") == 0) {
        if (!apm_is_arch()) apm_warn("Not Arch Linux â this may not work.");
        if (lock_acquire() != 0) { apm_err("Another APM instance is running."); ret = APM_ERR; goto done; }
        apm_mkdir_p(APM_BUILD_DIR);
        apm_mkdir_p(APM_DB_DIR);
        ret = apm_update();
        lock_release();
        goto done;
    }

    /* remove */
    if (strcmp(sub, "remove") == 0 || strcmp(sub, "uninstall") == 0) {
        if (argc < 3) { apm_err("'remove' requires a package name."); usage_short(); ret = APM_BADARGS; goto done; }
        for (int i = 2; i < argc; i++) {
            if (argv[i][0] == '-') continue;
            char cmd[APM_BUF_S];
            snprintf(cmd, sizeof(cmd), "sudo pacman -Rs %s %s",
                     g_cfg.no_confirm ? "--noconfirm" : "", argv[i]);
            int r = apm_runcmd(cmd);
            if (r != 0) ret = r;
        }
        goto done;
    }

    /* search */
    if (strcmp(sub, "search") == 0) {
        if (argc < 3) { apm_err("'search' requires a query."); usage_short(); ret = APM_BADARGS; goto done; }
        char query[APM_MAX_PKG * 4] = {0};
        for (int i = 2; i < argc; i++) {
            if (argv[i][0] == '-') continue;
            if (query[0]) strncat(query, " ", sizeof(query)-strlen(query)-1);
            strncat(query, argv[i], sizeof(query)-strlen(query)-1);
        }
        apm_info("Searching AUR for: %s", query);
        ApmResult res = apm_aur_search(query);
        if (res.count == 0) {
            apm_err("No packages found for '%s'", query);
            ret = APM_NOTFOUND;
        } else {
            apm_sep();
            for (int i = 0; i < res.count; i++) apm_print_pkg(&res.pkgs[i], i+1);
            apm_sep();
            apm_info("Found %d result(s)", res.count);
            apm_result_free(&res);
        }
        goto done;
    }

    /* info */
    if (strcmp(sub, "info") == 0) {
        if (argc < 3) { apm_err("'info' requires a package name."); usage_short(); ret = APM_BADARGS; goto done; }
        ApmPkg *p = apm_aur_info(argv[2]);
        if (!p) { apm_err("Package '%s' not found in AUR.", argv[2]); ret = APM_NOTFOUND; goto done; }
        apm_print_pkg_full(p);
        apm_pkg_free(p); free(p);
        goto done;
    }

    /* list */
    if (strcmp(sub, "list") == 0) {
        ApmPkg *list = NULL; int n = 0;
        apm_read_db(&list, &n);
        if (n == 0) { apm_info("No AUR packages tracked by APM."); goto done; }
        printf("\n" A_BOLD "  Installed AUR packages:\n\n" A_RESET);
        for (int i = 0; i < n; i++)
            printf("  " A_WHITE "%-32s" A_RESET " " A_GREEN "%s" A_RESET "\n",
                   list[i].name, list[i].version);
        printf("\n");
        apm_free_pkglist(list, n);
        goto done;
    }

    /* clean */
    if (strcmp(sub, "clean") == 0) {
        apm_info("Cleaning build cache at %s ...", APM_BUILD_DIR);
        if (!g_cfg.dry_run) {
            apm_rmrf(APM_BUILD_DIR);
            apm_mkdir_p(APM_BUILD_DIR);
        }
        apm_ok("Cache cleaned.");
        goto done;
    }

    /* Unknown subcommand */
    apm_err("Unknown command: '%s'", sub);
    usage_short();
    ret = APM_BADARGS;

done:
    curl_global_cleanup();
    return ret;
}
