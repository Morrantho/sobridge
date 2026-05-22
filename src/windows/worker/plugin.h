#ifndef SO_PLUGIN_H
#define SO_PLUGIN_H

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "../../shared/base/typedefs.h"
#include "../../shared/vst3/vst3.h"
#include "host.h"
#include "stream.h"

#define SO_PLUGIN_PATH_MAX 4096
#define SO_PLUGIN_PROCESS_SCRATCH_MAX 4096

typedef Steinberg_IPluginFactory *(*so_plugin_get_factory_fn_t)( void );

typedef struct so_plugin_t so_plugin_t;

typedef struct{
	Steinberg_Vst_IConnectionPoint iface;
	u32 refs;
	so_plugin_t *plugin;
	Steinberg_Vst_IConnectionPoint *target;
} so_plugin_connection_proxy_t;

struct so_plugin_t{
	HMODULE module;
	Steinberg_IPluginFactory *factory;
	Steinberg_Vst_IComponent *component;
	Steinberg_Vst_IAudioProcessor *processor;
	Steinberg_Vst_IEditController *controller;
	Steinberg_TUID component_cid;
	Steinberg_TUID controller_cid;
	char module_path[SO_PLUGIN_PATH_MAX];
	u32 component_initialized;
	u32 controller_initialized;
	u32 active;
	u32 processing;
	Steinberg_Vst_IConnectionPoint *component_connection;
	Steinberg_Vst_IConnectionPoint *controller_connection;
	so_plugin_connection_proxy_t component_proxy;
	so_plugin_connection_proxy_t controller_proxy;
	u32 connected;
	u32 process_context_requirements;
	u32 force_mono_input;
	i32 bus_input_channels;
	i32 bus_output_channels;
	f64 sample_rate;
	Steinberg_Vst_TSamples project_time_samples;
};

int so_plugin_module_path( char *dst, size_t cap, const char *path );
so_plugin_get_factory_fn_t so_plugin_factory_fn( FARPROC proc );
int so_plugin_class_is_audio_module( const char *category );
int so_plugin_find_component_cid( so_plugin_t *plugin );
int so_plugin_create_component( so_plugin_t *plugin );
int so_plugin_create_processor( so_plugin_t *plugin );
int so_plugin_create_controller( so_plugin_t *plugin );
int so_plugin_open( so_plugin_t *plugin, const char *path );
Steinberg_tresult SO_CALL so_plugin_connection_proxy_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_plugin_connection_proxy_add_ref( void *self );
u32 SO_CALL so_plugin_connection_proxy_release( void *self );
Steinberg_tresult SO_CALL so_plugin_connection_proxy_connect( void *self, Steinberg_Vst_IConnectionPoint *other );
Steinberg_tresult SO_CALL so_plugin_connection_proxy_disconnect( void *self, Steinberg_Vst_IConnectionPoint *other );
Steinberg_tresult SO_CALL so_plugin_connection_proxy_notify( void *self, Steinberg_Vst_IMessage *message );
void so_plugin_connection_proxy_init( so_plugin_connection_proxy_t *proxy, so_plugin_t *plugin, Steinberg_Vst_IConnectionPoint *target );
int so_plugin_connect( so_plugin_t *plugin );
int so_plugin_sync_component_state( so_plugin_t *plugin );
int so_plugin_save_state( so_plugin_t *plugin, u8 *dst, u32 cap, u32 *component_bytes, u32 *controller_bytes );
int so_plugin_load_state( so_plugin_t *plugin, const u8 *data, u32 component_bytes, u32 controller_bytes );
void so_plugin_query_process_context_requirements( so_plugin_t *plugin );
void so_plugin_configure_bus_mode_from_env( so_plugin_t *plugin );
Steinberg_int64 so_plugin_system_time_ns( void );
void so_plugin_process_context_init( so_plugin_t *plugin, struct Steinberg_Vst_ProcessContext *context );
int so_plugin_prepare( so_plugin_t *plugin, so_host_t *host, so_component_handler_t *component_handler, i32 max_frames, i32 sample_size, f64 sample_rate, const u8 *initial_state, u32 initial_component_bytes, u32 initial_controller_bytes, u32 *initial_state_applied );
int so_plugin_process( so_plugin_t *plugin, f32 **inputs, f32 **outputs, i32 channels, i32 frames );
void so_plugin_close( so_plugin_t *plugin );
#endif
