/*****************************************************************************
 * ljtweb.c: LJT-Classical web server (library browsing and audio streaming)
 *****************************************************************************
 * Copyright (C) 2026 the LJT-Classical project
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

/*
 * A small HTTP/1.1 server that lets a browser (typically on a phone) browse
 * the classical music library and play the tracks.  VLC's own httpd cannot do
 * this: it has no Range support and builds every response in memory.
 *
 *   GET /api/login | /api/logout     start / end a session (cookie)
 *   GET /api/ping
 *   GET /api/composers | /api/conductors | /api/ensembles
 *   GET /api/composers/<id>/works
 *   GET /api/{composers,conductors,ensembles,works}/<id>/tracks
 *   POST /api/playlists/new?name=<name>
 *   POST /api/playlists/<id>/append?tracks=<id>,<id>,...   (at most 500)
 *   GET /api/radio/stations | next | another | why   (radio mode: what to play, and why)
 *   POST /api/radio/station?name=&genre=&composer=&category= | remove?station=
 *   POST /api/radio/event?media=&work=&station=&action=&percent= | rate?media=&stars= | mood?value=
 *   GET /api/radio/mood   (the declared mood, 0 to 6, and the seconds before it lapses)
 *   GET /media/<track id>            audio, with Range support
 *   GET /art/<track id>[?size=small] artwork of a track
 *   GET /<anything else>             static files of the web app
 *
 * Security rules:
 *  - the library, media and artwork need the password: either HTTP Basic (the
 *    user name is ignored) or the session cookie that GET /api/login hands out
 *    in exchange for it. Only the app's own files are public, so that it can
 *    show a sign-in page;
 *  - media and artwork are only ever looked up by media-library id, never by
 *    a path given by the client; static files are limited to one directory
 *    and to a strict set of characters in their names;
 *  - the only requests that change anything are the POSTs: the playlist ones
 *    and adding or removing a radio station are off unless "Let the web app
 *    change playlists and radio stations" is ticked; the other radio one only
 *    appends to the listening history. All take no body, need the
 *    password or session like everything else, and a header that a page on
 *    another site cannot send (cross-site forms and images cannot);
 *  - the server is off unless enabled and refuses to start without a password;
 *  - the password is kept only as a salted PBKDF2 hash ("ljtweb-password-hash"):
 *    a password typed in Preferences (or given on the command line) is converted
 *    the next time the server starts or LJT-Classical launches, and removed;
 *  - a client address that fails to sign in several times is refused for a while,
 *    and only one password check runs at a time;
 *  - every response carries headers that keep other sites from framing the app,
 *    leaking its address, or running scripts the app did not ship.
 */

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <assert.h>
#include <stdarg.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef HAVE_UNISTD_H
# include <unistd.h>
#endif
#ifdef _WIN32
# include <io.h>
#else
# include <poll.h>
#endif

#include <vlc_common.h>
#include <vlc_plugin.h>
#include <vlc_interface.h>
#include <vlc_threads.h>
#include <vlc_network.h>
#include <vlc_tls.h>
#include <vlc_interrupt.h>
#include <vlc_poll.h>
#include <vlc_fs.h>
#include <vlc_url.h>
#include <vlc_strings.h>
#include <vlc_memstream.h>
#include <vlc_rand.h>
#include <vlc_configuration.h>
#include <vlc_media_library.h>
#include <gcrypt.h>
#include <vlc_gcrypt.h>

#define MAX_CONNECTIONS   32
#define MAX_REQUEST_SIZE  8192
#define IDLE_TIMEOUT_MS   30000   /* waiting for a new request */
#define READ_TIMEOUT_MS   10000   /* the rest of a request */
#define WRITE_TIMEOUT_MS  60000   /* a client that stops reading */
#define FILE_CHUNK        (32 * 1024)

typedef struct conn conn_t;

#define MAX_SESSIONS   32
#define SESSION_DAYS   30
#define COOKIE_NAME    "ljtsid"

struct session
{
    char token[33];             /* 32 hex digits, empty when unused */
    vlc_tick_t expires;
};

#define MAX_TRACKED      64     /* client addresses remembered for throttling */
#define MAX_FAILS         8     /* wrong passwords tolerated ... */
#define FAIL_WINDOW_S   600     /* ... within this many seconds ... */
#define LOCKOUT_S       300     /* ... before the address is refused this long */

struct attempt
{
    char addr[64];              /* numeric peer address, empty when unused */
    unsigned fails;
    vlc_tick_t first;           /* time of the first failure counted */
    vlc_tick_t blocked_until;
};

struct intf_sys_t
{
    vlc_thread_t thread;
    bool running;               /* listening (thread started) */
    vlc_mutex_t control;        /* serialises start / stop requests */
    int *fds;
    char *hash;                 /* "pbkdf2-sha512$iterations$salt$hash" */
    char *root;                 /* directory of the web app, may not exist */
    vlc_mutex_t lock;
    conn_t *conns;
    unsigned nconns;
    struct session sessions[MAX_SESSIONS];   /* protected by lock */
    vlc_mutex_t kdf;            /* one password check at a time */
    struct attempt attempts[MAX_TRACKED];    /* protected by lock */
};

struct conn
{
    conn_t *next;
    vlc_thread_t thread;
    intf_thread_t *intf;
    vlc_tls_t *tls;
    char peer[64];              /* numeric address of the client */
    atomic_bool done;
};

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static const char *MimeOf(const char *name)
{
    static const struct { const char *ext, *mime; } map[] = {
        { "mp3", "audio/mpeg" },  { "flac", "audio/flac" },
        { "m4a", "audio/mp4" },   { "m4b", "audio/mp4" },
        { "aac", "audio/aac" },   { "ogg", "audio/ogg" },
        { "oga", "audio/ogg" },   { "opus", "audio/ogg" },
        { "wav", "audio/wav" },   { "weba", "audio/webm" },
        { "html", "text/html; charset=utf-8" },
        { "css", "text/css; charset=utf-8" },
        { "js", "text/javascript; charset=utf-8" },
        { "mjs", "text/javascript; charset=utf-8" },
        { "json", "application/json" },
        { "webmanifest", "application/manifest+json" },
        { "svg", "image/svg+xml" },
        { "png", "image/png" },   { "jpg", "image/jpeg" },
        { "jpeg", "image/jpeg" }, { "webp", "image/webp" },
        { "gif", "image/gif" },   { "ico", "image/x-icon" },
        { "txt", "text/plain; charset=utf-8" },
    };
    const char *dot = strrchr(name, '.');
    if (dot == NULL)
        return NULL;
    for (size_t i = 0; i < ARRAY_SIZE(map); i++)
        if (!strcasecmp(dot + 1, map[i].ext))
            return map[i].mime;
    return NULL;
}

static bool IsAudioMime(const char *mime)
{
    return mime != NULL && !strncmp(mime, "audio/", 6);
}

/* Constant-time comparison, so the password cannot be guessed byte by byte. */
static bool SecretEquals(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    unsigned char diff = la != lb;
    for (size_t i = 0; i < la; i++)
        diff |= (unsigned char)a[i] ^ (unsigned char)b[i % (lb ? lb : 1)];
    return diff == 0;
}

/* ------------------------------------------------------------------ */
/* Password storage: a salted PBKDF2 hash, never the password itself    */
/* ------------------------------------------------------------------ */

#define HASH_PREFIX     "pbkdf2-sha512$"
#define HASH_ITER       210000      /* OWASP's figure for PBKDF2-HMAC-SHA512 */
#define HASH_SALT       16
#define HASH_LEN        64
#define HASH_TEXT_MAX   (sizeof (HASH_PREFIX) + 16 + 2 * HASH_SALT + 2 * HASH_LEN)

static void Wipe(void *p, size_t n)
{
    volatile unsigned char *v = p;
    while (n--)
        *v++ = 0;
}

static void ToHex(const unsigned char *in, size_t n, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++)
    {
        out[2 * i] = digits[in[i] >> 4];
        out[2 * i + 1] = digits[in[i] & 15];
    }
    out[2 * n] = '\0';
}

static int HexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Exactly 2 * n lower-case hex digits, then the end of the string. */
static int FromHex(const char *in, size_t n, unsigned char *out)
{
    if (strlen(in) != 2 * n)
        return -1;
    for (size_t i = 0; i < n; i++)
    {
        int hi = HexDigit(in[2 * i]), lo = HexDigit(in[2 * i + 1]);
        if (hi < 0 || lo < 0)
            return -1;
        out[i] = (unsigned char)(hi << 4 | lo);
    }
    return 0;
}

static bool Derive(const char *password, const unsigned char *salt,
                   unsigned long iterations, unsigned char *key)
{
    vlc_gcrypt_init();
    return gcry_kdf_derive(password, strlen(password), GCRY_KDF_PBKDF2,
                           GCRY_MD_SHA512, salt, HASH_SALT, iterations,
                           HASH_LEN, key) == 0;
}

/* Writes "pbkdf2-sha512$<iterations>$<salt hex>$<hash hex>" to out. */
static int HashPassword(const char *password, char *out, size_t size)
{
    unsigned char salt[HASH_SALT], key[HASH_LEN];
    char salt_hex[2 * HASH_SALT + 1], key_hex[2 * HASH_LEN + 1];

    vlc_rand_bytes(salt, sizeof (salt));
    if (!Derive(password, salt, HASH_ITER, key))
        return -1;
    ToHex(salt, sizeof (salt), salt_hex);
    ToHex(key, sizeof (key), key_hex);
    Wipe(key, sizeof (key));
    int n = snprintf(out, size, HASH_PREFIX "%u$%s$%s", (unsigned)HASH_ITER,
                     salt_hex, key_hex);
    return n < 0 || (size_t)n >= size ? -1 : 0;
}

static bool VerifyPassword(const char *password, const char *stored)
{
    if (strncmp(stored, HASH_PREFIX, strlen(HASH_PREFIX)))
        return false;
    const char *p = stored + strlen(HASH_PREFIX);
    char *end;
    unsigned long iterations = strtoul(p, &end, 10);
    /* a damaged or tampered setting must not make every check take forever */
    if (end == p || *end != '$' || iterations < 1000 || iterations > 5000000)
        return false;
    p = end + 1;
    const char *dollar = strchr(p, '$');
    if (dollar == NULL || (size_t)(dollar - p) != 2 * HASH_SALT)
        return false;

    char salt_hex[2 * HASH_SALT + 1];
    memcpy(salt_hex, p, 2 * HASH_SALT);
    salt_hex[2 * HASH_SALT] = '\0';
    unsigned char salt[HASH_SALT], want[HASH_LEN], got[HASH_LEN];
    if (FromHex(salt_hex, HASH_SALT, salt) || FromHex(dollar + 1, HASH_LEN, want))
        return false;
    if (!Derive(password, salt, iterations, got))
        return false;

    unsigned char diff = 0;
    for (size_t i = 0; i < HASH_LEN; i++)
        diff |= got[i] ^ want[i];
    Wipe(got, sizeof (got));
    return diff == 0;
}

