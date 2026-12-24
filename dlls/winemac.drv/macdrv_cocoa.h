/*
 * MACDRV Cocoa interface declarations
 *
 * Copyright 2011, 2012, 2013 Ken Thomases for CodeWeavers Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

/* This header serves as a C interface between the Wine parts of MACDRV
 * and the Objective-C parts.  It should restrict itself to C and the C-based
 * Mac APIs, avoiding both Wine and Objective-C/Cocoa features, so that it can
 * be included by both sides without contaminating either.
 */

#ifndef __WINE_MACDRV_COCOA_H
#define __WINE_MACDRV_COCOA_H


#define GetCurrentProcess MacGetCurrentProcess
#define GetCurrentThread MacGetCurrentThread
#define GetProcessInformation MacGetProcessInformation
#define LoadResource MacLoadResource
#define Polygon MacPolygon
#ifdef __i386__
#  define CheckMenuItem MacCheckMenuItem
#  define DeleteMenu MacDeleteMenu
#  define DrawMenuBar MacDrawMenuBar
#  define EnableMenuItem MacEnableMenuItem
#  define GetMenu MacGetMenu
#  define IsWindowVisible MacIsWindowVisible
#  define MoveWindow MacMoveWindow
#  define ShowWindow MacShowWindow
#endif

#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>

#undef GetCurrentProcess
#undef GetCurrentThread
#undef GetProcessInformation
#undef LoadResource
#undef Polygon
#ifdef __i386__
#  undef CheckMenuItem
#  undef DeleteMenu
#  undef DrawMenuBar
#  undef EnableMenuItem
#  undef GetMenu
#  undef IsWindowVisible
#  undef MoveWindow
#  undef ShowWindow
#endif

#include <pthread.h>
#include <stdbool.h>

#include "macdrv_res.h"


/* Must match the values of Cocoa's NSDragOperation enum. */
enum {
    DRAG_OP_NONE    = 0,
    DRAG_OP_COPY    = 1,
    DRAG_OP_LINK    = 2,
    DRAG_OP_GENERIC = 4,
    DRAG_OP_PRIVATE = 8,
    DRAG_OP_MOVE    = 16,
    DRAG_OP_DELETE  = 32,
    DRAG_OP_EVERY   = UINT32_MAX
};

enum {
    TOPMOST_FLOAT_INACTIVE_NONE,
    TOPMOST_FLOAT_INACTIVE_NONFULLSCREEN,
    TOPMOST_FLOAT_INACTIVE_ALL,
};

enum {
    GL_SURFACE_IN_FRONT_OPAQUE,
    GL_SURFACE_IN_FRONT_TRANSPARENT,
    GL_SURFACE_BEHIND,
};

enum {
    MACDRV_HOTKEY_SUCCESS,
    MACDRV_HOTKEY_ALREADY_REGISTERED,
    MACDRV_HOTKEY_FAILURE,
};

typedef struct macdrv_opaque_window* macdrv_window;
typedef struct macdrv_opaque_event_queue* macdrv_event_queue;
typedef struct macdrv_opaque_view* macdrv_view;
extern void *macdrv_get_view_d3dmetal_client_surface(macdrv_view v);
extern void macdrv_set_view_d3dmetal_client_surface(macdrv_view v, void *client_surface);
typedef struct macdrv_opaque_opengl_context* macdrv_opengl_context;
typedef struct macdrv_opaque_metal_device* macdrv_metal_device;
typedef struct macdrv_opaque_metal_view* macdrv_metal_view;
typedef struct macdrv_opaque_metal_layer* macdrv_metal_layer;
typedef struct macdrv_opaque_metal_swapchain* macdrv_metal_swapchain;
typedef struct macdrv_opaque_status_item* macdrv_status_item;
struct macdrv_event;
struct macdrv_query;


/* main */
extern bool macdrv_err_on;
extern int topmost_float_inactive;
extern bool capture_displays_for_fullscreen;
extern bool left_option_is_alt;
extern bool right_option_is_alt;
extern bool left_command_is_ctrl;
extern bool right_command_is_ctrl;
extern bool allow_immovable_windows;
extern bool use_confinement_cursor_clipping;
extern bool cursor_clipping_locks_windows;
/* Presentation-scaled windows: the user resizes the window, the program keeps
   drawing at its own size, and Core Animation scales the frame to fit.
   RESIZABLE_WINDOWS_FIXED takes only windows the program made non-resizable;
   RESIZABLE_WINDOWS_ALL takes every titled window;
   RESIZABLE_WINDOWS_WINDOW is FIXED plus the borderless windows that cover a
   screen, which are shown in a titled, resizable window at a smaller size
   while the program keeps believing it fills the screen. */
