#include "bridge.h"

so_transport_t *so_transport;
size_t so_transport_bytes;
pid_t so_worker_pid = -1;
char so_transport_path[PATH_MAX];
char so_transport_wine_path[PATH_MAX];
char so_worker_path[PATH_MAX];
int so_transport_fd = -1;
static char so_vst3_path[PATH_MAX];
const u8 so_so_anchor;
static u32 so_submit_slot;
static u32 so_last_response_id;
u32 so_bridge_latency_samples;

#define SO_BRIDGE_STATE_MAGIC 0x53544253u
#define SO_BRIDGE_STATE_VERSION 1u
static u8 *so_pending_state_blob;
static u32 so_pending_component_bytes;
static u32 so_pending_controller_bytes;
static int so_bridge_publish_state_blob( const u8 *blob, u32 component_bytes, u32 controller_bytes );

void so_unix_to_wine_path( char *dst, size_t cap, const char *src ){
	if( !dst || !src || cap < 4 ) return;
	size_t n = 0;
	dst[n++] = 'Z';
	dst[n++] = ':';
	for( size_t i = 0; src[i] && n + 1 < cap; i++ ) dst[n++] = src[i] == '/' ? '\\' : src[i];
	dst[n] = 0;
}

static int so_transport_open_memfd( size_t bytes ){
#ifdef SYS_memfd_create
	int fd = (int)syscall( SYS_memfd_create, "sobridge-transport", 0 );
	if( fd < 0 ) return -1;
	if( ftruncate( fd, (off_t)bytes ) < 0 ){ close( fd ); return -1; }

	/* Keep the fd inheritable. flatpak-spawn forwards it to the host-side Wine
	   process, and the worker reopens it as Z:\proc\self\fd\<fd>. */
	int flags = fcntl( fd, F_GETFD );
	if( flags >= 0 ) (void)fcntl( fd, F_SETFD, flags & ~FD_CLOEXEC );

	int n = snprintf( so_transport_path, sizeof( so_transport_path ), "/proc/self/fd/%d", fd );
	if( n < 0 || (size_t)n >= sizeof( so_transport_path ) ){ close( fd ); return -1; }
	so_unix_to_wine_path( so_transport_wine_path, sizeof( so_transport_wine_path ), so_transport_path );
	so_transport_fd = fd;
	return fd;
#else
	(void)bytes;
	return -1;
#endif
}

const char *so_get_vst3_path( void ){
	return so_vst3_path;
}

void so_set_vst3_path( const char *path ){
	if( !path ) path = "";
	snprintf( so_vst3_path, sizeof( so_vst3_path ), "%s", path );
}

void so_worker_restart( void ){
	so_worker_stop();
	if( so_transport ){
		SO_STORE_RELAXED( &so_transport->control.command, SO_CMD_NONE );
		SO_STORE_RELAXED( &so_transport->control.worker_state, SO_WORKER_BOOTING );
		SO_STORE_RELAXED( &so_transport->control.request_id, 0 );
		SO_STORE_RELAXED( &so_transport->control.response_id, 0 );
		SO_STORE_RELAXED( &so_transport->control.error, 0 );
		SO_STORE_RELAXED( &so_transport->control.ui_command, SO_UI_CMD_NONE );
		SO_STORE_RELAXED( &so_transport->control.ui_request_id, 0 );
		SO_STORE_RELAXED( &so_transport->control.ui_response_id, 0 );
		SO_STORE_RELAXED( &so_transport->state.command, SO_STATE_CMD_NONE );
		SO_STORE_RELAXED( &so_transport->state.request_id, 0 );
		SO_STORE_RELAXED( &so_transport->state.response_id, 0 );
		SO_STORE_RELAXED( &so_transport->state.result, 0 );
		so_submit_slot = 0;
		so_last_response_id = 0;
		if( so_pending_state_blob && ( so_pending_component_bytes || so_pending_controller_bytes ) ) so_bridge_publish_state_blob( so_pending_state_blob, so_pending_component_bytes, so_pending_controller_bytes );
	}
	so_worker_start();
}