/* The stored hash of the password. A plain password typed in Preferences (or
 * given with --ljtweb-password) is first turned into a hash and removed from
 * the settings. Returns a new string, or NULL when no password is set. */
static char *StoredHash(vlc_object_t *obj)
{
    char *plain = var_InheritString(obj, "ljtweb-password");
    if (plain != NULL && plain[0] != '\0')
    {
        char hash[HASH_TEXT_MAX];
        if (HashPassword(plain, hash, sizeof (hash)) == 0)
        {
            config_PutPsz("ljtweb-password-hash", hash);
            config_PutPsz("ljtweb-password", "");
            config_SaveConfigFile(obj);
        }
        else
            msg_Err(obj, "cannot hash the web server password");
    }
    if (plain != NULL)
    {
        Wipe(plain, strlen(plain));
        free(plain);
    }

    char *hash = var_InheritString(obj, "ljtweb-password-hash");
    if (hash != NULL && hash[0] == '\0')
    {
        free(hash);
        hash = NULL;
    }
    return hash;
}

static bool ParseId(const char *s, int64_t *id)
{
    if (*s == '\0' || strlen(s) > 18)
        return false;
    int64_t v = 0;
    for (; *s; s++)
    {
        if (*s < '0' || *s > '9')
            return false;
        v = v * 10 + (*s - '0');
    }
    *id = v;
    return true;
}

/* Waits until the socket is readable. */
static int WaitReadable(vlc_tls_t *tls, int timeout_ms)
{
    struct pollfd ufd = { .fd = vlc_tls_GetFD(tls), .events = POLLIN };
    int ret = vlc_poll_i11e(&ufd, 1, timeout_ms);
    if (ret <= 0)
        return -1;
    return 0;
}

static int WaitWritable(vlc_tls_t *tls, int timeout_ms)
{
    struct pollfd ufd = { .fd = vlc_tls_GetFD(tls), .events = POLLOUT };
    int ret = vlc_poll_i11e(&ufd, 1, timeout_ms);
    return ret > 0 ? 0 : -1;
}

static int SendAll(vlc_tls_t *tls, const void *data, size_t len)
{
    const char *p = data;
    while (len > 0)
    {
        if (WaitWritable(tls, WRITE_TIMEOUT_MS))
            return -1;
        ssize_t n = vlc_tls_Write(tls, p, len);
        if (n <= 0)
            return -1;
        p += n;
        len -= n;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Responses                                                           */
/* ------------------------------------------------------------------ */

typedef struct
{
    const char *method;     /* "GET", "HEAD" or "POST" */
    bool head;
    bool post;
    bool xhr;               /* has an X-Requested-With header */
    bool https;             /* a TLS-terminating proxy said so (X-Forwarded-Proto) */
    const char *peer;       /* numeric address of the client */
    bool keepalive;
    const char *range;      /* value of the Range header or NULL */
    const char *auth;       /* Authorization header or NULL */
    const char *cookie;     /* Cookie header or NULL */
} request_t;

/* Sent with every response. The app is one origin: its own script and styles,
 * images and audio from itself (or blob:/data: for artwork), no frames, no
 * plug-ins, no other site's content, and no referrer when following a link. */
#define SECURITY_HEADERS \
    "Content-Security-Policy: default-src 'self'; img-src 'self' data: blob:; " \
        "media-src 'self' blob:; object-src 'none'; base-uri 'none'; " \
        "form-action 'self'; frame-ancestors 'none'\r\n" \
    "X-Frame-Options: DENY\r\n" \
    "Referrer-Policy: no-referrer\r\n" \
    "Cross-Origin-Resource-Policy: same-origin\r\n" \
    "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\n"

static int SendHead(vlc_tls_t *tls, const request_t *rq, int code,
                    const char *reason, const char *ctype, int64_t length,
                    const char *extra, bool nostore)
{
    char head[2048];
    int n = snprintf(head, sizeof (head),
        "HTTP/1.1 %d %s\r\n"
        "Server: LJT-Classical\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %" PRId64 "\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        SECURITY_HEADERS
        "%s"
        "%s"
        "Connection: %s\r\n"
        "\r\n",
        code, reason, ctype, length,
        nostore ? "Cache-Control: no-store\r\n" : "Cache-Control: no-cache\r\n",
        extra ? extra : "",
        rq->keepalive ? "keep-alive" : "close");
    if (n < 0 || (size_t)n >= sizeof (head))
        return -1;
    return SendAll(tls, head, n);
}

static int SendBody(vlc_tls_t *tls, const request_t *rq, int code,
                    const char *reason, const char *ctype, const char *body,
                    size_t len, const char *extra, bool nostore)
{
    if (SendHead(tls, rq, code, reason, ctype, len, extra, nostore))
        return -1;
    if (!rq->head && len > 0)
        return SendAll(tls, body, len);
    return 0;
}

static int SendError(vlc_tls_t *tls, const request_t *rq, int code,
                     const char *reason, const char *extra)
{
    char body[128];
    int n = snprintf(body, sizeof (body), "{\"error\":\"%s\"}", reason);
    return SendBody(tls, rq, code, reason, "application/json", body, n,
                    extra, true);
}

/* ------------------------------------------------------------------ */
/* Files                                                               */
/* ------------------------------------------------------------------ */

/* Parses a single "bytes=a-b" range. Returns 0 (whole file), 1 (partial,
 * first and last are set) or -1 (not satisfiable). */
static int ParseRange(const char *h, int64_t size, int64_t *first, int64_t *last)
{
    if (h == NULL)
        return 0;
    if (strncasecmp(h, "bytes=", 6))
        return 0;                   /* unknown unit: ignore the header */
    h += 6;
    if (strchr(h, ','))
        return 0;                   /* several ranges: send everything */

    char *end;
    int64_t a, b;
    if (*h == '-')
    {                               /* suffix: the last N bytes */
        errno = 0;
        b = strtoll(h + 1, &end, 10);
        if (errno || end == h + 1 || *end != '\0' || b <= 0)
            return -1;
        if (b > size)
            b = size;
        *first = size - b;
        *last = size - 1;
        return size > 0 ? 1 : -1;
    }
    errno = 0;
    a = strtoll(h, &end, 10);
    if (errno || end == h || *end != '-' || a < 0)
        return -1;
    if (end[1] == '\0')
        b = size - 1;
    else
    {
        char *end2;
        b = strtoll(end + 1, &end2, 10);
        if (errno || *end2 != '\0' || b < a)
            return -1;
    }
    if (a >= size)
        return -1;
    if (b >= size)
        b = size - 1;
    *first = a;
    *last = b;
    return 1;
}

static void CloseFd(void *fd)
{
    vlc_close((int)(intptr_t)fd);
}

static int SendFile(vlc_tls_t *tls, const request_t *rq, const char *path,
                    const char *mime, bool cache)
{
    struct stat st;
    if (vlc_stat(path, &st) || !S_ISREG(st.st_mode))
        return SendError(tls, rq, 404, "Not Found", NULL);

    int64_t size = st.st_size, first = 0, last = size - 1;
    int part = ParseRange(rq->range, size, &first, &last);
    if (part < 0)
    {
        char extra[64];
        snprintf(extra, sizeof (extra), "Content-Range: bytes */%" PRId64 "\r\n", size);
        return SendError(tls, rq, 416, "Range Not Satisfiable", extra);
    }

    int fd = vlc_open(path, O_RDONLY);
    if (fd == -1)
        return SendError(tls, rq, 404, "Not Found", NULL);

    int ret = -1;
    char extra[160];
    char buf[FILE_CHUNK];
    int64_t length = size > 0 ? last - first + 1 : 0;
    snprintf(extra, sizeof (extra), "Accept-Ranges: bytes\r\n");
    if (part == 1)
        snprintf(extra, sizeof (extra),
                 "Accept-Ranges: bytes\r\n"
                 "Content-Range: bytes %" PRId64 "-%" PRId64 "/%" PRId64 "\r\n",
                 first, last, size);

    vlc_cleanup_push(CloseFd, (void *)(intptr_t)fd);
    if (SendHead(tls, rq, part == 1 ? 206 : 200,
                 part == 1 ? "Partial Content" : "OK", mime, length, extra,
                 !cache))
        goto out;
    if (rq->head || length == 0)
    {
        ret = 0;
        goto out;
    }
    if (first > 0 && lseek(fd, first, SEEK_SET) == (off_t)-1)
        goto out;

    int64_t left = length;
    ret = 0;
    while (left > 0)
    {
        size_t want = left < FILE_CHUNK ? (size_t)left : FILE_CHUNK;
        ssize_t n = read(fd, buf, want);
        if (n <= 0 || SendAll(tls, buf, n))
        {
            ret = -1;           /* file shrank or client left: drop the link */
            break;
        }
        left -= n;
    }
out:
    vlc_cleanup_pop();
    vlc_close(fd);
    return ret;
}

/* Chooses the thumbnail to serve among the sizes a library item has. */
static const char *ThumbMrl(const vlc_ml_thumbnail_t *t, bool small)
{
    const vlc_ml_thumbnail_t *pick = &t[small ? VLC_ML_THUMBNAIL_SMALL : VLC_ML_THUMBNAIL_BANNER];
    if (pick->i_status != VLC_ML_THUMBNAIL_STATUS_AVAILABLE)
        pick = &t[small ? VLC_ML_THUMBNAIL_BANNER : VLC_ML_THUMBNAIL_SMALL];
    return pick->i_status == VLC_ML_THUMBNAIL_STATUS_AVAILABLE ? pick->psz_mrl : NULL;
}

static bool HasThumb(const vlc_ml_thumbnail_t *t)
{
    return ThumbMrl(t, true) != NULL;
}

/* Maps a media-library track id to the path of its main file. */
static char *TrackPath(intf_thread_t *intf, int64_t id)
{
    vlc_medialibrary_t *ml = vlc_ml_instance_get(intf);
    if (ml == NULL)
        return NULL;
    vlc_ml_media_t *m = vlc_ml_get_media(ml, id);
    if (m == NULL)
        return NULL;

    const char *mrl = NULL;
    if (m->i_type == VLC_ML_MEDIA_TYPE_AUDIO && m->p_files != NULL)
        for (size_t i = 0; i < m->p_files->i_nb_items; i++)
            if (m->p_files->p_items[i].i_type == VLC_ML_FILE_TYPE_MAIN)
            {
                mrl = m->p_files->p_items[i].psz_mrl;
                break;
            }
    char *path = NULL;
    if (mrl != NULL && !strncasecmp(mrl, "file://", 7))
        path = vlc_uri2path(mrl);
    vlc_ml_release(m);
    return path;
}

/* Maps an artwork request ("track", "album", "artist", "genre" or
 * "playlist" and an id) to the path of the image file. */
static char *ArtPath(intf_thread_t *intf, const char *kind, int64_t id, bool small)
{
    vlc_medialibrary_t *ml = vlc_ml_instance_get(intf);
    if (ml == NULL)
        return NULL;

    char *mrl = NULL;
    if (!strcmp(kind, "track"))
    {
        vlc_ml_media_t *m = vlc_ml_get_media(ml, id);
        if (m != NULL)
        {
            const char *t = ThumbMrl(m->thumbnails, small);
            mrl = t ? strdup(t) : NULL;
            vlc_ml_release(m);
        }
    }
    else if (!strcmp(kind, "album"))
    {
        vlc_ml_album_t *x = vlc_ml_get_album(ml, id);
        if (x != NULL)
        {
            const char *t = ThumbMrl(x->thumbnails, small);
            mrl = t ? strdup(t) : NULL;
            vlc_ml_release(x);
        }
    }
    else if (!strcmp(kind, "artist"))
    {
        vlc_ml_artist_t *x = vlc_ml_get_artist(ml, id);
        if (x != NULL)
        {
            const char *t = ThumbMrl(x->thumbnails, small);
            mrl = t ? strdup(t) : NULL;
            vlc_ml_release(x);
        }
    }
    else if (!strcmp(kind, "genre"))
    {
        vlc_ml_genre_t *x = vlc_ml_get_genre(ml, id);
        if (x != NULL)
        {
            const char *t = ThumbMrl(x->thumbnails, small);
            mrl = t ? strdup(t) : NULL;
            vlc_ml_release(x);
        }
    }
    else if (!strcmp(kind, "playlist"))
    {
        vlc_ml_playlist_t *x = vlc_ml_get_playlist(ml, id);
        if (x != NULL)
        {
            mrl = x->psz_artwork_mrl && x->psz_artwork_mrl[0] ? strdup(x->psz_artwork_mrl) : NULL;
            vlc_ml_release(x);
        }
    }

    char *path = NULL;
    if (mrl != NULL && !strncasecmp(mrl, "file://", 7))
        path = vlc_uri2path(mrl);
    free(mrl);
    return path;
}

static int ServeMedia(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                      int64_t id)
{
    char *path = TrackPath(intf, id);
    if (path == NULL)
        return SendError(tls, rq, 404, "Not Found", NULL);
    const char *mime = MimeOf(path);
    int ret;
    if (!IsAudioMime(mime))
        ret = SendError(tls, rq, 415, "Unsupported Media Type", NULL);
    else
        ret = SendFile(tls, rq, path, mime, true);
    free(path);
    return ret;
}

static int ServeArt(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                    const char *kind, int64_t id, bool small)
{
    char *path = ArtPath(intf, kind, id, small);
    if (path == NULL)
        return SendError(tls, rq, 404, "Not Found", NULL);
    const char *mime = MimeOf(path);
    int ret;
    if (mime == NULL || strncmp(mime, "image/", 6))
        ret = SendError(tls, rq, 404, "Not Found", NULL);
    else
        ret = SendFile(tls, rq, path, mime, true);
    free(path);
    return ret;
}

/* Static files of the web app. The name may only contain letters, digits,
 * '.', '_', '-' and '/', no "..", no hidden files. */
static bool SafeStaticName(const char *name)
{
    if (name[0] != '/')
        return false;
    for (const char *p = name; *p; p++)
    {
        unsigned char c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
           || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'
           || c == '/'))
            return false;
        if (c == '.' && (p[1] == '.' || p == name || p[-1] == '/'))
            return false;        /* "..", and hidden files */
        if (c == '/' && p[1] == '/')
            return false;
    }
    return true;
}

