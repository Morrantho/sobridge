#include "worker.h"

struct so_worker_editor_t;

typedef struct{
	Steinberg_IPlugFrame iface;
	u32 refs;
	struct so_worker_editor_t *editor;
} so_worker_plug_frame_t;

typedef struct so_worker_editor_t{
	Steinberg_IPlugView *view;
	HWND hwnd;
	so_worker_plug_frame_t frame;
	u32 opened;
	u32 attached;
	u32 repaint_requested;
	DWORD last_repaint_ms;
	DWORD repaint_interval_ms;
	struct Steinberg_ViewRect last_rect;
} so_worker_editor_t;

typedef struct{
	so_transport_t *transport;
	so_plugin_t *plugin;
	volatile LONG done;
} so_worker_audio_thread_t;

DWORD WINAPI so_worker_audio_thread_main( LPVOID param );

Steinberg_tresult SO_CALL so_worker_plug_frame_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_worker_plug_frame_add_ref( void *self );
u32 SO_CALL so_worker_plug_frame_release( void *self );
Steinberg_tresult SO_CALL so_worker_plug_frame_resize_view( void *self, Steinberg_IPlugView *view, struct Steinberg_ViewRect *new_size );

const Steinberg_IPlugFrameVtbl so_worker_plug_frame_vtbl = {
	so_worker_plug_frame_qi,
	so_worker_plug_frame_add_ref,
	so_worker_plug_frame_release,
	so_worker_plug_frame_resize_view
};

Steinberg_tresult SO_CALL so_worker_plug_frame_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_IPlugFrame_iid ) ){
		so_worker_plug_frame_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_worker_plug_frame_add_ref( void *self ){
	so_worker_plug_frame_t *frame = self;
	return frame ? ++frame->refs : 0;
}

u32 SO_CALL so_worker_plug_frame_release( void *self ){
	so_worker_plug_frame_t *frame = self;
	if( !frame ) return 0;
	if( frame->refs ) frame->refs--;
	return frame->refs;
}

Steinberg_tresult SO_CALL so_worker_plug_frame_resize_view( void *self, Steinberg_IPlugView *view, struct Steinberg_ViewRect *new_size ){
	so_worker_plug_frame_t *frame = self;
	if( !frame || !frame->editor || !view || !new_size ) return Steinberg_kInvalidArgument;
	so_worker_editor_t *editor = frame->editor;
	editor->last_rect = *new_size;
	int width = (int)( new_size->right - new_size->left );
	int height = (int)( new_size->bottom - new_size->top );
	if( width < 1 ) width = 1;
	if( height < 1 ) height = 1;
	if( editor->hwnd && IsWindow( editor->hwnd ) ){
		RECT wr = {0, 0, width, height};
		AdjustWindowRectEx( &wr, GetWindowLongA( editor->hwnd, GWL_STYLE ), FALSE, GetWindowLongA( editor->hwnd, GWL_EXSTYLE ) );
		SetWindowPos( editor->hwnd, NULL, 0, 0, wr.right - wr.left, wr.bottom - wr.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
		RedrawWindow( editor->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW );
	}
	return Steinberg_kResultTrue;
}


DWORD WINAPI so_worker_audio_thread_main( LPVOID param ){
	so_worker_audio_thread_t *ctx = (so_worker_audio_thread_t *)param;
	if( !ctx || !ctx->transport || !ctx->plugin ) return 1;

	so_transport_t *t = ctx->transport;
	so_plugin_t *plugin = ctx->plugin;
	SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_READY );
	u32 seen = SO_LOAD_ACQUIRE( &t->control.request_id );
	u32 idle_spins = 0;

	for(;; ){
		u32 req = SO_LOAD_ACQUIRE( &t->control.request_id );
		if( req == seen ){
			if( idle_spins++ < 1024u ) YieldProcessor();
			else{ idle_spins = 0; SwitchToThread(); }
			continue;
		}
		idle_spins = 0;

		seen = req;
		u32 cmd = SO_LOAD_ACQUIRE( &t->control.command );

		if( cmd == SO_CMD_SHUTDOWN ){
			SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_STOPPED );
			SO_STORE_RELEASE( &t->control.response_id, req );
			break;
		}

		if( cmd != SO_CMD_PROCESS ){
			SO_STORE_RELAXED( &t->control.error, 2 );
			SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
			SO_STORE_RELEASE( &t->control.response_id, req );
			continue;
		}

		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_BUSY );

		if( t->block.req.channels <= 0 || t->block.req.channels > SO_CHANNELS || t->block.req.frames <= 0 || t->block.req.frames > t->setup.max_frames || t->block.req.slot < 0 || t->block.req.slot >= SO_AUDIO_SLOTS ){
			SO_STORE_RELAXED( &t->control.error, 6 );
			SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
			SO_STORE_RELEASE( &t->control.response_id, req );
			continue;
		}

		f32 *inputs[SO_CHANNELS] = {0};
		f32 *outputs[SO_CHANNELS] = {0};

		for( i32 c = 0; c < t->block.req.channels; c++ ){
			inputs[c] = so_transport_slot_in( t, t->block.req.slot, c );
			outputs[c] = so_transport_slot_out( t, t->block.req.slot, c );
		}

		int process_ok = so_plugin_process( plugin, inputs, outputs, t->block.req.channels, t->block.req.frames );
		if( !process_ok ){
			SO_STORE_RELAXED( &t->control.error, 4 );
			SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
			SO_STORE_RELEASE( &t->control.response_id, req );
			continue;
		}

		t->block.res.channels = t->block.req.channels;
		t->block.res.frames = t->block.req.frames;
		t->block.res.slot = t->block.req.slot;

		SO_STORE_RELEASE( &t->control.response_id, req );
		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_READY );
	}

	InterlockedExchange( &ctx->done, 1 );
	return 0;
}


