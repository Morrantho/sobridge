#include "ui.h"

static Steinberg_tresult SO_CALL so_view_qi( void *self, const Steinberg_TUID iid, void **obj );
static u32 SO_CALL so_view_add_ref( void *self );
static u32 SO_CALL so_view_release( void *self );
static Steinberg_tresult SO_CALL so_view_platform( void *self, Steinberg_FIDString type );
static Steinberg_tresult SO_CALL so_view_attached( void *self, void *parent, Steinberg_FIDString type );
static Steinberg_tresult SO_CALL so_view_removed( void *self );
static Steinberg_tresult SO_CALL so_view_wheel( void *self, float distance );
static Steinberg_tresult SO_CALL so_view_key_down( void *self, Steinberg_char16 key, i16 code, i16 mods );
static Steinberg_tresult SO_CALL so_view_key_up( void *self, Steinberg_char16 key, i16 code, i16 mods );
static Steinberg_tresult SO_CALL so_view_size( void *self, struct Steinberg_ViewRect *size );
static Steinberg_tresult SO_CALL so_view_on_size( void *self, struct Steinberg_ViewRect *size );
static Steinberg_tresult SO_CALL so_view_focus( void *self, u8 state );
static Steinberg_tresult SO_CALL so_view_frame( void *self, struct Steinberg_IPlugFrame *frame );
static Steinberg_tresult SO_CALL so_view_can_resize( void *self );
static Steinberg_tresult SO_CALL so_view_check_size( void *self, struct Steinberg_ViewRect *size );
static i32 SO_CALL so_coordinate_get_unit( void *self );
static Steinberg_tresult SO_CALL so_render_supported( void *self, Steinberg_TUID type, i32 format );
static Steinberg_tresult SO_CALL so_render_render( void *self, struct Steinberg_FUnknown *target, struct Steinberg_ViewRect *update_rect );
static Steinberg_tresult SO_CALL so_mouse_event( void *self, so_s1_mouse_event_t *event );


static Steinberg_IPlugViewVtbl so_view_vtbl = {
    so_view_qi,
    so_view_add_ref,
    so_view_release,
    so_view_platform,
    so_view_attached,
    so_view_removed,
    so_view_wheel,
    so_view_key_down,
    so_view_key_up,
    so_view_size,
    so_view_on_size,
    so_view_focus,
    so_view_frame,
    so_view_can_resize,
    so_view_check_size
};

static so_s1_coordinate_support_vtbl_t so_coordinate_vtbl = {
    so_view_qi,
    so_view_add_ref,
    so_view_release,
    so_coordinate_get_unit
};

static so_s1_view_rendering_vtbl_t so_render_vtbl = {
    so_view_qi,
    so_view_add_ref,
    so_view_release,
    so_render_supported,
    so_render_render
};

static so_s1_mouse_input_vtbl_t so_mouse_vtbl = {
    so_view_qi,
    so_view_add_ref,
    so_view_release,
    so_mouse_event
};

static so_view_t *so_view_from_view( void *self ){ return self; }
static so_view_t *so_view_from_coordinate( void *self ){ return (so_view_t *)( (char *)self - offsetof( so_view_t, coordinate ) ); }
static so_view_t *so_view_from_render( void *self ){ return (so_view_t *)( (char *)self - offsetof( so_view_t, render ) ); }
static so_view_t *so_view_from_mouse( void *self ){ return (so_view_t *)( (char *)self - offsetof( so_view_t, mouse ) ); }
static so_view_t *so_view_from_any( void *self ){
    so_view_t *view = so_view_from_view( self );
    if( view->view.lpVtbl == &so_view_vtbl ) return view;
    view = so_view_from_coordinate( self );
    if( view->coordinate.lpVtbl == &so_coordinate_vtbl ) return view;
    view = so_view_from_render( self );
    if( view->render.lpVtbl == &so_render_vtbl ) return view;
    return so_view_from_mouse( self );
}

