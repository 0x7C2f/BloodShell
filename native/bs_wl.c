#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include "xdg-shell-client-protocol.h"

#define GLYPH_CACHE_CAP 4096
#define KEY_QUEUE_CAP 64
#define KEY_BYTES_CAP 32
#define CLICK_QUEUE_CAP 16
#define MAX_FALLBACK_FACES 8
#define MAX_ROW_CELLS 1024

typedef struct {
    int32_t col;
    int32_t row;
    int32_t ctrl;
} ClickItem;

typedef struct {
    uint32_t cp;
    uint32_t fg;
    uint32_t bg;
    uint32_t flags;
} CellDraw;

typedef struct {
    uint32_t cp;
    uint8_t bold;
    uint8_t kind;
    uint8_t valid;
    int16_t left;
    int16_t top;
    int16_t width;
    int16_t rows;
    uint8_t *alpha;
} CachedGlyph;

typedef struct {
    struct wl_buffer *buffer;
    uint32_t *pixels;
    int32_t width;
    int32_t height;
    int32_t stride;
    size_t size;
    int busy;
} ShmBuf;

typedef struct {
    uint8_t data[KEY_BYTES_CAP];
    int32_t len;
} KeyItem;

typedef struct {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct xdg_wm_base *wm_base;
    struct wl_seat *seat;
    struct wl_keyboard *keyboard;
    struct wl_pointer *pointer;
    struct wl_surface *surface;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;

    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_keymap;
    struct xkb_state *xkb_state;

    FT_Library ft;
    FT_Face face_reg;
    FT_Face face_bold;
    FT_Face fallbacks[MAX_FALLBACK_FACES];
    int num_fallbacks;
    double font_size;
    hb_font_t *hb_reg;
    hb_font_t *hb_bold;
    hb_buffer_t *hb_buf;

    CachedGlyph cache[GLYPH_CACHE_CAP];
    int32_t pending_row;
    int32_t pending_len;
    CellDraw pending_cells[MAX_ROW_CELLS];

    ShmBuf bufs[2];
    int cur_buf;
    int active_buf;

    int32_t width;
    int32_t height;
    int32_t pending_w;
    int32_t pending_h;
    int32_t cell_w;
    int32_t cell_h;
    int32_t baseline;
    int32_t pad_x;
    int32_t pad_y;
    int configured;
    int closed;
    int resized;

    KeyItem keys[KEY_QUEUE_CAP];
    int key_head;
    int key_tail;

    ClickItem clicks[CLICK_QUEUE_CAP];
    int click_head;
    int click_tail;
    int32_t ptr_x;
    int32_t ptr_y;

    uint32_t mods_ctrl;
    uint32_t mods_alt;
    uint32_t mods_shift;

    int32_t scroll_pending;
    double scroll_accum;
    int32_t scroll_have_discrete;
    int32_t alt_screen;

    int32_t sel_dragging;
    int32_t sel_active;
    int32_t sel_r0;
    int32_t sel_c0;
    int32_t sel_r1;
    int32_t sel_c1;
    int32_t sel_dirty;
    int32_t copy_pending;
    int32_t paste_pending;

    int32_t key_repeat_rate;
    int32_t key_repeat_delay;
    int32_t repeat_active;
    xkb_keycode_t repeat_kc;
    xkb_keysym_t repeat_sym;
    uint64_t repeat_next_ms;
} BsWl;

static BsWl g;

static inline uint32_t rgb_to_argb(uint32_t rgb) {
    return 0xFF000000u | (rgb & 0x00FFFFFFu);
}

static inline uint32_t blend_pixel(uint32_t dst, uint32_t fg, uint8_t a) {
    if (a == 0) return dst;
    if (a == 255) return 0xFF000000u | (fg & 0x00FFFFFFu);
    uint32_t ia = 255u - a;
    uint32_t dr = (dst >> 16) & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = dst & 0xFFu;
    uint32_t fr = (fg >> 16) & 0xFFu;
    uint32_t fg_c = (fg >> 8) & 0xFFu;
    uint32_t fb = fg & 0xFFu;
    uint32_t r = (fr * a + dr * ia + 127u) / 255u;
    uint32_t gr = (fg_c * a + dg * ia + 127u) / 255u;
    uint32_t b = (fb * a + db * ia + 127u) / 255u;
    return 0xFF000000u | (r << 16) | (gr << 8) | b;
}

static void key_push(const uint8_t *data, int32_t len) {
    if (len <= 0 || len > KEY_BYTES_CAP) return;
    int next = (g.key_tail + 1) % KEY_QUEUE_CAP;
    if (next == g.key_head) return;
    memcpy(g.keys[g.key_tail].data, data, (size_t)len);
    g.keys[g.key_tail].len = len;
    g.key_tail = next;
}

static void key_push_str(const char *s) {
    key_push((const uint8_t *)s, (int32_t)strlen(s));
}

static void shm_buf_destroy(ShmBuf *b) {
    if (b->buffer) {
        wl_buffer_destroy(b->buffer);
        b->buffer = NULL;
    }
    if (b->pixels && b->pixels != MAP_FAILED) {
        munmap(b->pixels, b->size);
        b->pixels = NULL;
    }
    b->width = 0;
    b->height = 0;
    b->stride = 0;
    b->size = 0;
    b->busy = 0;
}

static void shm_buf_release(void *data, struct wl_buffer *buffer) {
    (void)buffer;
    ShmBuf *b = (ShmBuf *)data;
    b->busy = 0;
}

static const struct wl_buffer_listener shm_buf_listener = {
    .release = shm_buf_release,
};

static int shm_buf_create(ShmBuf *b, int32_t w, int32_t h) {
    shm_buf_destroy(b);
    if (w <= 0 || h <= 0) return -1;
    int32_t stride = w * 4;
    size_t size = (size_t)stride * (size_t)h;
    int fd = memfd_create("bloodshell-shm", MFD_CLOEXEC);
    if (fd < 0) return -1;
    if (ftruncate(fd, (off_t)size) < 0) {
        close(fd);
        return -1;
    }
    void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        close(fd);
        return -1;
    }
    struct wl_shm_pool *pool = wl_shm_create_pool(g.shm, fd, (int32_t)size);
    b->buffer = wl_shm_pool_create_buffer(pool, 0, w, h, stride, WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    close(fd);
    if (!b->buffer) {
        munmap(ptr, size);
        return -1;
    }
    wl_buffer_add_listener(b->buffer, &shm_buf_listener, b);
    b->pixels = (uint32_t *)ptr;
    b->width = w;
    b->height = h;
    b->stride = stride;
    b->size = size;
    b->busy = 0;
    return 0;
}

static void xdg_wm_base_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

static void xdg_surface_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    (void)data;
    xdg_surface_ack_configure(xdg_surface, serial);
    if (g.pending_w > 0 && g.pending_h > 0 &&
        (g.pending_w != g.width || g.pending_h != g.height)) {
        g.width = g.pending_w;
        g.height = g.pending_h;
        g.resized = 1;
    }
    g.configured = 1;
}

static const struct xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure,
};

