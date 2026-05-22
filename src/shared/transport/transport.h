#ifndef SO_TRANSPORT_H
#define SO_TRANSPORT_H

#include <stddef.h>
#include "../base/typedefs.h"

#define SO_CHANNELS 2
#define SO_AUDIO_SLOTS 3
#define SO_TRANSPORT_MAGIC 0x42505247u
#define SO_TRANSPORT_VERSION 5u
#define SO_STATE_BYTES_MAX ( 4u * 1024u * 1024u )
#define SO_LOAD_RELAXED( p ) __atomic_load_n( ( p ), __ATOMIC_RELAXED )
#define SO_LOAD_ACQUIRE( p ) __atomic_load_n( ( p ), __ATOMIC_ACQUIRE )
#define SO_STORE_RELAXED( p, v ) __atomic_store_n( ( p ), ( v ), __ATOMIC_RELAXED )
#define SO_STORE_RELEASE( p, v ) __atomic_store_n( ( p ), ( v ), __ATOMIC_RELEASE )
#define SO_FETCH_ADD_RELAXED( p, v ) __atomic_fetch_add( ( p ), ( v ), __ATOMIC_RELAXED )
#ifndef SO_CACHELINE
#define SO_CACHELINE 64u
#endif
#if defined(__GNUC__) || defined(__clang__)
#define SO_CACHE_ALIGN __attribute__((aligned(SO_CACHELINE)))
#else
#define SO_CACHE_ALIGN
#endif

typedef enum{
	SO_CMD_NONE,
	SO_CMD_PROCESS,
	SO_CMD_SHUTDOWN
} so_cmd_t;

typedef enum{
	SO_UI_CMD_NONE,
	SO_UI_CMD_TOGGLE_EDITOR
} so_ui_cmd_t;

typedef enum{
	SO_STATE_CMD_NONE,
	SO_STATE_CMD_GET,
	SO_STATE_CMD_SET
} so_state_cmd_t;

typedef enum{
	SO_WORKER_BOOTING,
	SO_WORKER_READY,
	SO_WORKER_BUSY,
	SO_WORKER_STOPPED,
	SO_WORKER_ERROR
} so_worker_state_t;

typedef struct{
	i32 channels;
	i32 frames;
	i32 slot;
} so_bridge_request_t;

typedef struct{
	i32 channels;
	i32 frames;
	i32 slot;
} so_bridge_response_t;

typedef struct{
	i32 max_frames;
	i32 sample_size;
	u32 bridge_latency_samples;
	u32 plugin_latency_samples;
	double sample_rate;
} so_setup_t;

typedef struct{
	u32 command;
	u32 worker_state;
	u32 request_id;
	u32 response_id;
	u32 error;
	u32 ui_command;
	u32 ui_request_id;
	u32 ui_response_id;
	u32 _pad[8];
} SO_CACHE_ALIGN so_transport_control_t;

typedef struct{
	u32 command;
	u32 request_id;
	u32 response_id;
	u32 result;
	u32 path_bytes;
	u32 component_bytes;
	u32 controller_bytes;
	u32 _pad[9];
} SO_CACHE_ALIGN so_transport_state_t;

typedef struct{
	so_bridge_request_t req;
	so_bridge_response_t res;
	u32 _pad[10];
} SO_CACHE_ALIGN so_transport_block_t;

typedef struct{
	u32 magic;
	u32 version;
	so_setup_t setup;
	so_transport_control_t control;
	so_transport_state_t state;
	so_transport_block_t block;
	f32 samples[];
} so_transport_t;

f32 *so_transport_slot_in( so_transport_t *t, i32 slot, i32 c );
f32 *so_transport_slot_out( so_transport_t *t, i32 slot, i32 c );
f32 *so_transport_in( so_transport_t *t, i32 c );
f32 *so_transport_out( so_transport_t *t, i32 c );
size_t so_transport_audio_bytes( i32 max_frames );
u8 *so_transport_state_data( so_transport_t *t );

#endif