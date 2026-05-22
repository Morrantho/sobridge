#include "plugin.h"

int so_plugin_module_path( char *dst, size_t cap, const char *path ){
	if( !dst || !cap || !path || !path[0] ) return 0;

	DWORD attr = GetFileAttributesA( path );
	if( attr == INVALID_FILE_ATTRIBUTES ) return 0;

	if( !( attr & FILE_ATTRIBUTE_DIRECTORY ) ){
		size_t len = strlen( path );
		if( len >= cap ) return 0;
		memcpy( dst, path, len + 1 );
		return 1;
	}

	size_t end = strlen( path );
	while( end && ( path[end - 1] == '\\' || path[end - 1] == '/' ) ) end--;
	if( !end ) return 0;

	size_t name_start = 0;
	for( size_t i = 0; i < end; i++ ) if( path[i] == '\\' || path[i] == '/' ) name_start = i + 1;
	if( name_start >= end ) return 0;

	size_t path_len = end;
	size_t name_len = end - name_start;
	const char *mid = "\\Contents\\x86_64-win\\";
	size_t mid_len = strlen( mid );

	if( path_len + mid_len + name_len + 1 > cap ) return 0;

	memcpy( dst, path, path_len );
	memcpy( dst + path_len, mid, mid_len );
	memcpy( dst + path_len + mid_len, path + name_start, name_len );
	dst[path_len + mid_len + name_len] = 0;
	return 1;
}

so_plugin_get_factory_fn_t so_plugin_factory_fn( FARPROC proc ){
	union{
		FARPROC proc;
		so_plugin_get_factory_fn_t fn;
	} cast = { .proc = proc };

	return cast.fn;
}

int so_plugin_class_is_audio_module( const char *category ){
	return category && strcmp( category, "Audio Module Class" ) == 0;
}

int so_plugin_find_component_cid( so_plugin_t *plugin ){
	if( !plugin || !plugin->factory ) return 0;

	i32 count = plugin->factory->lpVtbl->countClasses( plugin->factory );

	Steinberg_IPluginFactory2 *factory2 = NULL;
	Steinberg_tresult qi = plugin->factory->lpVtbl->queryInterface(
		plugin->factory,
		Steinberg_IPluginFactory2_iid,
		(void **)&factory2
	);

	int has_factory2 = qi == Steinberg_kResultTrue && factory2;

	for( i32 i = 0; i < count; i++ ){
		if( has_factory2 ){
			struct Steinberg_PClassInfo2 info = {0};

			if( factory2->lpVtbl->getClassInfo2( factory2, i, &info ) != Steinberg_kResultTrue ) continue;
			if( !so_plugin_class_is_audio_module( info.category ) ) continue;

			memcpy( plugin->component_cid, info.cid, sizeof( Steinberg_TUID ) );
			factory2->lpVtbl->release( factory2 );
			return 1;
		}

		struct Steinberg_PClassInfo info = {0};

		if( plugin->factory->lpVtbl->getClassInfo( plugin->factory, i, &info ) != Steinberg_kResultTrue ) continue;
		if( !so_plugin_class_is_audio_module( info.category ) ) continue;

		memcpy( plugin->component_cid, info.cid, sizeof( Steinberg_TUID ) );
		if( factory2 ) factory2->lpVtbl->release( factory2 );
		return 1;
	}

	if( factory2 ) factory2->lpVtbl->release( factory2 );
	return 0;
}

int so_plugin_create_component( so_plugin_t *plugin ){
	if( !plugin || !plugin->factory ) return 0;

	Steinberg_tresult result = plugin->factory->lpVtbl->createInstance(
		plugin->factory,
		plugin->component_cid,
		Steinberg_Vst_IComponent_iid,
		(void **)&plugin->component
	);

	return result == Steinberg_kResultTrue && plugin->component;
}

int so_plugin_create_processor( so_plugin_t *plugin ){
	if( !plugin || !plugin->component ) return 0;

	Steinberg_tresult result = plugin->component->lpVtbl->queryInterface(
		plugin->component,
		Steinberg_Vst_IAudioProcessor_iid,
		(void **)&plugin->processor
	);

	return result == Steinberg_kResultTrue && plugin->processor;
}