static void xdg_toplevel_configure(
    void *data,
    struct xdg_toplevel *toplevel,
    int32_t width,
    int32_t height,
    struct wl_array *states
) {
    (void)data;
    (void)toplevel;
    (void)states;
    if (width > 0 && height > 0) {
        g.pending_w = width;
        g.pending_h = height;
    }
}

static void xdg_toplevel_close(void *data, struct xdg_toplevel *toplevel) {
    (void)data;
    (void)toplevel;
    g.closed = 1;
}

static const struct xdg_toplevel_listener xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

static void kb_keymap(void *data, struct wl_keyboard *kb, uint32_t format, int32_t fd, uint32_t size) {
    (void)data;
    (void)kb;
    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1) {
        close(fd);
        return;
    }
    char *map_shm = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map_shm == MAP_FAILED) {
        close(fd);
        return;
    }
    if (g.xkb_state) xkb_state_unref(g.xkb_state);
    if (g.xkb_keymap) xkb_keymap_unref(g.xkb_keymap);
    g.xkb_keymap = xkb_keymap_new_from_string(
        g.xkb_ctx, map_shm, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS
    );
    munmap(map_shm, size);
    close(fd);
    if (g.xkb_keymap) {
        g.xkb_state = xkb_state_new(g.xkb_keymap);
    }
}

static void kb_enter(void *data, struct wl_keyboard *kb, uint32_t serial, struct wl_surface *surface, struct wl_array *keys) {
    (void)data; (void)kb; (void)serial; (void)surface; (void)keys;
    g.repeat_active = 0;
}

static void kb_leave(void *data, struct wl_keyboard *kb, uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)kb; (void)serial; (void)surface;
    g.repeat_active = 0;
}

static void kb_modifiers(void *data, struct wl_keyboard *kb, uint32_t serial, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    (void)data; (void)kb; (void)serial;
    if (!g.xkb_state) return;
    xkb_state_update_mask(g.xkb_state, depressed, latched, locked, 0, 0, group);
    g.mods_ctrl = (uint32_t)xkb_state_mod_name_is_active(g.xkb_state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE);
    g.mods_alt = (uint32_t)xkb_state_mod_name_is_active(g.xkb_state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE);
    g.mods_shift = (uint32_t)xkb_state_mod_name_is_active(g.xkb_state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE);
}

static void kb_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)data; (void)kb;
    g.key_repeat_rate = rate < 0 ? 0 : (rate > 100 ? 100 : rate);
    g.key_repeat_delay = delay < 0 ? 0 : delay;
}

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/// Emit one key press (or scroll step). Returns 1 when the key produced output and can repeat.
static int emit_key(xkb_keycode_t kc, xkb_keysym_t sym) {
    if (g.mods_ctrl && g.mods_shift && (sym == XKB_KEY_Q || sym == XKB_KEY_q)) {
        g.closed = 1;
        return 0;
    }
    if ((g.mods_ctrl && g.mods_shift && (sym == XKB_KEY_C || sym == XKB_KEY_c))
        || (g.mods_ctrl && sym == XKB_KEY_Insert)) {
        g.copy_pending = 1;
        return 0;
    }
    if ((g.mods_ctrl && g.mods_shift && (sym == XKB_KEY_V || sym == XKB_KEY_v))
        || (g.mods_shift && sym == XKB_KEY_Insert)) {
        g.paste_pending = 1;
        return 0;
    }

    if ((sym == XKB_KEY_Page_Up || sym == XKB_KEY_Page_Down) && (g.mods_shift || !g.alt_screen)) {
        int32_t rows = (g.cell_h > 0) ? (g.height - 2 * g.pad_y) / g.cell_h : 24;
        if (rows < 1) rows = 1;
        g.scroll_pending += (sym == XKB_KEY_Page_Up) ? rows : -rows;
        return 1;
    }

    switch (sym) {
        case XKB_KEY_Return:
        case XKB_KEY_KP_Enter:
            if (g.mods_alt) key_push_str("\x1b\r");
            else key_push_str("\r");
            return 1;
        case XKB_KEY_BackSpace:
            if (g.mods_alt) key_push_str("\x1b\x7f");
            else key_push_str("\x7f");
            return 1;
        case XKB_KEY_Tab:
            key_push_str("\t");
            return 1;
        case XKB_KEY_ISO_Left_Tab:
            key_push_str("\x1b[Z");
            return 1;
        case XKB_KEY_Escape:
            key_push_str("\x1b");
            return 1;
        case XKB_KEY_Up:
            key_push_str("\x1b[A");
            return 1;
        case XKB_KEY_Down:
            key_push_str("\x1b[B");
            return 1;
        case XKB_KEY_Right:
            key_push_str("\x1b[C");
            return 1;
        case XKB_KEY_Left:
            key_push_str("\x1b[D");
            return 1;
        case XKB_KEY_Home:
            key_push_str("\x1b[H");
            return 1;
        case XKB_KEY_End:
            key_push_str("\x1b[F");
            return 1;
        case XKB_KEY_Page_Up:
            key_push_str("\x1b[5~");
            return 1;
        case XKB_KEY_Page_Down:
            key_push_str("\x1b[6~");
            return 1;
        case XKB_KEY_Insert:
            key_push_str("\x1b[2~");
            return 1;
        case XKB_KEY_Delete:
            key_push_str("\x1b[3~");
            return 1;
        case XKB_KEY_F1: key_push_str("\x1bOP"); return 1;
        case XKB_KEY_F2: key_push_str("\x1bOQ"); return 1;
        case XKB_KEY_F3: key_push_str("\x1bOR"); return 1;
        case XKB_KEY_F4: key_push_str("\x1bOS"); return 1;
        case XKB_KEY_F5: key_push_str("\x1b[15~"); return 1;
        case XKB_KEY_F6: key_push_str("\x1b[17~"); return 1;
        case XKB_KEY_F7: key_push_str("\x1b[18~"); return 1;
        case XKB_KEY_F8: key_push_str("\x1b[19~"); return 1;
        case XKB_KEY_F9: key_push_str("\x1b[20~"); return 1;
        case XKB_KEY_F10: key_push_str("\x1b[21~"); return 1;
        case XKB_KEY_F11: key_push_str("\x1b[23~"); return 1;
        case XKB_KEY_F12: key_push_str("\x1b[24~"); return 1;
        default: break;
    }

    char buf[KEY_BYTES_CAP];
    int n = xkb_state_key_get_utf8(g.xkb_state, kc, buf, sizeof(buf) - 1);
    if (n > 0) {
        if (g.mods_alt && n == 1 && (uint8_t)buf[0] < 0x80) {
            uint8_t out[2] = { 0x1bu, (uint8_t)buf[0] };
            key_push(out, 2);
        } else {
            key_push((const uint8_t *)buf, n);
        }
        return 1;
    }
    return 0;
}

static void repeat_tick(void) {
    if (!g.repeat_active || g.key_repeat_rate <= 0 || !g.xkb_state) return;
    uint64_t now = now_ms();
    if (now > g.repeat_next_ms + 1000u) {
        g.repeat_next_ms = now;
    }
    uint64_t interval = 1000u / (uint64_t)g.key_repeat_rate;
    if (interval == 0) interval = 1;
    int guard = 0;
    while (now >= g.repeat_next_ms && guard < 32) {
        emit_key(g.repeat_kc, g.repeat_sym);
        g.repeat_next_ms += interval;
        guard++;
    }
}