void so_worker_toggle_editor( void ){
	if( !so_transport || so_worker_pid <= 0 ) return;
	SO_STORE_RELAXED( &so_transport->control.ui_command, SO_UI_CMD_TOGGLE_EDITOR );
	u32 req = SO_LOAD_RELAXED( &so_transport->control.ui_request_id ) + 1;
	SO_STORE_RELEASE( &so_transport->control.ui_request_id, req );
}

int so_worker_resolve_path( void ){
	Dl_info info;
	if( !dladdr( &so_so_anchor, &info ) || !info.dli_fname ) return 0;

	int len = snprintf( so_worker_path, sizeof( so_worker_path ), "%s", info.dli_fname );
	if( len < 0 || (size_t)len >= sizeof( so_worker_path ) ) return 0;

	char *slash = strrchr( so_worker_path, '/' );
	if( !slash ) return 0;
	*slash = 0;

	slash = strrchr( so_worker_path, '/' );
	if( !slash ) return 0;
	*slash = 0;

	const char *leaf = "/Resources/soworker.exe";
	size_t base_len = strlen( so_worker_path );
	size_t leaf_len = strlen( leaf );
	if( base_len + leaf_len >= sizeof( so_worker_path ) ) return 0;

	memcpy( so_worker_path + base_len, leaf, leaf_len + 1 );
	return 1;
}

static void so_audio_copy_through( so_audio_t *audio ){
	if( !audio ) return;
	for( i32 c = 0; c < audio->channels; c++ ){
		if( !audio->in[c] || !audio->out[c] || audio->in[c] == audio->out[c] ) continue;
		memcpy( audio->out[c], audio->in[c], (size_t)audio->frames * sizeof( float ) );
	}
}

void so_worker_start( void ){
	if( so_worker_pid > 0 ) return;
	if( !so_worker_resolve_path() ) return;

	const char *vst3_path = so_get_vst3_path();
	if( !vst3_path || !vst3_path[0] ) return;

	char env_vst3_path[PATH_MAX + 32];
	int env_len = snprintf( env_vst3_path, sizeof( env_vst3_path ), "--env=SO_VST3_PATH=%s", vst3_path );
	if( env_len < 0 || (size_t)env_len >= sizeof( env_vst3_path ) ) return;

	char forward_fd_arg[64];
	char *argv[24];
	i32 argc = 0;
	argv[argc++] = "flatpak-spawn";
	argv[argc++] = "--host";
	if( so_transport_fd < 0 ) return;
	int forward_len = snprintf( forward_fd_arg, sizeof( forward_fd_arg ), "--forward-fd=%d", so_transport_fd );
	if( forward_len < 0 || (size_t)forward_len >= sizeof( forward_fd_arg ) ) return;
	argv[argc++] = forward_fd_arg;
	argv[argc++] = env_vst3_path;
	argv[argc++] = "wine";
	argv[argc++] = so_worker_path;
	argv[argc++] = so_transport_wine_path;
	argv[argc++] = NULL;

	pid_t pid = fork();
	if( pid < 0 ) return;

	if( pid == 0 ){
		execvp( "flatpak-spawn", argv );
		_exit( 127 );
	}

	so_worker_pid = pid;
}

void so_worker_stop( void ){
	if( so_worker_pid <= 0 ) return;

	if( so_transport ){
		SO_STORE_RELAXED( &so_transport->control.command, SO_CMD_SHUTDOWN );
		u32 req = SO_LOAD_RELAXED( &so_transport->control.request_id ) + 1;
		SO_STORE_RELEASE( &so_transport->control.request_id, req );

		for( i32 i = 0; i < 50; i++ ){
			if( waitpid( so_worker_pid, NULL, WNOHANG ) == so_worker_pid ){
				so_worker_pid = -1;
				return;
			}
			struct timespec ts = { .tv_sec = 0, .tv_nsec = 1000000L };
			nanosleep( &ts, NULL );
		}
	}

	kill( so_worker_pid, SIGTERM );
	waitpid( so_worker_pid, NULL, 0 );
	so_worker_pid = -1;
}