static void so_worker_take_state_commands( so_transport_t *t, so_plugin_t *plugin, u32 *seen ){
	if( !t || !plugin || !seen ) return;
	u32 req = SO_LOAD_ACQUIRE( &t->state.request_id );
	if( req == 0 || req == *seen ) return;
	*seen = req;
	u32 cmd = SO_LOAD_ACQUIRE( &t->state.command );
	u8 *data = so_transport_state_data( t );
	u32 result = 0;
	if( data && cmd == SO_STATE_CMD_GET ){
		u32 component_bytes = 0;
		u32 controller_bytes = 0;
		if( so_plugin_save_state( plugin, data, SO_STATE_BYTES_MAX, &component_bytes, &controller_bytes ) ){
			SO_STORE_RELAXED( &t->state.component_bytes, component_bytes );
			SO_STORE_RELAXED( &t->state.controller_bytes, controller_bytes );
			result = 1;
		}
	}else if( data && cmd == SO_STATE_CMD_SET ){
		u32 component_bytes = SO_LOAD_ACQUIRE( &t->state.component_bytes );
		u32 controller_bytes = SO_LOAD_ACQUIRE( &t->state.controller_bytes );
		if( component_bytes <= SO_STATE_BYTES_MAX && controller_bytes <= SO_STATE_BYTES_MAX && component_bytes + controller_bytes <= SO_STATE_BYTES_MAX ){
			result = so_plugin_load_state( plugin, data, component_bytes, controller_bytes ) ? 1u : 0u;
		}
	}
	SO_STORE_RELEASE( &t->state.result, result );
	SO_STORE_RELEASE( &t->state.response_id, req );
}

void so_worker_editor_resize_to_client( so_worker_editor_t *editor ){
	if( !editor || !editor->view || !editor->hwnd || !IsWindow( editor->hwnd ) ) return;
	RECT client = {0};
	if( !GetClientRect( editor->hwnd, &client ) ) return;
	struct Steinberg_ViewRect rect = {0};
	rect.left = 0;
	rect.top = 0;
	rect.right = client.right - client.left;
	rect.bottom = client.bottom - client.top;
	if( rect.right <= 0 || rect.bottom <= 0 ) return;
	editor->last_rect = rect;
	editor->view->lpVtbl->onSize( editor->view, &rect );
	editor->repaint_requested = 1;
}