enum { RESIZABLE_WINDOWS_OFF, RESIZABLE_WINDOWS_FIXED, RESIZABLE_WINDOWS_ALL, RESIZABLE_WINDOWS_WINDOW };
/* Traces every presentation frame decision to stderr: SEVO_PRESENTATION_LOG
   in the environment, or `Mac Driver\PresentationLog` in the registry, which
   reaches a game the client spawned. */
extern int presentation_log_on;
/* The presenter: the driver takes the game's rendered frame and puts it on
   screen itself, so it can be scaled and filtered on the way. `Mac Driver\
   Presenter=Y`, or SEVO_PRESENTER=1 in the environment as the bottle default.
   Off, the driver behaves as it does without the presenter at all. */
extern int presenter_on;
/* With the presenter on, an OpenGL window drawable is drawn off screen and
   shown by the presenter, which is what puts the upscaler over wined3d's
   Direct3D 9. `Mac Driver\OpenGLPresenter=N` or SEVO_GL_PRESENTER=0 keeps
   OpenGL on its own view. */
extern int gl_presenter_on;
extern char upscaler_option[64];      /* the upscaler in force; the View menu changes it */
extern char final_filter_option[16];
/* A frame-rate counter at the top right of the game's window from its first
   frame: `Mac Driver\FrameRate=Y` or SEVO_FPS=1. View > Show Frame Rate
   switches it while the game runs. */
extern int frame_rate_on;
/* How much the counter shows: the number alone; a card with the frame-time graph of the
   last few seconds and the 1 % low; or that card with the process's CPU, the GPU's
   utilization, the Mac's power draw and its CPU temperature. `Mac Driver\OverlayLevel=<1-3>`
   or SEVO_OVERLAY_LEVEL=<1-3>, and View > Overlay Detail. `FrameRateGraph=Y` or
   SEVO_FPS_GRAPH=1 is level 2 and also shows the counter. */
enum
{
    OVERLAY_LEVEL_FRAME_RATE = 1,
    OVERLAY_LEVEL_FRAME_TIME = 2,
    OVERLAY_LEVEL_SYSTEM     = 3,
};
extern int overlay_level;
/* The app became active or resigned: the display hold follows it. Main thread. */
extern void macdrv_note_app_active(int active);
/* Traces the presenter's frames and the Metal view lifecycle to stderr:
   `Mac Driver\PresenterLog=Y` or SEVO_PRESENTER_LOG=1. */
extern int presenter_log_on;
/* Raw mouse deltas while a game holds the cursor for mouse-look: `Mac Driver\
   LinearMouse=Y`, or SEVO_LINEAR_MOUSE=1 in the environment as the bottle
   default. The pointer-acceleration curve shapes what the cursor does, which
   is right for a cursor and wrong for a camera. */
extern int linear_mouse;
/* A top-level window's Win32 menu bar is shown in the macOS menu bar, between the app menu
   and View, and the strip in the window is cropped away: `Mac Driver\NativeMenuBar=Y` or
   SEVO_MENU_BAR=1. */
extern int native_menu_bar;
/* Confine the cursor at the window server rather than through an event tap or
   a window's confinement rect: `Mac Driver\CursorConfine=Y`, or
   SEVO_CURSOR_CONFINE=1 in the environment. The private call reaches the
   compositor, which is the layer that can hold a pointer inside one display of
   a multi-display Mac. */
extern int cursor_confine;
extern int resizable_windows;
extern bool use_precise_scrolling;
extern int gl_surface_mode;
extern CFDictionaryRef localized_strings;
extern bool retina_enabled;  /* Whether Retina mode is enabled via registry setting. */
extern bool retina_on;       /* Whether Retina mode is currently active (enabled and display is in default mode). */
extern bool enable_app_nap;

