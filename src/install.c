/*
 * install.c â ApmCC+ Package Installation
 * AUR clone â makepkg build â pacman install + dependency resolution.
 */
#include "apm.h"

/* ââ Check if a package is already installed via pacman âââââââââââââââââââ */
bool apm_installed(const char *name) {
    char cmd[APM_BUF_S];
    snprintf(cmd, sizeof(cmd), "pacman -Q %s > /dev/null 2>&1", name);
    return system(cmd) == 0;
}

/* ââ Install a native pacman package âââââââââââââââââââââââââââââââââââââââ */
int apm_install_native(const char *pkg) {
    char cmd[APM_BUF_M];
    snprintf(cmd, sizeof(cmd), "sudo pacman -S --needed %s %s",
             g_cfg.no_confirm ? "--noconfirm" : "", pkg);
    return apm_runcmd(cmd);
}

/* ââ Clone a package from the AUR ââââââââââââââââââââââââââââââââââââââââââ */
int apm_clone_aur(const char *name, const char *dest) {
    /* Remove stale build dir if present */
    apm_rmrf(dest);

    char url[APM_MAX_URL];
    snprintf(url, sizeof(url), AUR_GIT_URL, name);

    const char *argv[] = { GIT_BIN, "clone", "--depth=1", url, dest, NULL };
    apm_info("Cloning %s from AUR ...", name);
    int r = apm_runv(argv);
    if (r != 0) {
        apm_err("Failed to clone AUR package '%s'", name);
    }
    return r;
}

/* ââ Run makepkg inside a build directory âââââââââââââââââââââââââââââââââââ */
int apm_makepkg(const char *dir) {
    /* Build the makepkg argument list */
    char cmd[APM_BUF_M];
    snprintf(cmd, sizeof(cmd),
             "cd %s && %s -si %s %s %s",
             dir, MAKEPKG_BIN,
             g_cfg.no_confirm  ? "--noconfirm"   : "",
             g_cfg.skip_pgp    ? "--skippgpcheck" : "",
             g_cfg.force       ? "--force"        : "");
    apm_info("Building package with makepkg ...");
    int r = apm_runcmd(cmd);
    if (r != 0) apm_err("makepkg failed (exit %d)", r);
    return r;
}

/* ââ Resolve dependencies: install missing native deps first ââââââââââââââââ */
int apm_resolve_deps(const ApmPkg *p) {
    int failed = 0;
    for (int i = 0; i < p->ndepends; i++) {
        /* Strip version constraints: pkg>=1.0 â pkg */
        char dep[APM_MAX_PKG];
        strncpy(dep, p->depends[i], sizeof(dep)-1);
        dep[sizeof(dep)-1] = '\0';
        char *cut;
        if ((cut = strpbrk(dep, ">=<"))) *cut = '\0';

        if (apm_installed(dep)) continue;
        apm_info("Installing dependency: %s", dep);
        if (apm_install_native(dep) != 0) {
            apm_warn("Could not install native dep '%s' â will try anyway", dep);
            failed++;
        }
    }
    return failed;
}

/* ââ Record installed AUR package in local DB âââââââââââââââââââââââââââââââ */
int apm_record(const ApmPkg *p) {
    apm_mkdir_p(APM_DB_DIR);
    FILE *f = fopen(APM_DB_FILE, "a");
    if (!f) return -1;
    fprintf(f, "%s %s\n", p->name, p->version);
    fclose(f);
    return 0;
}

/* ââ Full AUR package install âââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_install_aur(const ApmPkg *p) {
    /* Prepare build directory */
    char build_path[APM_BUF_S];
    snprintf(build_path, sizeof(build_path), "%s/%s", APM_BUILD_DIR, p->name);

    apm_mkdir_p(APM_BUILD_DIR);

    /* 1. Resolve dependencies */
    if (p->ndepends > 0) {
        apm_info("Resolving %d dependencies ...", p->ndepends);
        apm_resolve_deps(p);
    }

    /* 2. Clone from AUR */
    if (apm_clone_aur(p->name, build_path) != 0)
        return APM_BUILDFAIL;

    /* 3. makepkg -si */
    if (apm_makepkg(build_path) != 0)
        return APM_BUILDFAIL;

    /* 4. Record in local DB */
    apm_record(p);

    if (g_color) printf(A_BOLD A_GREEN "\nDone.\n" A_RESET);
    else         printf("\nDone.\n");

    return APM_OK;
}

/* ââ Present search results and prompt user to pick one ââââââââââââââââââââ */
int apm_pick_and_install(ApmResult *r, const char *query, const ApmCfg *cfg) {
    UNUSED(cfg);
    printf("\n");
    if (g_color) printf(A_BOLD A_CYAN);
    printf("Packages found â %d package(s) available:\n\n", r->count);
    if (g_color) printf(A_RESET);

    for (int i = 0; i < r->count; i++)
        apm_print_pkg(&r->pkgs[i], i + 1);

    printf("\n");
    if (g_color) printf(A_BOLD);
    printf("Select package you want to install:\n");
    if (g_color) printf(A_RESET);

    int sel = apm_select(r->count, 1);
    ApmPkg *chosen = &r->pkgs[sel - 1];

    printf("\n");
    char q[APM_BUF_S];
    snprintf(q, sizeof(q),
             "Do you want to install " A_WHITE "%s" A_RESET " ?", chosen->name);
    if (!apm_confirm(q, true)) {
        if (g_color) printf(A_BOLD A_YELLOW "\nAbort.\n" A_RESET);
        else         printf("\nAbort.\n");
        return APM_ABORT;
    }

    printf("\n");
    return apm_install_aur(chosen);
}

/* ââ Top-level install entry point âââââââââââââââââââââââââââââââââââââââââââ */
int apm_install(const char *pkgname) {
    apm_info("Searching for '%s' ...", pkgname);

    ApmResult res = apm_aur_search(pkgname);

    if (res.count == 0) {
        /* "Did you mean?" â collect candidate names from a broader search */
        /* For now, just report not found */
        if (g_color)
            printf(A_RED A_BOLD
                   "\nE: No actual package found for '%s'\n" A_RESET,
                   pkgname);
        else
            printf("\nE: No actual package found for '%s'\n", pkgname);

        /* Attempt a partial-name suggestion using levenshtein on the query */
        char broader[APM_MAX_PKG];
        /* Use first 4 chars as a looser search */
        snprintf(broader, sizeof(broader), "%.*s", 4, pkgname);
        ApmResult suggest = apm_aur_search(broader);
        if (suggest.count > 0) {
            const char **names = malloc(suggest.count * sizeof(char*));
            if (names) {
                for (int i = 0; i < suggest.count; i++)
                    names[i] = suggest.pkgs[i].name;
                int best = apm_best_match(pkgname, names, suggest.count);
                if (best >= 0)
                    printf("   Did you mean: " A_BOLD "%s" A_RESET "?\n\n",
                           suggest.pkgs[best].name);
                free(names);
            }
            apm_result_free(&suggest);
        }
        return APM_NOTFOUND;
    }

    int r = apm_pick_and_install(&res, pkgname, &g_cfg);
    apm_result_free(&res);
    return r;
}