static int32_t repeat_wait_ms(int32_t timeout_ms) {
    if (!g.repeat_active || g.key_repeat_rate <= 0) return timeout_ms;
    uint64_t now = now_ms();
    if (g.repeat_next_ms <= now) return 0;
    uint64_t d = g.repeat_next_ms - now;
    if (d < (uint64_t)timeout_ms) return (int32_t)d;
    return timeout_ms;
}

static void kb_key(void *data, struct wl_keyboard *kb, uint32_t serial, uint32_t time, uint32_t key, uint32_t state) {
    (void)data; (void)kb; (void)serial; (void)time;
    if (!g.xkb_state) return;
    xkb_keycode_t kc = key + 8;
    if (state == WL_KEYBOARD_KEY_STATE_RELEASED) {
        if (g.repeat_active && kc == g.repeat_kc) g.repeat_active = 0;
        return;
    }
    if (state != WL_KEYBOARD_KEY_STATE_PRESSED) return;
    xkb_keysym_t sym = xkb_state_key_get_one_sym(g.xkb_state, kc);
    int emitted = emit_key(kc, sym);
    if (emitted && g.key_repeat_rate > 0) {
        g.repeat_active = 1;
        g.repeat_kc = kc;
        g.repeat_sym = sym;
        uint64_t delay = g.key_repeat_delay > 0 ? (uint64_t)g.key_repeat_delay : 500u;
        g.repeat_next_ms = now_ms() + delay;
    } else {
        if (g.repeat_active && kc == g.repeat_kc) g.repeat_active = 0;
    }
}

static const struct wl_keyboard_listener kb_listener = {
    .keymap = kb_keymap,
    .enter = kb_enter,
    .leave = kb_leave,
    .key = kb_key,
    .modifiers = kb_modifiers,
    .repeat_info = kb_repeat_info,
};

static void ptr_enter(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surface, wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)ptr; (void)serial; (void)surface;
    g.ptr_x = wl_fixed_to_int(sx);
    g.ptr_y = wl_fixed_to_int(sy);
}

static void ptr_leave(void *data, struct wl_pointer *ptr, uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)ptr; (void)serial; (void)surface;
}

static void ptr_motion(void *data, struct wl_pointer *ptr, uint32_t time, wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)ptr; (void)time;
    g.ptr_x = wl_fixed_to_int(sx);
    g.ptr_y = wl_fixed_to_int(sy);
    if (g.sel_dragging && g.cell_w > 0 && g.cell_h > 0) {
        int32_t col = (g.ptr_x - g.pad_x) / g.cell_w;
        int32_t row = (g.ptr_y - g.pad_y) / g.cell_h;
        if (col < 0) col = 0;
        if (row < 0) row = 0;
        if (col != g.sel_c1 || row != g.sel_r1) {
            g.sel_c1 = col;
            g.sel_r1 = row;
            g.sel_active = (g.sel_r1 != g.sel_r0 || g.sel_c1 != g.sel_c0) ? 1 : 0;
            g.sel_dirty = 1;
        }
    }
}

static void ptr_button(void *data, struct wl_pointer *ptr, uint32_t serial, uint32_t time, uint32_t button, uint32_t state) {
    (void)data; (void)ptr; (void)serial; (void)time;
    // BTN_LEFT == 0x110 (272)
    if (button == 0x110u && state == WL_POINTER_BUTTON_STATE_PRESSED && g.cell_w > 0 && g.cell_h > 0) {
        int32_t col = (g.ptr_x - g.pad_x) / g.cell_w;
        int32_t row = (g.ptr_y - g.pad_y) / g.cell_h;
        if (col < 0) col = 0;
        if (row < 0) row = 0;
        g.sel_dragging = 1;
        g.sel_active = 0;
        g.sel_r0 = row;
        g.sel_c0 = col;
        g.sel_r1 = row;
        g.sel_c1 = col;
        g.sel_dirty = 1;
        int next = (g.click_tail + 1) % CLICK_QUEUE_CAP;
        if (next != g.click_head) {
            g.clicks[g.click_tail].col = col;
            g.clicks[g.click_tail].row = row;
            g.clicks[g.click_tail].ctrl = (int32_t)(g.mods_ctrl ? 1 : 0);
            g.click_tail = next;
        }
    } else if (button == 0x110u && state == WL_POINTER_BUTTON_STATE_RELEASED) {
        if (g.sel_dragging) {
            g.sel_dragging = 0;
            g.sel_dirty = 1;
        }
    }
}

static void ptr_axis(void *data, struct wl_pointer *ptr, uint32_t time, uint32_t axis, wl_fixed_t value) {
    (void)data; (void)ptr; (void)time;
    if (axis != WL_POINTER_AXIS_VERTICAL_SCROLL) return;
    if (g.scroll_have_discrete) {
        g.scroll_have_discrete = 0;
        return;
    }
    // Positive axis value scrolls down (toward the prompt); negative scrolls up into history.
    g.scroll_accum -= wl_fixed_to_double(value);
    while (g.scroll_accum >= 10.0) {
        g.scroll_pending += 1;
        g.scroll_accum -= 10.0;
    }
    while (g.scroll_accum <= -10.0) {
        g.scroll_pending -= 1;
        g.scroll_accum += 10.0;
    }
}

static void ptr_frame(void *data, struct wl_pointer *ptr) {
    (void)data; (void)ptr;
}

static void ptr_axis_source(void *data, struct wl_pointer *ptr, uint32_t axis_source) {
    (void)data; (void)ptr; (void)axis_source;
}

static void ptr_axis_stop(void *data, struct wl_pointer *ptr, uint32_t time, uint32_t axis) {
    (void)data; (void)ptr; (void)time; (void)axis;
}

static void ptr_axis_discrete(void *data, struct wl_pointer *ptr, uint32_t axis, int32_t discrete) {
    (void)data; (void)ptr;
    if (axis != WL_POINTER_AXIS_VERTICAL_SCROLL) return;
    g.scroll_have_discrete = 1;
    g.scroll_pending -= discrete;
}

static const struct wl_pointer_listener ptr_listener = {
    .enter = ptr_enter,
    .leave = ptr_leave,
    .motion = ptr_motion,
    .button = ptr_button,
    .axis = ptr_axis,
    .frame = ptr_frame,
    .axis_source = ptr_axis_source,
    .axis_stop = ptr_axis_stop,
    .axis_discrete = ptr_axis_discrete,
};

static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    (void)data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !g.keyboard) {
        g.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(g.keyboard, &kb_listener, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && g.keyboard) {
        wl_keyboard_destroy(g.keyboard);
        g.keyboard = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !g.pointer) {
        g.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(g.pointer, &ptr_listener, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && g.pointer) {
        wl_pointer_destroy(g.pointer);
        g.pointer = NULL;
    }
}

static void seat_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data; (void)seat; (void)name;
}

static const struct wl_seat_listener seat_listener = {
    .capabilities = seat_capabilities,
    .name = seat_name,
};