static inline CGRect cgrect_mac_from_win(CGRect rect)
{
    if (retina_on)
    {
        rect.origin.x /= 2;
        rect.origin.y /= 2;
        rect.size.width /= 2;
        rect.size.height /= 2;
    }

    return rect;
}

static inline CGRect cgrect_win_from_mac(CGRect rect)
{
    if (retina_on)
    {
        rect.origin.x *= 2;
        rect.origin.y *= 2;
        rect.size.width *= 2;
        rect.size.height *= 2;
    }

    return rect;
}

static inline CGSize cgsize_mac_from_win(CGSize size)
{
    if (retina_on)
    {
        size.width /= 2;
        size.height /= 2;
    }

    return size;
}

static inline CGSize cgsize_win_from_mac(CGSize size)
{
    if (retina_on)
    {
        size.width *= 2;
        size.height *= 2;
    }

    return size;
}

static inline CGPoint cgpoint_mac_from_win(CGPoint point)
{
    if (retina_on)
    {
        point.x /= 2;
        point.y /= 2;
    }

    return point;
}

static inline CGPoint cgpoint_win_from_mac(CGPoint point)
{
    if (retina_on)
    {
        point.x *= 2;
        point.y *= 2;
    }

    return point;
}

extern int macdrv_start_cocoa_app(unsigned long long tickcount);
extern void macdrv_window_rejected_focus(const struct macdrv_event *event);
extern void macdrv_beep(void);
extern void macdrv_set_application_icon(CFArrayRef images);
extern void macdrv_quit_reply(int reply);
extern bool macdrv_using_input_method(void);
extern void macdrv_set_mouse_capture_window(macdrv_window window);
extern void macdrv_set_cocoa_retina_mode(bool new_mode);


/* cursor */
extern void macdrv_set_cursor(CFStringRef name, CFArrayRef frames);
extern int macdrv_get_cursor_position(CGPoint *pos);
extern int macdrv_set_cursor_position(CGPoint pos);
extern int macdrv_clip_cursor(CGRect rect);


/* display */

/* Used DISPLAY_DEVICE.StateFlags for adapters */
#define DISPLAY_DEVICE_ATTACHED_TO_DESKTOP      0x00000001
#define DISPLAY_DEVICE_PRIMARY_DEVICE           0x00000004

/* Represent a physical GPU in the PCI slots */
struct macdrv_gpu
{
    /* PCI GPU io registry entry id */
    uint64_t id;
    /* Name, in UTF-8 encoding */
    char name[128];
    /* PCI ID */
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t subsys_id;
    uint32_t revision_id;
};

/* Represent an adapter in EnumDisplayDevices context */
struct macdrv_adapter
{
    /* ID to uniquely identify an adapter */
    CGDirectDisplayID id;
    /* as StateFlags in DISPLAY_DEVICE struct */
    uint32_t state_flags;
};

/* Represent a monitor in EnumDisplayDevices context */
struct macdrv_monitor
{
    CGDirectDisplayID id;
    /* as RcMonitor in MONITORINFO struct after conversion by rect_from_cgrect */
    CGRect rc_monitor;
    /* as RcWork in MONITORINFO struct after conversion by rect_from_cgrect */
    CGRect rc_work;
    unsigned char *edid;
    uint32_t edid_len;
    bool hdr_enabled;
};

extern int macdrv_set_display_mode(CGDirectDisplayID id, CGDisplayModeRef display_mode);
extern int macdrv_get_gpus(struct macdrv_gpu** gpus, int* count);
extern void macdrv_free_gpus(struct macdrv_gpu* gpus);
extern int macdrv_get_adapters(uint64_t gpu_id, struct macdrv_adapter** adapters, int* count);
extern void macdrv_free_adapters(struct macdrv_adapter* adapters);
extern int macdrv_get_monitors(CGDirectDisplayID adapter_id, struct macdrv_monitor** monitors, int* count);
extern void macdrv_free_monitors(struct macdrv_monitor* monitors, int monitor_count);


