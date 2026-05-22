#include "transport.h"

f32 *so_transport_slot_in( so_transport_t *t, i32 slot, i32 c ){
	return t->samples + ( (size_t)slot * (size_t)SO_CHANNELS * 2u + (size_t)c ) * (size_t)t->setup.max_frames;
}

f32 *so_transport_slot_out( so_transport_t *t, i32 slot, i32 c ){
	return t->samples + ( (size_t)slot * (size_t)SO_CHANNELS * 2u + (size_t)SO_CHANNELS + (size_t)c ) * (size_t)t->setup.max_frames;
}

f32 *so_transport_in( so_transport_t *t, i32 c ){
	return so_transport_slot_in( t, 0, c );
}

f32 *so_transport_out( so_transport_t *t, i32 c ){
	return so_transport_slot_out( t, 0, c );
}

size_t so_transport_audio_bytes( i32 max_frames ){
	if( max_frames <= 0 ) return 0;
	return sizeof( so_transport_t ) + (size_t)SO_AUDIO_SLOTS * (size_t)SO_CHANNELS * 2u * (size_t)max_frames * sizeof( f32 );
}

u8 *so_transport_state_data( so_transport_t *t ){
	if( !t || t->setup.max_frames <= 0 ) return NULL;
	return (u8 *)t + so_transport_audio_bytes( t->setup.max_frames );
}