static const char placeholder[] =
    "<!DOCTYPE html><meta charset=\"utf-8\"><meta name=\"viewport\" "
    "content=\"width=device-width,initial-scale=1\"><title>LJT-Classical</title>"
    "<body style=\"font-family:sans-serif;margin:2em\"><h1>LJT-Classical</h1>"
    "<p>The web server is running, but the web app is not installed.</p>";

static int ServeStatic(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                       const char *name)
{
    intf_sys_t *sys = intf->p_sys;
    if (!strcmp(name, "/"))
        name = "/index.html";
    if (!SafeStaticName(name))
        return SendError(tls, rq, 404, "Not Found", NULL);

    const char *mime = MimeOf(name);
    if (mime == NULL)
        return SendError(tls, rq, 404, "Not Found", NULL);

    char *path;
    if (sys->root == NULL || asprintf(&path, "%s%s", sys->root, name) < 0)
        path = NULL;
    struct stat st;
    if (path == NULL || vlc_stat(path, &st) || !S_ISREG(st.st_mode))
    {
        free(path);
        if (!strcmp(name, "/index.html"))
            return SendBody(tls, rq, 200, "OK", "text/html; charset=utf-8",
                            placeholder, sizeof (placeholder) - 1, NULL, false);
        return SendError(tls, rq, 404, "Not Found", NULL);
    }
    int ret = SendFile(tls, rq, path, mime, false);
    free(path);
    return ret;
}

/* ------------------------------------------------------------------ */
/* JSON API                                                            */
/* ------------------------------------------------------------------ */

static void JsonString(struct vlc_memstream *ms, const char *s)
{
    vlc_memstream_putc(ms, '"');
    for (; s != NULL && *s; s++)
    {
        unsigned char c = *s;
        switch (c)
        {
            case '"':  vlc_memstream_puts(ms, "\\\""); break;
            case '\\': vlc_memstream_puts(ms, "\\\\"); break;
            case '\n': vlc_memstream_puts(ms, "\\n"); break;
            case '\r': vlc_memstream_puts(ms, "\\r"); break;
            case '\t': vlc_memstream_puts(ms, "\\t"); break;
            default:
                if (c < 0x20)
                    vlc_memstream_printf(ms, "\\u%04x", c);
                else
                    vlc_memstream_putc(ms, c);
        }
    }
    vlc_memstream_putc(ms, '"');
}

static void JsonNamed(struct vlc_memstream *ms, bool first, int64_t id,
                      const char *name, size_t nb)
{
    vlc_memstream_printf(ms, "%s{\"id\":%" PRId64 ",\"name\":", first ? "" : ",", id);
    JsonString(ms, name);
    vlc_memstream_printf(ms, ",\"tracks\":%zu", nb);
}

/* Artist names of tracks, looked up once per artist for a response. */
#define NAME_CACHE 64
typedef struct
{
    int64_t id[NAME_CACHE];
    char *name[NAME_CACHE];
    unsigned n;
    vlc_medialibrary_t *ml;
} namecache_t;

static const char *ArtistName(namecache_t *c, int64_t id)
{
    if (id <= 0)
        return NULL;
    for (unsigned i = 0; i < c->n; i++)
        if (c->id[i] == id)
            return c->name[i];
    if (c->n == NAME_CACHE)
        return NULL;
    vlc_ml_artist_t *a = vlc_ml_get_artist(c->ml, id);
    char *name = NULL;
    if (a != NULL)
    {
        if (a->psz_name != NULL)
            name = strdup(a->psz_name);
        vlc_ml_release(a);
    }
    c->id[c->n] = id;
    c->name[c->n++] = name;     /* NULL is remembered too: no second lookup */
    return name;
}

/* The composer of a work, kept in the same cache under the negative work id */
static const char *ComposerName(namecache_t *c, int64_t work)
{
    for (unsigned i = 0; i < c->n; i++)
        if (c->id[i] == -work)
            return c->name[i];
    if (c->n == NAME_CACHE)
        return NULL;
    char *name = vlc_ml_work_composer_name(c->ml, work);
    c->id[c->n] = -work;
    c->name[c->n++] = name;
    return name;
}

static void NameCacheClear(namecache_t *c)
{
    for (unsigned i = 0; i < c->n; i++)
        free(c->name[i]);
}

static void JsonTrack(struct vlc_memstream *ms, bool first,
                      const vlc_ml_media_t *m, namecache_t *names)
{
    const char *mime = NULL;
    if (m->p_files != NULL)
        for (size_t i = 0; i < m->p_files->i_nb_items; i++)
            if (m->p_files->p_items[i].i_type == VLC_ML_FILE_TYPE_MAIN)
            {
                mime = MimeOf(m->p_files->p_items[i].psz_mrl);
                break;
            }
    bool playable = m->i_type == VLC_ML_MEDIA_TYPE_AUDIO && IsAudioMime(mime);
    bool is_album_track = m->i_subtype == VLC_ML_MEDIA_SUBTYPE_ALBUMTRACK;

    vlc_memstream_printf(ms, "%s{\"id\":%" PRId64 ",\"title\":", first ? "" : ",", m->i_id);
    JsonString(ms, m->psz_title);
    vlc_memstream_printf(ms, ",\"duration\":%" PRId64 ",\"workId\":%" PRId64
                         ",\"movement\":%u,\"movementName\":",
                         m->i_duration, m->i_work_id, (unsigned)m->i_movement_nb);
    JsonString(ms, m->psz_movement_name);
    vlc_memstream_printf(ms, ",\"track\":%d,\"disc\":%d,\"albumId\":%" PRId64 ",\"artist\":",
                         is_album_track ? m->album_track.i_track_nb : 0,
                         is_album_track ? m->album_track.i_disc_nb : 0,
                         is_album_track ? m->album_track.i_album_id : (int64_t)0);
    const char *artist = is_album_track ? ArtistName(names, m->album_track.i_artist_id) : NULL;
    if (artist != NULL)
        JsonString(ms, artist);
    else
        vlc_memstream_puts(ms, "null");
    /* the composer, for a track of a work: players show it when there is no artist */
    vlc_memstream_puts(ms, ",\"composer\":");
    const char *composer = m->i_work_id > 0 ? ComposerName(names, m->i_work_id) : NULL;
    if (composer != NULL)
        JsonString(ms, composer);
    else
        vlc_memstream_puts(ms, "null");
    vlc_memstream_puts(ms, ",\"mime\":");
    if (mime != NULL)
        JsonString(ms, mime);
    else
        vlc_memstream_puts(ms, "null");
    vlc_memstream_printf(ms, ",\"playable\":%s,\"art\":%s}",
                         playable ? "true" : "false",
                         HasThumb(m->thumbnails) ? "true" : "false");
}

static int SendJson(vlc_tls_t *tls, const request_t *rq, struct vlc_memstream *ms)
{
    if (vlc_memstream_close(ms))
        return SendError(tls, rq, 500, "Internal Server Error", NULL);
    int ret = SendBody(tls, rq, 200, "OK", "application/json; charset=utf-8",
                       ms->ptr, ms->length, NULL, true);
    free(ms->ptr);
    return ret;
}

/* Query string: q=<search>, limit=<n>, offset=<n>. */
static bool QueryValue(const char *query, const char *key, char *out, size_t size)
{
    size_t kl = strlen(key);
    for (const char *p = query; p != NULL && *p; )
    {
        const char *amp = strchr(p, '&');
        size_t len = amp != NULL ? (size_t)(amp - p) : strlen(p);
        if (len > kl && !strncmp(p, key, kl) && p[kl] == '=')
        {
            size_t vl = len - kl - 1;
            if (vl >= size)
                vl = size - 1;
            memcpy(out, p + kl + 1, vl);
            out[vl] = '\0';
            for (char *c = out; *c; c++)
                if (*c == '+')
                    *c = ' ';
            if (vlc_uri_decode(out) == NULL)
                out[0] = '\0';
            for (unsigned char *c = (unsigned char *)out; *c; c++)
                if (*c < 0x20)
                    *c = ' ';
            return true;
        }
        p = amp != NULL ? amp + 1 : NULL;
    }
    return false;
}

