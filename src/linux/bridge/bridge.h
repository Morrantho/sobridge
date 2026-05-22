#ifndef SO_BRIDGE_H
#define SO_BRIDGE_H

#include <stdio.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sched.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../../shared/vst3/vst3.h"
#include "../../shared/transport/transport.h"

#define SO_CALL SMTG_STDMETHODCALLTYPE
#ifndef SO_PLUGIN_NAME
#define SO_PLUGIN_NAME "sobridge"
#endif
#define SO_VENDOR "Tony Morris"
#define SO_EMAIL "morrantho@gmail.com"
#define SO_URL "local.dev"
#define SO_VERSION "0.0.1"
#define SO_SDK_VERSION "3.8"

static const Steinberg_TUID so_cpu_uid = SMTG_INLINE_UID( 0x4C1189E2, 0x7F5D4A31, 0xA6C2D9B8, 0x13E04F77 );

typedef struct{
	float **in;
	float **out;
	i32 channels;
	i32 frames;
} so_audio_t;

extern const u8 so_so_anchor;
extern so_transport_t *so_transport;
extern size_t so_transport_bytes;
extern pid_t so_worker_pid;
extern char so_transport_path[PATH_MAX];
extern char so_transport_wine_path[PATH_MAX];
extern char so_worker_path[PATH_MAX];
extern u32 so_bridge_latency_samples;
extern int so_transport_fd;

int so_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b );
int so_worker_resolve_path( void );
void so_unix_to_wine_path( char *dst, size_t cap, const char *src );

Steinberg_tresult so_setup( struct Steinberg_Vst_ProcessSetup *setup );
void so_shutdown( void );
void so_worker_start( void );
void so_worker_stop( void );
const char *so_get_vst3_path( void );
void so_set_vst3_path( const char *path );
void so_worker_restart( void );
void so_worker_toggle_editor( void );
void so_bridge_process( so_audio_t *audio );
Steinberg_tresult so_process( void *self, struct Steinberg_Vst_ProcessData *data );
u32 so_plugin_latency_samples( void );
u32 so_total_latency_samples( void );
u32 SO_CALL so_audio_latency( void *self );
Steinberg_tresult so_bridge_get_state_stream( struct Steinberg_IBStream *state );
Steinberg_tresult so_bridge_set_state_stream( struct Steinberg_IBStream *state );

#endif