void so_shutdown( void ){
	so_worker_stop();
	if( so_transport ){
		munlock( so_transport, so_transport_audio_bytes( so_transport->setup.max_frames ) );
		munmap( so_transport, so_transport_bytes );
	}
	if( so_transport_fd >= 0 ){
		close( so_transport_fd );
		so_transport_fd = -1;
	}
	so_transport = NULL;
	so_transport_bytes = 0;
	so_transport_path[0] = 0;
	so_transport_wine_path[0] = 0;
	so_worker_path[0] = 0;
	so_submit_slot = 0;
	so_last_response_id = 0;
	so_bridge_latency_samples = 0;
}

Steinberg_tresult so_setup( struct Steinberg_Vst_ProcessSetup *setup ){
	if( !setup || setup->maxSamplesPerBlock <= 0 ) return Steinberg_kInvalidArgument;
	so_shutdown();

	size_t audio_bytes = so_transport_audio_bytes( setup->maxSamplesPerBlock );
	so_transport_bytes = audio_bytes + SO_STATE_BYTES_MAX;

	int fd = so_transport_open_memfd( so_transport_bytes );
	if( fd < 0 ){ so_shutdown(); return Steinberg_kResultFalse; }

	so_transport = mmap( NULL, so_transport_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0 );
	if( so_transport == MAP_FAILED ){ so_transport = NULL; so_shutdown(); return Steinberg_kResultFalse; }

	memset( so_transport, 0, so_transport_bytes );
#ifdef MADV_DONTDUMP
	madvise( so_transport, so_transport_bytes, MADV_DONTDUMP );
#endif
	(void)mlock( so_transport, audio_bytes );
	so_transport->magic = SO_TRANSPORT_MAGIC;
	so_transport->version = SO_TRANSPORT_VERSION;
	SO_STORE_RELAXED( &so_transport->control.command, SO_CMD_NONE );
	SO_STORE_RELAXED( &so_transport->control.worker_state, SO_WORKER_BOOTING );
	SO_STORE_RELAXED( &so_transport->control.request_id, 0 );
	SO_STORE_RELAXED( &so_transport->control.response_id, 0 );
	SO_STORE_RELAXED( &so_transport->control.error, 0 );
	SO_STORE_RELAXED( &so_transport->control.ui_command, SO_UI_CMD_NONE );
	SO_STORE_RELAXED( &so_transport->control.ui_request_id, 0 );
	SO_STORE_RELAXED( &so_transport->control.ui_response_id, 0 );
	SO_STORE_RELAXED( &so_transport->state.command, SO_STATE_CMD_NONE );
	SO_STORE_RELAXED( &so_transport->state.request_id, 0 );
	SO_STORE_RELAXED( &so_transport->state.response_id, 0 );
	SO_STORE_RELAXED( &so_transport->state.result, 0 );
	so_submit_slot = 0;
	so_last_response_id = 0;

	so_transport->setup.max_frames = setup->maxSamplesPerBlock;
	so_transport->setup.sample_size = setup->symbolicSampleSize;
	so_transport->setup.bridge_latency_samples = (u32)setup->maxSamplesPerBlock;
	so_transport->setup.plugin_latency_samples = 0;
	so_transport->setup.sample_rate = setup->sampleRate;
	so_bridge_latency_samples = (u32)setup->maxSamplesPerBlock;

	if( so_pending_state_blob && ( so_pending_component_bytes || so_pending_controller_bytes ) ) so_bridge_publish_state_blob( so_pending_state_blob, so_pending_component_bytes, so_pending_controller_bytes );
	so_worker_start();
	return Steinberg_kResultTrue;
}

