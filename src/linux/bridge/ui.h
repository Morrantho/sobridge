#ifndef SO_UI_H
#define SO_UI_H

#include "bridge.h"


/*
    Minimal C ABI mirror for Studio One's bitmap-rendered plug-in view path.
    This is intentionally local to the bridge UI. There is no external
    extension header dependency and no X11/Wayland surface implementation here.
*/
#define SO_S1_PLATFORM_RENDERING "IPlugViewRendering"
#define SO_S1_PIXEL_FORMAT_RGBA 0x52474241 /* 'RGBA' */
#define SO_S1_COORDINATE_UNIT_PHYSICAL_PIXELS 0

static const Steinberg_TUID so_s1_bitmap_accessor_iid = SMTG_INLINE_UID( 0x1c4b3ab0, 0x76384cb2, 0x8adafd1b, 0xdd198055 );
static const Steinberg_TUID so_s1_coordinate_support_iid = SMTG_INLINE_UID( 0x0eae3ebb, 0xb301468a, 0xa127bd34, 0x8fab0824 );
static const Steinberg_TUID so_s1_view_rendering_iid = SMTG_INLINE_UID( 0x215519ce, 0xb4de449f, 0x9572b7f2, 0x4a004a8f );
static const Steinberg_TUID so_s1_mouse_input_iid = SMTG_INLINE_UID( 0xc13c4ea4, 0x868e4af7, 0x9614d52c, 0x7cd07b47 );
static const Steinberg_TUID so_s1_rendering_frame_iid = SMTG_INLINE_UID( 0x68956019, 0x4b964921, 0x9c249f6a, 0xbcff47c6 );

typedef struct{
    i32 width;
    i32 height;
    i32 format;
    i32 rowBytes;
    void *scan0;
} so_s1_bitmap_pixel_buffer_t;

typedef struct so_s1_bitmap_accessor_vtbl_t{
    Steinberg_tresult (SO_CALL *queryInterface)( void *self, const Steinberg_TUID iid, void **obj );
    u32 (SO_CALL *addRef)( void *self );
    u32 (SO_CALL *release)( void *self );
    Steinberg_tresult (SO_CALL *lockPixelBuffer)( void *self, so_s1_bitmap_pixel_buffer_t *buffer );
    Steinberg_tresult (SO_CALL *unlockPixelBuffer)( void *self, so_s1_bitmap_pixel_buffer_t *buffer );
} so_s1_bitmap_accessor_vtbl_t;

typedef struct{
    so_s1_bitmap_accessor_vtbl_t *lpVtbl;
} so_s1_bitmap_accessor_t;

typedef struct so_s1_coordinate_support_vtbl_t{
    Steinberg_tresult (SO_CALL *queryInterface)( void *self, const Steinberg_TUID iid, void **obj );
    u32 (SO_CALL *addRef)( void *self );
    u32 (SO_CALL *release)( void *self );
    i32 (SO_CALL *getCoordinateUnit)( void *self );
} so_s1_coordinate_support_vtbl_t;

typedef struct{
    so_s1_coordinate_support_vtbl_t *lpVtbl;
} so_s1_coordinate_support_t;

typedef struct so_s1_view_rendering_vtbl_t{
    Steinberg_tresult (SO_CALL *queryInterface)( void *self, const Steinberg_TUID iid, void **obj );
    u32 (SO_CALL *addRef)( void *self );
    u32 (SO_CALL *release)( void *self );
    Steinberg_tresult (SO_CALL *isRenderingTypeSupported)( void *self, Steinberg_TUID type, i32 format );
    Steinberg_tresult (SO_CALL *render)( void *self, struct Steinberg_FUnknown *target, struct Steinberg_ViewRect *update_rect );
} so_s1_view_rendering_vtbl_t;

typedef struct{
    so_s1_view_rendering_vtbl_t *lpVtbl;
} so_s1_view_rendering_t;

enum{
    SO_S1_MOUSE_DOWN = 0,
    SO_S1_MOUSE_UP = 1,
    SO_S1_MOUSE_ENTER = 2,
    SO_S1_MOUSE_MOVE = 3,
    SO_S1_MOUSE_LEAVE = 4
};

typedef struct{
    i32 type;
    i16 button;
    i16 modifiers;
    i32 x;
    i32 y;
} so_s1_mouse_event_t;

typedef struct so_s1_mouse_input_vtbl_t{
    Steinberg_tresult (SO_CALL *queryInterface)( void *self, const Steinberg_TUID iid, void **obj );
    u32 (SO_CALL *addRef)( void *self );
    u32 (SO_CALL *release)( void *self );
    Steinberg_tresult (SO_CALL *onMouseEvent)( void *self, so_s1_mouse_event_t *event );
} so_s1_mouse_input_vtbl_t;

typedef struct{
    so_s1_mouse_input_vtbl_t *lpVtbl;
} so_s1_mouse_input_t;

typedef struct so_s1_rendering_frame_vtbl_t{
    Steinberg_tresult (SO_CALL *queryInterface)( void *self, const Steinberg_TUID iid, void **obj );
    u32 (SO_CALL *addRef)( void *self );
    u32 (SO_CALL *release)( void *self );
    Steinberg_tresult (SO_CALL *invalidateViewRect)( void *self, struct Steinberg_ViewRect *dirty_rect );
} so_s1_rendering_frame_vtbl_t;

typedef struct{
    so_s1_rendering_frame_vtbl_t *lpVtbl;
} so_s1_rendering_frame_t;

#define SO_UI_WINDOW_WIDTH 1040
#define SO_UI_WINDOW_HEIGHT 380


typedef struct{
    Steinberg_IPlugView view;
    so_s1_coordinate_support_t coordinate;
    so_s1_view_rendering_t render;
    so_s1_mouse_input_t mouse;
    so_s1_rendering_frame_t *rendering_frame;
    u32 refs;
    i32 width;
    i32 height;
    i32 armed;
    i32 hover_hit_button;
} so_view_t;

struct Steinberg_IPlugView *so_view_create( void );

#endif
