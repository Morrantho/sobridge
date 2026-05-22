#include "baggage.h"

const Steinberg_TUID so_ctl_uid = SMTG_INLINE_UID( 0x9B72C5A4, 0x2E184D6F, 0xB1A8F033, 0x6DCE9241 );
/* I hate vtables. */
const struct so_cpuvt_t so_cpu_vtbl = {
	.cmp = {
		so_cpu_qi,
		so_cpu_add_ref,
		so_cpu_release,
		so_init,
		so_term,
		so_cmp_get_ctl_id,
		so_cmp_set_io_mode,
		so_cmp_bus_count,
		so_cmp_bus_info,
		so_cmp_routing,
		so_cmp_activate_bus,
		so_bool_ok,
		so_cpu_set_state,
		so_cpu_get_state
	},
	.audio = {
		so_audio_qi,
		so_audio_add_ref,
		so_audio_release,
		so_audio_set_buses,
		so_audio_get_bus,
		so_audio_can_sample,
		so_audio_latency,
		so_audio_setup,
		so_bool_ok,
		so_audio_process,
		so_zero_u32
	}
};

const Steinberg_Vst_IEditControllerVtbl so_ctl_vtbl = {
	so_ctl_qi,
	so_ctl_add_ref,
	so_ctl_release,
	so_init,
	so_term,
	so_ctl_set_component_state,
	so_ctl_set_state,
	so_ctl_get_state,
	so_ctl_param_count,
	so_ctl_param_info,
	so_ctl_param_to_string,
	so_ctl_string_to_param,
	so_ctl_value,
	so_ctl_value,
	so_ctl_get_norm,
	so_ctl_set_norm,
	so_ctl_set_handler,
	so_ctl_view
};

const struct so_factoryvt_t so_factory_vtbl = {
	.factory = {
		so_factory_qi,
		so_factory_ref,
		so_factory_ref,
		so_factory_info,
		so_factory_count,
		so_factory_class,
		so_factory_make,
		so_factory_class2
	}
};