int so_bridge_submit( so_transport_t *t, so_audio_t *audio, i32 avoid_slot ){
	if( !t || !audio ) return 0;
	if( SO_LOAD_ACQUIRE( &t->control.worker_state ) != SO_WORKER_READY ) return 0;

	i32 slot = (i32)( so_submit_slot % SO_AUDIO_SLOTS );
	for( i32 i = 0; i < SO_AUDIO_SLOTS && slot == avoid_slot; i++ ){
		so_submit_slot = ( so_submit_slot + 1u ) % SO_AUDIO_SLOTS;
		slot = (i32)( so_submit_slot % SO_AUDIO_SLOTS );
	}
	so_submit_slot = ( so_submit_slot + 1u ) % SO_AUDIO_SLOTS;

	t->block.req.channels = audio->channels;
	t->block.req.frames = audio->frames;
	t->block.req.slot = slot;

	for( i32 c = 0; c < audio->channels; c++ ){
		if( !audio->in[c] ) continue;
		memcpy( so_transport_slot_in( t, slot, c ), audio->in[c], (size_t)audio->frames * sizeof( float ) );
	}

	SO_STORE_RELAXED( &t->control.command, SO_CMD_PROCESS );
	SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_BUSY );
	u32 req = SO_LOAD_RELAXED( &t->control.request_id ) + 1;
	SO_STORE_RELEASE( &t->control.request_id, req );
	return 1;
}

int so_bridge_take_response( so_transport_t *t, so_audio_t *audio ){
	if( !t || !audio ) return 0;
	u32 res_id = SO_LOAD_ACQUIRE( &t->control.response_id );
	if( res_id == 0 || res_id == so_last_response_id ) return 0;
	so_last_response_id = res_id;

	if( t->block.res.channels <= 0 || t->block.res.frames != audio->frames ) return 0;
	if( t->block.res.slot < 0 || t->block.res.slot >= SO_AUDIO_SLOTS ) return 0;

	i32 channels = t->block.res.channels < audio->channels ? t->block.res.channels : audio->channels;
	for( i32 c = 0; c < channels; c++ ){
		if( !audio->out[c] ) continue;
		memcpy( audio->out[c], so_transport_slot_out( t, t->block.res.slot, c ), (size_t)audio->frames * sizeof( float ) );
	}
	for( i32 c = channels; c < audio->channels; c++ ){
		if( !audio->in[c] || !audio->out[c] || audio->in[c] == audio->out[c] ) continue;
		memcpy( audio->out[c], audio->in[c], (size_t)audio->frames * sizeof( float ) );
	}
	return 1;
}

void so_bridge_process( so_audio_t *audio ){
	if( !audio ) return;
	if( !so_transport || audio->frames > so_transport->setup.max_frames ){
		so_audio_copy_through( audio );
		return;
	}

	if( audio->channels > SO_CHANNELS ) audio->channels = SO_CHANNELS;

	/* Realtime-safe bridge behavior: never wait for Wine in the host audio
	   callback. Submit the current input block only if the worker is idle, then
	   consume the latest finished block if one is ready. Submitting before writing
	   host outputs keeps in-place host buffers safe; the submit slot skips the
	   pending response slot so the worker cannot overwrite what we are about to
	   copy. This adds up to one block of bridge latency, but avoids deadline
	   misses, timeout tearing, and shared-buffer corruption while plugin editors
	   are active. */
	i32 avoid_slot = -1;
	u32 res_id = SO_LOAD_ACQUIRE( &so_transport->control.response_id );
	if( res_id != 0 && res_id != so_last_response_id && so_transport->block.res.slot >= 0 && so_transport->block.res.slot < SO_AUDIO_SLOTS ) avoid_slot = so_transport->block.res.slot;

	if( SO_LOAD_ACQUIRE( &so_transport->control.worker_state ) != SO_WORKER_ERROR ) so_bridge_submit( so_transport, audio, avoid_slot );

	int produced = so_bridge_take_response( so_transport, audio );
	if( !produced ) so_audio_copy_through( audio );
}




static int so_stream_write_exact( struct Steinberg_IBStream *stream, const void *data, u32 bytes ){
	if( !stream || ( bytes && !data ) ) return 0;
	i32 written = 0;
	return stream->lpVtbl->write( stream, (void *)data, (i32)bytes, &written ) == Steinberg_kResultTrue && written == (i32)bytes;
}