LRESULT CALLBACK so_worker_editor_window_proc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam ){
	so_worker_editor_t *editor = (so_worker_editor_t *)GetWindowLongPtrA( hwnd, GWLP_USERDATA );
	switch( message ){
		case WM_CLOSE:
			ShowWindow( hwnd, SW_HIDE );
			return 0;
		case WM_SETFOCUS:
			if( editor && editor->view ) editor->view->lpVtbl->onFocus( editor->view, 1 );
			return DefWindowProcA( hwnd, message, wparam, lparam );
		case WM_KILLFOCUS:
			if( editor && editor->view ) editor->view->lpVtbl->onFocus( editor->view, 0 );
			return DefWindowProcA( hwnd, message, wparam, lparam );
		case WM_SIZE:
			if( editor ) so_worker_editor_resize_to_client( editor );
			return DefWindowProcA( hwnd, message, wparam, lparam );
		case WM_PAINT:
			if( editor ) editor->repaint_requested = 1;
			return DefWindowProcA( hwnd, message, wparam, lparam );
		default:
			return DefWindowProcA( hwnd, message, wparam, lparam );
	}
}

void so_worker_editor_pump( void ){
	MSG msg;
	while( PeekMessageA( &msg, NULL, 0, 0, PM_REMOVE ) ){
		TranslateMessage( &msg );
		DispatchMessageA( &msg );
	}
}

static void so_worker_editor_toggle( so_worker_editor_t *editor ){
	if( !editor || !editor->opened || !editor->hwnd || !IsWindow( editor->hwnd ) ) return;
	if( IsWindowVisible( editor->hwnd ) ){
		ShowWindow( editor->hwnd, SW_HIDE );
	}else{
		ShowWindow( editor->hwnd, SW_SHOW );
		SetForegroundWindow( editor->hwnd );
		editor->repaint_requested = 1;
	}
}

static void so_worker_editor_take_ui_commands( so_worker_editor_t *editor, so_transport_t *t, u32 *seen ){
	if( !t || !seen ) return;
	u32 req = SO_LOAD_ACQUIRE( &t->control.ui_request_id );
	if( req == 0 || req == *seen ) return;
	*seen = req;
	u32 cmd = SO_LOAD_ACQUIRE( &t->control.ui_command );
	if( cmd == SO_UI_CMD_TOGGLE_EDITOR ) so_worker_editor_toggle( editor );
	SO_STORE_RELEASE( &t->control.ui_response_id, req );
}

void so_worker_editor_service( so_worker_editor_t *editor ){
	so_worker_editor_pump();
	if( !editor || !editor->opened || !editor->hwnd || !IsWindow( editor->hwnd ) ) return;

	DWORD now = GetTickCount();
	DWORD interval = editor->repaint_interval_ms ? editor->repaint_interval_ms : 33u;
	if( editor->repaint_requested || now - editor->last_repaint_ms >= interval ){
		RedrawWindow( editor->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW );
		UpdateWindow( editor->hwnd );
		editor->last_repaint_ms = now;
		editor->repaint_requested = 0;
	}
}

void so_worker_editor_close( so_worker_editor_t *editor ){
	if( !editor ) return;
	if( editor->view ){
		if( editor->attached ) editor->view->lpVtbl->removed( editor->view );
		editor->view->lpVtbl->release( editor->view );
		editor->view = NULL;
	}
	if( editor->hwnd && IsWindow( editor->hwnd ) ) DestroyWindow( editor->hwnd );
	memset( editor, 0, sizeof( *editor ) );
}

