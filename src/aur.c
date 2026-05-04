/*
 * aur.c â ApmCC+ AUR API Layer
 * HTTP requests via libcurl, JSON parsing, URL encoding.
 */
#include "apm.h"

/* ââ Dynamic buffer âââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
void buf_init(Buf *b) { b->data = NULL; b->len = 0; b->cap = 0; }

void buf_free(Buf *b) { FREE(b->data); b->len = 0; b->cap = 0; }

int buf_append(Buf *b, const char *d, size_t n) {
    if (b->len + n + 1 > b->cap) {
        size_t newcap = (b->cap == 0) ? 4096 : b->cap * 2;
        while (newcap < b->len + n + 1) newcap *= 2;
        char *tmp = realloc(b->data, newcap);
        if (!tmp) return -1;
        b->data = tmp;
        b->cap  = newcap;
    }
    memcpy(b->data + b->len, d, n);
    b->len += n;
    b->data[b->len] = '\0';
    return 0;
}

/* libcurl write callback */
static size_t curl_write_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    size_t total = size * nmemb;
    Buf *b = (Buf *)userdata;
    if (buf_append(b, ptr, total) != 0) return 0;
    return total;
}

/* ââ HTTP GET âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int apm_http_get(const char *url, Buf *out) {
    CURL *h = curl_easy_init();
    if (!h) return -1;

    buf_init(out);
    curl_easy_setopt(h, CURLOPT_URL,            url);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION,  curl_write_cb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA,      out);
    curl_easy_setopt(h, CURLOPT_TIMEOUT,        APM_HTTP_TIMEOUT);
    curl_easy_setopt(h, CURLOPT_USERAGENT,      "ApmCC+/" APM_VERSION_STR);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);

    CURLcode rc = curl_easy_perform(h);
    curl_easy_cleanup(h);

    if (rc != CURLE_OK) {
        apm_err("HTTP request failed: %s", curl_easy_strerror(rc));
        buf_free(out);
        return -1;
    }
    return 0;
}

/* ââ URL encoding âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
char *url_encode(const char *s) {
    CURL *h = curl_easy_init();
    if (!h) return NULL;
    char *enc = curl_easy_escape(h, s, (int)strlen(s));
    /* Copy to heap string that caller can free() */
    char *out = enc ? strdup(enc) : NULL;
    if (enc) curl_free(enc);
    curl_easy_cleanup(h);
    return out;
}

/* ââ Minimal JSON field extractors âââââââââââââââââââââââââââââââââââââââââ */
/*
 * All extractors scan the raw JSON string for a key and pull the value.
 * This avoids pulling in an external JSON library â keeping APM minimal.
 */

/* Extract a string field: "key":"value" â value written to out */
char *json_str_field(const char *json, const char *key, char *out, size_t outsz) {
    char pat[256];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) { out[0] = '\0'; return out; }
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') {
        p++;
        size_t i = 0;
        while (*p && *p != '"' && i < outsz - 1) {
            if (*p == '\\') { p++; if (!*p) break; }
            out[i++] = *p++;
        }
        out[i] = '\0';
    } else if (*p == 'n' && strncmp(p, "null", 4) == 0) {
        out[0] = '\0';
    } else {
        out[0] = '\0';
    }
    return out;
}

int json_int_field(const char *json, const char *key, int def) {
    char pat[256]; snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) return def;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p == 'n') return def;
    return atoi(p);
}

double json_dbl_field(const char *json, const char *key, double def) {
    char pat[256]; snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) return def;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p == 'n') return def;
    return atof(p);
}

/* ââ Parse an array of strings from a JSON array field âââââââââââââââââââââ */
static char **json_str_array(const char *json, const char *key, int *count) {
    *count = 0;
    char pat[256]; snprintf(pat, sizeof(pat), "\"%s\":[", key);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    /* Quick count */
    int cap = 16;
    char **arr = malloc(cap * sizeof(char *));
    if (!arr) return NULL;
    while (*p && *p != ']') {
        while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n') p++;
        if (*p == ']') break;
        if (*p == '"') {
            p++;
            char tmp[APM_MAX_PKG] = {0};
            int i = 0;
            while (*p && *p != '"' && i < (int)sizeof(tmp)-1) {
                if (*p == '\\') { p++; if (!*p) break; }
                tmp[i++] = *p++;
            }
            if (*p == '"') p++;
            if (*count >= cap) {
                cap *= 2;
                char **t = realloc(arr, cap * sizeof(char*));
                if (!t) break;
                arr = t;
            }
            arr[(*count)++] = strdup(tmp);
        } else {
            p++;
        }
    }
    return arr;
}

