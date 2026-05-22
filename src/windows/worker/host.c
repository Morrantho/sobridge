#include "host.h"

const Steinberg_Vst_IHostApplicationVtbl so_host_vtbl = {
	so_host_qi,
	so_host_add_ref,
	so_host_release,
	so_host_get_name,
	so_host_create_instance
};

const Steinberg_Vst_IAttributeListVtbl so_host_attribute_list_vtbl = {
	so_host_attribute_list_qi,
	so_host_attribute_list_add_ref,
	so_host_attribute_list_release,
	so_host_attribute_list_set_int,
	so_host_attribute_list_get_int,
	so_host_attribute_list_set_float,
	so_host_attribute_list_get_float,
	so_host_attribute_list_set_string,
	so_host_attribute_list_get_string,
	so_host_attribute_list_set_binary,
	so_host_attribute_list_get_binary
};

const Steinberg_Vst_IMessageVtbl so_host_message_vtbl = {
	so_host_message_qi,
	so_host_message_add_ref,
	so_host_message_release,
	so_host_message_get_message_id,
	so_host_message_set_message_id,
	so_host_message_get_attributes
};

const Steinberg_Vst_IComponentHandlerVtbl so_component_handler_vtbl = {
	so_component_handler_qi,
	so_component_handler_add_ref,
	so_component_handler_release,
	so_component_handler_begin_edit,
	so_component_handler_perform_edit,
	so_component_handler_end_edit,
	so_component_handler_restart_component
};

int so_host_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b ){ return memcmp( a, b, sizeof( Steinberg_TUID ) ) == 0; }

static char *so_host_string_dup( const char *text ){
	if( !text ) return NULL;
	size_t len = strlen( text );
	char *copy = malloc( len + 1u );
	if( !copy ) return NULL;
	memcpy( copy, text, len + 1u );
	return copy;
}

static u32 so_host_tchar_bytes( const Steinberg_Vst_TChar *text ){
	if( !text ) return 0;
	u32 units = 0;
	while( text[units] ) units++;
	return ( units + 1u ) * (u32)sizeof( Steinberg_Vst_TChar );
}