/* event */
enum {
    APP_ACTIVATED,
    APP_DEACTIVATED,
    APP_QUIT_REQUESTED,
    DISPLAYS_CHANGED,
    HOTKEY_PRESS,
    IM_SET_TEXT,
    KEY_PRESS,
    KEY_RELEASE,
    KEYBOARD_CHANGED,
    LOST_PASTEBOARD_OWNERSHIP,
    MOUSE_BUTTON,
    MOUSE_MOVED_RELATIVE,
    MOUSE_MOVED_ABSOLUTE,
    MOUSE_SCROLL,
    QUERY_EVENT,
    QUERY_EVENT_NO_PREEMPT_WAIT,
    REASSERT_WINDOW_POSITION,
    RELEASE_CAPTURE,
    STATUS_ITEM_MOUSE_BUTTON,
    STATUS_ITEM_MOUSE_MOVE,
    WINDOW_BROUGHT_FORWARD,
    WINDOW_CLOSE_REQUESTED,
    WINDOW_DID_MINIMIZE,
    WINDOW_DID_UNMINIMIZE,
    WINDOW_DRAG_BEGIN,
    WINDOW_DRAG_END,
    WINDOW_FRAME_CHANGED,
    WINDOW_GOT_FOCUS,
    WINDOW_LOST_FOCUS,
    WINDOW_MAXIMIZE_REQUESTED,
    WINDOW_MINIMIZE_REQUESTED,
    WINDOW_RESIZE_ENDED,
    WINDOW_RESTORE_REQUESTED,
    CLIENT_SURFACE_PRESENTED,
    WINDOW_MENU_COMMAND,
    NUM_EVENT_TYPES
};

enum {
    QUIT_REASON_NONE,
    QUIT_REASON_LOGOUT,
    QUIT_REASON_RESTART,
    QUIT_REASON_SHUTDOWN,
};

typedef uint64_t macdrv_event_mask;

typedef struct macdrv_event {
    int                 refs;
    int                 deliver;
    int                 taken;      /* it left its queue: a thread took it, or it was discarded */
    int                 type;
    macdrv_window       window;
    union {
        struct {
            int reason;
        }                                           app_quit_requested;
        struct {
            bool activating;
        }                                           displays_changed;
        struct {
            unsigned int    vkey;
            unsigned int    mod_flags;
            unsigned int    keycode;
            unsigned long   time_ms;
        }                                           hotkey_press;
        struct {
            void           *himc;
            CFStringRef     text;       /* new text or NULL if just completing existing text */
            unsigned int    cursor_begin;
            unsigned int    cursor_end;
            bool            complete;   /* is completing text? */
        }                                           im_set_text;
        struct {
            CGKeyCode                   keycode;
            CGEventFlags                modifiers;
            unsigned long               time_ms;
        }                                           key;
        struct {
            CFDataRef                   uchr;
            CGEventSourceKeyboardType   keyboard_type;
            bool                        iso_keyboard;
            TISInputSourceRef           input_source;
        }                                           keyboard_changed;
        struct {
            int             button;
            bool            pressed;
            /* The press is where Wine already has the cursor, and x and y
               are unused: the pointer is held (cocoa_app.h, pointerHeld). */
            bool            at_cursor;
            int             x;
            int             y;
            unsigned long   time_ms;
        }                                           mouse_button;
        struct {
            int             x;
            int             y;
            bool            drag;
            unsigned long   time_ms;
        }                                           mouse_moved;
        struct {
            int             x_scroll;
            int             y_scroll;
            bool            at_cursor;
            int             x;
            int             y;
            unsigned long   time_ms;
        }                                           mouse_scroll;
        struct {
            struct macdrv_query *query;
        }                                           query_event;
        struct {
            macdrv_status_item  item;
            int                 button;
            bool                down;
            int                 count;
            int                 x;
            int                 y;
        }                                           status_item_mouse_button;
        struct {
            macdrv_status_item  item;
            int                 x;
            int                 y;
        }                                           status_item_mouse_move;
        struct {
            bool no_activate;
        }                                           window_drag_begin;
        struct {
            CGRect  frame;
            bool    fullscreen;
            bool    in_resize;
            bool    skip_size_move_loop;
        }                                           window_frame_changed;
        struct {
            unsigned long   serial;
            void           *tried_windows;
        }                                           window_got_focus;
        struct {
            bool    keep_frame;
            CGRect  frame;
        }                                           window_restore_requested;
        struct {
            void   *client_surface;
        }                                           client_surface_presented;
        struct {
            unsigned int    id;
            uint64_t        menu;           /* the HMENU holding the item */
            unsigned int    position;       /* the item's position in it */
            bool            by_position;    /* posted as WM_MENUCOMMAND, MNS_NOTIFYBYPOS */
        }                                           window_menu_command;
    };
} macdrv_event;