static void registry_global(
    void *data,
    struct wl_registry *registry,
    uint32_t name,
    const char *interface,
    uint32_t version
) {
    (void)data;
    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        g.compositor = wl_registry_bind(registry, name, &wl_compositor_interface, version < 4 ? version : 4);
    } else if (strcmp(interface, wl_shm_interface.name) == 0) {
        g.shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    } else if (strcmp(interface, xdg_wm_base_interface.name) == 0) {
        g.wm_base = wl_registry_bind(registry, name, &xdg_wm_base_interface, version < 2 ? version : 2);
        xdg_wm_base_add_listener(g.wm_base, &wm_base_listener, NULL);
    } else if (strcmp(interface, wl_seat_interface.name) == 0 && !g.seat) {
        g.seat = wl_registry_bind(registry, name, &wl_seat_interface, version < 5 ? version : 5);
        wl_seat_add_listener(g.seat, &seat_listener, NULL);
    }
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

static FT_Face load_font_face_path(const char *path, int idx, double size_pt) {
    if (!path || !path[0]) return NULL;
    FT_Face face = NULL;
    if (FT_New_Face(g.ft, path, idx, &face) == 0) {
        FT_Set_Pixel_Sizes(face, 0, (FT_UInt)(size_pt * 96.0 / 72.0 + 0.5));
        return face;
    }
    return NULL;
}

static FT_Face load_font_face(const char *family, int bold, double size_pt, char *out_path, size_t out_cap, int *out_idx) {
    FcPattern *pat = FcPatternCreate();
    if (!pat) return NULL;
    if (family && family[0]) {
        FcPatternAddString(pat, FC_FAMILY, (const FcChar8 *)family);
    }
    FcPatternAddInteger(pat, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
    FcPatternAddDouble(pat, FC_SIZE, size_pt);
    FcPatternAddInteger(pat, FC_SPACING, FC_MONO);
    FcConfigSubstitute(NULL, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);

    FcResult res;
    FcPattern *match = FcFontMatch(NULL, pat, &res);
    FcPatternDestroy(pat);
    if (!match) return NULL;

    FcChar8 *file = NULL;
    int idx = 0;
    FT_Face face = NULL;
    if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch) {
        FcPatternGetInteger(match, FC_INDEX, 0, &idx);
        if (FT_New_Face(g.ft, (const char *)file, idx, &face) == 0) {
            FT_Set_Pixel_Sizes(face, 0, (FT_UInt)(size_pt * 96.0 / 72.0 + 0.5));
            if (out_path && out_cap > 0) {
                snprintf(out_path, out_cap, "%s", (const char *)file);
            }
            if (out_idx) *out_idx = idx;
        } else {
            face = NULL;
        }
    }
    FcPatternDestroy(match);
    return face;
}

static int font_cache_path(char *buf, size_t cap) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return -1;
    int n = snprintf(buf, cap, "%s/.bs/font.cache", home);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

static int read_font_cache(const char *family, char *reg_path, size_t reg_cap, int *reg_idx, char *bold_path, size_t bold_cap, int *bold_idx) {
    char cpath[512];
    if (font_cache_path(cpath, sizeof(cpath)) != 0) return -1;
    FILE *fp = fopen(cpath, "r");
    if (!fp) return -1;
    char line[1536];
    int ok = 0;
    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (strncmp(line, "family=", 7) == 0) {
            if (strcmp(line + 7, family) != 0) { fclose(fp); return -1; }
            ok |= 1;
        } else if (strncmp(line, "reg=", 4) == 0) {
            char *sep = strrchr(line + 4, ':');
            if (sep) {
                *sep = '\0';
                snprintf(reg_path, reg_cap, "%s", line + 4);
                *reg_idx = atoi(sep + 1);
                ok |= 2;
            }
        } else if (strncmp(line, "bold=", 5) == 0) {
            char *sep = strrchr(line + 5, ':');
            if (sep) {
                *sep = '\0';
                snprintf(bold_path, bold_cap, "%s", line + 5);
                *bold_idx = atoi(sep + 1);
                ok |= 4;
            }
        }
    }
    fclose(fp);
    return (ok & 3) == 3 ? 0 : -1;
}

static void write_font_cache(const char *family, const char *reg_path, int reg_idx, const char *bold_path, int bold_idx) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/.bs", home);
    mkdir(dir, 0755);
    char cpath[512];
    if (font_cache_path(cpath, sizeof(cpath)) != 0) return;
    FILE *fp = fopen(cpath, "w");
    if (!fp) return;
    fprintf(fp, "family=%s\nreg=%s:%d\n", family, reg_path ? reg_path : "", reg_idx);
    if (bold_path && bold_path[0]) {
        fprintf(fp, "bold=%s:%d\n", bold_path, bold_idx);
    }
    fclose(fp);
}

static FT_Face find_fallback_face(uint32_t cp) {
    for (int i = 0; i < g.num_fallbacks; i++) {
        if (FT_Get_Char_Index(g.fallbacks[i], cp) != 0) {
            return g.fallbacks[i];
        }
    }
    if (g.num_fallbacks >= MAX_FALLBACK_FACES) return NULL;

    FcCharSet *cs = FcCharSetCreate();
    FcCharSetAddChar(cs, cp);
    FcPattern *pat = FcPatternCreate();
    FcPatternAddCharSet(pat, FC_CHARSET, cs);
    FcPatternAddDouble(pat, FC_SIZE, g.font_size);
    FcConfigSubstitute(NULL, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);

    FcResult res;
    FcPattern *match = FcFontMatch(NULL, pat, &res);
    FcPatternDestroy(pat);
    FcCharSetDestroy(cs);
    if (!match) return NULL;

    FcChar8 *file = NULL;
    int idx = 0;
    FT_Face face = NULL;
    if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch) {
        FcPatternGetInteger(match, FC_INDEX, 0, &idx);
        if (FT_New_Face(g.ft, (const char *)file, idx, &face) == 0) {
            FT_Set_Pixel_Sizes(face, 0, (FT_UInt)(g.font_size * 96.0 / 72.0 + 0.5));
            if (FT_Get_Char_Index(face, cp) != 0) {
                g.fallbacks[g.num_fallbacks++] = face;
            } else {
                FT_Done_Face(face);
                face = NULL;
            }
        } else {
            face = NULL;
        }
    }
    FcPatternDestroy(match);
    return face;
}

static CachedGlyph *glyph_slot(uint32_t key, int bold, uint8_t kind, int *hit) {
    uint32_t h = ((key * 2654435761u) ^ ((uint32_t)(bold * 97)) ^ ((uint32_t)kind * 193u)) & (GLYPH_CACHE_CAP - 1);
    CachedGlyph *cg = &g.cache[h];
    if (cg->valid && cg->cp == key && cg->bold == (uint8_t)bold && cg->kind == kind) {
        if (hit) *hit = 1;
        return cg;
    }
    if (hit) *hit = 0;
    free(cg->alpha);
    memset(cg, 0, sizeof(*cg));
    cg->cp = key;
    cg->bold = (uint8_t)bold;
    cg->kind = kind;
    cg->valid = 1;
    return cg;
}

