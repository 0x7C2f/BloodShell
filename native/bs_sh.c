#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <wchar.h>

#define BS_HIST_CAP 256
#define BS_HIST_LEN 512
#define BS_MAX_JOBS 32
#define BS_MAX_PROCS 16
#define BS_MAX_ARGS 64

typedef struct {
    int id;
    pid_t pgid;
    int active;
    int stopped;
    char cmd[256];
} BsJob;

static char g_hist[BS_HIST_CAP][BS_HIST_LEN];
static int g_hist_count = 0;
static BsJob g_jobs[BS_MAX_JOBS];
static int g_next_job_id = 1;
static int g_interactive_init = 0;
static pid_t g_shell_pgid = 0;
static struct termios g_orig_tios;
static int g_lines = 1;       // lines occupied by the last drawn prompt+buffer
static int g_cursor_line = 1; // 1-based line within that block holding the cursor

static void hist_add(const char *line) {
    if (!line || !line[0]) return;
    if (g_hist_count > 0 && strcmp(g_hist[g_hist_count - 1], line) == 0) return;
    if (g_hist_count < BS_HIST_CAP) {
        snprintf(g_hist[g_hist_count], BS_HIST_LEN, "%s", line);
        g_hist_count++;
    } else {
        memmove(g_hist[0], g_hist[1], (size_t)(BS_HIST_CAP - 1) * BS_HIST_LEN);
        snprintf(g_hist[BS_HIST_CAP - 1], BS_HIST_LEN, "%s", line);
    }
}

static int hist_file_path(char *buf, size_t cap) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return -1;
    int n = snprintf(buf, cap, "%s/.bs/history", home);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

void bs_sh_init(void) {
    setlocale(LC_ALL, "");
    if (g_interactive_init) return;
    g_interactive_init = 1;
    if (isatty(STDIN_FILENO)) {
        g_shell_pgid = getpgrp();
        signal(SIGINT, SIG_IGN);
        signal(SIGQUIT, SIG_IGN);
        signal(SIGTSTP, SIG_IGN);
        signal(SIGTTIN, SIG_IGN);
        signal(SIGTTOU, SIG_IGN);
        tcgetattr(STDIN_FILENO, &g_orig_tios);
    }
    char path[512];
    if (hist_file_path(path, sizeof(path)) == 0) {
        FILE *fp = fopen(path, "r");
        if (fp) {
            char line[BS_HIST_LEN];
            while (fgets(line, sizeof(line), fp)) {
                size_t len = strlen(line);
                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
                hist_add(line);
            }
            fclose(fp);
        }
    }
}

void bs_sh_history_save(void) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/.bs", home);
    mkdir(dir, 0755);
    char path[512];
    if (hist_file_path(path, sizeof(path)) != 0) return;
    FILE *fp = fopen(path, "w");
    if (!fp) return;
    for (int i = 0; i < g_hist_count; i++) {
        fprintf(fp, "%s\n", g_hist[i]);
    }
    fclose(fp);
}

void bs_sh_history_print(void) {
    for (int i = 0; i < g_hist_count; i++) {
        printf("%4d  %s\n", i + 1, g_hist[i]);
    }
    fflush(stdout);
}

static int term_cols(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return (int)ws.ws_col;
    return 80;
}

/* Decode one UTF-8 character at p. *adv receives the byte count consumed and
 * the return value is the character's display width: 0 for non-printable,
 * 1 for invalid UTF-8 (the byte is emitted as-is). */
static int utf8_char_info(const unsigned char *p, int remaining, int *adv) {
    unsigned char c = p[0];
    int extra;
    if (c < 0x80) {
        *adv = 1;
        return c == 0 ? 0 : 1;
    }
    if ((c & 0xE0) == 0xC0) extra = 1;
    else if ((c & 0xF0) == 0xE0) extra = 2;
    else if ((c & 0xF8) == 0xF0) extra = 3;
    else { *adv = 1; return 1; } /* stray continuation byte / bad lead */
    if (remaining < 1 + extra) { *adv = 1; return 1; }
    for (int i = 1; i <= extra; i++)
        if ((p[i] & 0xC0) != 0x80) { *adv = 1; return 1; }
    mbstate_t st;
    memset(&st, 0, sizeof(st));
    wchar_t wc;
    size_t r = mbrtowc(&wc, (const char *)p, (size_t)remaining, &st);
    if (r == (size_t)-1 || r == (size_t)-2) { *adv = 1; return 1; }
    if (r == 0) { *adv = 1; return 0; }
    int w = wcwidth(wc);
    *adv = (int)r;
    return w < 0 ? 0 : w;
}