int so_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b ){ return memcmp( a, b, sizeof( Steinberg_TUID ) ) == 0; }
i32 SO_CALL so_init( void *self, struct Steinberg_FUnknown *ctx ){ SO_UNUSED( self ); SO_UNUSED( ctx ); return Steinberg_kResultTrue; }
i32 SO_CALL so_term( void *self ){ SO_UNUSED( self ); return Steinberg_kResultTrue; }
i32 SO_CALL so_state_ok( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); SO_UNUSED( state ); return Steinberg_kResultTrue; }
i32 SO_CALL so_cpu_get_state( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); return so_bridge_get_state_stream( state ); }
i32 SO_CALL so_cpu_set_state( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); return so_bridge_set_state_stream( state ); }
i32 SO_CALL so_ctl_get_state( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); return so_bridge_get_state_stream( state ); }
i32 SO_CALL so_ctl_set_state( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); return so_bridge_set_state_stream( state ); }
i32 SO_CALL so_ctl_set_component_state( void *self, struct Steinberg_IBStream *state ){ SO_UNUSED( self ); SO_UNUSED( state ); return Steinberg_kResultTrue; }
i32 SO_CALL so_bool_ok( void *self, u8 state ){ SO_UNUSED( self ); SO_UNUSED( state ); return Steinberg_kResultTrue; }
u32 SO_CALL so_zero_u32( void *self ){ SO_UNUSED( self ); return 0; }
void *so_audio_to_cpu( void *audio ){ return (void *)( (char *)audio - SO_AUDIO_OFFSET ); }
void *so_cpu_to_audio( void *cpu ){ return (void *)( (char *)cpu + SO_AUDIO_OFFSET ); }
u32 SO_CALL so_cpu_add_ref( void *self ){ so_cpu_t *cpu = self; return (u32)++cpu->refs; }
u32 SO_CALL so_audio_add_ref( void *self ){ return so_cpu_add_ref( so_audio_to_cpu( self ) ); }
u32 SO_CALL so_cpu_release( void *self ){ so_cpu_t *cpu = self; if( cpu->refs <= 1 ){ free( cpu ); return 0; } return (u32)--cpu->refs; }
u32 SO_CALL so_audio_release( void *self ){ return so_cpu_release( so_audio_to_cpu( self ) ); }
i32 SO_CALL so_audio_qi( void *self, const Steinberg_TUID iid, void **obj ){ return so_cpu_qi( so_audio_to_cpu( self ), iid, obj ); }
i32 SO_CALL so_cmp_get_ctl_id( void *self, Steinberg_TUID id ){ SO_UNUSED( self ); memcpy( id, so_ctl_uid, sizeof( Steinberg_TUID ) ); return Steinberg_kResultTrue; }
i32 SO_CALL so_cmp_set_io_mode( void *self, Steinberg_Vst_IoMode mode ){ SO_UNUSED( self ); SO_UNUSED( mode ); return Steinberg_kResultOk; }
i32 SO_CALL so_cmp_bus_count( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir ){ SO_UNUSED( self ); SO_UNUSED( dir ); return type == Steinberg_Vst_MediaTypes_kAudio ? 1 : 0; }
i32 SO_CALL so_cmp_routing( void *self, struct Steinberg_Vst_RoutingInfo *in, struct Steinberg_Vst_RoutingInfo *out ){ SO_UNUSED( self ); SO_UNUSED( in ); SO_UNUSED( out ); return Steinberg_kNotImplemented; }
i32 SO_CALL so_cmp_activate_bus( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, i32 index, u8 state ){ SO_UNUSED( self ); SO_UNUSED( dir ); SO_UNUSED( state ); return type == Steinberg_Vst_MediaTypes_kAudio && index == 0 ? Steinberg_kResultTrue : Steinberg_kResultFalse; }
i32 SO_CALL so_audio_get_bus( void *self, Steinberg_Vst_BusDirection dir, i32 index, Steinberg_Vst_SpeakerArrangement *arr ){ SO_UNUSED( self ); SO_UNUSED( dir ); if( !arr || index != 0 ) return Steinberg_kInvalidArgument; *arr = Steinberg_Vst_SpeakerArr_kStereo; return Steinberg_kResultTrue; }
i32 SO_CALL so_audio_can_sample( void *self, i32 size ){ SO_UNUSED( self ); return size == Steinberg_Vst_SymbolicSampleSizes_kSample32 ? Steinberg_kResultTrue : Steinberg_kResultFalse; }
i32 SO_CALL so_audio_setup( void *self, struct Steinberg_Vst_ProcessSetup *setup ){ SO_UNUSED( self ); return so_setup( setup ); }
i32 SO_CALL so_audio_process( void *self, struct Steinberg_Vst_ProcessData *data ){ return so_process( self, data ); }
u32 SO_CALL so_ctl_add_ref( void *self ){ so_ctl_t *ctl = self; return (u32)++ctl->refs; }
u32 SO_CALL so_ctl_release( void *self ){ so_ctl_t *ctl = self; if( ctl->refs <= 1 ){ free( ctl ); return 0; } return (u32)--ctl->refs; }
i32 SO_CALL so_ctl_param_count( void *self ){ SO_UNUSED( self ); return 0; }
i32 SO_CALL so_ctl_param_info( void *self, i32 index, struct Steinberg_Vst_ParameterInfo *info ){ SO_UNUSED( self ); SO_UNUSED( index ); SO_UNUSED( info ); return Steinberg_kResultFalse; }
i32 SO_CALL so_ctl_param_to_string( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value, Steinberg_Vst_String128 text ){ SO_UNUSED( self ); SO_UNUSED( id ); SO_UNUSED( value ); SO_UNUSED( text ); return Steinberg_kResultFalse; }
i32 SO_CALL so_ctl_string_to_param( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_TChar *text, Steinberg_Vst_ParamValue *value ){ SO_UNUSED( self ); SO_UNUSED( id ); SO_UNUSED( text ); SO_UNUSED( value ); return Steinberg_kResultFalse; }
Steinberg_Vst_ParamValue SO_CALL so_ctl_value( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value ){ SO_UNUSED( self ); SO_UNUSED( id ); return value; }
Steinberg_Vst_ParamValue SO_CALL so_ctl_get_norm( void *self, Steinberg_Vst_ParamID id ){ SO_UNUSED( self ); SO_UNUSED( id ); return 0; }
i32 SO_CALL so_ctl_set_norm( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value ){ SO_UNUSED( self ); SO_UNUSED( id ); SO_UNUSED( value ); return Steinberg_kResultFalse; }
i32 SO_CALL so_ctl_set_handler( void *self, struct Steinberg_Vst_IComponentHandler *handler ){ SO_UNUSED( self ); SO_UNUSED( handler ); return Steinberg_kResultTrue; }
struct Steinberg_IPlugView *SO_CALL so_ctl_view( void *self, Steinberg_FIDString name ){ SO_UNUSED( self ); if( !name || strcmp( name, Steinberg_Vst_ViewType_kEditor ) != 0 ) return NULL; return so_view_create(); }
u32 SO_CALL so_factory_ref( void *self ){ SO_UNUSED( self ); return 100; }
i32 SO_CALL so_factory_info( void *self, struct Steinberg_PFactoryInfo *info ){ if( !info ) return Steinberg_kInvalidArgument; so_factory_t *factory = self; memcpy( info, &factory->info, sizeof( *info ) ); return Steinberg_kResultTrue; }
i32 SO_CALL so_factory_count( void *self ){ SO_UNUSED( self ); return 2; }
i32 SO_CALL so_factory_class( void *self, i32 index, struct Steinberg_PClassInfo *info ){ SO_UNUSED( self ); SO_UNUSED( index ); SO_UNUSED( info ); return Steinberg_kNotImplemented; }
i32 SO_CALL so_factory_class2( void *self, i32 index, struct Steinberg_PClassInfo2 *info ){ if( !info || index < 0 || index > 1 ) return Steinberg_kInvalidArgument; so_factory_t *factory = self; memcpy( info, &factory->classes[index], sizeof( *info ) ); return Steinberg_kResultTrue; }
SO_EXPORT u8 ModuleEntry( void *handle ){ SO_UNUSED( handle ); return 1; }
SO_EXPORT u8 ModuleExit( void ){ so_shutdown( ); return 1; }

