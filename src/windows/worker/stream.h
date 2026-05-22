#ifndef SO_STREAM_H
#define SO_STREAM_H

#include <stdlib.h>
#include <string.h>

#include "../../shared/base/typedefs.h"
#include "../../shared/vst3/vst3.h"

#ifndef SO_CALL
#define SO_CALL SMTG_STDMETHODCALLTYPE
#endif

typedef struct{
	const Steinberg_IBStreamVtbl *vtbl;
	u32 refs;
	u8 *data;
	i64 size;
	i64 capacity;
	i64 position;
} so_stream_t;

extern const Steinberg_IBStreamVtbl so_stream_vtbl;

int so_stream_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b );
Steinberg_tresult SO_CALL so_stream_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_stream_add_ref( void *self );
u32 SO_CALL so_stream_release( void *self );
Steinberg_tresult SO_CALL so_stream_read( void *self, void *buffer, i32 bytes, i32 *read );
Steinberg_tresult SO_CALL so_stream_write( void *self, void *buffer, i32 bytes, i32 *written );
Steinberg_tresult SO_CALL so_stream_seek( void *self, i64 offset, i32 mode, i64 *result );
Steinberg_tresult SO_CALL so_stream_tell( void *self, i64 *position );

void so_stream_init( so_stream_t *stream );
void so_stream_free( so_stream_t *stream );
void so_stream_rewind( so_stream_t *stream );

#endif