/* Display width of the first n bytes of s (n < 0 means NUL-terminated).
 * ANSI CSI sequences (ESC '[' .. final byte 0x40-0x7e) carry no width. */
static int vis_width_n(const char *s, int n) {
    if (!s) return 0;
    if (n < 0) n = (int)strlen(s);
    int width = 0;
    const unsigned char *p = (const unsigned char *)s;
    int remaining = n;
    while (remaining > 0) {
        if (p[0] == 0x1b && remaining >= 2 && p[1] == '[') {
            int i = 2;
            while (i < remaining && !(p[i] >= 0x40 && p[i] <= 0x7e)) i++;
            if (i < remaining) {
                p += i + 1;
                remaining -= i + 1;
                continue;
            }
            break; /* unterminated CSI: ignore the tail */
        }
        int adv = 0;
        width += utf8_char_info(p, remaining, &adv);
        p += adv;
        remaining -= adv;
    }
    return width;
}

static int vis_width(const char *s) {
    return s ? vis_width_n(s, -1) : 0;
}

/* Emit s[0..n) to stdout, wrapping at cols columns. ANSI CSI sequences are
 * emitted verbatim without consuming width; invalid UTF-8 emits one byte and
 * counts as one column. *col receives the next write column. */
static void print_text(const char *s, int n, int cols, int *col) {
    if (!s) return;
    if (n < 0) n = (int)strlen(s);
    const unsigned char *p = (const unsigned char *)s;
    int remaining = n;
    while (remaining > 0) {
        if (p[0] == 0x1b && remaining >= 2 && p[1] == '[') {
            int i = 2;
            while (i < remaining && !(p[i] >= 0x40 && p[i] <= 0x7e)) i++;
            if (i < remaining) {
                fwrite(p, 1, (size_t)(i + 1), stdout);
                p += i + 1;
                remaining -= i + 1;
                continue;
            }
        }
        int adv = 0;
        int w = utf8_char_info(p, remaining, &adv);
        if (w > 0 && *col + w > cols) {
            fputs("\r\n\x1b[2K", stdout);
            *col = 0;
        }
        fwrite(p, 1, (size_t)adv, stdout);
        *col += w;
        p += adv;
        remaining -= adv;
    }
}

/* Redraw prompt+buf with the cursor at index cur. The previous drawing is a
 * g_lines-line block whose cursor sits on g_cursor_line; move to its top,
 * erase every line of the block, reprint with manual wrapping, then place the
 * cursor at cur (possibly on an earlier line than the block end). */
static void redraw_line(const char *prompt, const char *buf, int len, int cur) {
    int cols = term_cols();
    int pw = vis_width(prompt);
    int bv = vis_width_n(buf, len);
    int total = pw + bv;
    int new_lines = total <= 0 ? 1 : 1 + (total - 1) / cols;
    int cur_vis = pw + vis_width_n(buf, cur);
    int new_cursor_line = cur_vis <= 0 ? 1 : 1 + (cur_vis - 1) / cols;

    if (g_cursor_line > 1)
        printf("\x1b[%dA", g_cursor_line - 1);
    fputs("\r", stdout);

    fputs("\x1b[2K", stdout);
    for (int i = 1; i < g_lines; i++)
        fputs("\r\n\x1b[2K", stdout);
    if (g_lines > 1)
        printf("\x1b[%dA", g_lines - 1);
    fputs("\r", stdout);

    int col = 0;
    print_text(prompt, -1, cols, &col);
    print_text(buf, len, cols, &col);

    int cur_buf_vis = vis_width_n(buf, cur);
    if (cur != len) {
        int line = (pw + cur_buf_vis) / cols + 1;
        int c = (pw + cur_buf_vis) % cols;
        if (c == 0 && pw + cur_buf_vis > 0) {
            line = (pw + cur_buf_vis) / cols;
            c = 0;
        }
        if (line == new_lines) {
            int back = bv - cur_buf_vis;
            if (back > 0)
                printf("\x1b[%dD", back);
        } else {
            if (line < new_lines)
                printf("\x1b[%dA", new_lines - line);
            fputs("\r", stdout);
            if (c > 0)
                printf("\x1b[%dC", c);
        }
    }
    fflush(stdout);

    g_lines = new_lines;
    g_cursor_line = new_cursor_line;
}

