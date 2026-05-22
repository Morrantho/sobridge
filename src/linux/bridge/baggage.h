#ifndef SO_BAGGAGE_H
#define SO_BAGGAGE_H

#include <stdlib.h>
#include <string.h>
#include "bridge.h"
#include "ui.h"

#define SO_EXPORT __attribute__( ( visibility("default"), externally_visible ) )
#define SO_UNUSED( x ) ( ( void )( x ) )
#define SO_AUDIO_OFFSET sizeof( void* )

struct so_cpuvt_t{
	Steinberg_Vst_IComponentVtbl cmp;
	Steinberg_Vst_IAudioProcessorVtbl audio;
};

typedef struct{
	const Steinberg_Vst_IComponentVtbl *cmp_vtbl;
	const Steinberg_Vst_IAudioProcessorVtbl *audio_vtbl;
	i32 refs;
} so_cpu_t;

typedef struct{
	const Steinberg_Vst_IEditControllerVtbl *ctl_vtbl;
	i32 refs;
} so_ctl_t;

struct so_factoryvt_t{
	Steinberg_IPluginFactory2Vtbl factory;
};

typedef struct{
	const Steinberg_IPluginFactory2Vtbl *factory_vtbl;
	struct Steinberg_PClassInfo2 classes[2];
	struct Steinberg_PFactoryInfo info;
} so_factory_t;

extern const Steinberg_TUID so_ctl_uid;
extern const struct so_cpuvt_t so_cpu_vtbl;
extern const Steinberg_Vst_IEditControllerVtbl so_ctl_vtbl;
extern const struct so_factoryvt_t so_factory_vtbl;

int so_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b );
i32 SO_CALL so_init( void *self, struct Steinberg_FUnknown *ctx );
i32 SO_CALL so_term( void *self );
i32 SO_CALL so_state_ok( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_cpu_get_state( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_cpu_set_state( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_ctl_get_state( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_ctl_set_state( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_ctl_set_component_state( void *self, struct Steinberg_IBStream *state );
i32 SO_CALL so_bool_ok( void *self, u8 state );
u32 SO_CALL so_zero_u32( void *self );
void *so_audio_to_cpu( void *audio );
void *so_cpu_to_audio( void *cpu );
u32 SO_CALL so_cpu_add_ref( void *self );
u32 SO_CALL so_audio_add_ref( void *self );
u32 SO_CALL so_cpu_release( void *self );
u32 SO_CALL so_audio_release( void *self );
i32 SO_CALL so_cpu_qi( void *self, const Steinberg_TUID iid, void **obj );
i32 SO_CALL so_audio_qi( void *self, const Steinberg_TUID iid, void **obj );
i32 SO_CALL so_cmp_get_ctl_id( void *self, Steinberg_TUID id );
i32 SO_CALL so_cmp_set_io_mode( void *self, Steinberg_Vst_IoMode mode );
i32 SO_CALL so_cmp_bus_count( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir );
i32 SO_CALL so_cmp_bus_info( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, i32 index, struct Steinberg_Vst_BusInfo *bus );
i32 SO_CALL so_cmp_routing( void *self, struct Steinberg_Vst_RoutingInfo *in, struct Steinberg_Vst_RoutingInfo *out );
i32 SO_CALL so_cmp_activate_bus( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, i32 index, u8 state );
i32 SO_CALL so_audio_set_buses( void *self, Steinberg_Vst_SpeakerArrangement *ins, i32 nins, Steinberg_Vst_SpeakerArrangement *outs, i32 nouts );
i32 SO_CALL so_audio_get_bus( void *self, Steinberg_Vst_BusDirection dir, i32 index, Steinberg_Vst_SpeakerArrangement *arr );
i32 SO_CALL so_audio_can_sample( void *self, i32 size );
i32 SO_CALL so_audio_setup( void *self, struct Steinberg_Vst_ProcessSetup *setup );
i32 SO_CALL so_audio_process( void *self, struct Steinberg_Vst_ProcessData *data );
u32 SO_CALL so_ctl_add_ref( void *self );
u32 SO_CALL so_ctl_release( void *self );
i32 SO_CALL so_ctl_qi( void *self, const Steinberg_TUID iid, void **obj );
i32 SO_CALL so_ctl_param_count( void *self );
i32 SO_CALL so_ctl_param_info( void *self, i32 index, struct Steinberg_Vst_ParameterInfo *info );
i32 SO_CALL so_ctl_param_to_string( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value, Steinberg_Vst_String128 text );
i32 SO_CALL so_ctl_string_to_param( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_TChar *text, Steinberg_Vst_ParamValue *value );
Steinberg_Vst_ParamValue SO_CALL so_ctl_value( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value );
Steinberg_Vst_ParamValue SO_CALL so_ctl_get_norm( void *self, Steinberg_Vst_ParamID id );
i32 SO_CALL so_ctl_set_norm( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value );
i32 SO_CALL so_ctl_set_handler( void *self, struct Steinberg_Vst_IComponentHandler *handler );
struct Steinberg_IPlugView *SO_CALL so_ctl_view( void *self, Steinberg_FIDString name );
u32 SO_CALL so_factory_ref( void *self );
i32 SO_CALL so_factory_qi( void *self, const Steinberg_TUID iid, void **obj );
i32 SO_CALL so_factory_info( void *self, struct Steinberg_PFactoryInfo *info );
i32 SO_CALL so_factory_count( void *self );
i32 SO_CALL so_factory_class( void *self, i32 index, struct Steinberg_PClassInfo *info );
i32 SO_CALL so_factory_make( void *self, Steinberg_FIDString cid, Steinberg_FIDString iid, void **obj );
i32 SO_CALL so_factory_class2( void *self, i32 index, struct Steinberg_PClassInfo2 *info );
SO_EXPORT Steinberg_IPluginFactory *SO_CALL GetPluginFactory( void );
SO_EXPORT u8 ModuleEntry( void *handle );
SO_EXPORT u8 ModuleExit( void );

#endif