enum {
    QUERY_DRAG_DROP_ENTER,
    QUERY_DRAG_DROP_LEAVE,
    QUERY_DRAG_DROP_DRAG,
    QUERY_DRAG_DROP_DROP,
    QUERY_PASTEBOARD_DATA,
    QUERY_RESIZE_SIZE,
    QUERY_RESIZE_START,
    QUERY_MIN_MAX_INFO,
    QUERY_MENU_INIT,
    NUM_QUERY_TYPES
};

typedef struct macdrv_query {
    int                 refs;
    int                 type;
    macdrv_window       window;
    bool                status;
    bool                done;
    union {
        struct {
            int                 x;
            int                 y;
            uint32_t            ops;
            CFTypeRef           pasteboard;
        }                                           drag_drop;
        struct {
            CFStringRef type;
        }                                           pasteboard_data;
        struct {
            CGRect          rect;
            unsigned int    from_left : 1;
            unsigned int    from_top : 1;
        }                                           resize_size;
        struct {
            unsigned int    scaled : 1;
        }                                           resize_start;
        struct {
            uint64_t        popup;      /* the HMENU about to open */
            int             position;   /* its position in the menu that holds it */
            bool            begin;      /* it opens from the bar: WM_INITMENU comes first */
            bool            abandoned;  /* the menu opened without the answer; skip asking */
            CFTypeRef       snapshot;   /* out: the menu after the program's WM_INITMENUPOPUP */
        }                                           menu_init;
    };
} macdrv_query;

static inline macdrv_event_mask event_mask_for_type(int type)
{
    return ((macdrv_event_mask)1 << type);
}

typedef void (*macdrv_event_handler)(const macdrv_event *event);

extern macdrv_event_queue macdrv_create_event_queue(macdrv_event_handler handler);
extern void macdrv_destroy_event_queue(macdrv_event_queue queue);
extern int macdrv_get_event_queue_fd(macdrv_event_queue queue);

extern int macdrv_copy_event_from_queue(macdrv_event_queue queue,
        macdrv_event_mask mask, macdrv_event **event);
extern void macdrv_release_event(macdrv_event *event);

extern macdrv_query* macdrv_create_query(void);
extern macdrv_query* macdrv_retain_query(macdrv_query *query);
extern void macdrv_release_query(macdrv_query *query);
extern void macdrv_set_query_done(macdrv_query *query);
extern int macdrv_register_hot_key(macdrv_event_queue q, unsigned int vkey, unsigned int mod_flags,
                                   unsigned int keycode, unsigned int modifiers);
extern void macdrv_unregister_hot_key(macdrv_event_queue q, unsigned int vkey, unsigned int mod_flags);


/* window */
struct macdrv_window_features {
    unsigned int    title_bar:1;
    unsigned int    close_button:1;
    unsigned int    minimize_button:1;
    unsigned int    resizable:1;
    unsigned int    maximize_button:1;
    unsigned int    utility:1;
    unsigned int    shadow:1;
    unsigned int    prevents_app_activation:1;
};

struct macdrv_window_state {
    unsigned int    disabled:1;
    unsigned int    no_foreground:1;
    unsigned int    floating:1;
    unsigned int    excluded_by_expose:1;
    unsigned int    excluded_by_cycle:1;
    unsigned int    minimized:1;
    unsigned int    minimized_valid:1;
    unsigned int    maximized:1;
};

struct window_surface;

extern macdrv_window macdrv_create_cocoa_window(const struct macdrv_window_features* wf,
        CGRect frame, void* hwnd, macdrv_event_queue queue);
extern void macdrv_destroy_cocoa_window(macdrv_window w);
extern void* macdrv_get_window_hwnd(macdrv_window w);
extern void macdrv_set_cocoa_window_features(macdrv_window w,
        const struct macdrv_window_features* wf);
extern void macdrv_set_cocoa_window_state(macdrv_window w,
        const struct macdrv_window_state* state);
extern void macdrv_set_cocoa_window_title(macdrv_window w, const UniChar* title,
        size_t length);