static unsigned QueryNumber(const char *query, const char *key, unsigned def, unsigned max)
{
    char v[16];
    if (!QueryValue(query, key, v, sizeof (v)) || v[0] == '\0')
        return def;
    char *end;
    unsigned long n = strtoul(v, &end, 10);
    if (*end != '\0')
        return def;
    return n > max ? max : (unsigned)n;
}

static void JsonAlbum(struct vlc_memstream *ms, bool first, const vlc_ml_album_t *a)
{
    vlc_memstream_printf(ms, "%s{\"id\":%" PRId64 ",\"title\":", first ? "" : ",", a->i_id);
    JsonString(ms, a->psz_title);
    vlc_memstream_puts(ms, ",\"artist\":");
    JsonString(ms, a->psz_artist);
    vlc_memstream_printf(ms, ",\"artistId\":%" PRId64 ",\"year\":%u,\"tracks\":%u,"
                         "\"duration\":%" PRId64 ",\"art\":%s}",
                         a->i_artist_id, a->i_year, (unsigned)a->i_nb_present_tracks,
                         a->i_duration, HasThumb(a->thumbnails) ? "true" : "false");
}

static void JsonTracks(struct vlc_memstream *ms, const vlc_ml_media_list_t *l,
                       namecache_t *names)
{
    for (size_t i = 0; i < l->i_nb_items; i++)
        JsonTrack(ms, i == 0, &l->p_items[i], names);
}

static int ApiLists(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                    const char *kind, const char *sub, int64_t id, bool has_id,
                    const char *query)
{
    vlc_medialibrary_t *ml = vlc_ml_instance_get(intf);
    if (ml == NULL)
        return SendError(tls, rq, 503, "Media library not available", NULL);

    vlc_ml_query_params_t params = vlc_ml_query_params_create();
    char pattern[128] = "";
    if (query != NULL && QueryValue(query, "q", pattern, sizeof (pattern)) && pattern[0])
        params.psz_pattern = pattern;

    namecache_t names = { .n = 0, .ml = ml };
    struct vlc_memstream ms;
    if (vlc_memstream_open(&ms))
        return SendError(tls, rq, 500, "Internal Server Error", NULL);
    vlc_memstream_puts(&ms, "{\"items\":[");
    bool first = true;
    bool paged = false;
    size_t total = 0;

    if (!has_id && !strcmp(kind, "composers"))
    {
        vlc_ml_composer_list_t *l = vlc_ml_list_composers(ml, &params);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_composer_t *c = &l->p_items[i];
            JsonNamed(&ms, first, c->i_id, c->psz_name, c->i_nb_present_tracks);
            vlc_memstream_puts(&ms, ",\"displayName\":");
            JsonString(&ms, c->psz_display_name);
            vlc_memstream_putc(&ms, '}');
        }
        vlc_ml_composer_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "conductors"))
    {
        vlc_ml_conductor_list_t *l = vlc_ml_list_conductors(ml, &params);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_conductor_t *c = &l->p_items[i];
            JsonNamed(&ms, first, c->i_id, c->psz_name, c->i_nb_present_tracks);
            vlc_memstream_putc(&ms, '}');
        }
        vlc_ml_conductor_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "ensembles"))
    {
        vlc_ml_ensemble_list_t *l = vlc_ml_list_ensembles(ml, &params);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_ensemble_t *e = &l->p_items[i];
            JsonNamed(&ms, first, e->i_id, e->psz_name, e->i_nb_present_tracks);
            vlc_memstream_putc(&ms, '}');
        }
        vlc_ml_ensemble_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "albums"))
    {
        params.i_sort = VLC_ML_SORTING_ALPHA;
        vlc_ml_album_list_t *l = vlc_ml_list_albums(ml, &params);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
            JsonAlbum(&ms, first, &l->p_items[i]);
        vlc_ml_album_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "artists"))
    {
        params.i_sort = VLC_ML_SORTING_ALPHA;
        vlc_ml_artist_list_t *l = vlc_ml_list_artists(ml, &params, false);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_artist_t *a = &l->p_items[i];
            JsonNamed(&ms, first, a->i_id, a->psz_name, a->i_nb_present_tracks);
            vlc_memstream_printf(&ms, ",\"albums\":%u,\"art\":%s}", a->i_nb_album,
                                 HasThumb(a->thumbnails) ? "true" : "false");
        }
        vlc_ml_artist_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "genres"))
    {
        params.i_sort = VLC_ML_SORTING_ALPHA;
        vlc_ml_genre_list_t *l = vlc_ml_list_genres(ml, &params);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_genre_t *g = &l->p_items[i];
            JsonNamed(&ms, first, g->i_id, g->psz_name, g->i_nb_tracks);
            vlc_memstream_printf(&ms, ",\"art\":%s}", HasThumb(g->thumbnails) ? "true" : "false");
        }
        vlc_ml_genre_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "playlists"))
    {
        params.i_sort = VLC_ML_SORTING_ALPHA;
        vlc_ml_playlist_list_t *l = vlc_ml_list_playlists(ml, &params, VLC_ML_PLAYLIST_TYPE_AUDIO);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_playlist_t *p = &l->p_items[i];
            JsonNamed(&ms, first, p->i_id, p->psz_name, p->i_nb_audio);
            vlc_memstream_printf(&ms, ",\"art\":%s}",
                                 p->psz_artwork_mrl && p->psz_artwork_mrl[0] ? "true" : "false");
        }
        vlc_ml_playlist_list_release(l);
    }
    else if (!has_id && !strcmp(kind, "tracks"))
    {
        /* Every audio track: paged, and sorted by title. */
        paged = true;
        params.i_sort = VLC_ML_SORTING_ALPHA;
        params.i_nbResults = QueryNumber(query, "limit", 100, 500);
        if (params.i_nbResults == 0)
            params.i_nbResults = 100;
        params.i_offset = QueryNumber(query, "offset", 0, 10000000);
        vlc_ml_query_params_t all = params;
        all.i_nbResults = 0;
        all.i_offset = 0;
        total = vlc_ml_count_audio_media(ml, &all);
        vlc_ml_media_list_t *l = vlc_ml_list_audio_media(ml, &params);
        if (l == NULL) goto fail;
        JsonTracks(&ms, l, &names);
        vlc_ml_release(l);
    }
    else if (has_id && !strcmp(kind, "composers") && sub && !strcmp(sub, "works"))
    {
        vlc_ml_work_list_t *l = vlc_ml_list_composer_works(ml, &params, id);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
        {
            const vlc_ml_work_t *w = &l->p_items[i];
            vlc_memstream_printf(&ms, "%s{\"id\":%" PRId64 ",\"title\":",
                                 first ? "" : ",", w->i_id);
            JsonString(&ms, w->psz_title);
            vlc_memstream_puts(&ms, ",\"catalogue\":");
            JsonString(&ms, w->psz_catalogue);
            vlc_memstream_printf(&ms, ",\"category\":%u,\"tracks\":%zu}",
                                 (unsigned)w->i_category, w->i_nb_present_tracks);
        }
        vlc_ml_work_list_release(l);
    }
    else if (has_id && sub && !strcmp(kind, "artists") && !strcmp(sub, "albums"))
    {
        vlc_ml_album_list_t *l = vlc_ml_list_artist_albums(ml, &params, id);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
            JsonAlbum(&ms, first, &l->p_items[i]);
        vlc_ml_album_list_release(l);
    }
    else if (has_id && sub && !strcmp(kind, "genres") && !strcmp(sub, "albums"))
    {
        vlc_ml_album_list_t *l = vlc_ml_list_genre_albums(ml, &params, id);
        if (l == NULL) goto fail;
        for (size_t i = 0; i < l->i_nb_items; i++, first = false)
            JsonAlbum(&ms, first, &l->p_items[i]);
        vlc_ml_album_list_release(l);
    }
    else if (has_id && sub && !strcmp(sub, "tracks"))
    {
        vlc_ml_media_list_t *l;
        if (!strcmp(kind, "playlists"))
            l = vlc_ml_list_playlist_media(ml, &params, id);
        else
        {
            int parent;
            if (!strcmp(kind, "works"))           parent = VLC_ML_PARENT_WORK;
            else if (!strcmp(kind, "conductors")) parent = VLC_ML_PARENT_CONDUCTOR;
            else if (!strcmp(kind, "ensembles"))  parent = VLC_ML_PARENT_ENSEMBLE;
            else if (!strcmp(kind, "composers"))  parent = VLC_ML_PARENT_COMPOSER_NO_WORK;
            else if (!strcmp(kind, "albums"))     parent = VLC_ML_PARENT_ALBUM;
            else if (!strcmp(kind, "artists"))    parent = VLC_ML_PARENT_ARTIST;
            else if (!strcmp(kind, "genres"))     parent = VLC_ML_PARENT_GENRE;
            else goto notfound;
            l = vlc_ml_list_media_of(ml, &params, parent, id);
        }
        if (l == NULL) goto fail;
        JsonTracks(&ms, l, &names);
        vlc_ml_release(l);
    }
    else
        goto notfound;

    vlc_memstream_puts(&ms, "]");
    if (paged)
        vlc_memstream_printf(&ms, ",\"total\":%zu,\"offset\":%u", total, params.i_offset);
    vlc_memstream_puts(&ms, "}");
    NameCacheClear(&names);
    return SendJson(tls, rq, &ms);

fail:
    NameCacheClear(&names);
    if (vlc_memstream_close(&ms) == 0)
        free(ms.ptr);
    return SendError(tls, rq, 500, "Internal Server Error", NULL);
notfound:
    NameCacheClear(&names);
    if (vlc_memstream_close(&ms) == 0)
        free(ms.ptr);
    return SendError(tls, rq, 404, "Not Found", NULL);
}

/* ------------------------------------------------------------------ */
/* Request handling                                                    */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Sessions                                                            */
/* ------------------------------------------------------------------ */

/* The web app signs in once (GET /api/login with the password in an
 * Authorization header), gets a random cookie, and the browser then sends it
 * with every request, <audio> and <img> included. Sessions live in memory:
 * restarting the server signs everybody out. */

static bool CookieToken(const char *cookie, char token[33])
{
    const size_t nlen = strlen(COOKIE_NAME "=");
    while (cookie != NULL && *cookie != '\0')
    {
        while (*cookie == ' ' || *cookie == ';')
            cookie++;
        if (!strncmp(cookie, COOKIE_NAME "=", nlen))
        {
            cookie += nlen;
            size_t n = strcspn(cookie, "; ");
            if (n != 32)
                return false;
            memcpy(token, cookie, 32);
            token[32] = '\0';
            return true;
        }
        cookie += strcspn(cookie, ";");
    }
    return false;
}