static int try_complete(char *buf, int *len, int *cur, int cap) {
    int word_start = *cur;
    while (word_start > 0 && buf[word_start - 1] != ' ' && buf[word_start - 1] != '\t') {
        word_start--;
    }
    int is_first = 1;
    for (int i = 0; i < word_start; i++) {
        if (buf[i] != ' ' && buf[i] != '\t') { is_first = 0; break; }
    }
    int wlen = *cur - word_start;
    char prefix[256];
    if (wlen >= (int)sizeof(prefix)) return 0;
    memcpy(prefix, buf + word_start, (size_t)wlen);
    prefix[wlen] = '\0';

    char matches[64][256];
    int nmatch = 0;
    int is_dir[64];
    memset(is_dir, 0, sizeof(is_dir));

    if (is_first && strchr(prefix, '/') == NULL && wlen > 0) {
        const char *path_env = getenv("PATH");
        if (path_env) {
            char *pcopy = strdup(path_env);
            if (pcopy) {
                for (char *d = strtok(pcopy, ":"); d && nmatch < 64; d = strtok(NULL, ":")) {
                    DIR *dir = opendir(d);
                    if (!dir) continue;
                    struct dirent *de;
                    while ((de = readdir(dir)) && nmatch < 64) {
                        if (strncmp(de->d_name, prefix, (size_t)wlen) == 0) {
                            int dup = 0;
                            for (int k = 0; k < nmatch; k++) {
                                if (strcmp(matches[k], de->d_name) == 0) { dup = 1; break; }
                            }
                            if (!dup) {
                                snprintf(matches[nmatch], 256, "%s", de->d_name);
                                nmatch++;
                            }
                        }
                    }
                    closedir(dir);
                }
                free(pcopy);
            }
        }
    } else {
        char dpath[256] = ".";
        const char *base = prefix;
        const char *slash = strrchr(prefix, '/');
        if (slash) {
            size_t dl = (size_t)(slash - prefix);
            if (dl == 0) strcpy(dpath, "/");
            else {
                if (dl >= sizeof(dpath)) dl = sizeof(dpath) - 1;
                memcpy(dpath, prefix, dl);
                dpath[dl] = '\0';
            }
            base = slash + 1;
        }
        size_t blen = strlen(base);
        DIR *dir = opendir(dpath);
        if (dir) {
            struct dirent *de;
            while ((de = readdir(dir)) && nmatch < 64) {
                if (blen == 0 && de->d_name[0] == '.') continue;
                if (strncmp(de->d_name, base, blen) == 0) {
                    char full[512];
                    if (slash) snprintf(full, sizeof(full), "%s%s%s", dpath, strcmp(dpath, "/") == 0 ? "" : "/", de->d_name);
                    else snprintf(full, sizeof(full), "%s", de->d_name);
                    struct stat st;
                    int dir_flag = (stat(full, &st) == 0 && S_ISDIR(st.st_mode));
                    if (slash) snprintf(matches[nmatch], 256, "%s%s%s", dpath, strcmp(dpath, "/") == 0 ? "" : "/", de->d_name);
                    else snprintf(matches[nmatch], 256, "%s", de->d_name);
                    is_dir[nmatch] = dir_flag;
                    nmatch++;
                }
            }
            closedir(dir);
        }
    }

    if (nmatch == 0) return 0;
    if (nmatch == 1) {
        char ins[260];
        snprintf(ins, sizeof(ins), "%s%s", matches[0], is_dir[0] ? "/" : " ");
        int ilen = (int)strlen(ins);
        int delta = ilen - wlen;
        if (*len + delta < cap - 1) {
            memmove(buf + word_start + ilen, buf + *cur, (size_t)(*len - *cur));
            memcpy(buf + word_start, ins, (size_t)ilen);
            *len += delta;
            *cur = word_start + ilen;
            buf[*len] = '\0';
        }
        return 1;
    }

    // Print options if multiple matches
    fputc('\n', stdout);
    for (int i = 0; i < nmatch; i++) {
        fprintf(stdout, "%s%s  ", matches[i], is_dir[i] ? "/" : "");
    }
    fputc('\n', stdout);
    return 2;
}

