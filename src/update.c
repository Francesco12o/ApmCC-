/*
 * update.c â ApmCC+ Package Update
 * Update native packages via pacman -Syu and AUR packages via APM.
 */
#include "apm.h"
#include <ctype.h>

/* ââ Read the local APM installed-package database âââââââââââââââââââââââââ */
int apm_read_db(ApmPkg **out, int *n) {
    *out = NULL; *n = 0;
    FILE *f = fopen(APM_DB_FILE, "r");
    if (!f) return 0; /* No DB yet â no AUR packages installed */

    int cap = 16;
    ApmPkg *list = malloc(cap * sizeof(ApmPkg));
    if (!list) { fclose(f); return -1; }

    char line[APM_BUF_S];
    while (fgets(line, sizeof(line), f)) {
        char *p = apm_trim(line);
        if (!*p || *p == '#') continue;
        if (*n >= cap) {
            cap *= 2;
            ApmPkg *t = realloc(list, cap * sizeof(ApmPkg));
            if (!t) break;
            list = t;
        }
        memset(&list[*n], 0, sizeof(ApmPkg));
        sscanf(p, "%255s %63s", list[*n].name, list[*n].version);
        if (list[*n].name[0]) (*n)++;
    }
    fclose(f);
    *out = list;
    return 0;
}

void apm_free_pkglist(ApmPkg *list, int n) {
    if (!list) return;
    for (int i = 0; i < n; i++) apm_pkg_free(&list[i]);
    free(list);
}

/* ââ Simple version comparison âââââââââââââââââââââââââââââââââââââââââââââ */
/*
 * Returns: -1 if a < b, 0 if equal, 1 if a > b
 * Handles epoch:version-pkgrel  e.g. "2:1.5.0-1"
 */
int apm_ver_cmp(const char *a, const char *b) {
    /* Strip epoch */
    const char *ca = strchr(a, ':'); if (ca) ca++; else ca = a;
    const char *cb = strchr(b, ':'); if (cb) cb++; else cb = b;

    while (*ca && *cb) {
        /* Skip non-alphanumeric */
        while (*ca && !isalnum((unsigned char)*ca)) ca++;
        while (*cb && !isalnum((unsigned char)*cb)) cb++;

        /* Numeric segment? */
        if (isdigit((unsigned char)*ca) && isdigit((unsigned char)*cb)) {
            long va = strtol(ca, (char**)&ca, 10);
            long vb = strtol(cb, (char**)&cb, 10);
            if (va != vb) return (va < vb) ? -1 : 1;
        } else {
            /* Alpha segment */
            while (*ca && isalpha((unsigned char)*ca) &&
                   *cb && isalpha((unsigned char)*cb)) {
                int d = tolower((unsigned char)*ca) - tolower((unsigned char)*cb);
                if (d) return (d < 0) ? -1 : 1;
                ca++; cb++;
            }
            if (isalpha((unsigned char)*ca) && !isalpha((unsigned char)*cb)) return  1;
            if (!isalpha((unsigned char)*ca) && isalpha((unsigned char)*cb)) return -1;
        }
    }
    if (*ca) return  1;
    if (*cb) return -1;
    return 0;
}

bool apm_newer(const char *cand, const char *cur) {
    return apm_ver_cmp(cand, cur) > 0;
}

/* ââ Update native (core/extra/community) packages via pacman ââââââââââââââ */
int apm_update_native(void) {
    apm_info("Updating native packages (pacman -Syu) ...");
    char cmd[APM_BUF_S];
    snprintf(cmd, sizeof(cmd),
             "sudo pacman -Syu %s",
             g_cfg.no_confirm ? "--noconfirm" : "");
    return apm_runcmd(cmd);
}

/* ââ Check and rebuild outdated AUR packages âââââââââââââââââââââââââââââââ */
int apm_update_aur(void) {
    ApmPkg *installed = NULL;
    int count = 0;
    if (apm_read_db(&installed, &count) != 0 || count == 0) {
        apm_info("No AUR packages tracked by APM.");
        return APM_OK;
    }

    apm_info("Checking %d AUR package(s) for updates ...", count);
    int updated = 0, failed = 0;

    for (int i = 0; i < count; i++) {
        ApmPkg *loc = &installed[i];
        if (!loc->name[0]) continue;

        ApmPkg *remote = apm_aur_info(loc->name);
        if (!remote) {
            apm_warn("Could not fetch info for '%s' â skipping", loc->name);
            continue;
        }

        if (apm_newer(remote->version, loc->version)) {
            printf("  " A_BOLD "%s" A_RESET "  " A_RED "%s" A_RESET
                   " â " A_GREEN "%s" A_RESET "\n",
                   loc->name, loc->version, remote->version);

            char q[APM_BUF_S];
            snprintf(q, sizeof(q), "Upgrade %s?", loc->name);
            if (apm_confirm(q, true)) {
                char build_path[APM_BUF_S];
                snprintf(build_path, sizeof(build_path),
                         "%s/%s", APM_BUILD_DIR, loc->name);
                apm_mkdir_p(APM_BUILD_DIR);
                if (apm_clone_aur(loc->name, build_path) == 0 &&
                    apm_makepkg(build_path)             == 0) {
                    /* Update local DB version */
                    strncpy(loc->version, remote->version, sizeof(loc->version)-1);
                    updated++;
                } else {
                    apm_err("Failed to upgrade '%s'", loc->name);
                    failed++;
                }
            }
        } else {
            if (g_cfg.verbose)
                apm_info("%s is up to date (%s)", loc->name, loc->version);
        }

        apm_pkg_free(remote);
        free(remote);
    }

    /* Rewrite DB with updated versions */
    if (updated > 0) {
        FILE *f = fopen(APM_DB_FILE, "w");
        if (f) {
            for (int i = 0; i < count; i++) {
                if (installed[i].name[0])
                    fprintf(f, "%s %s\n", installed[i].name, installed[i].version);
            }
            fclose(f);
        }
        apm_ok("Upgraded %d AUR package(s).", updated);
    } else if (failed == 0) {
        apm_ok("All AUR packages are up to date.");
    }

    if (failed > 0) apm_warn("%d package(s) failed to upgrade.", failed);

    apm_free_pkglist(installed, count);
    return (failed > 0) ? APM_ERR : APM_OK;
}

/* ââ Top-level update entry point ââââââââââââââââââââââââââââââââââââââââââ */
int apm_update(void) {
    printf("\n");
    apm_sep();
    if (g_color) printf(A_BOLD A_CYAN);
    printf("  APM â System Update\n");
    if (g_color) printf(A_RESET);
    apm_sep();

    int r = APM_OK;

    if (!g_cfg.aur_only) {
        int rn = apm_update_native();
        if (rn != 0) { apm_warn("Native update had issues."); r = rn; }
    }

    int ra = apm_update_aur();
    if (ra != 0) r = ra;

    printf("\n");
    if (r == APM_OK)
        apm_ok("System is fully up to date.");
    else
        apm_warn("Update completed with some issues â check output above.");
    printf("\n");
    return r;
}