static void render_glyph_bitmap(CachedGlyph *cg, FT_Face face, FT_UInt gi) {
    if (gi == 0) return;
    if (FT_Load_Glyph(face, gi, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL) != 0) return;

    FT_Bitmap *bm = &face->glyph->bitmap;
    cg->left = (int16_t)face->glyph->bitmap_left;
    cg->top = (int16_t)face->glyph->bitmap_top;
    cg->width = (int16_t)bm->width;
    cg->rows = (int16_t)bm->rows;
    if (bm->width > 0 && bm->rows > 0) {
        size_t n = (size_t)bm->width * (size_t)bm->rows;
        cg->alpha = (uint8_t *)malloc(n);
        if (cg->alpha) {
            for (unsigned int y = 0; y < bm->rows; y++) {
                memcpy(cg->alpha + (size_t)y * bm->width, bm->buffer + (size_t)y * (size_t)abs(bm->pitch), bm->width);
            }
        }
    }
}

static CachedGlyph *get_glyph(uint32_t cp, int bold) {
    int hit = 0;
    CachedGlyph *cg = glyph_slot(cp, bold, 0, &hit);
    if (hit) return cg;

    FT_Face face = (bold && g.face_bold) ? g.face_bold : g.face_reg;
    FT_UInt gi = FT_Get_Char_Index(face, cp);
    if (gi == 0) {
        FT_Face fb = find_fallback_face(cp);
        if (fb) {
            face = fb;
            gi = FT_Get_Char_Index(face, cp);
        }
    }
    render_glyph_bitmap(cg, face, gi);
    return cg;
}

static CachedGlyph *get_shaped_glyph(uint32_t gid, int bold) {
    if (gid == 0) return NULL;
    int hit = 0;
    CachedGlyph *cg = glyph_slot(gid, bold, 1, &hit);
    if (hit) return cg;
    FT_Face face = (bold && g.face_bold) ? g.face_bold : g.face_reg;
    render_glyph_bitmap(cg, face, gid);
    return cg;
}

int32_t bs_wl_open(
    const char *title,
    const char *font,
    double font_size,
    int32_t pad_x,
    int32_t pad_y,
    int32_t width,
    int32_t height,
    uint32_t bg_rgb,
    int32_t use_font_cache
) {
    memset(&g, 0, sizeof(g));
    g.width = width > 0 ? width : 960;
    g.height = height > 0 ? height : 600;
    g.pad_x = pad_x >= 0 ? pad_x : 12;
    g.pad_y = pad_y >= 0 ? pad_y : 10;
    g.font_size = font_size > 4.0 ? font_size : 14.0;
    g.active_buf = -1;

    if (FT_Init_FreeType(&g.ft) != 0) {
        return -1;
    }
    const char *fam = (font && font[0]) ? font : "FiraCode Nerd Font Mono";
    char reg_path[512] = {0};
    char bold_path[512] = {0};
    int reg_idx = 0;
    int bold_idx = 0;
    if (use_font_cache &&
        read_font_cache(fam, reg_path, sizeof(reg_path), &reg_idx, bold_path, sizeof(bold_path), &bold_idx) == 0) {
        g.face_reg = load_font_face_path(reg_path, reg_idx, g.font_size);
        if (bold_path[0]) {
            g.face_bold = load_font_face_path(bold_path, bold_idx, g.font_size);
        }
    }
    if (!g.face_reg) {
        g.face_reg = load_font_face(fam, 0, g.font_size, reg_path, sizeof(reg_path), &reg_idx);
        if (!g.face_reg) g.face_reg = load_font_face("monospace", 0, g.font_size, reg_path, sizeof(reg_path), &reg_idx);
        if (!g.face_reg) return -2;
        g.face_bold = load_font_face(fam, 1, g.font_size, bold_path, sizeof(bold_path), &bold_idx);
        if (use_font_cache && reg_path[0]) {
            write_font_cache(fam, reg_path, reg_idx, bold_path, bold_idx);
        }
    }
    g.hb_reg = hb_ft_font_create_referenced(g.face_reg);
    if (g.face_bold) g.hb_bold = hb_ft_font_create_referenced(g.face_bold);
    g.hb_buf = hb_buffer_create();
    if (g.hb_buf && !hb_buffer_allocation_successful(g.hb_buf)) {
        hb_buffer_destroy(g.hb_buf);
        g.hb_buf = NULL;
    }

    if (FT_Load_Char(g.face_reg, 'M', FT_LOAD_DEFAULT) == 0) {
        g.cell_w = (int32_t)(g.face_reg->glyph->advance.x >> 6);
    }
    if (g.cell_w <= 0) g.cell_w = (int32_t)(g.font_size * 0.65) + 1;
    g.baseline = (int32_t)(g.face_reg->size->metrics.ascender >> 6);
    int32_t desc = (int32_t)(-(g.face_reg->size->metrics.descender >> 6));
    g.cell_h = g.baseline + desc + 2;
    if (g.cell_h <= 0) g.cell_h = (int32_t)(g.font_size * 1.35) + 2;

    g.display = wl_display_connect(NULL);
    if (!g.display) return -3;

    g.xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    g.registry = wl_display_get_registry(g.display);
    wl_registry_add_listener(g.registry, &registry_listener, NULL);
    wl_display_roundtrip(g.display);

    if (!g.compositor || !g.shm || !g.wm_base) {
        return -4;
    }

    g.surface = wl_compositor_create_surface(g.compositor);
    g.xdg_surface = xdg_wm_base_get_xdg_surface(g.wm_base, g.surface);
    xdg_surface_add_listener(g.xdg_surface, &xdg_surface_listener, NULL);
    g.xdg_toplevel = xdg_surface_get_toplevel(g.xdg_surface);
    xdg_toplevel_add_listener(g.xdg_toplevel, &xdg_toplevel_listener, NULL);
    xdg_toplevel_set_title(g.xdg_toplevel, (title && title[0]) ? title : "BloodShell");
    xdg_toplevel_set_app_id(g.xdg_toplevel, "BloodShell");
    wl_surface_commit(g.surface);

    wl_display_roundtrip(g.display);

    if (shm_buf_create(&g.bufs[0], g.width, g.height) != 0 ||
        shm_buf_create(&g.bufs[1], g.width, g.height) != 0) {
        return -5;
    }

    // Commit an initial blank frame so the compositor maps the window immediately.
    uint32_t bg = rgb_to_argb(bg_rgb);
    ShmBuf *b = &g.bufs[0];
    size_t count = (size_t)b->width * (size_t)b->height;
    for (size_t i = 0; i < count; i++) b->pixels[i] = bg;
    b->busy = 1;
    wl_surface_attach(g.surface, b->buffer, 0, 0);
    wl_surface_damage_buffer(g.surface, 0, 0, b->width, b->height);
    wl_surface_commit(g.surface);
    wl_display_flush(g.display);
    g.cur_buf = 1;
    return 0;
}