int32_t bs_sh_readline(const char *prompt, uint8_t *out, int32_t cap) {
    if (!out || cap <= 1) return -1;
    if (!isatty(STDIN_FILENO)) {
        if (!fgets((char *)out, cap, stdin)) return -1;
        int32_t n = (int32_t)strlen((char *)out);
        while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) out[--n] = '\0';
        return n;
    }

    struct termios raw = g_orig_tios;
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
    raw.c_iflag &= (tcflag_t)~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSADRAIN, &raw);

    char *buf = (char *)out;
    int len = 0;
    int cur = 0;
    int hidx = g_hist_count;
    buf[0] = '\0';
    int cols = term_cols();
    int col = 0;
    fputs("\r\x1b[2K", stdout);
    print_text(prompt, -1, cols, &col);
    fflush(stdout);
    g_lines = col <= 0 ? 1 : 1 + (col - 1) / cols;
    int pw = vis_width(prompt);
    g_cursor_line = pw <= 0 ? 1 : 1 + (pw - 1) / cols;

    int32_t ret = 0;
    for (;;) {
        unsigned char c = 0;
        ssize_t r = read(STDIN_FILENO, &c, 1);
        if (r <= 0) { ret = -1; break; }

        if (c == '\r' || c == '\n') {
            fputc('\n', stdout);
            fflush(stdout);
            buf[len] = '\0';
            if (len > 0) hist_add(buf);
            ret = len;
            break;
        }
        if (c == 3) { // Ctrl+C
            fputs("^C\n", stdout);
            fflush(stdout);
            ret = -2;
            break;
        }
        if (c == 4) { // Ctrl+D
            if (len == 0) {
                fputc('\n', stdout);
                fflush(stdout);
                ret = -1;
                break;
            }
            continue;
        }
        if (c == 12) { // Ctrl+L
            fputs("\x1b[2J\x1b[H", stdout);
            g_lines = 1;
            g_cursor_line = 1;
            redraw_line(prompt, buf, len, cur);
            continue;
        }
        if (c == 1) { // Ctrl+A
            cur = 0;
            redraw_line(prompt, buf, len, cur);
            continue;
        }
        if (c == 5) { // Ctrl+E
            cur = len;
            redraw_line(prompt, buf, len, cur);
            continue;
        }
        if (c == '\t') {
            int cr = try_complete(buf, &len, &cur, cap);
            if (cr > 0) {
                if (cr == 2) { // option lines were printed below; block restarts here
                    g_lines = 1;
                    g_cursor_line = 1;
                }
                redraw_line(prompt, buf, len, cur);
            }
            continue;
        }
        if (c == 127 || c == 8) { // Backspace
            if (cur > 0) {
                memmove(buf + cur - 1, buf + cur, (size_t)(len - cur));
                cur--;
                len--;
                buf[len] = '\0';
                redraw_line(prompt, buf, len, cur);
            }
            continue;
        }
        if (c == 27) {
            unsigned char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) <= 0) continue;
            if (seq[0] == '[') {
                if (read(STDIN_FILENO, &seq[1], 1) <= 0) continue;
                if (seq[1] == 'D' && cur > 0) cur--;
                else if (seq[1] == 'C' && cur < len) cur++;
                else if (seq[1] == 'H') cur = 0;
                else if (seq[1] == 'F') cur = len;
                else if (seq[1] == 'A' && hidx > 0) {
                    hidx--;
                    len = snprintf(buf, (size_t)cap, "%s", g_hist[hidx]);
                    if (len >= cap) len = cap - 1;
                    cur = len;
                } else if (seq[1] == 'B') {
                    if (hidx < g_hist_count - 1) {
                        hidx++;
                        len = snprintf(buf, (size_t)cap, "%s", g_hist[hidx]);
                        if (len >= cap) len = cap - 1;
                        cur = len;
                    } else {
                        hidx = g_hist_count;
                        len = 0; cur = 0; buf[0] = '\0';
                    }
                } else if (seq[1] == '3') {
                    unsigned char tilde = 0;
                    if (read(STDIN_FILENO, &tilde, 1) > 0 && tilde == '~' && cur < len) {
                        memmove(buf + cur, buf + cur + 1, (size_t)(len - cur - 1));
                        len--;
                        buf[len] = '\0';
                    }
                }
                redraw_line(prompt, buf, len, cur);
            }
            continue;
        }
        if (c >= 32 && len < cap - 1) {
            memmove(buf + cur + 1, buf + cur, (size_t)(len - cur));
            buf[cur] = (char)c;
            cur++;
            len++;
            buf[len] = '\0';
            redraw_line(prompt, buf, len, cur);
        }
    }

    tcsetattr(STDIN_FILENO, TCSADRAIN, &g_orig_tios);
    return ret;
}