void so_worker_editor_open( so_worker_editor_t *editor, Steinberg_Vst_IEditController *controller ){
	if( !editor ) return;
	memset( editor, 0, sizeof( *editor ) );
	editor->frame.iface.lpVtbl = (Steinberg_IPlugFrameVtbl *)&so_worker_plug_frame_vtbl;
	editor->frame.refs = 1;
	editor->frame.editor = editor;
	if( !controller ){
		return;
	}

	Steinberg_IPlugView *view = controller->lpVtbl->createView( controller, "editor" );
	if( !view ) return;
	editor->view = view;

	(void)view->lpVtbl->isPlatformTypeSupported( view, Steinberg_kPlatformTypeHWND );

	struct Steinberg_ViewRect rect = {0};
	(void)view->lpVtbl->getSize( view, &rect );

	int width = (int)( rect.right - rect.left );
	int height = (int)( rect.bottom - rect.top );
	if( width < 320 ) width = 960;
	if( height < 240 ) height = 640;

	const char *class_name = "sobridge_worker_editor_window";
	WNDCLASSA wc = {0};
	wc.lpfnWndProc = so_worker_editor_window_proc;
	wc.hInstance = GetModuleHandleA( NULL );
	wc.lpszClassName = class_name;
	wc.hCursor = LoadCursorA( NULL, IDC_ARROW );
	RegisterClassA( &wc );

	HWND hwnd = CreateWindowExA(
		0,
		class_name,
		"sobridge Windows VST3 editor",
		WS_OVERLAPPEDWINDOW | WS_VISIBLE,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		width,
		height,
		NULL,
		NULL,
		GetModuleHandleA( NULL ),
		NULL
	);
	if( !hwnd ) return;
	editor->hwnd = hwnd;
	SetWindowLongPtrA( hwnd, GWLP_USERDATA, (LONG_PTR)editor );
	view->lpVtbl->setFrame( view, &editor->frame.iface );

	ShowWindow( hwnd, SW_SHOW );
	UpdateWindow( hwnd );
	Steinberg_tresult attached = view->lpVtbl->attached( view, hwnd, Steinberg_kPlatformTypeHWND );
	if( attached == Steinberg_kResultTrue || attached == Steinberg_kResultOk ){
		editor->attached = 1;
		editor->opened = 1;
		editor->last_rect = rect;
		view->lpVtbl->onSize( view, &rect );
		view->lpVtbl->onFocus( view, 1 );
		editor->last_repaint_ms = GetTickCount();
		editor->repaint_requested = 1;
		so_worker_editor_service( editor );
	}
}