Steinberg_tresult SO_CALL so_host_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_Vst_IHostApplication_iid ) ){
		so_host_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_host_add_ref( void *self ){
	so_host_t *host = self;
	return host ? ++host->refs : 0;
}

u32 SO_CALL so_host_release( void *self ){
	so_host_t *host = self;
	if( !host ) return 0;
	if( host->refs ) host->refs--;
	return host->refs;
}

Steinberg_tresult SO_CALL so_host_get_name( void *self, Steinberg_Vst_String128 name ){
	(void)self;
	if( !name ) return Steinberg_kInvalidArgument;
	memset( name, 0, sizeof( Steinberg_Vst_String128 ) );
	static const Steinberg_char16 text[] = { 's', 'o', 'b', 'r', 'i', 'd', 'g', 'e', 0 };
	memcpy( name, text, sizeof( text ) );
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_create_instance( void *self, Steinberg_TUID cid, Steinberg_TUID iid, void **obj ){
	so_host_t *host = self;
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;

	if( so_host_iid_eq( cid, Steinberg_Vst_IMessage_iid ) && so_host_iid_eq( iid, Steinberg_Vst_IMessage_iid ) ){
		so_host_message_t *message = so_host_message_new();
		if( !message ) return Steinberg_kOutOfMemory;
		*obj = message;
		return Steinberg_kResultTrue;
	}

	if( so_host_iid_eq( cid, Steinberg_Vst_IAttributeList_iid ) && so_host_iid_eq( iid, Steinberg_Vst_IAttributeList_iid ) ){
		so_host_attribute_list_t *attributes = so_host_attribute_list_new();
		if( !attributes ) return Steinberg_kOutOfMemory;
		*obj = attributes;
		return Steinberg_kResultTrue;
	}

	return Steinberg_kNoInterface;
}

void so_host_init( so_host_t *host ){
	if( !host ) return;
	memset( host, 0, sizeof( *host ) );
	host->vtbl = &so_host_vtbl;
	host->refs = 1;
}

so_host_attribute_list_t *so_host_attribute_list_new( void ){
	so_host_attribute_list_t *list = calloc( 1, sizeof( *list ) );
	if( !list ) return NULL;
	list->vtbl = &so_host_attribute_list_vtbl;
	list->refs = 1;
	return list;
}

void so_host_attribute_clear( so_host_attribute_t *attribute ){
	if( !attribute ) return;
	free( attribute->id );
	free( attribute->string_value );
	free( attribute->binary_value );
	memset( attribute, 0, sizeof( *attribute ) );
}

so_host_attribute_t *so_host_attribute_find( so_host_attribute_list_t *list, Steinberg_Vst_IAttributeList_AttrID id, int create ){
	if( !list || !id ) return NULL;
	for( u32 i = 0; i < list->count; i++ ){
		if( list->attributes[i].id && strcmp( list->attributes[i].id, id ) == 0 ) return &list->attributes[i];
	}
	if( !create || list->count >= SO_HOST_ATTRIBUTE_CAPACITY ) return NULL;

	so_host_attribute_t *attribute = &list->attributes[list->count];
	memset( attribute, 0, sizeof( *attribute ) );
	attribute->id = so_host_string_dup( id );
	if( !attribute->id ) return NULL;
	list->count++;
	return attribute;
}

Steinberg_tresult SO_CALL so_host_attribute_list_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_Vst_IAttributeList_iid ) ){
		so_host_attribute_list_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_host_attribute_list_add_ref( void *self ){
	so_host_attribute_list_t *list = self;
	return list ? ++list->refs : 0;
}

u32 SO_CALL so_host_attribute_list_release( void *self ){
	so_host_attribute_list_t *list = self;
	if( !list ) return 0;
	if( list->refs ) list->refs--;
	u32 refs = list->refs;
	if( refs == 0 ){
		for( u32 i = 0; i < list->count; i++ ) so_host_attribute_clear( &list->attributes[i] );
		free( list );
	}
	return refs;
}

Steinberg_tresult SO_CALL so_host_attribute_list_set_int( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_int64 value ){
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 1 );
	if( !attribute ) return Steinberg_kResultFalse;
	free( attribute->string_value );
	free( attribute->binary_value );
	attribute->string_value = NULL;
	attribute->binary_value = NULL;
	attribute->string_size_bytes = 0;
	attribute->binary_size_bytes = 0;
	attribute->type = SO_HOST_ATTRIBUTE_INT;
	attribute->int_value = value;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_get_int( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_int64 *value ){
	if( !value ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 0 );
	if( !attribute || attribute->type != SO_HOST_ATTRIBUTE_INT ) return Steinberg_kResultFalse;
	*value = attribute->int_value;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_set_float( void *self, Steinberg_Vst_IAttributeList_AttrID id, double value ){
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 1 );
	if( !attribute ) return Steinberg_kResultFalse;
	free( attribute->string_value );
	free( attribute->binary_value );
	attribute->string_value = NULL;
	attribute->binary_value = NULL;
	attribute->string_size_bytes = 0;
	attribute->binary_size_bytes = 0;
	attribute->type = SO_HOST_ATTRIBUTE_FLOAT;
	attribute->float_value = value;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_get_float( void *self, Steinberg_Vst_IAttributeList_AttrID id, double *value ){
	if( !value ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 0 );
	if( !attribute || attribute->type != SO_HOST_ATTRIBUTE_FLOAT ) return Steinberg_kResultFalse;
	*value = attribute->float_value;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_set_string( void *self, Steinberg_Vst_IAttributeList_AttrID id, const Steinberg_Vst_TChar *string ){
	if( !string ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 1 );
	if( !attribute ) return Steinberg_kResultFalse;
	u32 size_in_bytes = so_host_tchar_bytes( string );
	Steinberg_Vst_TChar *copy = malloc( size_in_bytes );
	if( !copy ) return Steinberg_kOutOfMemory;
	memcpy( copy, string, size_in_bytes );
	free( attribute->string_value );
	free( attribute->binary_value );
	attribute->string_value = copy;
	attribute->binary_value = NULL;
	attribute->string_size_bytes = size_in_bytes;
	attribute->binary_size_bytes = 0;
	attribute->type = SO_HOST_ATTRIBUTE_STRING;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_get_string( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_Vst_TChar *string, Steinberg_uint32 size_in_bytes ){
	if( !string ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 0 );
	if( !attribute || attribute->type != SO_HOST_ATTRIBUTE_STRING || !attribute->string_value ) return Steinberg_kResultFalse;
	if( size_in_bytes < attribute->string_size_bytes ) return Steinberg_kResultFalse;
	memcpy( string, attribute->string_value, attribute->string_size_bytes );
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_set_binary( void *self, Steinberg_Vst_IAttributeList_AttrID id, const void *data, Steinberg_uint32 size_in_bytes ){
	if( !data && size_in_bytes ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 1 );
	if( !attribute ) return Steinberg_kResultFalse;
	void *copy = NULL;
	if( size_in_bytes ){
		copy = malloc( size_in_bytes );
		if( !copy ) return Steinberg_kOutOfMemory;
		memcpy( copy, data, size_in_bytes );
	}
	free( attribute->string_value );
	free( attribute->binary_value );
	attribute->string_value = NULL;
	attribute->binary_value = copy;
	attribute->string_size_bytes = 0;
	attribute->binary_size_bytes = size_in_bytes;
	attribute->type = SO_HOST_ATTRIBUTE_BINARY;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_host_attribute_list_get_binary( void *self, Steinberg_Vst_IAttributeList_AttrID id, const void **data, Steinberg_uint32 *size_in_bytes ){
	if( !data || !size_in_bytes ) return Steinberg_kInvalidArgument;
	so_host_attribute_t *attribute = so_host_attribute_find( self, id, 0 );
	if( !attribute || attribute->type != SO_HOST_ATTRIBUTE_BINARY ) return Steinberg_kResultFalse;
	*data = attribute->binary_value;
	*size_in_bytes = attribute->binary_size_bytes;
	return Steinberg_kResultTrue;
}

so_host_message_t *so_host_message_new( void ){
	so_host_message_t *message = calloc( 1, sizeof( *message ) );
	if( !message ) return NULL;
	message->vtbl = &so_host_message_vtbl;
	message->refs = 1;
	return message;
}

Steinberg_tresult SO_CALL so_host_message_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_Vst_IMessage_iid ) ){
		so_host_message_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_host_message_add_ref( void *self ){
	so_host_message_t *message = self;
	return message ? ++message->refs : 0;
}

u32 SO_CALL so_host_message_release( void *self ){
	so_host_message_t *message = self;
	if( !message ) return 0;
	if( message->refs ) message->refs--;
	u32 refs = message->refs;
	if( refs == 0 ){
		free( message->message_id );
		if( message->attributes ) so_host_attribute_list_release( message->attributes );
		free( message );
	}
	return refs;
}

Steinberg_FIDString SO_CALL so_host_message_get_message_id( void *self ){
	so_host_message_t *message = self;
	return message ? message->message_id : NULL;
}

void SO_CALL so_host_message_set_message_id( void *self, Steinberg_FIDString id ){
	so_host_message_t *message = self;
	if( !message ) return;
	char *copy = so_host_string_dup( id );
	if( id && !copy ) return;
	free( message->message_id );
	message->message_id = copy;
}

Steinberg_Vst_IAttributeList *SO_CALL so_host_message_get_attributes( void *self ){
	so_host_message_t *message = self;
	if( !message ) return NULL;
	if( !message->attributes ) message->attributes = so_host_attribute_list_new();
	return message->attributes ? (Steinberg_Vst_IAttributeList *)message->attributes : NULL;
}

Steinberg_tresult SO_CALL so_component_handler_qi( void *self, const Steinberg_TUID iid, void **obj ){
	if( !obj ) return Steinberg_kInvalidArgument;
	*obj = NULL;
	if( so_host_iid_eq( iid, Steinberg_FUnknown_iid ) || so_host_iid_eq( iid, Steinberg_Vst_IComponentHandler_iid ) ){
		so_component_handler_add_ref( self );
		*obj = self;
		return Steinberg_kResultTrue;
	}
	return Steinberg_kNoInterface;
}

u32 SO_CALL so_component_handler_add_ref( void *self ){
	so_component_handler_t *handler = self;
	return handler ? ++handler->refs : 0;
}

u32 SO_CALL so_component_handler_release( void *self ){
	so_component_handler_t *handler = self;
	if( !handler ) return 0;
	if( handler->refs ) handler->refs--;
	return handler->refs;
}

Steinberg_tresult SO_CALL so_component_handler_begin_edit( void *self, Steinberg_Vst_ParamID id ){
	(void)self;
	(void)id;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_component_handler_perform_edit( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value_normalized ){
	(void)self;
	(void)id;
	(void)value_normalized;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_component_handler_end_edit( void *self, Steinberg_Vst_ParamID id ){
	(void)self;
	(void)id;
	return Steinberg_kResultTrue;
}

Steinberg_tresult SO_CALL so_component_handler_restart_component( void *self, Steinberg_int32 flags ){
	(void)self;
	(void)flags;
	return Steinberg_kResultTrue;
}

void so_component_handler_init( so_component_handler_t *handler ){
	if( !handler ) return;
	memset( handler, 0, sizeof( *handler ) );
	handler->vtbl = &so_component_handler_vtbl;
	handler->refs = 1;
}