void bs_wl_close(void) {
    for (int i = 0; i < GLYPH_CACHE_CAP; i++) {
        free(g.cache[i].alpha);
        g.cache[i].alpha = NULL;
    }
    shm_buf_destroy(&g.bufs[0]);
    shm_buf_destroy(&g.bufs[1]);
    if (g.pointer) wl_pointer_destroy(g.pointer);
    if (g.keyboard) wl_keyboard_destroy(g.keyboard);
    if (g.seat) wl_seat_destroy(g.seat);
    if (g.xdg_toplevel) xdg_toplevel_destroy(g.xdg_toplevel);
    if (g.xdg_surface) xdg_surface_destroy(g.xdg_surface);
    if (g.surface) wl_surface_destroy(g.surface);
    if (g.wm_base) xdg_wm_base_destroy(g.wm_base);
    if (g.shm) wl_shm_destroy(g.shm);
    if (g.compositor) wl_compositor_destroy(g.compositor);
    if (g.registry) wl_registry_destroy(g.registry);
    if (g.xkb_state) xkb_state_unref(g.xkb_state);
    if (g.xkb_keymap) xkb_keymap_unref(g.xkb_keymap);
    if (g.xkb_ctx) xkb_context_unref(g.xkb_ctx);
    if (g.hb_buf) hb_buffer_destroy(g.hb_buf);
    if (g.hb_bold) hb_font_destroy(g.hb_bold);
    if (g.hb_reg) hb_font_destroy(g.hb_reg);
    for (int i = 0; i < g.num_fallbacks; i++) FT_Done_Face(g.fallbacks[i]);
    if (g.face_bold) FT_Done_Face(g.face_bold);
    if (g.face_reg) FT_Done_Face(g.face_reg);
    if (g.ft) FT_Done_FreeType(g.ft);
    if (g.display) wl_display_disconnect(g.display);
    memset(&g, 0, sizeof(g));
}

int32_t bs_wl_reload_font(
    const char *font,
    double font_size,
    int32_t pad_x,
    int32_t pad_y,
    int32_t use_font_cache
) {
    if (!g.ft) return -1;
    if (pad_x >= 0) g.pad_x = pad_x;
    if (pad_y >= 0) g.pad_y = pad_y;

    double next_size = font_size > 4.0 ? font_size : 14.0;
    const char *fam = (font && font[0]) ? font : "FiraCode Nerd Font Mono";
    char reg_path[512] = {0};
    char bold_path[512] = {0};
    int reg_idx = 0;
    int bold_idx = 0;
    FT_Face new_reg = NULL;
    FT_Face new_bold = NULL;

    if (use_font_cache &&
        read_font_cache(fam, reg_path, sizeof(reg_path), &reg_idx, bold_path, sizeof(bold_path), &bold_idx) == 0) {
        new_reg = load_font_face_path(reg_path, reg_idx, next_size);
        if (bold_path[0]) {
            new_bold = load_font_face_path(bold_path, bold_idx, next_size);
        }
    }
    if (!new_reg) {
        new_reg = load_font_face(fam, 0, next_size, reg_path, sizeof(reg_path), &reg_idx);
        if (!new_reg) new_reg = load_font_face("monospace", 0, next_size, reg_path, sizeof(reg_path), &reg_idx);
        if (!new_reg) return -2;
        new_bold = load_font_face(fam, 1, next_size, bold_path, sizeof(bold_path), &bold_idx);
        if (use_font_cache && reg_path[0]) {
            write_font_cache(fam, reg_path, reg_idx, bold_path, bold_idx);
        }
    }

    for (int i = 0; i < GLYPH_CACHE_CAP; i++) {
        free(g.cache[i].alpha);
        g.cache[i].alpha = NULL;
    }
    memset(g.cache, 0, sizeof(g.cache));

    if (g.hb_bold) {
        hb_font_destroy(g.hb_bold);
        g.hb_bold = NULL;
    }
    if (g.hb_reg) {
        hb_font_destroy(g.hb_reg);
        g.hb_reg = NULL;
    }
    for (int i = 0; i < g.num_fallbacks; i++) {
        FT_Done_Face(g.fallbacks[i]);
        g.fallbacks[i] = NULL;
    }
    g.num_fallbacks = 0;
    if (g.face_bold) FT_Done_Face(g.face_bold);
    if (g.face_reg) FT_Done_Face(g.face_reg);

    g.face_reg = new_reg;
    g.face_bold = new_bold;
    g.font_size = next_size;
    g.hb_reg = hb_ft_font_create_referenced(g.face_reg);
    if (g.face_bold) g.hb_bold = hb_ft_font_create_referenced(g.face_bold);

    g.cell_w = 0;
    if (FT_Load_Char(g.face_reg, 'M', FT_LOAD_DEFAULT) == 0) {
        g.cell_w = (int32_t)(g.face_reg->glyph->advance.x >> 6);
    }
    if (g.cell_w <= 0) g.cell_w = (int32_t)(g.font_size * 0.65) + 1;
    g.baseline = (int32_t)(g.face_reg->size->metrics.ascender >> 6);
    int32_t desc = (int32_t)(-(g.face_reg->size->metrics.descender >> 6));
    g.cell_h = g.baseline + desc + 2;
    if (g.cell_h <= 0) g.cell_h = (int32_t)(g.font_size * 1.35) + 2;
    return 0;
}