int so_plugin_create_controller( so_plugin_t *plugin ){
	if( !plugin || !plugin->component || !plugin->processor || !plugin->factory ) return 0;

	Steinberg_tresult result = plugin->component->lpVtbl->getControllerClassId(
		plugin->component,
		plugin->controller_cid
	);

	if( result == Steinberg_kResultTrue ){
		Steinberg_tresult create = plugin->factory->lpVtbl->createInstance(
			plugin->factory,
			plugin->controller_cid,
			Steinberg_Vst_IEditController_iid,
			(void **)&plugin->controller
		);

		if( create == Steinberg_kResultTrue && plugin->controller ) return 1;
	}

	Steinberg_tresult embedded = plugin->processor->lpVtbl->queryInterface(
		plugin->processor,
		Steinberg_Vst_IEditController_iid,
		(void **)&plugin->controller
	);

	return embedded == Steinberg_kResultTrue && plugin->controller;
}

int so_plugin_open( so_plugin_t *plugin, const char *path ){
	if( !plugin || !path || !path[0] ) return 0;
	memset( plugin, 0, sizeof( *plugin ) );

	if( !so_plugin_module_path( plugin->module_path, sizeof( plugin->module_path ), path ) ) goto fail;

	plugin->module = LoadLibraryA( plugin->module_path );
	if( !plugin->module ) goto fail;

	FARPROC proc = GetProcAddress( plugin->module, "GetPluginFactory" );
	if( !proc ) goto fail;

	so_plugin_get_factory_fn_t get_factory = so_plugin_factory_fn( proc );
	plugin->factory = get_factory();
	if( !plugin->factory ) goto fail;

	if( !so_plugin_find_component_cid( plugin ) ) goto fail;
	if( !so_plugin_create_component( plugin ) ) goto fail;
	if( !so_plugin_create_processor( plugin ) ) goto fail;

	so_plugin_create_controller( plugin );
	return 1;

fail:
	so_plugin_close( plugin );
	return 0;
}


const Steinberg_Vst_IConnectionPointVtbl so_plugin_connection_proxy_vtbl = {
	so_plugin_connection_proxy_qi,
	so_plugin_connection_proxy_add_ref,
	so_plugin_connection_proxy_release,
	so_plugin_connection_proxy_connect,
	so_plugin_connection_proxy_disconnect,
	so_plugin_connection_proxy_notify
};