i32 SO_CALL so_cpu_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_iid_eq( iid, Steinberg_FUnknown_iid ) || so_iid_eq( iid, Steinberg_IPluginBase_iid ) || so_iid_eq( iid, Steinberg_Vst_IComponent_iid ) ){ so_cpu_add_ref( self ); *obj = self; return Steinberg_kResultTrue; }
	if( so_iid_eq( iid, Steinberg_Vst_IAudioProcessor_iid ) ){ so_cpu_add_ref( self ); *obj = so_cpu_to_audio( self ); return Steinberg_kResultTrue; }
	return Steinberg_kNoInterface;
}

i32 SO_CALL so_cmp_bus_info( void *self, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, i32 index, struct Steinberg_Vst_BusInfo *bus ){
	SO_UNUSED( self );
	if( !bus ) return Steinberg_kInvalidArgument;
	if( type != Steinberg_Vst_MediaTypes_kAudio || index != 0 ) return Steinberg_kResultFalse;
	memset( bus, 0, sizeof( *bus ) );
	bus->mediaType = type;
	bus->direction = dir;
	bus->channelCount = 2;
	bus->busType = Steinberg_Vst_BusTypes_kMain;
	bus->flags = Steinberg_Vst_BusInfo_BusFlags_kDefaultActive;
	static const Steinberg_char16 name[] = { 'A', 'u', 'd', 'i', 'o', 0 };
	memcpy( bus->name, name, sizeof( name ) );
	return Steinberg_kResultTrue;
}

i32 SO_CALL so_audio_set_buses( void *self, Steinberg_Vst_SpeakerArrangement *ins, i32 nins, Steinberg_Vst_SpeakerArrangement *outs, i32 nouts ){
	SO_UNUSED( self );
	if( !ins || !outs ) return Steinberg_kResultFalse;
	if( nins != 1 || nouts != 1 ) return Steinberg_kResultFalse;
	if( ins[0] != Steinberg_Vst_SpeakerArr_kStereo || outs[0] != Steinberg_Vst_SpeakerArr_kStereo ) return Steinberg_kResultFalse;
	return Steinberg_kResultTrue;
}