typedef struct{
    i32 x;
    i32 y;
    i32 w;
    i32 h;
} so_rect_t;

typedef struct{
    so_rect_t load;
    so_rect_t toggle;
    so_rect_t restart;
    i32 title_x;
    i32 title_y;
    i32 plugin_x;
    i32 plugin_y;
    i32 path_x;
    i32 path_y;
    i32 latency_x;
    i32 latency_y;
    i32 title_scale;
    i32 text_scale;
} so_ui_layout_t;

static i32 so_clamp_i32( i32 v, i32 lo, i32 hi ){
    if( v < lo ) return lo;
    if( v > hi ) return hi;
    return v;
}

static void so_ui_layout_make( i32 width, i32 height, so_ui_layout_t *layout ){
    if( width <= 0 ) width = SO_UI_WINDOW_WIDTH;
    if( height <= 0 ) height = SO_UI_WINDOW_HEIGHT;

    i32 margin = so_clamp_i32( width / 28, 16, 48 );
    i32 gap = so_clamp_i32( width / 34, 12, 36 );
    i32 button_h = so_clamp_i32( height / 5, 36, 72 );
    i32 button_y = height - margin - button_h;
    i32 usable_w = width - margin * 2 - gap * 2;
    i32 load_w = usable_w / 3;
    i32 toggle_w = usable_w / 3;
    i32 restart_w = usable_w - load_w - toggle_w;

    layout->load.x = margin;
    layout->load.y = button_y;
    layout->load.w = load_w;
    layout->load.h = button_h;

    layout->toggle.x = layout->load.x + layout->load.w + gap;
    layout->toggle.y = button_y;
    layout->toggle.w = toggle_w;
    layout->toggle.h = button_h;

    layout->restart.x = layout->toggle.x + layout->toggle.w + gap;
    layout->restart.y = button_y;
    layout->restart.w = restart_w;
    layout->restart.h = button_h;

    layout->title_scale = so_clamp_i32( height / 150, 2, 5 );
    layout->text_scale = so_clamp_i32( height / 240, 1, 3 );
    layout->title_x = margin;
    layout->title_y = margin;
    layout->plugin_x = margin;
    layout->plugin_y = margin + 42 * layout->text_scale;
    layout->path_x = margin + 62 * layout->text_scale;
    layout->path_y = layout->plugin_y;
    layout->latency_x = margin;
    layout->latency_y = layout->plugin_y + 20 * layout->text_scale;
}