int main( int argc, char **argv ){
	if( argc != 2 ) return 1;


	HANDLE file = CreateFileA(
		argv[1],
		GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);

	if( file == INVALID_HANDLE_VALUE ){
		return 1;
	}

	LARGE_INTEGER size;
	if( !GetFileSizeEx( file, &size ) ){
		CloseHandle( file );
		return 1;
	}

	HANDLE map = CreateFileMappingA( file, NULL, PAGE_READWRITE, 0, 0, NULL );
	CloseHandle( file );
	if( !map ){
		return 1;
	}

	so_transport_t *t = MapViewOfFile( map, FILE_MAP_ALL_ACCESS, 0, 0, (SIZE_T)size.QuadPart );
	CloseHandle( map );
	if( !t ){
		return 1;
	}
	(void)VirtualLock( t, so_transport_audio_bytes( t->setup.max_frames ) );

	if( t->magic != SO_TRANSPORT_MAGIC || t->version != SO_TRANSPORT_VERSION ){
		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
		VirtualUnlock( t, so_transport_audio_bytes( t->setup.max_frames ) );
		UnmapViewOfFile( t );
		return 1;
	}

	const char *vst3_path = getenv( "SO_VST3_PATH" );
	so_host_t host;
	so_component_handler_t component_handler;
	so_plugin_t plugin;

	so_host_init( &host );
	so_component_handler_init( &component_handler );

	if( !so_plugin_open( &plugin, vst3_path ) ){
		SO_STORE_RELAXED( &t->control.error, 1 );
		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
		VirtualUnlock( t, so_transport_audio_bytes( t->setup.max_frames ) );
		UnmapViewOfFile( t );
		return 1;
	}

	u32 state_seen = 0;
	u32 initial_state_req = SO_LOAD_ACQUIRE( &t->state.request_id );
	u32 initial_state_cmd = SO_LOAD_ACQUIRE( &t->state.command );
	u32 initial_component_bytes = 0;
	u32 initial_controller_bytes = 0;
	const u8 *initial_state = NULL;
	if( initial_state_req && initial_state_cmd == SO_STATE_CMD_SET ){
		initial_component_bytes = SO_LOAD_ACQUIRE( &t->state.component_bytes );
		initial_controller_bytes = SO_LOAD_ACQUIRE( &t->state.controller_bytes );
		if( initial_component_bytes <= SO_STATE_BYTES_MAX && initial_controller_bytes <= SO_STATE_BYTES_MAX && initial_component_bytes + initial_controller_bytes <= SO_STATE_BYTES_MAX ){
			initial_state = so_transport_state_data( t );
		}else{
			initial_component_bytes = 0;
			initial_controller_bytes = 0;
		}
	}

	u32 initial_state_applied = 0;
	if( !so_plugin_prepare( &plugin, &host, &component_handler, t->setup.max_frames, t->setup.sample_size, t->setup.sample_rate, initial_state, initial_component_bytes, initial_controller_bytes, &initial_state_applied ) ){
		SO_STORE_RELAXED( &t->control.error, 3 );
		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
		so_plugin_close( &plugin );
		VirtualUnlock( t, so_transport_audio_bytes( t->setup.max_frames ) );
		UnmapViewOfFile( t );
		return 1;
	}

	if( initial_state_req && initial_state_cmd == SO_STATE_CMD_SET ){
		SO_STORE_RELEASE( &t->state.result, initial_state_applied ? 1u : 0u );
		SO_STORE_RELEASE( &t->state.response_id, initial_state_req );
		state_seen = initial_state_req;
	}

	u32 plugin_latency = 0;
	if( plugin.processor ) plugin_latency = plugin.processor->lpVtbl->getLatencySamples( plugin.processor );
	SO_STORE_RELEASE( &t->setup.plugin_latency_samples, plugin_latency );

	so_worker_editor_t editor;
	so_worker_editor_open( &editor, plugin.controller );


	so_worker_audio_thread_t audio_thread = {
		.transport = t,
		.plugin = &plugin,
		.done = 0
	};

	HANDLE audio_handle = CreateThread( NULL, 0, so_worker_audio_thread_main, &audio_thread, 0, NULL );
	if( !audio_handle ){
		SO_STORE_RELAXED( &t->control.error, 5 );
		SO_STORE_RELEASE( &t->control.worker_state, SO_WORKER_ERROR );
	}else{
		SetThreadPriority( audio_handle, THREAD_PRIORITY_TIME_CRITICAL );
		u32 ui_seen = SO_LOAD_ACQUIRE( &t->control.ui_request_id );
		for(;; ){
			DWORD wait = MsgWaitForMultipleObjects( 1, &audio_handle, FALSE, 1, QS_ALLINPUT );
			so_worker_editor_take_ui_commands( &editor, t, &ui_seen );
			so_worker_take_state_commands( t, &plugin, &state_seen );
			so_worker_editor_service( &editor );
			if( wait == WAIT_OBJECT_0 ) break;
			if( InterlockedCompareExchange( &audio_thread.done, 0, 0 ) ) break;
		}
		WaitForSingleObject( audio_handle, INFINITE );
		CloseHandle( audio_handle );
	}

	so_worker_editor_close( &editor );
	so_plugin_close( &plugin );
	VirtualUnlock( t, so_transport_audio_bytes( t->setup.max_frames ) );
	UnmapViewOfFile( t );
	return 0;
}