static bool SessionValid(intf_sys_t *sys, const char *cookie)
{
    char token[33];
    if (!CookieToken(cookie, token))
        return false;
    bool ok = false;
    vlc_tick_t now = vlc_tick_now();
    vlc_mutex_lock(&sys->lock);
    for (int i = 0; i < MAX_SESSIONS; i++)
    {
        struct session *se = &sys->sessions[i];
        if (se->token[0] == '\0')
            continue;
        if (se->expires <= now)
            se->token[0] = '\0';
        else if (SecretEquals(se->token, token))
            ok = true;              /* no early exit: constant time */
    }
    vlc_mutex_unlock(&sys->lock);
    return ok;
}

static void SessionCreate(intf_sys_t *sys, char token[33])
{
    uint8_t raw[16];
    vlc_rand_bytes(raw, sizeof (raw));
    for (int i = 0; i < 16; i++)
        sprintf(token + 2 * i, "%02x", raw[i]);

    vlc_tick_t now = vlc_tick_now();
    vlc_mutex_lock(&sys->lock);
    struct session *slot = &sys->sessions[0];
    for (int i = 0; i < MAX_SESSIONS; i++)
    {
        struct session *se = &sys->sessions[i];
        if (se->token[0] == '\0' || se->expires <= now)
        {
            slot = se;
            break;
        }
        if (se->expires < slot->expires)
            slot = se;              /* otherwise drop the oldest */
    }
    memcpy(slot->token, token, 33);
    slot->expires = now + VLC_TICK_FROM_SEC(SESSION_DAYS * 24 * 3600);
    vlc_mutex_unlock(&sys->lock);
}

static void SessionDestroy(intf_sys_t *sys, const char *cookie)
{
    char token[33];
    if (!CookieToken(cookie, token))
        return;
    vlc_mutex_lock(&sys->lock);
    for (int i = 0; i < MAX_SESSIONS; i++)
        if (SecretEquals(sys->sessions[i].token, token))
            sys->sessions[i].token[0] = '\0';
    vlc_mutex_unlock(&sys->lock);
}

/* ------------------------------------------------------------------ */
/* Sign-in attempts                                                     */
/* ------------------------------------------------------------------ */

/* The entry for a client address (the caller holds sys->lock). With create,
 * a new one is made, dropping the oldest entry when the table is full. */
static struct attempt *AttemptFor(intf_sys_t *sys, const char *addr,
                                  vlc_tick_t now, bool create)
{
    struct attempt *spare = NULL, *oldest = &sys->attempts[0];
    for (int i = 0; i < MAX_TRACKED; i++)
    {
        struct attempt *a = &sys->attempts[i];
        if (!strcmp(a->addr, addr))
            return a;
        if (a->addr[0] == '\0')
        {
            if (spare == NULL)
                spare = a;
        }
        else if (a->first < oldest->first)
            oldest = a;
    }
    if (!create)
        return NULL;
    struct attempt *a = spare != NULL ? spare : oldest;
    memset(a, 0, sizeof (*a));
    snprintf(a->addr, sizeof (a->addr), "%s", addr);
    a->first = now;
    return a;
}

static bool Throttled(intf_sys_t *sys, const char *addr)
{
    vlc_tick_t now = vlc_tick_now();
    vlc_mutex_lock(&sys->lock);
    struct attempt *a = AttemptFor(sys, addr, now, false);
    bool blocked = a != NULL && a->blocked_until > now;
    vlc_mutex_unlock(&sys->lock);
    return blocked;
}

static void NoteAttempt(intf_thread_t *intf, const char *addr, bool ok)
{
    intf_sys_t *sys = intf->p_sys;
    vlc_tick_t now = vlc_tick_now();
    bool locked = false;

    vlc_mutex_lock(&sys->lock);
    struct attempt *a = AttemptFor(sys, addr, now, !ok);
    if (a != NULL)
    {
        if (ok)
            memset(a, 0, sizeof (*a));          /* signed in: forget the failures */
        else
        {
            if (a->first + VLC_TICK_FROM_SEC(FAIL_WINDOW_S) <= now)
            {
                a->fails = 0;
                a->first = now;
            }
            if (++a->fails >= MAX_FAILS)
            {
                a->blocked_until = now + VLC_TICK_FROM_SEC(LOCKOUT_S);
                a->fails = 0;
                a->first = now;
                locked = true;
            }
        }
    }
    vlc_mutex_unlock(&sys->lock);

    if (locked)
        msg_Warn(intf, "too many wrong passwords from %s: refusing it for %d minutes",
                 addr, LOCKOUT_S / 60);
}

enum { AUTH_NO = 0, AUTH_YES = 1, AUTH_LOCKED = -1 };

/* Checks the password in an Authorization: Basic header (the user name is
 * ignored). Addresses that keep getting it wrong are refused without any
 * checking, and only one check runs at a time, so guessing cannot be used to
 * keep the computer busy. */
static int BasicCheck(intf_thread_t *intf, const request_t *rq)
{
    intf_sys_t *sys = intf->p_sys;
    if (rq->auth == NULL || strncasecmp(rq->auth, "Basic ", 6))
        return AUTH_NO;
    if (Throttled(sys, rq->peer))
        return AUTH_LOCKED;

    bool ok = false;
    char *decoded = vlc_b64_decode(rq->auth + 6);
    if (decoded != NULL)
    {
        const char *colon = strchr(decoded, ':');
        if (colon != NULL)
        {
            vlc_mutex_lock(&sys->kdf);
            ok = VerifyPassword(colon + 1, sys->hash);
            vlc_mutex_unlock(&sys->kdf);
        }
        Wipe(decoded, strlen(decoded));
        free(decoded);
    }
    NoteAttempt(intf, rq->peer, ok);
    return ok ? AUTH_YES : AUTH_NO;
}

#define MAX_APPEND 500

/* POST /api/playlists/new?name=...  and  /api/playlists/<id>/append?tracks=1,2,3 */
static int ApiPlaylistWrite(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                            char *path, const char *query)
{
    vlc_medialibrary_t *ml = vlc_ml_instance_get(intf);
    if (ml == NULL)
        return SendError(tls, rq, 503, "Media library not available", NULL);

    char body[64];
    if (!strcmp(path, "new"))
    {
        char name[201];
        if (query == NULL || !QueryValue(query, "name", name, sizeof (name)))
            return SendError(tls, rq, 400, "Bad Request", NULL);
        char *n = name;
        while (*n == ' ')
            n++;
        for (size_t l = strlen(n); l > 0 && n[l - 1] == ' '; l--)
            n[l - 1] = '\0';
        if (*n == '\0')
            return SendError(tls, rq, 400, "Bad Request", NULL);
        vlc_ml_playlist_t *pl = vlc_ml_playlist_create(ml, n);
        if (pl == NULL)
            return SendError(tls, rq, 500, "Internal Server Error", NULL);
        int len = snprintf(body, sizeof (body), "{\"id\":%" PRId64 "}", pl->i_id);
        vlc_ml_playlist_release(pl);
        return SendBody(tls, rq, 200, "OK", "application/json", body, len, NULL, true);
    }

    char *slash = strchr(path, '/');
    int64_t pid;
    if (slash == NULL || strcmp(slash + 1, "append"))
        return SendError(tls, rq, 404, "Not Found", NULL);
    *slash = '\0';
    if (!ParseId(path, &pid))
        return SendError(tls, rq, 404, "Not Found", NULL);

    char list[MAX_REQUEST_SIZE];
    if (query == NULL || !QueryValue(query, "tracks", list, sizeof (list)))
        return SendError(tls, rq, 400, "Bad Request", NULL);
    int64_t ids[MAX_APPEND];
    size_t count = 0;
    for (char *p = list; ; )
    {
        char *comma = strchr(p, ',');
        if (comma != NULL)
            *comma = '\0';
        int64_t id;
        if (!ParseId(p, &id) || id <= 0 || count >= MAX_APPEND)
            return SendError(tls, rq, 400, "Bad Request", NULL);
        ids[count++] = id;
        if (comma == NULL)
            break;
        p = comma + 1;
    }
    if (vlc_ml_playlist_append(ml, pid, ids, count) != VLC_SUCCESS)
        return SendError(tls, rq, 500, "Internal Server Error", NULL);
    int len = snprintf(body, sizeof (body), "{\"added\":%zu}", count);
    return SendBody(tls, rq, 200, "OK", "application/json", body, len, NULL, true);
}

/* A numeric query value (absent means 0); false if it is not a plain number */
static bool QueryId(const char *query, const char *key, int64_t *id)
{
    char v[24];
    *id = 0;
    if (query == NULL || !QueryValue(query, key, v, sizeof (v)) || v[0] == '\0')
        return true;
    return ParseId(v, id);
}

/* The radio: GET /api/radio/stations, /api/radio/next?station=&work=&media=,
 * /api/radio/another?work=&media= (they choose, they change nothing), and
 * POST /api/radio/event?media=&work=&station=&action=&percent= (what the
 * listener did with a piece: finished, skipped, up, down, another). */