static BsJob *job_add(pid_t pgid, int stopped, const char *cmd) {
    for (int i = 0; i < BS_MAX_JOBS; i++) {
        if (!g_jobs[i].active) {
            g_jobs[i].id = g_next_job_id++;
            g_jobs[i].pgid = pgid;
            g_jobs[i].active = 1;
            g_jobs[i].stopped = stopped;
            snprintf(g_jobs[i].cmd, sizeof(g_jobs[i].cmd), "%s", cmd ? cmd : "");
            return &g_jobs[i];
        }
    }
    return NULL;
}

void bs_sh_reap(void) {
    int status = 0;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0) {
        for (int i = 0; i < BS_MAX_JOBS; i++) {
            if (g_jobs[i].active && g_jobs[i].pgid == pid) {
                if (WIFSTOPPED(status)) {
                    g_jobs[i].stopped = 1;
                } else {
                    printf("[%d] Done  %s\n", g_jobs[i].id, g_jobs[i].cmd);
                    fflush(stdout);
                    g_jobs[i].active = 0;
                }
            }
        }
    }
}

void bs_sh_jobs_list(void) {
    bs_sh_reap();
    for (int i = 0; i < BS_MAX_JOBS; i++) {
        if (g_jobs[i].active) {
            printf("[%d] %-8s %s\n", g_jobs[i].id, g_jobs[i].stopped ? "Stopped" : "Running", g_jobs[i].cmd);
        }
    }
    fflush(stdout);
}

static BsJob *job_find(int id) {
    if (id <= 0) {
        for (int i = BS_MAX_JOBS - 1; i >= 0; i--) {
            if (g_jobs[i].active) return &g_jobs[i];
        }
        return NULL;
    }
    for (int i = 0; i < BS_MAX_JOBS; i++) {
        if (g_jobs[i].active && g_jobs[i].id == id) return &g_jobs[i];
    }
    return NULL;
}