i32 SO_CALL so_ctl_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_iid_eq( iid, Steinberg_FUnknown_iid ) || so_iid_eq( iid, Steinberg_IPluginBase_iid ) || so_iid_eq( iid, Steinberg_Vst_IEditController_iid ) ){ so_ctl_add_ref( self ); *obj = self; return Steinberg_kResultTrue; }
	return Steinberg_kNoInterface;
}

i32 SO_CALL so_factory_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_iid_eq( iid, Steinberg_FUnknown_iid ) || so_iid_eq( iid, Steinberg_IPluginFactory_iid ) || so_iid_eq( iid, Steinberg_IPluginFactory2_iid ) ){ so_factory_ref( self ); *obj = self; return Steinberg_kResultTrue; }
	return Steinberg_kNoInterface;
}

i32 SO_CALL so_factory_make( void *self, Steinberg_FIDString cid, Steinberg_FIDString iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	so_factory_t *factory = self;
	if( so_iid_eq( cid, factory->classes[0].cid ) ){
		so_cpu_t *cpu = calloc( 1, sizeof( *cpu ) );
		if( !cpu ) return Steinberg_kResultFalse;
		cpu->cmp_vtbl = &so_cpu_vtbl.cmp;
		cpu->audio_vtbl = &so_cpu_vtbl.audio;
		return cpu->cmp_vtbl->queryInterface( cpu, iid, obj );
	}
	if( so_iid_eq( cid, factory->classes[1].cid ) ){
		so_ctl_t *ctl = calloc( 1, sizeof( *ctl ) );
		if( !ctl ) return Steinberg_kResultFalse;
		ctl->ctl_vtbl = &so_ctl_vtbl;
		return ctl->ctl_vtbl->queryInterface( ctl, iid, obj );
	}
	return Steinberg_kResultFalse;
}

SO_EXPORT Steinberg_IPluginFactory *SO_CALL GetPluginFactory( void ){
	static so_factory_t factory;
	static int once = 1;
	if( once ){
		once = 0;
		memset( &factory, 0, sizeof( factory ) );
		factory.factory_vtbl = &so_factory_vtbl.factory;

		strcpy( factory.info.vendor, SO_VENDOR );
		strcpy( factory.info.email, SO_EMAIL );
		strcpy( factory.info.url, SO_URL );
		factory.info.flags = 16;

		memcpy( factory.classes[0].cid, so_cpu_uid, sizeof( Steinberg_TUID ) );
		factory.classes[0].cardinality = Steinberg_PClassInfo_ClassCardinality_kManyInstances;
		strcpy( factory.classes[0].category, "Audio Module Class" );
		strcpy( factory.classes[0].name, SO_PLUGIN_NAME );
		factory.classes[0].classFlags = Steinberg_Vst_ComponentFlags_kDistributable;
		strcpy( factory.classes[0].subCategories, "Fx" );
		strcpy( factory.classes[0].vendor, SO_VENDOR );
		strcpy( factory.classes[0].version, SO_VERSION );
		strcpy( factory.classes[0].sdkVersion, SO_SDK_VERSION );

		memcpy( factory.classes[1].cid, so_ctl_uid, sizeof( Steinberg_TUID ) );
		factory.classes[1].cardinality = Steinberg_PClassInfo_ClassCardinality_kManyInstances;
		strcpy( factory.classes[1].category, "Component Controller Class" );
		strcpy( factory.classes[1].name, SO_PLUGIN_NAME );
		factory.classes[1].classFlags = Steinberg_Vst_ComponentFlags_kDistributable;
		strcpy( factory.classes[1].subCategories, "Fx" );
		strcpy( factory.classes[1].vendor, SO_VENDOR );
		strcpy( factory.classes[1].version, SO_VERSION );
		strcpy( factory.classes[1].sdkVersion, SO_SDK_VERSION );
	}
	return (Steinberg_IPluginFactory *)&factory;
}