static int ApiRadio(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                    const char *what, const char *query)
{
    vlc_medialibrary_t *ml = vlc_ml_instance_get(intf);
    if (ml == NULL)
        return SendError(tls, rq, 503, "Media library not available", NULL);

    int64_t station, work, media;
    if (!QueryId(query, "station", &station) || !QueryId(query, "work", &work)
     || !QueryId(query, "media", &media))
        return SendError(tls, rq, 400, "Bad Request", NULL);

    if (rq->post)
    {
        static const struct { const char *name; int action; } actions[] = {
            { "finished", VLC_ML_PLAY_EVENT_FINISHED },
            { "skipped", VLC_ML_PLAY_EVENT_SKIPPED },
            { "up", VLC_ML_PLAY_EVENT_THUMB_UP },
            { "down", VLC_ML_PLAY_EVENT_THUMB_DOWN },
            { "another", VLC_ML_PLAY_EVENT_ANOTHER_VERSION },
        };
        /* station management is a change to the library, so it is under the
         * same switch as playlist changes */
        if (!strcmp(what, "station") || !strcmp(what, "remove"))
        {
            if (!var_InheritBool(intf, "ljtweb-playlists"))
                return SendError(tls, rq, 403, "Forbidden", NULL);
            char body[64];
            if (!strcmp(what, "remove"))
            {
                if (station <= 0 || vlc_ml_station_delete(ml, station) != VLC_SUCCESS)
                    return SendError(tls, rq, 400, "Bad Request", NULL);
                static const char gone[] = "{\"ok\":true}";
                return SendBody(tls, rq, 200, "OK", "application/json", gone,
                                sizeof (gone) - 1, NULL, true);
            }
            char sname[201] = "", genre[201] = "", composer[201] = "";
            if (query == NULL || !QueryValue(query, "name", sname, sizeof (sname)))
                return SendError(tls, rq, 400, "Bad Request", NULL);
            QueryValue(query, "genre", genre, sizeof (genre));
            QueryValue(query, "composer", composer, sizeof (composer));
            char cat[8] = "";
            int64_t category = 0;
            bool has_category = QueryValue(query, "category", cat, sizeof (cat)) && cat[0] != '\0';
            if (has_category && (!ParseId(cat, &category) || category > 10))
                return SendError(tls, rq, 400, "Bad Request", NULL);
            char *n = sname;
            while (*n == ' ')
                n++;
            for (size_t l = strlen(n); l > 0 && n[l - 1] == ' '; l--)
                n[l - 1] = '\0';
            if (*n == '\0')
                return SendError(tls, rq, 400, "Bad Request", NULL);
            struct vlc_memstream f;
            if (vlc_memstream_open(&f))
                return SendError(tls, rq, 500, "Internal Server Error", NULL);
            vlc_memstream_putc(&f, '{');
            bool first = true;
            if (genre[0] != '\0')
            {
                vlc_memstream_puts(&f, "\"genre\":");
                JsonString(&f, genre);
                first = false;
            }
            if (composer[0] != '\0')
            {
                vlc_memstream_printf(&f, "%s\"composer\":", first ? "" : ",");
                JsonString(&f, composer);
                first = false;
            }
            if (has_category)
                vlc_memstream_printf(&f, "%s\"category\":%d", first ? "" : ",", (int)category);
            vlc_memstream_putc(&f, '}');
            if (vlc_memstream_close(&f))
                return SendError(tls, rq, 500, "Internal Server Error", NULL);
            int64_t id = vlc_ml_station_create(ml, n, f.ptr);
            free(f.ptr);
            if (id == 0)
                return SendError(tls, rq, 409, "Conflict", NULL);
            int len = snprintf(body, sizeof (body), "{\"id\":%" PRId64 "}", id);
            return SendBody(tls, rq, 200, "OK", "application/json", body, len, NULL, true);
        }
        if (!strcmp(what, "mood"))
        {
            /* the declared mood, 0 clears it; like a thumb it only tells the radio something */
            unsigned value = query != NULL ? QueryNumber(query, "value", 99, 99) : 99;
            if (value > VLC_ML_MOOD_FOCUS
             || vlc_ml_radio_set_mood(ml, (vlc_ml_radio_mood_t)value) != VLC_SUCCESS)
                return SendError(tls, rq, 400, "Bad Request", NULL);
            static const char ok[] = "{\"ok\":true}";
            return SendBody(tls, rq, 200, "OK", "application/json", ok,
                            sizeof (ok) - 1, NULL, true);
        }
        if (!strcmp(what, "rate"))
        {
            /* the stars of a recording, 0 clears them; like a thumb, it only tells the radio what the listener thinks */
            unsigned stars = query != NULL ? QueryNumber(query, "stars", 99, 99) : 99;
            if (media <= 0 || stars > 5
             || vlc_ml_media_set_rating(ml, media, (int)stars) != VLC_SUCCESS)
                return SendError(tls, rq, 400, "Bad Request", NULL);
            static const char ok[] = "{\"ok\":true}";
            return SendBody(tls, rq, 200, "OK", "application/json", ok,
                            sizeof (ok) - 1, NULL, true);
        }
        char name[16] = "";
        if (strcmp(what, "event") || media <= 0 || query == NULL
         || !QueryValue(query, "action", name, sizeof (name)))
            return SendError(tls, rq, 400, "Bad Request", NULL);
        int action = 0;
        for (size_t i = 0; i < ARRAY_SIZE(actions); i++)
            if (!strcmp(name, actions[i].name))
                action = actions[i].action;
        if (action == 0)
            return SendError(tls, rq, 400, "Bad Request", NULL);
        unsigned percent = QueryNumber(query, "percent", 0, 100);
        if (vlc_ml_record_play_event(ml, media, work, station, action,
                                     percent / 100.0, VLC_ML_DEVICE_WEBAPP) != VLC_SUCCESS)
            return SendError(tls, rq, 500, "Internal Server Error", NULL);
        static const char ok[] = "{\"ok\":true}";
        return SendBody(tls, rq, 200, "OK", "application/json", ok,
                        sizeof (ok) - 1, NULL, true);
    }

    if (!strcmp(what, "mood"))
    {
        int left = 0;
        int mood = (int)vlc_ml_radio_get_mood(ml, &left);
        char body[64];
        int len = snprintf(body, sizeof (body), "{\"mood\":%d,\"left\":%d}", mood, left);
        return SendBody(tls, rq, 200, "OK", "application/json", body, len, NULL, true);
    }

    if (strcmp(what, "stations") && strcmp(what, "next") && strcmp(what, "another")
     && strcmp(what, "why"))
        return SendError(tls, rq, 404, "Not Found", NULL);

    struct vlc_memstream ms;
    if (vlc_memstream_open(&ms))
        return SendError(tls, rq, 500, "Internal Server Error", NULL);

    if (!strcmp(what, "why"))
    {
        /* Why a piece is played as often as it is. Numbers are sent as whole
         * thousandths, so no locale can change how they are written. */
#define MILLI(x) ((long long)((x) * 1000.0 + ((x) < 0 ? -0.5 : 0.5)))
        vlc_ml_radio_explanation_t *e = (media > 0 || work > 0)
            ? vlc_ml_radio_explain(ml, work, media, VLC_ML_DEVICE_WEBAPP) : NULL;
        if (e == NULL)
        {
            vlc_memstream_puts(&ms, "{\"found\":false}");
            return SendJson(tls, rq, &ms);
        }
        vlc_memstream_puts(&ms, "{\"found\":true,\"title\":");
        JsonString(&ms, e->psz_title);
        vlc_memstream_puts(&ms, ",\"composer\":");
        JsonString(&ms, e->psz_composer);
        vlc_memstream_puts(&ms, ",\"genre\":");
        JsonString(&ms, e->psz_genre);
        vlc_memstream_printf(&ms, ",\"stars\":%lld,\"rated\":%u,\"never\":%s,\"recordings\":%u,"
                             "\"scoreWeight\":%lld,\"averageWeight\":%lld,\"context\":%lld,"
                             "\"momentum\":%lld,\"momentumEvents\":%u,"
                             "\"finished\":%u,\"skipped\":%u,\"up\":%u,\"down\":%u,\"last\":%" PRId64
                             ",\"factors\":[",
                             MILLI((double)e->f_stars), (unsigned)e->i_rated_stars,
                             e->b_never_played ? "true" : "false", e->i_nb_recordings,
                             MILLI(e->f_score_weight), MILLI(e->f_average_weight),
                             MILLI(e->f_context_factor), MILLI(e->f_momentum_factor),
                             e->i_momentum_events, e->i_finished, e->i_skipped,
                             e->i_thumbs_up, e->i_thumbs_down, e->i_last_played);
        for (size_t i = 0; i < e->i_nb_factors; i++)
        {
            const vlc_ml_radio_factor_t *f = &e->p_factors[i];
            vlc_memstream_printf(&ms, "%s{\"kind\":%u,\"value\":%u,\"multiplier\":%lld,"
                                 "\"composerPlays\":%u,\"composerEnjoyed\":%u,"
                                 "\"genrePlays\":%u,\"genreEnjoyed\":%u}",
                                 i ? "," : "", (unsigned)f->i_kind, (unsigned)f->i_value,
                                 MILLI(f->f_multiplier), f->i_composer_plays,
                                 f->i_composer_enjoyed, f->i_genre_plays, f->i_genre_enjoyed);
        }
        vlc_memstream_puts(&ms, "],\"recent\":[");
        for (size_t i = 0; e->p_recent != NULL && i < e->p_recent->i_nb_items; i++)
        {
            const vlc_ml_play_event_t *ev = &e->p_recent->p_items[i];
            vlc_memstream_printf(&ms, "%s{\"time\":%" PRId64 ",\"action\":%d,\"fraction\":%lld}",
                                 i ? "," : "", ev->i_timestamp, ev->i_action,
                                 MILLI((double)ev->f_fraction));
        }
        vlc_memstream_puts(&ms, "]}");
#undef MILLI
        vlc_ml_radio_explanation_release(e);
        return SendJson(tls, rq, &ms);
    }

    if (!strcmp(what, "stations"))
    {
        vlc_ml_station_list_t *l = vlc_ml_list_stations(ml);
        vlc_memstream_puts(&ms, "{\"items\":[");
        for (size_t i = 0; l != NULL && i < l->i_nb_items; i++)
        {
            const vlc_ml_station_t *st = &l->p_items[i];
            vlc_memstream_printf(&ms, "%s{\"id\":%" PRId64 ",\"builtin\":%s,\"name\":",
                                 i ? "," : "", st->i_id, st->b_builtin ? "true" : "false");
            JsonString(&ms, st->psz_name);
            vlc_memstream_puts(&ms, ",\"filter\":");
            JsonString(&ms, st->psz_filter);
            vlc_memstream_printf(&ms, ",\"pieces\":%" PRId64 ",\"played\":%" PRId64 "}",
                                 st->i_nb_pieces, st->i_nb_played);
        }
        vlc_memstream_puts(&ms, "]}");
        if (l != NULL)
            vlc_ml_station_list_release(l);
        return SendJson(tls, rq, &ms);
    }

    vlc_ml_radio_pick_t *pick = NULL;
    if (!strcmp(what, "next"))
        pick = vlc_ml_radio_next(ml, station, work, media, VLC_ML_DEVICE_WEBAPP);
    else if (!strcmp(what, "another"))
        pick = vlc_ml_radio_another_version(ml, work, media);

    /* no pick: the station has nothing to play (an empty list of tracks) */
    vlc_memstream_printf(&ms, "{\"work\":%" PRId64 ",\"station\":%" PRId64 ",\"title\":",
                         pick ? pick->i_work_id : (int64_t)0, station);
    JsonString(&ms, pick ? pick->psz_work_title : NULL);
    vlc_memstream_puts(&ms, ",\"tracks\":[");
    namecache_t names = { .n = 0, .ml = ml };
    bool first = true;
    for (size_t i = 0; pick != NULL && i < pick->i_nb_media; i++)
    {
        vlc_ml_media_t *m = vlc_ml_get_media(ml, pick->p_media_ids[i]);
        if (m == NULL)
            continue;
        JsonTrack(&ms, first, m, &names);
        first = false;
        vlc_ml_release(m);
    }
    vlc_memstream_puts(&ms, "]}");
    NameCacheClear(&names);
    if (pick != NULL)
        vlc_ml_radio_pick_release(pick);
    return SendJson(tls, rq, &ms);
}