static int so_rect_contains( so_rect_t r, i32 x, i32 y ){
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static i32 so_ui_hit( const so_ui_layout_t *layout, i32 x, i32 y ){
    if( so_rect_contains( layout->load, x, y ) ) return 1;
    if( so_rect_contains( layout->toggle, x, y ) ) return 2;
    if( so_rect_contains( layout->restart, x, y ) ) return 3;
    return 0;
}

static void so_view_rect( u32 *p, i32 stride, i32 canvas_w, i32 canvas_h, i32 x, i32 y, i32 w, i32 h, u32 c ){
    if( !p || canvas_w <= 0 || canvas_h <= 0 ) return;
    if( x < 0 ){ w += x; x = 0; }
    if( y < 0 ){ h += y; y = 0; }
    if( x + w > canvas_w ) w = canvas_w - x;
    if( y + h > canvas_h ) h = canvas_h - y;
    if( w <= 0 || h <= 0 ) return;
    for( i32 yy = 0; yy < h; yy++ ){
        u32 *row = (u32 *)( (char *)p + (size_t)( y + yy ) * (size_t)stride ) + x;
        for( i32 xx = 0; xx < w; xx++ ) row[xx] = c;
    }
}

static const u8 *so_font( char ch ){
    static const u8 blank[7] = {0,0,0,0,0,0,0};
    static const u8 A[7] = {14,17,17,31,17,17,17}; static const u8 B[7] = {30,17,17,30,17,17,30};
    static const u8 C[7] = {14,17,16,16,16,17,14}; static const u8 D[7] = {30,17,17,17,17,17,30};
    static const u8 E[7] = {31,16,16,30,16,16,31}; static const u8 F[7] = {31,16,16,30,16,16,16};
    static const u8 G[7] = {14,17,16,23,17,17,14}; static const u8 H[7] = {17,17,17,31,17,17,17};
    static const u8 I[7] = {14,4,4,4,4,4,14}; static const u8 J[7] = {7,2,2,2,18,18,12};
    static const u8 K[7] = {17,18,20,24,20,18,17}; static const u8 L[7] = {16,16,16,16,16,16,31};
    static const u8 M[7] = {17,27,21,21,17,17,17}; static const u8 N[7] = {17,25,21,19,17,17,17};
    static const u8 O[7] = {14,17,17,17,17,17,14}; static const u8 P[7] = {30,17,17,30,16,16,16};
    static const u8 Q[7] = {14,17,17,17,21,18,13}; static const u8 R[7] = {30,17,17,30,20,18,17};
    static const u8 S[7] = {15,16,16,14,1,1,30}; static const u8 T[7] = {31,4,4,4,4,4,4};
    static const u8 U[7] = {17,17,17,17,17,17,14}; static const u8 V[7] = {17,17,17,17,17,10,4};
    static const u8 W[7] = {17,17,17,21,21,21,10}; static const u8 X[7] = {17,17,10,4,10,17,17};
    static const u8 Y[7] = {17,17,10,4,4,4,4}; static const u8 Z[7] = {31,1,2,4,8,16,31};
    static const u8 N0[7] = {14,17,19,21,25,17,14}; static const u8 N1[7] = {4,12,4,4,4,4,14};
    static const u8 N2[7] = {14,17,1,2,4,8,31}; static const u8 N3[7] = {30,1,1,14,1,1,30};
    static const u8 N4[7] = {2,6,10,18,31,2,2}; static const u8 N5[7] = {31,16,16,30,1,1,30};
    static const u8 N6[7] = {14,16,16,30,17,17,14}; static const u8 N7[7] = {31,1,2,4,8,8,8};
    static const u8 N8[7] = {14,17,17,14,17,17,14}; static const u8 N9[7] = {14,17,17,15,1,1,14};
    static const u8 dot[7] = {0,0,0,0,0,12,12}; static const u8 colon[7] = {0,12,12,0,12,12,0};
    static const u8 slash[7] = {1,2,2,4,8,8,16}; static const u8 dash[7] = {0,0,0,31,0,0,0};
    static const u8 underscore[7] = {0,0,0,0,0,0,31};
    if( ch >= 'a' && ch <= 'z' ) ch = (char)( ch - 'a' + 'A' );
    switch( ch ){
        case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D; case 'E': return E;
        case 'F': return F; case 'G': return G; case 'H': return H; case 'I': return I; case 'J': return J;
        case 'K': return K; case 'L': return L; case 'M': return M; case 'N': return N; case 'O': return O;
        case 'P': return P; case 'Q': return Q; case 'R': return R; case 'S': return S; case 'T': return T;
        case 'U': return U; case 'V': return V; case 'W': return W; case 'X': return X; case 'Y': return Y; case 'Z': return Z;
        case '0': return N0; case '1': return N1; case '2': return N2; case '3': return N3; case '4': return N4;
        case '5': return N5; case '6': return N6; case '7': return N7; case '8': return N8; case '9': return N9;
        case '.': return dot; case ':': return colon; case '/': return slash; case '\\': return slash; case '-': return dash; case '_': return underscore;
        default: return blank;
    }
}

static void so_view_text( u32 *p, i32 stride, i32 canvas_w, i32 canvas_h, i32 x, i32 y, const char *text, u32 color, i32 scale ){
    if( !text || scale <= 0 ) return;
    for( i32 i = 0; text[i]; i++ ){
        const u8 *g = so_font( text[i] );
        for( i32 yy = 0; yy < 7; yy++ ){
            for( i32 xx = 0; xx < 5; xx++ ){
                if( g[yy] & ( 1u << ( 4 - xx ) ) ){
                    so_view_rect( p, stride, canvas_w, canvas_h, x + xx * scale, y + yy * scale, scale, scale, color );
                }
            }
        }
        x += 6 * scale;
        if( x >= canvas_w ) break;
    }
}

static i32 so_view_button_state( so_view_t *view, i32 button ){
    if( !view ) return 0;
    if( view->armed == button ) return 2;
    if( view->hover_hit_button == button ) return 1;
    return 0;
}

static void so_view_button( u32 *p, i32 stride, i32 canvas_w, i32 canvas_h, so_rect_t r, const char *label, i32 state ){
    u32 border = 0xff3a3a3a;
    u32 fill = 0xff565656;
    u32 text = 0xfff0f0f0;
    if( state == 1 ) fill = 0xff707070;
    else if( state == 2 ){
        border = 0xff1f5f98;
        fill = 0xff2f83c8;
        text = 0xffffffff;
    }
    so_view_rect( p, stride, canvas_w, canvas_h, r.x, r.y, r.w, r.h, border );
    so_view_rect( p, stride, canvas_w, canvas_h, r.x + 2, r.y + 2, r.w - 4, r.h - 4, fill );
    i32 scale = so_clamp_i32( r.h / 24, 1, 4 );
    i32 text_y = r.y + ( r.h - 7 * scale ) / 2;
    so_view_text( p, stride, canvas_w, canvas_h, r.x + 12, text_y, label, text, scale );
}

static void so_host_to_wine_vst3_path( char *dst, size_t cap, const char *src ){
    dst[0] = 0;
    if( !src || !src[0] || cap == 0 ) return;
    if( ( ( src[0] >= 'A' && src[0] <= 'Z' ) || ( src[0] >= 'a' && src[0] <= 'z' ) ) && src[1] == ':' ){
        snprintf( dst, cap, "%s", src );
        return;
    }
    const char *home = getenv( "HOME" );
    char prefix[PATH_MAX];
    if( home ){
        int n = snprintf( prefix, sizeof( prefix ), "%s/.wine/drive_c/", home );
        if( n > 0 && (size_t)n < sizeof( prefix ) && strncmp( src, prefix, (size_t)n ) == 0 ){
            size_t o = 0;
            if( cap < 4 ) return;
            dst[o++] = 'C'; dst[o++] = ':'; dst[o++] = '\\';
            for( const char *s = src + n; *s && o + 1 < cap; s++ ) dst[o++] = *s == '/' ? '\\' : *s;
            dst[o] = 0;
            return;
        }
    }
    so_unix_to_wine_path( dst, cap, src );
}

static void so_view_open_picker( void ){
    const char *home = getenv( "HOME" );
    char command[PATH_MAX + 256];
    if( home ) snprintf( command, sizeof( command ), "flatpak-spawn --host zenity --file-selection --title='Select Windows VST3' --filename='%s/.wine/drive_c/Program Files/Common Files/VST3/' 2>/dev/null", home );
    else snprintf( command, sizeof( command ), "flatpak-spawn --host zenity --file-selection --title='Select Windows VST3' 2>/dev/null" );
    FILE *fp = popen( command, "r" );
    if( !fp ) return;
    char path[PATH_MAX];
    if( fgets( path, sizeof( path ), fp ) ){
        path[strcspn( path, "\r\n" )] = 0;
        char wine_path[PATH_MAX];
        so_host_to_wine_vst3_path( wine_path, sizeof( wine_path ), path );
        if( wine_path[0] ){
            so_set_vst3_path( wine_path );
            so_worker_restart();
        }
    }
    pclose( fp );
}

static void so_view_do_button( i32 button ){
    if( button == 1 ) so_view_open_picker();
    else if( button == 2 ) so_worker_toggle_editor();
    else if( button == 3 ) so_worker_restart();
}

static void so_view_draw( so_view_t *view, u32 *p, i32 stride, i32 canvas_w, i32 canvas_h ){
    so_ui_layout_t layout;
    so_ui_layout_make( canvas_w, canvas_h, &layout );

    so_view_rect( p, stride, canvas_w, canvas_h, 0, 0, canvas_w, canvas_h, 0xff202020 );
    so_view_rect( p, stride, canvas_w, canvas_h, 0, 0, canvas_w, so_clamp_i32( canvas_h / 5, 42, 90 ), 0xff111111 );

    so_view_text( p, stride, canvas_w, canvas_h, layout.title_x, layout.title_y, "SOBRIDGE", 0xffffffff, layout.title_scale );
    so_view_text( p, stride, canvas_w, canvas_h, layout.plugin_x, layout.plugin_y, "PLUGIN:", 0xffb0b0b0, layout.text_scale );

    const char *path = so_get_vst3_path();
    if( !path || !path[0] ) path = "NO PATH";
    char short_path[96];
    snprintf( short_path, sizeof( short_path ), "%s", path );
    so_view_text( p, stride, canvas_w, canvas_h, layout.path_x, layout.path_y, short_path, 0xffffffff, layout.text_scale );

    u32 bridge_latency = so_bridge_latency_samples;
    u32 plugin_latency = so_plugin_latency_samples();
    u32 total_latency = bridge_latency + plugin_latency;
    char latency_text[96];
    snprintf( latency_text, sizeof( latency_text ), "LATENCY: %u SAMPLES  BRIDGE: %u  PLUGIN: %u", total_latency, bridge_latency, plugin_latency );
    so_view_text( p, stride, canvas_w, canvas_h, layout.latency_x, layout.latency_y, latency_text, 0xffb0b0b0, layout.text_scale );

    so_view_button( p, stride, canvas_w, canvas_h, layout.load, "LOAD", so_view_button_state( view, 1 ) );
    so_view_button( p, stride, canvas_w, canvas_h, layout.toggle, "TOGGLE", so_view_button_state( view, 2 ) );
    so_view_button( p, stride, canvas_w, canvas_h, layout.restart, "RESTART", so_view_button_state( view, 3 ) );

}

static void so_view_invalidate( so_view_t *view ){
    if( !view || !view->rendering_frame ) return;
    struct Steinberg_ViewRect rect;
    rect.left = 0;
    rect.top = 0;
    rect.right = view->width > 0 ? view->width : SO_UI_WINDOW_WIDTH;
    rect.bottom = view->height > 0 ? view->height : SO_UI_WINDOW_HEIGHT;
    view->rendering_frame->lpVtbl->invalidateViewRect( view->rendering_frame, &rect );
}

static Steinberg_tresult SO_CALL so_view_qi( void *self, const Steinberg_TUID iid, void **obj ){
    if( !obj ) return Steinberg_kInvalidArgument;
    *obj = NULL;
    so_view_t *view = so_view_from_any( self );
    if( so_iid_eq( iid, Steinberg_FUnknown_iid ) || so_iid_eq( iid, Steinberg_IPlugView_iid ) ) *obj = &view->view;
    else if( so_iid_eq( iid, so_s1_coordinate_support_iid ) ) *obj = &view->coordinate;
    else if( so_iid_eq( iid, so_s1_view_rendering_iid ) ) *obj = &view->render;
    else if( so_iid_eq( iid, so_s1_mouse_input_iid ) ) *obj = &view->mouse;
    else return Steinberg_kNoInterface;
    so_view_add_ref( view );
    return Steinberg_kResultTrue;
}

static u32 SO_CALL so_view_add_ref( void *self ){
    so_view_t *view = so_view_from_any( self );
    return ++view->refs;
}

static u32 SO_CALL so_view_release( void *self ){
    so_view_t *view = so_view_from_any( self );
    if( view->refs <= 1 ){
        if( view->rendering_frame ) view->rendering_frame->lpVtbl->release( view->rendering_frame );
        free( view );
        return 0;
    }
    return --view->refs;
}

static Steinberg_tresult SO_CALL so_view_platform( void *self, Steinberg_FIDString type ){
    (void)self;
    return type && strcmp( type, SO_S1_PLATFORM_RENDERING ) == 0 ? Steinberg_kResultTrue : Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_attached( void *self, void *parent, Steinberg_FIDString type ){
    (void)self;
    (void)parent;
    return type && strcmp( type, SO_S1_PLATFORM_RENDERING ) == 0 ? Steinberg_kResultTrue : Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_removed( void *self ){
    (void)self;
    return Steinberg_kResultTrue;
}

static Steinberg_tresult SO_CALL so_view_wheel( void *self, float distance ){
    (void)self;
    (void)distance;
    return Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_key_down( void *self, Steinberg_char16 key, i16 code, i16 mods ){
    (void)self;
    (void)key;
    (void)code;
    (void)mods;
    return Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_key_up( void *self, Steinberg_char16 key, i16 code, i16 mods ){
    (void)self;
    (void)key;
    (void)code;
    (void)mods;
    return Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_size( void *self, struct Steinberg_ViewRect *size ){
    (void)self;
    if( !size ) return Steinberg_kInvalidArgument;
    size->left = 0;
    size->top = 0;
    size->right = SO_UI_WINDOW_WIDTH;
    size->bottom = SO_UI_WINDOW_HEIGHT;
    return Steinberg_kResultTrue;
}

static Steinberg_tresult SO_CALL so_view_on_size( void *self, struct Steinberg_ViewRect *size ){
    so_view_t *view = so_view_from_view( self );
    if( size ){
        view->width = size->right - size->left;
        view->height = size->bottom - size->top;
    }
    return Steinberg_kResultTrue;
}

static Steinberg_tresult SO_CALL so_view_focus( void *self, u8 state ){
    (void)self;
    (void)state;
    return Steinberg_kResultTrue;
}

static Steinberg_tresult SO_CALL so_view_frame( void *self, struct Steinberg_IPlugFrame *frame ){
    so_view_t *view = so_view_from_view( self );
    if( view->rendering_frame ){
        view->rendering_frame->lpVtbl->release( view->rendering_frame );
        view->rendering_frame = NULL;
    }
    if( frame ) frame->lpVtbl->queryInterface( frame, so_s1_rendering_frame_iid, (void **)&view->rendering_frame );
    return Steinberg_kResultTrue;
}

static Steinberg_tresult SO_CALL so_view_can_resize( void *self ){
    (void)self;
    return Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_view_check_size( void *self, struct Steinberg_ViewRect *size ){
    return so_view_size( self, size );
}

static i32 SO_CALL so_coordinate_get_unit( void *self ){
    (void)self;
    return SO_S1_COORDINATE_UNIT_PHYSICAL_PIXELS;
}

static Steinberg_tresult SO_CALL so_render_supported( void *self, Steinberg_TUID type, i32 format ){
    (void)self;
    return so_iid_eq( type, so_s1_bitmap_accessor_iid ) && format == SO_S1_PIXEL_FORMAT_RGBA ? Steinberg_kResultTrue : Steinberg_kResultFalse;
}

static Steinberg_tresult SO_CALL so_render_render( void *self, struct Steinberg_FUnknown *target, struct Steinberg_ViewRect *update_rect ){
    (void)update_rect;
    if( !target ) return Steinberg_kInvalidArgument;
    so_s1_bitmap_accessor_t *accessor = NULL;
    if( target->lpVtbl->queryInterface( target, so_s1_bitmap_accessor_iid, (void **)&accessor ) != Steinberg_kResultTrue || !accessor ) return Steinberg_kNoInterface;

    so_s1_bitmap_pixel_buffer_t buffer;
    memset( &buffer, 0, sizeof( buffer ) );
    Steinberg_tresult result = accessor->lpVtbl->lockPixelBuffer( accessor, &buffer );
    if( result == Steinberg_kResultTrue || result == Steinberg_kResultOk ){
        if( buffer.scan0 && buffer.width > 0 && buffer.height > 0 && buffer.format == SO_S1_PIXEL_FORMAT_RGBA ){
            so_view_t *view = so_view_from_render( self );
            view->width = buffer.width;
            view->height = buffer.height;
            so_view_draw( view, buffer.scan0, buffer.rowBytes, buffer.width, buffer.height );
        }
        accessor->lpVtbl->unlockPixelBuffer( accessor, &buffer );
    }
    accessor->lpVtbl->release( accessor );
    return Steinberg_kResultTrue;
}

static i32 so_mouse_hit( const so_ui_layout_t *layout, const so_s1_mouse_event_t *event, i32 raw_hit ){
    i32 x = event->x;
    i32 y = event->y;

    /* Studio One's bitmap input uses full coordinates for move/enter/leave,
       but half coordinates for type 0/1 button action events. The button field
       is ignored because it is not reliable in this stream. */
    if( event->type == SO_S1_MOUSE_DOWN || event->type == SO_S1_MOUSE_UP ){
        x *= 2;
        y *= 2;
    }

    if( x != event->x || y != event->y ) return so_ui_hit( layout, x, y );
    return raw_hit;
}

static void so_mouse_release( so_view_t *view, i32 hit ){
    i32 armed = view->armed;
    view->armed = 0;
    so_view_invalidate( view );
    if( armed && hit == armed ) so_view_do_button( armed );
}

static Steinberg_tresult SO_CALL so_mouse_event( void *self, so_s1_mouse_event_t *event ){
    so_view_t *view = so_view_from_mouse( self );
    if( !view || !event ) return Steinberg_kInvalidArgument;

    so_ui_layout_t layout;
    so_ui_layout_make( view->width, view->height, &layout );

    i32 raw_hit = so_ui_hit( &layout, event->x, event->y );
    i32 action_hit = so_mouse_hit( &layout, event, raw_hit );
    if( event->type == SO_S1_MOUSE_LEAVE ){
        view->armed = 0;
        view->hover_hit_button = 0;
        so_view_invalidate( view );
        return Steinberg_kResultTrue;
    }

    if( event->type == SO_S1_MOUSE_DOWN ){
        view->armed = action_hit;
        view->hover_hit_button = action_hit;
        so_view_invalidate( view );
        return Steinberg_kResultTrue;
    }

    if( event->type == SO_S1_MOUSE_UP ){
        view->hover_hit_button = action_hit;
        so_mouse_release( view, action_hit );
        return Steinberg_kResultTrue;
    }

    if( event->type == SO_S1_MOUSE_ENTER || event->type == SO_S1_MOUSE_MOVE ){
        if( view->hover_hit_button != raw_hit ){
            view->hover_hit_button = raw_hit;
            so_view_invalidate( view );
        }
        return Steinberg_kResultTrue;
    }

    /* Unknown event: update hover only; do not click. */
    if( view->hover_hit_button != raw_hit ){
        view->hover_hit_button = raw_hit;
        so_view_invalidate( view );
    }
    return Steinberg_kResultTrue;
}


struct Steinberg_IPlugView *so_view_create( void ){
    so_view_t *view = calloc( 1, sizeof( *view ) );
    if( !view ) return NULL;
    view->view.lpVtbl = &so_view_vtbl;
    view->coordinate.lpVtbl = &so_coordinate_vtbl;
    view->render.lpVtbl = &so_render_vtbl;
    view->mouse.lpVtbl = &so_mouse_vtbl;
    view->refs = 1;
    view->width = SO_UI_WINDOW_WIDTH;
    view->height = SO_UI_WINDOW_HEIGHT;
    return &view->view;
}