static int so_stream_read_exact( struct Steinberg_IBStream *stream, void *data, u32 bytes ){
	if( !stream || ( bytes && !data ) ) return 0;
	i32 got = 0;
	return stream->lpVtbl->read( stream, data, (i32)bytes, &got ) == Steinberg_kResultTrue && got == (i32)bytes;
}

static int so_bridge_wait_state_response( u32 req ){
	if( !so_transport ) return 0;
	for( i32 i = 0; i < 1000; i++ ){
		if( SO_LOAD_ACQUIRE( &so_transport->state.response_id ) == req ) return SO_LOAD_ACQUIRE( &so_transport->state.result ) == 1;
		struct timespec ts = { .tv_sec = 0, .tv_nsec = 1000000L };
		nanosleep( &ts, NULL );
	}
	return 0;
}

static int so_bridge_request_worker_state( void ){
	if( !so_transport || so_worker_pid <= 0 ) return 0;
	if( SO_LOAD_ACQUIRE( &so_transport->control.worker_state ) == SO_WORKER_ERROR ) return 0;
	SO_STORE_RELAXED( &so_transport->state.command, SO_STATE_CMD_GET );
	u32 req = SO_LOAD_RELAXED( &so_transport->state.request_id ) + 1u;
	SO_STORE_RELEASE( &so_transport->state.request_id, req );
	return so_bridge_wait_state_response( req );
}

static int so_bridge_publish_state_blob( const u8 *blob, u32 component_bytes, u32 controller_bytes ){
	u32 bytes = component_bytes + controller_bytes;
	if( !blob || !bytes || component_bytes > SO_STATE_BYTES_MAX || controller_bytes > SO_STATE_BYTES_MAX || bytes > SO_STATE_BYTES_MAX ) return 0;
	if( !so_transport ) return 0;
	u8 *dst = so_transport_state_data( so_transport );
	if( !dst ) return 0;
	memcpy( dst, blob, bytes );
	SO_STORE_RELAXED( &so_transport->state.command, SO_STATE_CMD_SET );
	SO_STORE_RELAXED( &so_transport->state.path_bytes, 0 );
	SO_STORE_RELAXED( &so_transport->state.component_bytes, component_bytes );
	SO_STORE_RELAXED( &so_transport->state.controller_bytes, controller_bytes );
	u32 req = SO_LOAD_RELAXED( &so_transport->state.request_id ) + 1u;
	SO_STORE_RELEASE( &so_transport->state.request_id, req );
	return 1;
}

static void so_bridge_pending_state_replace( const u8 *data, u32 component_bytes, u32 controller_bytes ){
	u32 bytes = component_bytes + controller_bytes;
	free( so_pending_state_blob );
	so_pending_state_blob = NULL;
	so_pending_component_bytes = 0;
	so_pending_controller_bytes = 0;
	if( !data || !bytes ) return;
	u8 *copy = malloc( bytes );
	if( !copy ) return;
	memcpy( copy, data, bytes );
	so_pending_state_blob = copy;
	so_pending_component_bytes = component_bytes;
	so_pending_controller_bytes = controller_bytes;
}

Steinberg_tresult so_bridge_get_state_stream( struct Steinberg_IBStream *state ){
	if( !state ) return Steinberg_kInvalidArgument;
	const char *path = so_get_vst3_path();
	u32 path_bytes = path ? (u32)strlen( path ) : 0u;
	u32 component_bytes = 0;
	u32 controller_bytes = 0;
	u8 *state_data = NULL;

	if( so_bridge_request_worker_state() ){
		state_data = so_transport_state_data( so_transport );
		component_bytes = SO_LOAD_ACQUIRE( &so_transport->state.component_bytes );
		controller_bytes = SO_LOAD_ACQUIRE( &so_transport->state.controller_bytes );
		if( component_bytes > SO_STATE_BYTES_MAX ) component_bytes = 0;
		if( controller_bytes > SO_STATE_BYTES_MAX || component_bytes + controller_bytes > SO_STATE_BYTES_MAX ) controller_bytes = 0;
	}

	u32 header[5] = { SO_BRIDGE_STATE_MAGIC, SO_BRIDGE_STATE_VERSION, path_bytes, component_bytes, controller_bytes };
	if( !so_stream_write_exact( state, header, sizeof( header ) ) ) return Steinberg_kResultFalse;
	if( path_bytes && !so_stream_write_exact( state, path, path_bytes ) ) return Steinberg_kResultFalse;
	if( component_bytes && !so_stream_write_exact( state, state_data, component_bytes ) ) return Steinberg_kResultFalse;
	if( controller_bytes && !so_stream_write_exact( state, state_data + component_bytes, controller_bytes ) ) return Steinberg_kResultFalse;
	return Steinberg_kResultTrue;
}