/* ââ Parse one package object from JSON âââââââââââââââââââââââââââââââââââ */
static void parse_pkg_obj(const char *obj, ApmPkg *p) {
    json_str_field(obj, "Name",        p->name,        sizeof(p->name));
    json_str_field(obj, "Version",     p->version,     sizeof(p->version));
    json_str_field(obj, "Description", p->description, sizeof(p->description));
    json_str_field(obj, "URL",         p->url,         sizeof(p->url));
    json_str_field(obj, "Maintainer",  p->maintainer,  sizeof(p->maintainer));
    p->num_votes   = json_int_field(obj, "NumVotes",   0);
    p->popularity  = json_dbl_field(obj, "Popularity", 0.0);
    p->out_of_date = json_int_field(obj, "OutOfDate",  0);
    p->depends     = json_str_array(obj, "Depends",     &p->ndepends);
    p->makedepends = json_str_array(obj, "MakeDepends", &p->nmakedepends);
}

/* ââ Search result parser âââââââââââââââââââââââââââââââââââââââââââââââââââ */
int json_parse_search(const char *json, ApmResult *out) {
    out->count = 0; out->total = 0; out->pkgs = NULL;
    out->total = json_int_field(json, "resultcount", 0);
    if (out->total == 0) return 0;

    int cap = out->total < APM_MAX_RESULTS ? out->total : APM_MAX_RESULTS;
    out->pkgs = calloc(cap, sizeof(ApmPkg));
    if (!out->pkgs) return -1;

    /* Walk through each object in the results array */
    const char *results_start = strstr(json, "\"results\":[");
    if (!results_start) return 0;
    const char *p = results_start + strlen("\"results\":[");

    while (*p && out->count < cap) {
        /* Find next { */
        while (*p && *p != '{' && *p != ']') p++;
        if (!*p || *p == ']') break;
        /* Find matching } â naive but works for AUR's flat objects */
        const char *obj_start = p;
        int depth = 0;
        const char *q = p;
        while (*q) {
            if (*q == '{') depth++;
            else if (*q == '}') { depth--; if (depth == 0) { q++; break; } }
            q++;
        }
        /* Extract object string */
        size_t olen = (size_t)(q - obj_start);
        char *obj = malloc(olen + 1);
        if (!obj) break;
        memcpy(obj, obj_start, olen);
        obj[olen] = '\0';
        parse_pkg_obj(obj, &out->pkgs[out->count]);
        free(obj);
        if (out->pkgs[out->count].name[0]) out->count++;
        p = q;
    }
    return 0;
}

/* ââ Info parser âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
int json_parse_info(const char *json, ApmPkg *out) {
    memset(out, 0, sizeof(*out));
    const char *results_start = strstr(json, "\"results\":[");
    if (!results_start) return -1;
    const char *p = results_start + strlen("\"results\":[");
    while (*p && *p != '{' && *p != ']') p++;
    if (!*p || *p == ']') return -1;
    const char *obj_start = p;
    int depth = 0;
    const char *q = p;
    while (*q) {
        if (*q == '{') depth++;
        else if (*q == '}') { depth--; if (depth == 0) { q++; break; } }
        q++;
    }
    size_t olen = (size_t)(q - obj_start);
    char *obj = malloc(olen + 1);
    if (!obj) return -1;
    memcpy(obj, obj_start, olen);
    obj[olen] = '\0';
    parse_pkg_obj(obj, out);
    free(obj);
    return (out->name[0]) ? 0 : -1;
}

/* ââ Public AUR API ââââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
ApmResult apm_aur_search(const char *query) {
    ApmResult r = {0};
    char *enc = url_encode(query);
    if (!enc) return r;

    char url[APM_MAX_URL];
    snprintf(url, sizeof(url), AUR_SEARCH_URL, enc);
    free(enc);

    Buf resp; buf_init(&resp);
    if (apm_http_get(url, &resp) != 0) return r;

    json_parse_search(resp.data, &r);
    buf_free(&resp);
    return r;
}

ApmPkg *apm_aur_info(const char *name) {
    char *enc = url_encode(name);
    if (!enc) return NULL;

    char url[APM_MAX_URL];
    snprintf(url, sizeof(url), AUR_INFO_URL, enc);
    free(enc);

    Buf resp; buf_init(&resp);
    if (apm_http_get(url, &resp) != 0) return NULL;

    ApmPkg *p = apm_pkg_alloc();
    if (!p) { buf_free(&resp); return NULL; }

    if (json_parse_info(resp.data, p) != 0) {
        apm_pkg_free(p); free(p);
        buf_free(&resp);
        return NULL;
    }
    buf_free(&resp);
    return p;
}

/* ââ Memory management ââââââââââââââââââââââââââââââââââââââââââââââââââââââ */
ApmPkg *apm_pkg_alloc(void) {
    return calloc(1, sizeof(ApmPkg));
}

void apm_pkg_free(ApmPkg *p) {
    if (!p) return;
    if (p->depends)     { for (int i=0;i<p->ndepends;i++) free(p->depends[i]); free(p->depends); }
    if (p->makedepends) { for (int i=0;i<p->nmakedepends;i++) free(p->makedepends[i]); free(p->makedepends); }
}

void apm_result_free(ApmResult *r) {
    if (!r || !r->pkgs) return;
    for (int i = 0; i < r->count; i++) apm_pkg_free(&r->pkgs[i]);
    free(r->pkgs);
    r->pkgs = NULL; r->count = 0; r->total = 0;
}