static int Route(intf_thread_t *intf, vlc_tls_t *tls, const request_t *rq,
                 char *target)
{
    char *query = strchr(target, '?');
    if (query != NULL)
        *query++ = '\0';
    if (strstr(target, "%00") != NULL || vlc_uri_decode(target) == NULL
     || strchr(target, '\\') != NULL)
        return SendError(tls, rq, 400, "Bad Request", NULL);

    intf_sys_t *sys = intf->p_sys;

    if (rq->post && strncmp(target, "/api/playlists/", 15)
     && strncmp(target, "/api/radio/", 11))
        return SendError(tls, rq, 405, "Method Not Allowed", "Allow: GET, HEAD\r\n");

    if (!strcmp(target, "/api/login"))
    {
        /* the password comes in an Authorization header (never in the URL) */
        int auth = BasicCheck(intf, rq);
        if (auth == AUTH_LOCKED)
            return SendError(tls, rq, 429, "Too Many Requests", "Retry-After: 300\r\n");
        if (auth != AUTH_YES)
        {
            if (rq->auth != NULL)
                msg_Warn(intf, "rejected a sign-in with a wrong password");
            return SendError(tls, rq, 401, "Unauthorized", NULL);
        }
        char token[33], extra[192];
        SessionCreate(sys, token);
        snprintf(extra, sizeof (extra), "Set-Cookie: " COOKIE_NAME "=%s; Path=/; "
                 "HttpOnly; SameSite=Strict%s; Max-Age=%d\r\n",
                 token, rq->https ? "; Secure" : "", SESSION_DAYS * 24 * 3600);
        static const char ok[] = "{\"ok\":true}";
        return SendBody(tls, rq, 200, "OK", "application/json", ok,
                        sizeof (ok) - 1, extra, true);
    }

    if (!strcmp(target, "/api/logout"))
    {
        SessionDestroy(sys, rq->cookie);
        static const char ok[] = "{\"ok\":true}";
        return SendBody(tls, rq, 200, "OK", "application/json", ok, sizeof (ok) - 1,
                        rq->https ? "Set-Cookie: " COOKIE_NAME "=; Path=/; HttpOnly; "
                                    "SameSite=Strict; Secure; Max-Age=0\r\n"
                                  : "Set-Cookie: " COOKIE_NAME "=; Path=/; HttpOnly; "
                                    "SameSite=Strict; Max-Age=0\r\n", true);
    }

    /* The app itself (HTML, script, icons) is public so it can show the sign-in
     * page; the library, files and artwork need a session or the password. */
    const bool is_static = strncmp(target, "/api/", 5) && strncmp(target, "/media/", 7)
                        && strncmp(target, "/art/", 5);
    if (!is_static && !SessionValid(sys, rq->cookie))
    {
        int auth = BasicCheck(intf, rq);
        if (auth == AUTH_LOCKED)
            return SendError(tls, rq, 429, "Too Many Requests", "Retry-After: 300\r\n");
        if (auth != AUTH_YES)
        {
            if (rq->auth != NULL)
                msg_Warn(intf, "rejected a request with a wrong password");
            /* no WWW-Authenticate: the browser must not pop up its own dialog */
            return SendError(tls, rq, 401, "Unauthorized", NULL);
        }
    }

    if (rq->post)
    {
        if (!rq->xhr)
            return SendError(tls, rq, 403, "Forbidden", NULL);
        if (!strncmp(target, "/api/radio/", 11))
            return ApiRadio(intf, tls, rq, target + 11, query);
        if (!var_InheritBool(intf, "ljtweb-playlists"))
            return SendError(tls, rq, 403, "Forbidden", NULL);
        return ApiPlaylistWrite(intf, tls, rq, target + 15, query);
    }

    if (!strcmp(target, "/api/ping"))
    {
        char body[128];
        int n = snprintf(body, sizeof (body),
                         "{\"name\":\"LJT-Classical\",\"version\":\"%s\",\"playlists\":%s}",
                         LJT_VERSION, var_InheritBool(intf, "ljtweb-playlists") ? "true" : "false");
        return SendBody(tls, rq, 200, "OK", "application/json", body, n, NULL, true);
    }

    if (!strncmp(target, "/media/", 7))
    {
        int64_t id;
        if (!ParseId(target + 7, &id))
            return SendError(tls, rq, 404, "Not Found", NULL);
        return ServeMedia(intf, tls, rq, id);
    }

    if (!strncmp(target, "/art/", 5))
    {
        /* /art/<track id> or /art/<track|album|artist|genre|playlist>/<id> */
        const char *kind = "track";
        char *idstr = target + 5;
        char *slash = strchr(idstr, '/');
        if (slash != NULL)
        {
            *slash = '\0';
            kind = idstr;
            idstr = slash + 1;
        }
        int64_t id;
        if (!ParseId(idstr, &id))
            return SendError(tls, rq, 404, "Not Found", NULL);
        return ServeArt(intf, tls, rq, kind, id,
                        query != NULL && strstr(query, "size=small") != NULL);
    }

    if (!strncmp(target, "/api/radio/", 11))
        return ApiRadio(intf, tls, rq, target + 11, query);

    if (!strncmp(target, "/api/", 5))
    {
        /* /api/<kind>[/<id>/<sub>] */
        char *kind = target + 5, *idstr = NULL, *sub = NULL;
        char *slash = strchr(kind, '/');
        if (slash != NULL)
        {
            *slash = '\0';
            idstr = slash + 1;
            slash = strchr(idstr, '/');
            if (slash != NULL)
            {
                *slash = '\0';
                sub = slash + 1;
                if (strchr(sub, '/'))
                    return SendError(tls, rq, 404, "Not Found", NULL);
            }
        }
        int64_t id = 0;
        bool has_id = idstr != NULL;
        if (has_id && !ParseId(idstr, &id))
            return SendError(tls, rq, 404, "Not Found", NULL);
        return ApiLists(intf, tls, rq, kind, sub, id, has_id, query);
    }

    return ServeStatic(intf, tls, rq, target);
}

/* Reads a request head (up to the empty line). Returns its length, 0 on a
 * clean close, -1 on error / timeout / oversized request. */
static ssize_t ReadHead(vlc_tls_t *tls, char *buf, size_t max, bool idle)
{
    size_t len = 0;
    int timeout = idle ? IDLE_TIMEOUT_MS : READ_TIMEOUT_MS;
    while (len < max - 1)
    {
        if (WaitReadable(tls, timeout))
            return -1;
        ssize_t n = vlc_tls_Read(tls, buf + len, max - 1 - len, false);
        if (n < 0)
            return -1;
        if (n == 0)
            return len == 0 ? 0 : -1;
        len += n;
        buf[len] = '\0';
        if (strstr(buf, "\r\n\r\n") != NULL)
            return len;
        timeout = READ_TIMEOUT_MS;
    }
    return -1;                  /* head too large */
}

static void Serve(intf_thread_t *intf, vlc_tls_t *tls, const char *peer)
{
    char buf[MAX_REQUEST_SIZE];

    for (;;)
    {
        ssize_t len = ReadHead(tls, buf, sizeof (buf), true);
        if (len <= 0)
            return;

        /* Request line: METHOD SP target SP HTTP/1.x */
        char *eol = strstr(buf, "\r\n");
        *eol = '\0';
        char *method = buf;
        char *target = strchr(method, ' ');
        if (target == NULL)
            return;
        *target++ = '\0';
        char *version = strchr(target, ' ');
        if (version == NULL)
            return;
        *version++ = '\0';

        request_t rq = { .method = method, .keepalive = !strcmp(version, "HTTP/1.1"),
                         .peer = peer };
        bool has_body = false;

        /* Headers */
        char *line = eol + 2;
        while (*line != '\0' && strncmp(line, "\r\n", 2))
        {
            char *next = strstr(line, "\r\n");
            if (next == NULL)
                return;
            *next = '\0';
            char *colon = strchr(line, ':');
            if (colon != NULL)
            {
                *colon++ = '\0';
                while (*colon == ' ' || *colon == '\t')
                    colon++;
                if (!strcasecmp(line, "Authorization"))
                    rq.auth = colon;
                else if (!strcasecmp(line, "Cookie"))
                    rq.cookie = colon;
                else if (!strcasecmp(line, "Range"))
                    rq.range = colon;
                else if (!strcasecmp(line, "X-Requested-With"))
                    rq.xhr = true;
                else if (!strcasecmp(line, "X-Forwarded-Proto"))
                    rq.https = !strcasecmp(colon, "https");
                else if (!strcasecmp(line, "Connection"))
                {
                    if (!strcasecmp(colon, "close"))
                        rq.keepalive = false;
                    else if (!strcasecmp(colon, "keep-alive"))
                        rq.keepalive = true;
                }
                else if ((!strcasecmp(line, "Content-Length") && strcmp(colon, "0"))
                      || !strcasecmp(line, "Transfer-Encoding"))
                    has_body = true;
            }
            line = next + 2;
        }

        int ret;
        rq.head = !strcmp(method, "HEAD");
        rq.post = !strcmp(method, "POST");
        if (strncmp(version, "HTTP/1.", 7))
        {
            rq.keepalive = false;
            ret = SendError(tls, &rq, 400, "Bad Request", NULL);
        }
        else if (strcmp(method, "GET") && !rq.head && !rq.post)
        {
            rq.keepalive = false;
            ret = SendError(tls, &rq, 405, "Method Not Allowed", "Allow: GET, HEAD, POST\r\n");
        }
        else if (has_body)
        {
            rq.keepalive = false;
            ret = SendError(tls, &rq, 400, "Bad Request", NULL);
        }
        else if (target[0] != '/')
            ret = SendError(tls, &rq, 400, "Bad Request", NULL);
        else
            ret = Route(intf, tls, &rq, target);

        if (ret || !rq.keepalive)
            return;
    }
}

/* ------------------------------------------------------------------ */
/* Threads                                                             */
/* ------------------------------------------------------------------ */

static void TlsCleanup(void *tls)
{
    vlc_tls_SessionDelete(tls);
}

static void *ConnThread(void *data)
{
    conn_t *c = data;

    vlc_cleanup_push(TlsCleanup, c->tls);
    Serve(c->intf, c->tls, c->peer);
    vlc_cleanup_pop();
    TlsCleanup(c->tls);
    atomic_store(&c->done, true);
    return NULL;
}

/* Joins finished connection threads (all of them, cancelling the ones still
 * running, when closing). */
static void ReapConns(intf_sys_t *sys, bool all)
{
    conn_t *gone = NULL;

    vlc_mutex_lock(&sys->lock);
    conn_t **pp = &sys->conns;
    while (*pp != NULL)
    {
        conn_t *c = *pp;
        if (all || atomic_load(&c->done))
        {
            *pp = c->next;
            c->next = gone;
            gone = c;
            sys->nconns--;
        }
        else
            pp = &c->next;
    }
    vlc_mutex_unlock(&sys->lock);

    while (gone != NULL)
    {
        conn_t *c = gone;
        gone = c->next;
        if (!atomic_load(&c->done))
            vlc_cancel(c->thread);
        vlc_join(c->thread, NULL);
        free(c);
    }
}