extern void macdrv_order_cocoa_window(macdrv_window w, macdrv_window prev,
        macdrv_window next, bool activate);
extern void macdrv_hide_cocoa_window(macdrv_window w);
extern void macdrv_set_cocoa_window_frame(macdrv_window w, const CGRect* new_frame);
extern void macdrv_get_cocoa_window_frame(macdrv_window w, CGRect* out_frame);
extern void macdrv_set_cocoa_parent_window(macdrv_window w, macdrv_window parent);
extern void macdrv_window_set_color_image(macdrv_window w, CGImageRef image, CGRect rect, CGRect dirty);
/* A GDI window surface drawn by the presenter (sevo_presenter_attach_surface):
   the window gets a view for the presenter's layer, and gives it back with
   the presenter released. macdrv_window_surface_drawn marks the window drawn
   at the surface's first frame, as a color image would. */
extern void macdrv_window_attach_surface(macdrv_window w, void *presenter);
extern void macdrv_window_detach_surface(macdrv_window w, void *presenter);
extern void macdrv_window_surface_drawn(macdrv_window w);
/* An OpenGL drawable shown by the presenter (sevo_presenter_attach_gl): its
   client view gets a subview for the presenter's layer, and gives it back
   with the presenter released. */
extern void macdrv_view_attach_presenter(macdrv_view v, void *presenter);
extern void macdrv_view_detach_presenter(macdrv_view v, void *presenter);
extern void macdrv_view_drawn(macdrv_view v);
extern void macdrv_window_set_shape_image(macdrv_window w, CGImageRef image);
extern void macdrv_set_window_shape(macdrv_window w, const CGRect *rects, int count);
extern void macdrv_set_window_alpha(macdrv_window w, CGFloat alpha);
extern void macdrv_window_use_per_pixel_alpha(macdrv_window w, bool use_per_pixel_alpha);
extern void macdrv_set_window_mask(macdrv_window w, CGRect rect);
extern void macdrv_give_cocoa_window_focus(macdrv_window w, bool activate);
extern void macdrv_set_window_min_max_sizes(macdrv_window w, CGSize min_size, CGSize max_size);
extern macdrv_view macdrv_create_view(CGRect rect);
extern void macdrv_dispose_view(macdrv_view v);
extern void macdrv_set_view_frame(macdrv_view v, CGRect rect);
/* The client size the program is told, in Wine's coordinates. A Metal view
   answers with it when its frame is read off the main thread. */
extern void macdrv_set_view_program_size(macdrv_view v, CGSize size);
extern void macdrv_set_view_superview(macdrv_view v, macdrv_view s, macdrv_window w, macdrv_view p, macdrv_view n);
extern void macdrv_set_view_hidden(macdrv_view v, bool hidden);
extern void macdrv_add_view_opengl_context(macdrv_view v, macdrv_opengl_context c);
extern void macdrv_remove_view_opengl_context(macdrv_view v, macdrv_opengl_context c);
extern macdrv_metal_device macdrv_create_metal_device(void);
extern void macdrv_release_metal_device(macdrv_metal_device d);
extern macdrv_metal_view macdrv_view_create_metal_view(macdrv_view v, macdrv_metal_device d);
extern macdrv_metal_layer macdrv_view_get_metal_layer(macdrv_metal_view v);
extern void macdrv_view_release_metal_view(macdrv_metal_view v);
extern macdrv_metal_swapchain macdrv_create_view_swapchain(macdrv_view v);
extern macdrv_metal_swapchain macdrv_create_offscreen_swapchain(void* hwnd, CGRect bounds);
extern macdrv_metal_layer macdrv_swapchain_get_layer(macdrv_metal_swapchain swapchain);
extern void macdrv_destroy_swapchain(macdrv_metal_swapchain swapchain);
extern void macdrv_window_create_ca_layer_host_view(macdrv_window w, unsigned int context_id);
extern void macdrv_window_release_ca_layer_host_view(macdrv_window w, unsigned int context_id);
extern void macdrv_create_remote_layer(void* hwnd, unsigned int context_id);
extern void macdrv_release_remote_layer(void* hwnd, unsigned int context_id);
extern bool macdrv_get_view_backing_size(macdrv_view v, int backing_size[2]);
extern void macdrv_set_view_backing_size(macdrv_view v, const int backing_size[2]);
extern uint32_t macdrv_window_background_color(void);
extern bool macdrv_send_keydown_to_input_source(int keyc, unsigned int flags, int repeat, void *data);
extern bool macdrv_is_any_wine_window_visible(void);


