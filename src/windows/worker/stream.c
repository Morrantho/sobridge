#include "stream.h"

const Steinberg_IBStreamVtbl so_stream_vtbl = {
	so_stream_qi,
	so_stream_add_ref,
	so_stream_release,
	so_stream_read,
	so_stream_write,
	so_stream_seek,
	so_stream_tell
};

int so_stream_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b ){ return memcmp( a, b, sizeof( Steinberg_TUID ) ) == 0; }

Steinberg_tresult SO_CALL so_stream_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_stream_iid_eq( iid, Steinberg_FUnknown_iid ) || so_stream_iid_eq( iid, Steinberg_IBStream_iid ) ){
		so_stream_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_stream_add_ref( void *self ){
	so_stream_t *stream = self;
	return ++stream->refs;
}

u32 SO_CALL so_stream_release( void *self ){
	so_stream_t *stream = self;
	if( stream->refs ) stream->refs--;
	return stream->refs;
}

Steinberg_tresult SO_CALL so_stream_read( void *self, void *buffer, i32 bytes, i32 *read ){
	so_stream_t *stream = self;
	if( read ) *read = 0;
	if( !stream || !buffer || bytes < 0 ) return Steinberg_kInvalidArgument;

	i64 remain = stream->size - stream->position;
	i32 count = remain < bytes ? (i32)remain : bytes;

	if( count > 0 ){
		memcpy( buffer, stream->data + stream->position, (size_t)count );
		stream->position += count;
	}

	if( read ) *read = count;
	return count == bytes ? Steinberg_kResultTrue : Steinberg_kResultFalse;
}

Steinberg_tresult SO_CALL so_stream_write( void *self, void *buffer, i32 bytes, i32 *written ){
	so_stream_t *stream = self;
	if( written ) *written = 0;
	if( !stream || !buffer || bytes < 0 ) return Steinberg_kInvalidArgument;

	i64 end = stream->position + bytes;
	if( end < stream->position ) return Steinberg_kResultFalse;

	if( end > stream->capacity ){
		i64 capacity = stream->capacity ? stream->capacity : 256;
		while( capacity < end ){
			i64 next = capacity * 2;
			if( next <= capacity ) return Steinberg_kResultFalse;
			capacity = next;
		}

		u8 *data = realloc( stream->data, (size_t)capacity );
		if( !data ) return Steinberg_kResultFalse;

		stream->data = data;
		stream->capacity = capacity;
	}

	memcpy( stream->data + stream->position, buffer, (size_t)bytes );
	stream->position = end;
	if( stream->position > stream->size ) stream->size = stream->position;
	if( written ) *written = bytes;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_stream_seek( void *self, i64 offset, i32 mode, i64 *result ){
	so_stream_t *stream = self;
	if( !stream ) return Steinberg_kInvalidArgument;

	i64 base = 0;
	if( mode == Steinberg_IBStream_IStreamSeekMode_kIBSeekSet ) base = 0;
	else if( mode == Steinberg_IBStream_IStreamSeekMode_kIBSeekCur ) base = stream->position;
	else if( mode == Steinberg_IBStream_IStreamSeekMode_kIBSeekEnd ) base = stream->size;
	else return Steinberg_kInvalidArgument;

	i64 position = base + offset;
	if( position < 0 || position > stream->size ) return Steinberg_kResultFalse;

	stream->position = position;
	if( result ) *result = position;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_stream_tell( void *self, i64 *position ){
	so_stream_t *stream = self;
	if( !stream || !position ) return Steinberg_kInvalidArgument;
	*position = stream->position;
	return Steinberg_kResultTrue;
}

void so_stream_init( so_stream_t *stream ){
	if( !stream ) return;
	memset( stream, 0, sizeof( *stream ) );
	stream->vtbl = &so_stream_vtbl;
	stream->refs = 1;
}

void so_stream_free( so_stream_t *stream ){
	if( !stream ) return;
	free( stream->data );
	memset( stream, 0, sizeof( *stream ) );
}

void so_stream_rewind( so_stream_t *stream ){
	if( !stream ) return;
	stream->position = 0;
}