static void *AcceptThread(void *data)
{
    intf_thread_t *intf = data;
    intf_sys_t *sys = intf->p_sys;

    unsigned nfds = 0;
    while (sys->fds[nfds] != -1)
        nfds++;

    struct pollfd ufd[nfds];
    for (unsigned i = 0; i < nfds; i++)
        ufd[i] = (struct pollfd){ .fd = sys->fds[i], .events = POLLIN };

    for (;;)
    {
        int ret = vlc_poll_i11e(ufd, nfds, 1000);
        ReapConns(sys, false);
        if (ret <= 0)
            continue;

        for (unsigned i = 0; i < nfds; i++)
        {
            if (!(ufd[i].revents & POLLIN))
                continue;
            int fd = vlc_accept(sys->fds[i], NULL, NULL, true);
            if (fd == -1)
                continue;

            vlc_mutex_lock(&sys->lock);
            unsigned n = sys->nconns;
            vlc_mutex_unlock(&sys->lock);
            if (n >= MAX_CONNECTIONS)
            {
                net_Close(fd);
                continue;
            }
            vlc_tls_t *tls = vlc_tls_SocketOpen(fd);
            if (tls == NULL)
            {
                net_Close(fd);
                continue;
            }
            conn_t *c = malloc(sizeof (*c));
            if (c == NULL)
            {
                vlc_tls_SessionDelete(tls);
                continue;
            }
            c->intf = intf;
            c->tls = tls;
            if (net_GetPeerAddress(fd, c->peer, NULL))
                snprintf(c->peer, sizeof (c->peer), "?");
            atomic_init(&c->done, false);

            vlc_mutex_lock(&sys->lock);
            if (vlc_clone(&c->thread, ConnThread, c) == 0)
            {
                c->next = sys->conns;
                sys->conns = c;
                sys->nconns++;
            }
            else
            {
                vlc_tls_SessionDelete(tls);
                free(c);
            }
            vlc_mutex_unlock(&sys->lock);
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Module                                                              */
/* ------------------------------------------------------------------ */

/* Listens on every address of a comma-separated list ("127.0.0.1,100.64.1.2").
 * An address that cannot be opened (a VPN that is not up yet, say) is logged
 * and skipped; it fails only if none could be opened. The result is the
 * -1-terminated array net_ListenClose() expects. */
static int *ListenOnAll(vlc_object_t *obj, const char *list, unsigned port)
{
    char *copy = strdup(list != NULL && list[0] != '\0' ? list : "127.0.0.1");
    if (copy == NULL)
        return NULL;

    int *all = NULL;
    size_t count = 0;
    char *save = NULL;
    for (char *a = strtok_r(copy, ", ", &save); a != NULL; a = strtok_r(NULL, ", ", &save))
    {
        int *fds = net_ListenTCP(obj, a, port);
        if (fds == NULL)
        {
            msg_Warn(obj, "cannot listen on %s port %u", a, port);
            continue;
        }
        size_t n = 0;
        while (fds[n] != -1)
            n++;
        int *grown = realloc(all, (count + n + 1) * sizeof (int));
        if (grown == NULL)
        {
            net_ListenClose(fds);
            continue;
        }
        all = grown;
        memcpy(all + count, fds, n * sizeof (int));
        count += n;
        all[count] = -1;
        free(fds);                  /* the descriptors now belong to 'all' */
        msg_Info(obj, "LJT-Classical web server listening on %s port %u", a, port);
    }
    free(copy);
    return count > 0 ? all : (free(all), NULL);
}

/* Status for whoever shows it (the Preferences page): "running|<hosts>|<port>",
 * "stopped" or "error|<reason>", in the "ljtweb-status" variable of libvlc. */
static void SetStatus(intf_thread_t *intf, const char *fmt, ...)
{
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof (text), fmt, ap);
    va_end(ap);
    var_SetString(vlc_object_instance(intf), "ljtweb-status", text);
}

/* Reads the settings and starts listening. Needs sys->control (or exclusive
 * access, as in Open). */
static int StartListening(intf_thread_t *intf)
{
    intf_sys_t *sys = intf->p_sys;
    if (sys->running)
        return VLC_SUCCESS;

    char *hash = StoredHash(VLC_OBJECT(intf));
    if (hash == NULL)
    {
        msg_Err(intf, "the web server needs a password (--ljtweb-password)");
        SetStatus(intf, "error|a password is required");
        return VLC_EGENERIC;
    }

    char *host = var_InheritString(intf, "ljtweb-host");
    unsigned port = var_InheritInteger(intf, "ljtweb-port");
    int *fds = ListenOnAll(VLC_OBJECT(intf), host, port);
    if (fds == NULL)
    {
        msg_Err(intf, "cannot listen on %s port %u",
                host != NULL ? host : "127.0.0.1", port);
        SetStatus(intf, "error|cannot listen on %s port %u",
                  host != NULL ? host : "127.0.0.1", port);
        free(host);
        free(hash);
        return VLC_EGENERIC;
    }

    free(sys->hash);
    sys->hash = hash;
    sys->fds = fds;
    memset(sys->sessions, 0, sizeof (sys->sessions));   /* new password: sign everybody out */
    if (vlc_clone(&sys->thread, AcceptThread, intf))
    {
        net_ListenClose(sys->fds);
        sys->fds = NULL;
        SetStatus(intf, "error|cannot start a thread");
        free(host);
        return VLC_EGENERIC;
    }
    sys->running = true;
    SetStatus(intf, "running|%s|%u", host != NULL && host[0] ? host : "127.0.0.1", port);
    free(host);
    return VLC_SUCCESS;
}

static void StopListening(intf_thread_t *intf)
{
    intf_sys_t *sys = intf->p_sys;
    if (!sys->running)
        return;
    vlc_cancel(sys->thread);
    vlc_join(sys->thread, NULL);
    ReapConns(sys, true);
    net_ListenClose(sys->fds);
    sys->fds = NULL;
    sys->running = false;
    msg_Info(intf, "LJT-Classical web server stopped");
    SetStatus(intf, "stopped");
}

/* "ljtweb-control" on libvlc: "start" (also restarts with the current
 * settings), or "stop". Set by the Preferences page. */
static int ControlChanged(vlc_object_t *obj, const char *name, vlc_value_t old,
                          vlc_value_t cur, void *data)
{
    intf_thread_t *intf = data;
    intf_sys_t *sys = intf->p_sys;
    (void) obj; (void) name; (void) old;

    vlc_mutex_lock(&sys->control);
    if (cur.psz_string != NULL && !strcmp(cur.psz_string, "start"))
    {
        StopListening(intf);
        StartListening(intf);
    }
    else if (cur.psz_string != NULL && !strcmp(cur.psz_string, "stop"))
        StopListening(intf);
    vlc_mutex_unlock(&sys->control);
    return VLC_SUCCESS;
}

static int Open(vlc_object_t *obj)
{
    intf_thread_t *intf = (intf_thread_t *)obj;

    intf_sys_t *sys = calloc(1, sizeof (*sys));
    if (sys == NULL)
        return VLC_ENOMEM;

    sys->root = var_InheritString(intf, "ljtweb-root");
    if (sys->root == NULL || sys->root[0] == '\0')
    {
        free(sys->root);
        sys->root = config_GetSysPath(VLC_PKG_DATA_DIR, "ljtweb");
    }
    vlc_mutex_init(&sys->lock);
    vlc_mutex_init(&sys->control);
    vlc_mutex_init(&sys->kdf);
    intf->p_sys = sys;

    libvlc_int_t *libvlc = vlc_object_instance(intf);
    var_Create(libvlc, "ljtweb-status", VLC_VAR_STRING);
    var_Create(libvlc, "ljtweb-control", VLC_VAR_STRING);

    if (StartListening(intf))
    {
        free(sys->root);
        free(sys->hash);
        free(sys);
        return VLC_EGENERIC;
    }
    var_AddCallback(libvlc, "ljtweb-control", ControlChanged, intf);
    return VLC_SUCCESS;
}

static void Close(vlc_object_t *obj)
{
    intf_thread_t *intf = (intf_thread_t *)obj;
    intf_sys_t *sys = intf->p_sys;

    var_DelCallback(vlc_object_instance(intf), "ljtweb-control", ControlChanged, intf);
    vlc_mutex_lock(&sys->control);
    StopListening(intf);
    vlc_mutex_unlock(&sys->control);
    free(sys->root);
    free(sys->hash);
    free(sys);
}

#define HOST_TEXT N_("Listen address")
#define HOST_LONGTEXT N_("Address(es) the web server listens on, separated by " \
    "commas. The default only accepts connections from this computer. Add the " \
    "address of your VPN interface (for example NetBird) to reach it from your phone.")
#define PORT_TEXT N_("Port")
#define PASS_TEXT N_("Password")
#define PASS_LONGTEXT N_("Password to open the web app. The web server does " \
    "not start without one. It is kept only as a salted hash: a password " \
    "typed here is converted, and removed from the settings, the next time " \
    "the server starts or LJT-Classical launches.")
#define HASH_TEXT N_("Password hash")
#define HASH_LONGTEXT N_("The stored form of the web server password. Set it " \
    "with the password option, not by hand.")
#define ROOT_TEXT N_("Web app folder")
#define ROOT_LONGTEXT N_("Folder holding the web app (index.html and so on). " \
    "Leave empty to use the one installed with LJT-Classical.")

#define PLAYLISTS_TEXT N_("Let the web app change playlists and radio stations")
#define PLAYLISTS_LONGTEXT N_("Allow whoever has the password to create playlists, add tracks to " \
    "them, and add or remove radio stations from the web app. Off by default: the web app can then only browse and play.")

#define ENABLE_TEXT N_("Start the web server automatically")
#define ENABLE_LONGTEXT N_("Start the web server whenever LJT-Classical starts. " \
    "A password is required.")

/* Starts the interface at launch when the user turned it on in Preferences. */
static void AutoRun(libvlc_int_t *libvlc)
{
    /* A password saved by Preferences while the server was off: hash it now */
    free(StoredHash(VLC_OBJECT(libvlc)));

    if (var_InheritBool(libvlc, "ljtweb-enable"))
        intf_Create(libvlc, MODULE_STRING);
}

vlc_module_begin()
    set_shortname(N_("Web server"))
    set_description(N_("LJT-Classical web server (stream your library to a browser)"))
    set_subcategory(SUBCAT_INTERFACE_CONTROL)
    set_capability("interface", 0)
    set_callbacks(Open, Close)
    add_string("ljtweb-host", "127.0.0.1", HOST_TEXT, HOST_LONGTEXT)
    add_integer_with_range("ljtweb-port", 8090, 1, 65535, PORT_TEXT, PORT_TEXT)
    add_password("ljtweb-password", "", PASS_TEXT, PASS_LONGTEXT)
    add_string("ljtweb-password-hash", "", HASH_TEXT, HASH_LONGTEXT)
        change_private()
    add_directory("ljtweb-root", NULL, ROOT_TEXT, ROOT_LONGTEXT)
    add_shortcut("ljtweb")
    add_bool("ljtweb-enable", false, ENABLE_TEXT, ENABLE_LONGTEXT)
    add_bool("ljtweb-playlists", false, PLAYLISTS_TEXT, PLAYLISTS_LONGTEXT)
    add_submodule()
        set_capability("autorun", 30)
        set_callback(AutoRun)
vlc_module_end()