int32_t bs_sh_fg(int32_t id) {
    BsJob *j = job_find(id);
    if (!j) {
        fprintf(stderr, "bsh: fg: no such job\n");
        return 1;
    }
    j->stopped = 0;
    kill(-j->pgid, SIGCONT);
    if (isatty(STDIN_FILENO)) tcsetpgrp(STDIN_FILENO, j->pgid);
    int status = 0;
    waitpid(-j->pgid, &status, WUNTRACED);
    if (isatty(STDIN_FILENO)) tcsetpgrp(STDIN_FILENO, g_shell_pgid);
    if (WIFSTOPPED(status)) {
        j->stopped = 1;
        fprintf(stderr, "\n[%d] Stopped  %s\n", j->id, j->cmd);
        return 148;
    }
    j->active = 0;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

int32_t bs_sh_bg(int32_t id) {
    BsJob *j = job_find(id);
    if (!j) {
        fprintf(stderr, "bsh: bg: no such job\n");
        return 1;
    }
    j->stopped = 0;
    kill(-j->pgid, SIGCONT);
    printf("[%d] %s &\n", j->id, j->cmd);
    fflush(stdout);
    return 0;
}

// spec format: commands separated by unescaped ASCII 0x1E (RS), args separated by
// unescaped ASCII 0x1F (US).  User data is escaped with 0x02 (STX):
//   \x02\x1f -> \x1f   \x02\x1e -> \x1e   \x02\x01 -> \x01   \x02\x02 -> \x02
// Redirects are standalone tokens \x01<, \x01>, \x01>> followed by the (unescaped)
// filename token.
typedef struct {
    char *argv[BS_MAX_ARGS];
    int argc;
    char *redir_in;
    char *redir_out;
    int redir_append;
} BsCmd;

// Finalize one parsed argument token `arg` (already unescaped in place) into the
// current command `cur`.  Redirect marker tokens consume the following filename.
static void bs_sh_finalize_arg(BsCmd *cur, char *arg, int *pending_redir) {
    if (*pending_redir) {
        switch (*pending_redir) {
        case 1: cur->redir_in = arg; break;
        case 2: cur->redir_out = arg; cur->redir_append = 0; break;
        case 3: cur->redir_out = arg; cur->redir_append = 1; break;
        }
        *pending_redir = 0;
        return;
    }
    if (strcmp(arg, "\x01<") == 0) { *pending_redir = 1; return; }
    if (strcmp(arg, "\x01>>") == 0) { *pending_redir = 3; return; }
    if (strcmp(arg, "\x01>") == 0) { *pending_redir = 2; return; }
    if (cur->argc < BS_MAX_ARGS - 1) {
        cur->argv[cur->argc++] = arg;
    }
}

int32_t bs_sh_exec_pipeline(const char *spec, int32_t background, const char *display_cmd) {
    if (!spec || !spec[0]) return 0;

    char *copy = strdup(spec);
    if (!copy) return 1;

    BsCmd cmds[BS_MAX_PROCS];
    int ncmds = 0;
    memset(cmds, 0, sizeof(cmds));
    BsCmd *cur = &cmds[0];
    ncmds = 1;

    /* Parse the spec char-by-char, unescaping 0x02 sequences in place and
     * splitting commands on unescaped 0x1e and args on unescaped 0x1f. */
    char *p = copy;
    char *arg_start = p;
    int pending_redir = 0; /* 0=none, 1=in, 2=out, 3=append */

    for (;;) {
        unsigned char c = (unsigned char)*p;
        if (c == '\0') {
            break;
        }
        if (c == 0x02u) {
            /* Escape sequence: drop the 0x02; the next byte is literal data. */
            memmove(p, p + 1, strlen(p + 1) + 1);
            p++; /* keep the literal byte, advance past it */
            continue;
        }
        if (c == 0x1fu) {
            /* arg separator */
            if (arg_start < p) {
                *p = '\0';
                bs_sh_finalize_arg(cur, arg_start, &pending_redir);
            }
            arg_start = p + 1;
            p++;
            continue;
        }
        if (c == 0x1eu) {
            /* command separator */
            if (arg_start < p) {
                *p = '\0';
                bs_sh_finalize_arg(cur, arg_start, &pending_redir);
            }
            if (ncmds < BS_MAX_PROCS) {
                cur = &cmds[ncmds++];
            } else {
                cur = &cmds[BS_MAX_PROCS - 1];
            }
            arg_start = p + 1;
            p++;
            continue;
        }
        p++;
    }
    /* finalize the last arg of the last command, if any */
    if (arg_start < p) {
        *p = '\0';
        bs_sh_finalize_arg(cur, arg_start, &pending_redir);
    }

    /* Drop trailing empty commands. */
    while (ncmds > 1 && cmds[ncmds - 1].argc == 0) ncmds--;

    int prev_fd = -1;
    pid_t pgid = 0;
    pid_t last_pid = 0;

    for (int i = 0; i < ncmds; i++) {
        BsCmd *c = &cmds[i];
        char **argv = c->argv;
        int argc = c->argc;
        const char *redir_in = c->redir_in;
        const char *redir_out = c->redir_out;
        int redir_append = c->redir_append;

        int pipefd[2] = { -1, -1 };
        if (i + 1 < ncmds) {
            if (pipe(pipefd) < 0) {
                perror("bsh: pipe");
                free(copy);
                return 1;
            }
        }

        argv[argc] = NULL;

        if (argc == 0) {
            if (pipefd[0] >= 0) close(pipefd[0]);
            if (pipefd[1] >= 0) close(pipefd[1]);
            continue;
        }

        pid_t pid = fork();
        if (pid == 0) {
            if (pgid == 0) pgid = getpid();
            setpgid(0, pgid);
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGTTIN, SIG_DFL);
            signal(SIGTTOU, SIG_DFL);

            if (prev_fd >= 0) {
                dup2(prev_fd, STDIN_FILENO);
                close(prev_fd);
            }
            if (pipefd[1] >= 0) {
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[1]);
                close(pipefd[0]);
            }
            if (redir_in) {
                int fd = open(redir_in, O_RDONLY);
                if (fd < 0) { perror(redir_in); _exit(1); }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }
            if (redir_out) {
                int flags = O_WRONLY | O_CREAT | (redir_append ? O_APPEND : O_TRUNC);
                int fd = open(redir_out, flags, 0644);
                if (fd < 0) { perror(redir_out); _exit(1); }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }
            execvp(argv[0], argv);
            fprintf(stderr, "bsh: %s: %s\n", argv[0], strerror(errno));
            _exit(errno == ENOENT ? 127 : 126);
        }

        if (pid > 0) {
            if (pgid == 0) pgid = pid;
            setpgid(pid, pgid);
            last_pid = pid;
        }
        if (prev_fd >= 0) close(prev_fd);
        if (pipefd[1] >= 0) close(pipefd[1]);
        prev_fd = pipefd[0];
    }

    if (prev_fd >= 0) close(prev_fd);
    free(copy);

    if (pgid == 0) return 1;
    if (background) {
        BsJob *j = job_add(pgid, 0, display_cmd);
        if (j) {
            printf("[%d] %d\n", j->id, (int)pgid);
            fflush(stdout);
        }
        return 0;
    }

    if (isatty(STDIN_FILENO)) tcsetpgrp(STDIN_FILENO, pgid);
    int status = 0;
    int last_status = 0;
    pid_t wp;
    while ((wp = waitpid(-pgid, &status, WUNTRACED)) > 0) {
        if (WIFSTOPPED(status)) {
            BsJob *j = job_add(pgid, 1, display_cmd);
            if (j) fprintf(stderr, "\n[%d] Stopped  %s\n", j->id, j->cmd);
            last_status = 148;
            break;
        }
        if (wp == last_pid) {
            last_status = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
        }
    }
    if (isatty(STDIN_FILENO)) tcsetpgrp(STDIN_FILENO, g_shell_pgid);
    return last_status;
}

int32_t bs_sh_chdir(const char *path) {
    return chdir(path ? path : "/") == 0 ? 0 : -1;
}

int32_t bs_sh_getcwd(uint8_t *out, int32_t cap) {
    if (!out || cap <= 1) return -1;
    if (!getcwd((char *)out, (size_t)cap)) return -1;
    return (int32_t)strlen((char *)out);
}

int32_t bs_sh_setenv(const char *k, const char *v) {
    if (!k || !k[0]) return -1;
    return setenv(k, v ? v : "", 1) == 0 ? 0 : -1;
}

int32_t bs_sh_unsetenv(const char *k) {
    if (!k || !k[0]) return -1;
    return unsetenv(k) == 0 ? 0 : -1;
}

int32_t bs_sh_is_tty(void) {
    return isatty(STDIN_FILENO) ? 1 : 0;
}