Steinberg_tresult SO_CALL so_plugin_connection_proxy_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_Vst_IConnectionPoint_iid ) ){
		so_plugin_connection_proxy_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_plugin_connection_proxy_add_ref( void *self ){
	so_plugin_connection_proxy_t *proxy = self;
	return proxy ? ++proxy->refs : 0;
}

u32 SO_CALL so_plugin_connection_proxy_release( void *self ){
	so_plugin_connection_proxy_t *proxy = self;
	if( !proxy ) return 0;
	if( proxy->refs ) proxy->refs--;
	return proxy->refs;
}

Steinberg_tresult SO_CALL so_plugin_connection_proxy_connect( void *self, Steinberg_Vst_IConnectionPoint *other ){
	(void)self;
	(void)other;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_plugin_connection_proxy_disconnect( void *self, Steinberg_Vst_IConnectionPoint *other ){
	(void)self;
	(void)other;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_plugin_connection_proxy_notify( void *self, Steinberg_Vst_IMessage *message ){
	so_plugin_connection_proxy_t *proxy = self;
	if( !proxy || !proxy->plugin || !proxy->target ) return Steinberg_kInvalidArgument;

	return proxy->target->lpVtbl->notify( proxy->target, message );
}

void so_plugin_connection_proxy_init( so_plugin_connection_proxy_t *proxy, so_plugin_t *plugin, Steinberg_Vst_IConnectionPoint *target ){
	if( !proxy ) return;
	memset( proxy, 0, sizeof( *proxy ) );
	proxy->iface.lpVtbl = (Steinberg_Vst_IConnectionPointVtbl *)&so_plugin_connection_proxy_vtbl;
	proxy->refs = 1;
	proxy->plugin = plugin;
	proxy->target = target;
}

int so_plugin_connect( so_plugin_t *plugin ){
	if( !plugin || !plugin->component || !plugin->controller ) return 0;

	Steinberg_tresult component_qi = plugin->component->lpVtbl->queryInterface(
		plugin->component,
		Steinberg_Vst_IConnectionPoint_iid,
		(void **)&plugin->component_connection
	);

	Steinberg_tresult controller_qi = plugin->controller->lpVtbl->queryInterface(
		plugin->controller,
		Steinberg_Vst_IConnectionPoint_iid,
		(void **)&plugin->controller_connection
	);

	if(
		component_qi != Steinberg_kResultTrue ||
		controller_qi != Steinberg_kResultTrue ||
		!plugin->component_connection ||
		!plugin->controller_connection
	){
		return 0;
	}

	so_plugin_connection_proxy_init( &plugin->controller_proxy, plugin, plugin->controller_connection );
	so_plugin_connection_proxy_init( &plugin->component_proxy, plugin, plugin->component_connection );

	Steinberg_tresult component_connect = plugin->component_connection->lpVtbl->connect(
		plugin->component_connection,
		&plugin->controller_proxy.iface
	);

	Steinberg_tresult controller_connect = plugin->controller_connection->lpVtbl->connect(
		plugin->controller_connection,
		&plugin->component_proxy.iface
	);

	if( component_connect != Steinberg_kResultTrue || controller_connect != Steinberg_kResultTrue ){
		if( component_connect == Steinberg_kResultTrue ){
			plugin->component_connection->lpVtbl->disconnect(
				plugin->component_connection,
				&plugin->controller_proxy.iface
			);
		}

		if( controller_connect == Steinberg_kResultTrue ){
			plugin->controller_connection->lpVtbl->disconnect(
				plugin->controller_connection,
				&plugin->component_proxy.iface
			);
		}

		return 0;
	}

	plugin->connected = 1;
	return 1;
}

void so_plugin_query_process_context_requirements( so_plugin_t *plugin ){
	if( !plugin || !plugin->processor ) return;

	plugin->process_context_requirements = 0;

	Steinberg_Vst_IProcessContextRequirements *requirements = NULL;
	Steinberg_tresult query = plugin->processor->lpVtbl->queryInterface(
		plugin->processor,
		Steinberg_Vst_IProcessContextRequirements_iid,
		(void **)&requirements
	);

	if( query != Steinberg_kResultTrue || !requirements ) return;

	plugin->process_context_requirements = requirements->lpVtbl->getProcessContextRequirements( requirements );
	requirements->lpVtbl->release( requirements );
}

void so_plugin_configure_bus_mode_from_env( so_plugin_t *plugin ){
	if( !plugin ) return;
	plugin->force_mono_input = 0;
	plugin->bus_input_channels = 2;
	plugin->bus_output_channels = 2;

	const char *mono_env = getenv( "SO_VST3_FORCE_MONO_INPUT" );
	if( mono_env && mono_env[0] && strcmp( mono_env, "0" ) != 0 ){
		plugin->force_mono_input = 1;
		plugin->bus_input_channels = 1;
		plugin->bus_output_channels = 2;
	}
}

Steinberg_int64 so_plugin_system_time_ns( void ){
	return (Steinberg_int64)( GetTickCount64() * 1000000ull );
}

void so_plugin_process_context_init( so_plugin_t *plugin, struct Steinberg_Vst_ProcessContext *context ){
	if( !plugin || !context ) return;

	memset( context, 0, sizeof( *context ) );

	f64 sample_rate = plugin->sample_rate > 0.0 ? plugin->sample_rate : 48000.0;
	f64 tempo = 120.0;
	f64 quarter_notes = ( (f64)plugin->project_time_samples / sample_rate ) * ( tempo / 60.0 );
	i64 bar_index = (i64)( quarter_notes / 4.0 );
	f64 bar_position = (f64)bar_index * 4.0;

	context->sampleRate = sample_rate;
	context->projectTimeSamples = plugin->project_time_samples;
	context->systemTime = so_plugin_system_time_ns();
	context->continousTimeSamples = plugin->project_time_samples;
	context->projectTimeMusic = quarter_notes;
	context->barPositionMusic = bar_position;
	context->cycleStartMusic = 0.0;
	context->cycleEndMusic = 0.0;
	context->tempo = tempo;
	context->timeSigNumerator = 4;
	context->timeSigDenominator = 4;
	context->chord.keyNote = 0;
	context->chord.rootNote = 0;
	context->chord.chordMask = 0;
	context->smpteOffsetSubframes = 0;
	context->frameRate.framesPerSecond = 30;
	context->frameRate.flags = 0;
	context->samplesToNextClock = 0;

	u32 requirements = plugin->process_context_requirements;
	u32 state = 0;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTransportState ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedSystemTime ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kSystemTimeValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedContinousTimeSamples ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kContTimeValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedProjectTimeMusic ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedBarPositionMusic ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kBarPositionValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedCycleMusic ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kCycleValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTempo ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTimeSignature ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kTimeSigValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedChord ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kChordValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedFrameRate ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kSmpteValid;
	if( requirements & Steinberg_Vst_IProcessContextRequirements_Flags_kNeedSamplesToNextClock ) state |= Steinberg_Vst_ProcessContext_StatesAndFlags_kClockValid;

	context->state = state;
}

int so_plugin_sync_component_state( so_plugin_t *plugin ){
	if( !plugin || !plugin->component || !plugin->controller ) return 0;

	so_stream_t stream;
	so_stream_init( &stream );

	Steinberg_tresult get_state = plugin->component->lpVtbl->getState(
		plugin->component,
		(Steinberg_IBStream *)&stream
	);

	if( get_state != Steinberg_kResultTrue ){
		so_stream_free( &stream );
		return 0;
	}

	so_stream_rewind( &stream );

	Steinberg_tresult set_state = plugin->controller->lpVtbl->setComponentState(
		plugin->controller,
		(Steinberg_IBStream *)&stream
	);

	so_stream_free( &stream );
	return set_state == Steinberg_kResultTrue;
}


int so_plugin_save_state( so_plugin_t *plugin, u8 *dst, u32 cap, u32 *component_bytes, u32 *controller_bytes ){
	if( component_bytes ) *component_bytes = 0;
	if( controller_bytes ) *controller_bytes = 0;
	if( !plugin || !dst || !cap ) return 0;
	u32 used = 0;

	if( plugin->component ){
		so_stream_t stream;
		so_stream_init( &stream );
		if( plugin->component->lpVtbl->getState( plugin->component, (Steinberg_IBStream *)&stream ) == Steinberg_kResultTrue && stream.size > 0 && stream.size <= (i64)cap ){
			memcpy( dst, stream.data, (size_t)stream.size );
			used = (u32)stream.size;
			if( component_bytes ) *component_bytes = used;
		}
		so_stream_free( &stream );
	}

	if( plugin->controller && used < cap ){
		so_stream_t stream;
		so_stream_init( &stream );
		if( plugin->controller->lpVtbl->getState( plugin->controller, (Steinberg_IBStream *)&stream ) == Steinberg_kResultTrue && stream.size > 0 && stream.size <= (i64)( cap - used ) ){
			memcpy( dst + used, stream.data, (size_t)stream.size );
			if( controller_bytes ) *controller_bytes = (u32)stream.size;
		}
		so_stream_free( &stream );
	}
	return 1;
}

static int so_plugin_stream_from_blob( so_stream_t *stream, const u8 *data, u32 bytes ){
	so_stream_init( stream );
	if( !bytes ) return 1;
	stream->data = malloc( bytes );
	if( !stream->data ) return 0;
	memcpy( stream->data, data, bytes );
	stream->size = bytes;
	stream->capacity = bytes;
	stream->position = 0;
	return 1;
}

int so_plugin_load_state( so_plugin_t *plugin, const u8 *data, u32 component_bytes, u32 controller_bytes ){
	if( !plugin || !data ) return 0;
	if( component_bytes ){
		if( !plugin->component ) return 0;
		so_stream_t stream;
		if( !so_plugin_stream_from_blob( &stream, data, component_bytes ) ) return 0;
		Steinberg_tresult result = plugin->component->lpVtbl->setState( plugin->component, (Steinberg_IBStream *)&stream );
		if( result != Steinberg_kResultTrue && result != Steinberg_kResultOk ){
			so_stream_free( &stream );
			return 0;
		}
		if( plugin->controller ){
			so_stream_rewind( &stream );
			(void)plugin->controller->lpVtbl->setComponentState( plugin->controller, (Steinberg_IBStream *)&stream );
		}
		so_stream_free( &stream );
	}
	if( controller_bytes && plugin->controller ){
		so_stream_t stream;
		if( !so_plugin_stream_from_blob( &stream, data + component_bytes, controller_bytes ) ) return 0;
		(void)plugin->controller->lpVtbl->setState( plugin->controller, (Steinberg_IBStream *)&stream );
		so_stream_free( &stream );
	}
	return 1;
}

int so_plugin_prepare( so_plugin_t *plugin, so_host_t *host, so_component_handler_t *component_handler, i32 max_frames, i32 sample_size, f64 sample_rate, const u8 *initial_state, u32 initial_component_bytes, u32 initial_controller_bytes, u32 *initial_state_applied ){
	if( !plugin || !host || !plugin->component || !plugin->processor ) return 0;
	if( max_frames <= 0 || sample_rate <= 0.0 ) return 0;

	Steinberg_tresult result = plugin->component->lpVtbl->initialize(
		plugin->component,
		(Steinberg_FUnknown *)host
	);
	if( result != Steinberg_kResultTrue ) return 0;
	plugin->component_initialized = 1;

	if( plugin->controller ){
		result = plugin->controller->lpVtbl->initialize(
			plugin->controller,
			(Steinberg_FUnknown *)host
		);
		if( result == Steinberg_kResultTrue ){
			plugin->controller_initialized = 1;
			if( component_handler ){
				plugin->controller->lpVtbl->setComponentHandler(
					plugin->controller,
					(Steinberg_Vst_IComponentHandler *)component_handler
				);
			}
		}
	}

	plugin->sample_rate = sample_rate;
	plugin->project_time_samples = 0;
	so_plugin_configure_bus_mode_from_env( plugin );
	so_plugin_query_process_context_requirements( plugin );

	so_plugin_connect( plugin );
	if( initial_state_applied ) *initial_state_applied = 0;
	if( initial_state && ( initial_component_bytes || initial_controller_bytes ) ){
		int restored = so_plugin_load_state( plugin, initial_state, initial_component_bytes, initial_controller_bytes );
		if( initial_state_applied ) *initial_state_applied = restored ? 1u : 0u;
	}else{
		so_plugin_sync_component_state( plugin );
	}

	plugin->component->lpVtbl->setIoMode(
		plugin->component,
		Steinberg_Vst_IoModes_kSimple
	);

	result = plugin->processor->lpVtbl->canProcessSampleSize(
		plugin->processor,
		sample_size
	);
	if( result != Steinberg_kResultTrue ) return 0;

	Steinberg_Vst_SpeakerArrangement inputs[1] = {
		plugin->force_mono_input ? Steinberg_Vst_SpeakerArr_kMono : Steinberg_Vst_SpeakerArr_kStereo
	};

	Steinberg_Vst_SpeakerArrangement outputs[1] = {
		Steinberg_Vst_SpeakerArr_kStereo
	};

	result = plugin->processor->lpVtbl->setBusArrangements(
		plugin->processor,
		inputs,
		1,
		outputs,
		1
	);
	if( result != Steinberg_kResultTrue ) return 0;

	struct Steinberg_Vst_ProcessSetup setup = {
		.processMode = Steinberg_Vst_ProcessModes_kRealtime,
		.symbolicSampleSize = sample_size,
		.maxSamplesPerBlock = max_frames,
		.sampleRate = sample_rate
	};

	result = plugin->processor->lpVtbl->setupProcessing(
		plugin->processor,
		&setup
	);
	if( result != Steinberg_kResultTrue ) return 0;

	result = plugin->component->lpVtbl->activateBus(
		plugin->component,
		Steinberg_Vst_MediaTypes_kAudio,
		Steinberg_Vst_BusDirections_kInput,
		0,
		1
	);
	if( result != Steinberg_kResultTrue ) return 0;

	result = plugin->component->lpVtbl->activateBus(
		plugin->component,
		Steinberg_Vst_MediaTypes_kAudio,
		Steinberg_Vst_BusDirections_kOutput,
		0,
		1
	);
	if( result != Steinberg_kResultTrue ) return 0;

	Steinberg_int32 event_input_count = plugin->component->lpVtbl->getBusCount(
		plugin->component,
		Steinberg_Vst_MediaTypes_kEvent,
		Steinberg_Vst_BusDirections_kInput
	);
	if( event_input_count > 0 ){
		plugin->component->lpVtbl->activateBus(
			plugin->component,
			Steinberg_Vst_MediaTypes_kEvent,
			Steinberg_Vst_BusDirections_kInput,
			0,
			1
		);
	}

	result = plugin->component->lpVtbl->setActive( plugin->component, 1 );
	if( result != Steinberg_kResultTrue ) return 0;
	plugin->active = 1;

	result = plugin->processor->lpVtbl->setProcessing( plugin->processor, 1 );
	if( result != Steinberg_kResultTrue ) return 0;
	plugin->processing = 1;

	return 1;
}

int so_plugin_process( so_plugin_t *plugin, f32 **inputs, f32 **outputs, i32 channels, i32 frames ){
	if( !plugin || !plugin->processor || !inputs || !outputs ) return 0;
	if( channels <= 0 || frames <= 0 ) return 0;

	f32 mono_input[SO_PLUGIN_PROCESS_SCRATCH_MAX];
	f32 *process_inputs[1] = {0};
	f32 **input_buffers = inputs;
	i32 input_channels = channels;
	if( plugin->force_mono_input ){
		if( frames > SO_PLUGIN_PROCESS_SCRATCH_MAX ) return 0;
		for( i32 i = 0; i < frames; i++ ){
			f32 sum = 0.0f;
			for( i32 c = 0; c < channels; c++ ) if( inputs[c] ) sum += inputs[c][i];
			mono_input[i] = channels > 0 ? sum / (f32)channels : 0.0f;
		}
		process_inputs[0] = mono_input;
		input_buffers = process_inputs;
		input_channels = 1;
	}

	i32 output_channels = channels;
	if( plugin->bus_output_channels > 0 && plugin->bus_output_channels < output_channels ) output_channels = plugin->bus_output_channels;

	struct Steinberg_Vst_AudioBusBuffers input_bus = {
		.numChannels = input_channels,
		.silenceFlags = 0,
		.Steinberg_Vst_AudioBusBuffers_channelBuffers32 = input_buffers
	};

	struct Steinberg_Vst_AudioBusBuffers output_bus = {
		.numChannels = output_channels,
		.silenceFlags = 0,
		.Steinberg_Vst_AudioBusBuffers_channelBuffers32 = outputs
	};

	struct Steinberg_Vst_ProcessContext context = {0};
	struct Steinberg_Vst_ProcessContext *context_ptr = NULL;
	if( plugin->process_context_requirements ){
		so_plugin_process_context_init( plugin, &context );
		context_ptr = &context;
	}

	Steinberg_Vst_IParameterChanges *input_parameter_changes = NULL;

	struct Steinberg_Vst_ProcessData data = {
		.processMode = Steinberg_Vst_ProcessModes_kRealtime,
		.symbolicSampleSize = Steinberg_Vst_SymbolicSampleSizes_kSample32,
		.numSamples = frames,
		.numInputs = 1,
		.numOutputs = 1,
		.inputs = &input_bus,
		.outputs = &output_bus,
		.inputParameterChanges = input_parameter_changes,
		.outputParameterChanges = NULL,
		.inputEvents = NULL,
		.outputEvents = NULL,
		.processContext = context_ptr
	};

	Steinberg_tresult result = plugin->processor->lpVtbl->process( plugin->processor, &data );
	if( result == Steinberg_kResultTrue || result == Steinberg_kResultOk ) plugin->project_time_samples += frames;
	return result == Steinberg_kResultTrue || result == Steinberg_kResultOk;
}

void so_plugin_close( so_plugin_t *plugin ){
	if( !plugin ) return;

	if( plugin->processing && plugin->processor ) plugin->processor->lpVtbl->setProcessing( plugin->processor, 0 );
	if( plugin->active && plugin->component ) plugin->component->lpVtbl->setActive( plugin->component, 0 );

	if( plugin->connected && plugin->component_connection && plugin->controller_connection ){
		plugin->component_connection->lpVtbl->disconnect(
			plugin->component_connection,
			&plugin->controller_proxy.iface
		);

		plugin->controller_connection->lpVtbl->disconnect(
			plugin->controller_connection,
			&plugin->component_proxy.iface
		);
	}

	if( plugin->controller_initialized && plugin->controller ) plugin->controller->lpVtbl->terminate( plugin->controller );
	if( plugin->component_initialized && plugin->component ) plugin->component->lpVtbl->terminate( plugin->component );

	if( plugin->controller_connection ) plugin->controller_connection->lpVtbl->release( plugin->controller_connection );
	if( plugin->component_connection ) plugin->component_connection->lpVtbl->release( plugin->component_connection );

	if( plugin->controller ) plugin->controller->lpVtbl->release( plugin->controller );
	if( plugin->processor ) plugin->processor->lpVtbl->release( plugin->processor );
	if( plugin->component ) plugin->component->lpVtbl->release( plugin->component );
	if( plugin->factory ) plugin->factory->lpVtbl->release( plugin->factory );
	if( plugin->module ) FreeLibrary( plugin->module );

	memset( plugin, 0, sizeof( *plugin ) );
}