int32_t bs_wl_wait_event(int32_t pty_fd, int32_t timeout_ms) {
    if (g.closed) return 4;
    if (!g.display) return 4;

    repeat_tick();
    int32_t wait_ms = repeat_wait_ms(timeout_ms);

    while (wl_display_prepare_read(g.display) != 0) {
        wl_display_dispatch_pending(g.display);
        if (g.closed) return 4;
    }
    wl_display_flush(g.display);

    struct pollfd pfds[2];
    nfds_t n = 1;
    pfds[0].fd = wl_display_get_fd(g.display);
    pfds[0].events = POLLIN;
    pfds[0].revents = 0;
    if (pty_fd >= 0) {
        pfds[1].fd = pty_fd;
        pfds[1].events = POLLIN;
        pfds[1].revents = 0;
        n = 2;
    }

    int rc = poll(pfds, n, wait_ms);
    int32_t flags = 0;
    if (rc > 0 && (pfds[0].revents & POLLIN)) {
        wl_display_read_events(g.display);
        wl_display_dispatch_pending(g.display);
        flags |= 1;
    } else {
        wl_display_cancel_read(g.display);
        wl_display_dispatch_pending(g.display);
    }
    if (rc > 0 && n == 2 && (pfds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
        flags |= 2;
    }
    repeat_tick();
    if (g.closed) flags |= 4;
    if (g.resized) {
        flags |= 8;
        g.resized = 0;
    }
    return flags;
}

int32_t bs_wl_poll_key(uint8_t *out, int32_t cap) {
    if (g.closed) return -1;
    if (g.key_head == g.key_tail) return 0;
    KeyItem *k = &g.keys[g.key_head];
    int32_t n = k->len < cap ? k->len : cap;
    if (out && n > 0) memcpy(out, k->data, (size_t)n);
    g.key_head = (g.key_head + 1) % KEY_QUEUE_CAP;
    return n;
}

void bs_wl_set_alt_screen(int32_t on) {
    g.alt_screen = on ? 1 : 0;
}

int32_t bs_wl_poll_scroll(void) {
    int32_t d = g.scroll_pending;
    g.scroll_pending = 0;
    return d;
}

int32_t bs_wl_poll_clip_action(void) {
    if (g.copy_pending) { g.copy_pending = 0; return 1; }
    if (g.paste_pending) { g.paste_pending = 0; return 2; }
    return 0;
}

int32_t bs_wl_get_selection(int32_t *r0, int32_t *c0, int32_t *r1, int32_t *c1) {
    if (!g.sel_active) return 0;
    int32_t sr0 = g.sel_r0, sc0 = g.sel_c0, sr1 = g.sel_r1, sc1 = g.sel_c1;
    if (sr0 > sr1 || (sr0 == sr1 && sc0 > sc1)) {
        int32_t tr = sr0, tc = sc0;
        sr0 = sr1; sc0 = sc1;
        sr1 = tr; sc1 = tc;
    }
    if (r0) *r0 = sr0;
    if (c0) *c0 = sc0;
    if (r1) *r1 = sr1;
    if (c1) *c1 = sc1;
    return 1;
}

void bs_wl_clear_selection(void) {
    g.sel_active = 0;
    g.sel_dragging = 0;
    g.sel_dirty = 1;
}

int32_t bs_wl_take_sel_dirty(void) {
    int32_t d = g.sel_dirty;
    g.sel_dirty = 0;
    return d;
}

int32_t bs_wl_clip_write(const uint8_t *text, int32_t len) {
    if (!text || len <= 0) return -1;
    int pipefd[2];
    if (pipe(pipefd) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (pid == 0) {
        dup2(pipefd[0], STDIN_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        char *argv_wl[] = { "wl-copy", NULL };
        execvp("wl-copy", argv_wl);
        char *argv_xc[] = { "xclip", "-selection", "clipboard", NULL };
        execvp("xclip", argv_xc);
        _exit(127);
    }
    close(pipefd[0]);
    int32_t off = 0;
    while (off < len) {
        ssize_t w = write(pipefd[1], text + off, (size_t)(len - off));
        if (w <= 0) {
            if (errno == EINTR) continue;
            break;
        }
        off += (int32_t)w;
    }
    close(pipefd[1]);
    int st = 0;
    waitpid(pid, &st, 0);
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

int32_t bs_wl_clip_read(uint8_t *out, int32_t cap) {
    if (!out || cap <= 0) return 0;
    int pipefd[2];
    if (pipe(pipefd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return 0;
    }
    if (pid == 0) {
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        char *argv_wl[] = { "wl-paste", "--no-newline", NULL };
        execvp("wl-paste", argv_wl);
        char *argv_xc[] = { "xclip", "-selection", "clipboard", "-o", NULL };
        execvp("xclip", argv_xc);
        _exit(127);
    }
    close(pipefd[1]);
    int32_t total = 0;
    while (total < cap) {
        ssize_t r = read(pipefd[0], out + total, (size_t)(cap - total));
        if (r < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (r == 0) break;
        total += (int32_t)r;
    }
    close(pipefd[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? total : 0;
}

int32_t bs_wl_poll_click(int32_t *out_col, int32_t *out_row, int32_t *out_ctrl) {
    if (g.click_head == g.click_tail) return 0;
    ClickItem *c = &g.clicks[g.click_head];
    if (out_col) *out_col = c->col;
    if (out_row) *out_row = c->row;
    if (out_ctrl) *out_ctrl = c->ctrl;
    g.click_head = (g.click_head + 1) % CLICK_QUEUE_CAP;
    return 1;
}

void bs_wl_open_url(const char *url) {
    if (!url || !url[0]) return;
    if (strncmp(url, "https://", 8) != 0 &&
        strncmp(url, "http://", 7) != 0 &&
        strncmp(url, "mailto:", 7) != 0) {
        return;
    }
    pid_t pid = fork();
    if (pid == 0) {
        if (fork() == 0) {
            setsid();
            int devnull = open("/dev/null", O_RDWR);
            if (devnull >= 0) {
                dup2(devnull, 0);
                dup2(devnull, 1);
                dup2(devnull, 2);
                close(devnull);
            }
            char *argv[] = { "xdg-open", (char *)url, NULL };
            execvp("xdg-open", argv);
            _exit(127);
        }
        _exit(0);
    } else if (pid > 0) {
        int status = 0;
        waitpid(pid, &status, 0);
    }
}

void bs_wl_set_title(const char *title) {
    if (g.xdg_toplevel && title) {
        xdg_toplevel_set_title(g.xdg_toplevel, title);
    }
}

int32_t bs_wl_win_w(void) { return g.width; }
int32_t bs_wl_win_h(void) { return g.height; }
int32_t bs_wl_cell_w(void) { return g.cell_w; }
int32_t bs_wl_cell_h(void) { return g.cell_h; }
int32_t bs_wl_pad_x(void) { return g.pad_x; }
int32_t bs_wl_pad_y(void) { return g.pad_y; }

int32_t bs_wl_begin_frame(uint32_t bg_rgb) {
    if (g.closed || !g.surface) return 0;
    g.pending_row = -1;
    g.pending_len = 0;
    ShmBuf *b = &g.bufs[g.cur_buf];
    if (b->busy) {
        ShmBuf *alt = &g.bufs[g.cur_buf ^ 1];
        if (alt->busy) return 0;
        g.cur_buf ^= 1;
        b = alt;
    }
    if (b->width != g.width || b->height != g.height) {
        if (shm_buf_create(b, g.width, g.height) != 0) return 0;
    }
    g.active_buf = g.cur_buf;
    uint32_t bg = rgb_to_argb(bg_rgb);
    size_t count = (size_t)b->width * (size_t)b->height;
    for (size_t i = 0; i < count; i++) b->pixels[i] = bg;
    return 1;
}

static void fill_rect(ShmBuf *b, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) {
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = x + w > b->width ? b->width : x + w;
    int32_t y1 = y + h > b->height ? b->height : y + h;
    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = b->pixels + (size_t)py * (size_t)b->width;
        for (int32_t px = x0; px < x1; px++) {
            row[px] = argb;
        }
    }
}

static void draw_glyph_bitmap(
    ShmBuf *b,
    const CachedGlyph *cg,
    int32_t gx,
    int32_t gy,
    uint32_t fg_rgb
) {
    if (!cg || !cg->alpha) return;
    for (int32_t y = 0; y < cg->rows; y++) {
        int32_t py = gy + y;
        if (py < 0 || py >= b->height) continue;
        uint32_t *dst_row = b->pixels + (size_t)py * (size_t)b->width;
        const uint8_t *src_row = cg->alpha + (size_t)y * (size_t)cg->width;
        for (int32_t x = 0; x < cg->width; x++) {
            int32_t px = gx + x;
            if (px < 0 || px >= b->width) continue;
            dst_row[px] = blend_pixel(dst_row[px], fg_rgb, src_row[x]);
        }
    }
}

static void flush_row(void) {
    int32_t row = g.pending_row;
    int32_t n = g.pending_len;
    g.pending_row = -1;
    g.pending_len = 0;
    if (row < 0 || n <= 0 || g.active_buf < 0) return;
    if (n > MAX_ROW_CELLS) n = MAX_ROW_CELLS;
    ShmBuf *b = &g.bufs[g.active_buf];
    int32_t cy = g.pad_y + row * g.cell_h;
    if (cy >= b->height) return;

    uint32_t eff_fg[MAX_ROW_CELLS];
    uint8_t cell_bold[MAX_ROW_CELLS];
    uint8_t cell_under[MAX_ROW_CELLS];
    uint8_t cell_strike[MAX_ROW_CELLS];
    for (int32_t i = 0; i < n; i++) {
        CellDraw *c = &g.pending_cells[i];
        uint32_t fg = c->fg;
        uint32_t bg = c->bg;
        uint32_t fl = c->flags;
        int rev = (fl & 8u) != 0;
        int dim = (fl & 2u) != 0;
        int dbg = (fl & 32u) != 0;
        if (rev) {
            uint32_t tmp = fg;
            fg = bg;
            bg = tmp;
            dbg = 1;
        }
        if (dim) {
            uint32_t r = ((fg >> 16) & 0xFFu) * 2 / 3;
            uint32_t gr = ((fg >> 8) & 0xFFu) * 2 / 3;
            uint32_t bl = (fg & 0xFFu) * 2 / 3;
            fg = (r << 16) | (gr << 8) | bl;
        }
        eff_fg[i] = fg;
        cell_bold[i] = (uint8_t)((fl & 1u) != 0);
        cell_under[i] = (uint8_t)((fl & 4u) != 0);
        cell_strike[i] = (uint8_t)((fl & 16u) != 0);
        if (dbg) {
            int32_t cx = g.pad_x + i * g.cell_w;
            fill_rect(b, cx, cy, g.cell_w, g.cell_h, rgb_to_argb(bg));
        }
    }

    int32_t i = 0;
    while (i < n) {
        uint32_t cp = g.pending_cells[i].cp;
        if (cp == 0u || cp == 32u) {
            i++;
            continue;
        }
        if (cp < 33u || cp > 126u) {
            CachedGlyph *cg = get_glyph(cp, cell_bold[i]);
            draw_glyph_bitmap(
                b, cg,
                g.pad_x + i * g.cell_w + (cg ? cg->left : 0),
                cy + g.baseline - (cg ? cg->top : 0),
                eff_fg[i]
            );
            i++;
            continue;
        }
        int32_t start = i;
        int bold_flag = cell_bold[i];
        while (i < n) {
            uint32_t c_cp = g.pending_cells[i].cp;
            if (c_cp < 33u || c_cp > 126u || cell_bold[i] != bold_flag) break;
            i++;
        }
        int32_t len = i - start;
        hb_font_t *hbf = (bold_flag && g.hb_bold) ? g.hb_bold : g.hb_reg;
        if (g.hb_buf && hbf && len > 0) {
            char text[MAX_ROW_CELLS];
            for (int32_t k = 0; k < len; k++) {
                text[k] = (char)g.pending_cells[start + k].cp;
            }
            hb_buffer_clear_contents(g.hb_buf);
            hb_buffer_set_cluster_level(g.hb_buf, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_CHARACTERS);
            hb_buffer_add_utf8(g.hb_buf, text, len, 0, len);
            hb_buffer_guess_segment_properties(g.hb_buf);
            hb_shape(hbf, g.hb_buf, NULL, 0);
            unsigned int count = 0;
            const hb_glyph_info_t *info = hb_buffer_get_glyph_infos(g.hb_buf, &count);
            const hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(g.hb_buf, &count);
            for (unsigned int k = 0; k < count; k++) {
                uint32_t cluster = info[k].cluster;
                int32_t off = cluster < (uint32_t)len ? (int32_t)cluster : len - 1;
                int32_t gx = g.pad_x + (start + off) * g.cell_w + (int32_t)(pos[k].x_offset / 64);
                int32_t gy = cy + g.baseline - (int32_t)(pos[k].y_offset / 64);
                CachedGlyph *cg = get_shaped_glyph(info[k].codepoint, bold_flag);
                if (!cg) {
                    uint32_t ch = (uint32_t)(unsigned char)text[off];
                    cg = get_glyph(ch, bold_flag);
                }
                if (cg) {
                    draw_glyph_bitmap(b, cg, gx + cg->left, gy - cg->top, eff_fg[start + off]);
                }
            }
        } else {
            for (int32_t k = start; k < i; k++) {
                uint32_t c_cp = g.pending_cells[k].cp;
                CachedGlyph *cg = get_glyph(c_cp, bold_flag);
                draw_glyph_bitmap(
                    b, cg,
                    g.pad_x + k * g.cell_w + (cg ? cg->left : 0),
                    cy + g.baseline - (cg ? cg->top : 0),
                    eff_fg[k]
                );
            }
        }
    }

    for (int32_t k = 0; k < n; k++) {
        int32_t cx = g.pad_x + k * g.cell_w;
        if (cell_under[k]) {
            fill_rect(b, cx, cy + g.baseline + 1, g.cell_w, 1, rgb_to_argb(eff_fg[k]));
        }
        if (cell_strike[k]) {
            fill_rect(b, cx, cy + g.baseline - (g.cell_h / 4), g.cell_w, 1, rgb_to_argb(eff_fg[k]));
        }
    }
}

void bs_wl_draw_cell(
    int32_t col,
    int32_t row,
    uint32_t cp,
    uint32_t fg_rgb,
    uint32_t bg_rgb,
    uint32_t flags
) {
    if (g.active_buf < 0) return;
    if (col < 0 || row < 0 || col >= MAX_ROW_CELLS) return;
    if (g.pending_row != row || col < g.pending_len) {
        flush_row();
        g.pending_row = row;
        g.pending_len = 0;
    }
    while (g.pending_len < col) {
        CellDraw *gap = &g.pending_cells[g.pending_len];
        memset(gap, 0, sizeof(*gap));
        g.pending_len++;
    }
    CellDraw *c = &g.pending_cells[col];
    c->cp = cp;
    c->fg = fg_rgb;
    c->bg = bg_rgb;
    c->flags = flags;
    g.pending_len = col + 1;
}

void bs_wl_draw_cursor(int32_t col, int32_t row, uint32_t color_rgb, int32_t shape) {
    if (g.active_buf < 0) return;
    flush_row();
    ShmBuf *b = &g.bufs[g.active_buf];
    int32_t cx = g.pad_x + col * g.cell_w;
    int32_t cy = g.pad_y + row * g.cell_h;
    uint32_t c = rgb_to_argb(color_rgb);
    if (shape == 1) {
        fill_rect(b, cx, cy + g.cell_h - 2, g.cell_w, 2, c);
    } else if (shape == 2) {
        fill_rect(b, cx, cy, 2, g.cell_h, c);
    } else {
        fill_rect(b, cx, cy, g.cell_w, g.cell_h, c);
    }
}

void bs_wl_end_frame(void) {
    if (g.active_buf < 0 || !g.surface) return;
    flush_row();
    ShmBuf *b = &g.bufs[g.active_buf];
    b->busy = 1;
    wl_surface_attach(g.surface, b->buffer, 0, 0);
    wl_surface_damage_buffer(g.surface, 0, 0, b->width, b->height);
    wl_surface_commit(g.surface);
    wl_display_flush(g.display);
    g.cur_buf = g.active_buf ^ 1;
    g.active_buf = -1;
}