/* keyboard */
extern void macdrv_get_input_source_info(CFDataRef* uchr,CGEventSourceKeyboardType* keyboard_type, bool* is_iso,
                                         TISInputSourceRef* input_source);
extern CFArrayRef macdrv_create_input_source_list(void);
extern bool macdrv_select_input_source(TISInputSourceRef input_source);
extern const CFStringRef macdrv_input_source_input_key;
extern const CFStringRef macdrv_input_source_type_key;
extern const CFStringRef macdrv_input_source_lang_key;
extern int macdrv_layout_list_needs_update;


/* clipboard */
extern CFArrayRef macdrv_copy_pasteboard_types(CFTypeRef pasteboard);
extern CFDataRef macdrv_copy_pasteboard_data(CFTypeRef pasteboard, CFStringRef type);
extern bool macdrv_is_pasteboard_owner(macdrv_window w);
extern bool macdrv_has_pasteboard_changed(void);
extern void macdrv_clear_pasteboard(macdrv_window w);
extern int macdrv_set_pasteboard_data(CFStringRef type, CFDataRef data, macdrv_window w);


/* opengl */
extern macdrv_opengl_context macdrv_create_opengl_context(void* cglctx);
extern void macdrv_dispose_opengl_context(macdrv_opengl_context c);
extern void macdrv_make_context_current(macdrv_opengl_context c, macdrv_view v, CGRect r);
/* Makes the context current with no view: what it draws goes to framebuffer
   objects. */
extern void macdrv_make_context_current_offscreen(macdrv_opengl_context c);
extern void macdrv_update_opengl_context(macdrv_opengl_context c);
extern void macdrv_flush_opengl_context(macdrv_opengl_context c);


/* Win32 menu bar */
enum
{
    MACDRV_MENU_ITEM_SEPARATOR = 0x01,
    MACDRV_MENU_ITEM_DISABLED  = 0x02,
    MACDRV_MENU_ITEM_CHECKED   = 0x04,
    MACDRV_MENU_ITEM_RADIO     = 0x08,
    /* Chosen, it is posted as WM_MENUCOMMAND: its menu or the bar has MNS_NOTIFYBYPOS. */
    MACDRV_MENU_ITEM_BY_POSITION = 0x10,
};

/* One item of a window's menu, in a flat list where every submenu's items follow the item
   that opens it. */
struct macdrv_menu_item
{
    int             parent;     /* index of the item whose submenu this is in, -1 in the bar */
    unsigned int    id;         /* the command's id, for WM_COMMAND */
    unsigned int    flags;      /* MACDRV_MENU_ITEM_* */
    uint64_t        menu;       /* the HMENU holding the item */
    unsigned int    position;   /* the item's position in that menu, for WM_MENUCOMMAND */
    uint64_t        popup;      /* the HMENU this item opens, 0 for a command */
    CFStringRef     title;      /* without the mnemonic's ampersand */
    CFStringRef     shortcut;   /* the accelerator text after a tab, or NULL */
};

/* A snapshot of a menu, which the Cocoa side keeps; NULL for an empty one. */
extern CFTypeRef macdrv_create_menu_snapshot(const struct macdrv_menu_item *items, int count);
/* Gives the window its menu: the snapshot (retained) or NULL for none. */
extern void macdrv_set_cocoa_window_menu(macdrv_window w, CFTypeRef snapshot);

/* systray / status item */
extern macdrv_status_item macdrv_create_status_item(macdrv_event_queue q);
extern void macdrv_destroy_status_item(macdrv_status_item s);
extern void macdrv_set_status_item_image(macdrv_status_item s, CGImageRef cgimage);
extern void macdrv_set_status_item_tooltip(macdrv_status_item s, CFStringRef cftip);

/* ime */
extern pthread_mutex_t ime_composition_rect_mutex;
extern CGRect ime_composition_rect;
extern void macdrv_clear_ime_text(void);

#endif  /* __WINE_MACDRV_COCOA_H */