Steinberg_tresult so_bridge_set_state_stream( struct Steinberg_IBStream *state ){
	if( !state ) return Steinberg_kInvalidArgument;
	u32 header[5] = {0};
	if( !so_stream_read_exact( state, header, sizeof( header ) ) ) return Steinberg_kResultFalse;
	if( header[0] != SO_BRIDGE_STATE_MAGIC || header[1] != SO_BRIDGE_STATE_VERSION ) return Steinberg_kResultFalse;
	u32 path_bytes = header[2];
	u32 component_bytes = header[3];
	u32 controller_bytes = header[4];
	if( path_bytes >= PATH_MAX ) return Steinberg_kResultFalse;
	if( component_bytes > SO_STATE_BYTES_MAX || controller_bytes > SO_STATE_BYTES_MAX || component_bytes + controller_bytes > SO_STATE_BYTES_MAX ) return Steinberg_kResultFalse;

	char path[PATH_MAX];
	memset( path, 0, sizeof( path ) );
	if( path_bytes && !so_stream_read_exact( state, path, path_bytes ) ) return Steinberg_kResultFalse;
	if( path_bytes ) so_set_vst3_path( path );

	u32 blob_bytes = component_bytes + controller_bytes;
	u8 *blob = NULL;
	if( blob_bytes ){
		blob = malloc( blob_bytes );
		if( !blob ) return Steinberg_kResultFalse;
		if( !so_stream_read_exact( state, blob, blob_bytes ) ){ free( blob ); return Steinberg_kResultFalse; }
		so_bridge_pending_state_replace( blob, component_bytes, controller_bytes );
		if( so_transport ) (void)so_bridge_publish_state_blob( blob, component_bytes, controller_bytes );
		free( blob );
	}else{
		so_bridge_pending_state_replace( NULL, 0, 0 );
	}
	return Steinberg_kResultTrue;
}

Steinberg_tresult so_process( void *self, struct Steinberg_Vst_ProcessData *data ){
	(void)self;
	if( !data || data->numSamples <= 0 ) return Steinberg_kResultTrue;
	if( !data->inputs || !data->outputs ) return Steinberg_kResultTrue;
	if( data->numInputs < 1 || data->numOutputs < 1 ) return Steinberg_kResultTrue;

	struct Steinberg_Vst_AudioBusBuffers *in = &data->inputs[0];
	struct Steinberg_Vst_AudioBusBuffers *out = &data->outputs[0];

	if( in->numChannels < 1 || out->numChannels < 1 ) return Steinberg_kResultTrue;

	so_audio_t audio = {
		.in = in->Steinberg_Vst_AudioBusBuffers_channelBuffers32,
		.out = out->Steinberg_Vst_AudioBusBuffers_channelBuffers32,
		.channels = in->numChannels < out->numChannels ? in->numChannels : out->numChannels,
		.frames = data->numSamples
	};

	if( audio.channels > SO_CHANNELS ) audio.channels = SO_CHANNELS;
	so_bridge_process( &audio );
	return Steinberg_kResultTrue;
}

u32 so_plugin_latency_samples( void ){
	if( !so_transport ) return 0;
	return SO_LOAD_ACQUIRE( &so_transport->setup.plugin_latency_samples );
}

u32 so_total_latency_samples( void ){
	u32 plugin_latency = so_plugin_latency_samples();
	return so_bridge_latency_samples + plugin_latency;
}

u32 SO_CALL so_audio_latency( void *self ){
	(void)self;
	return so_total_latency_samples();
}
