#ifndef SO_HOST_H
#define SO_HOST_H

#include <stdlib.h>
#include <string.h>

#include "../../shared/base/typedefs.h"
#include "../../shared/vst3/vst3.h"

#ifndef SO_CALL
#define SO_CALL SMTG_STDMETHODCALLTYPE
#endif

#define SO_HOST_ATTRIBUTE_CAPACITY 64u

typedef struct{
	const Steinberg_Vst_IHostApplicationVtbl *vtbl;
	u32 refs;
} so_host_t;

typedef enum{
	SO_HOST_ATTRIBUTE_NONE = 0,
	SO_HOST_ATTRIBUTE_INT,
	SO_HOST_ATTRIBUTE_FLOAT,
	SO_HOST_ATTRIBUTE_STRING,
	SO_HOST_ATTRIBUTE_BINARY
} so_host_attribute_type_t;

typedef struct{
	char *id;
	so_host_attribute_type_t type;
	Steinberg_int64 int_value;
	double float_value;
	Steinberg_Vst_TChar *string_value;
	u32 string_size_bytes;
	void *binary_value;
	u32 binary_size_bytes;
} so_host_attribute_t;

typedef struct{
	const Steinberg_Vst_IAttributeListVtbl *vtbl;
	u32 refs;
	u32 count;
	so_host_attribute_t attributes[SO_HOST_ATTRIBUTE_CAPACITY];
} so_host_attribute_list_t;

typedef struct{
	const Steinberg_Vst_IMessageVtbl *vtbl;
	u32 refs;
	char *message_id;
	so_host_attribute_list_t *attributes;
} so_host_message_t;

typedef struct{
	const Steinberg_Vst_IComponentHandlerVtbl *vtbl;
	u32 refs;
} so_component_handler_t;

extern const Steinberg_Vst_IHostApplicationVtbl so_host_vtbl;
extern const Steinberg_Vst_IAttributeListVtbl so_host_attribute_list_vtbl;
extern const Steinberg_Vst_IMessageVtbl so_host_message_vtbl;
extern const Steinberg_Vst_IComponentHandlerVtbl so_component_handler_vtbl;

int so_host_iid_eq( const Steinberg_TUID a, const Steinberg_TUID b );
Steinberg_tresult SO_CALL so_host_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_host_add_ref( void *self );
u32 SO_CALL so_host_release( void *self );
Steinberg_tresult SO_CALL so_host_get_name( void *self, Steinberg_Vst_String128 name );
Steinberg_tresult SO_CALL so_host_create_instance( void *self, Steinberg_TUID cid, Steinberg_TUID iid, void **obj );

void so_host_init( so_host_t *host );

so_host_attribute_list_t *so_host_attribute_list_new( void );
void so_host_attribute_clear( so_host_attribute_t *attribute );
so_host_attribute_t *so_host_attribute_find( so_host_attribute_list_t *list, Steinberg_Vst_IAttributeList_AttrID id, int create );
Steinberg_tresult SO_CALL so_host_attribute_list_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_host_attribute_list_add_ref( void *self );
u32 SO_CALL so_host_attribute_list_release( void *self );
Steinberg_tresult SO_CALL so_host_attribute_list_set_int( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_int64 value );
Steinberg_tresult SO_CALL so_host_attribute_list_get_int( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_int64 *value );
Steinberg_tresult SO_CALL so_host_attribute_list_set_float( void *self, Steinberg_Vst_IAttributeList_AttrID id, double value );
Steinberg_tresult SO_CALL so_host_attribute_list_get_float( void *self, Steinberg_Vst_IAttributeList_AttrID id, double *value );
Steinberg_tresult SO_CALL so_host_attribute_list_set_string( void *self, Steinberg_Vst_IAttributeList_AttrID id, const Steinberg_Vst_TChar *string );
Steinberg_tresult SO_CALL so_host_attribute_list_get_string( void *self, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_Vst_TChar *string, Steinberg_uint32 size_in_bytes );
Steinberg_tresult SO_CALL so_host_attribute_list_set_binary( void *self, Steinberg_Vst_IAttributeList_AttrID id, const void *data, Steinberg_uint32 size_in_bytes );
Steinberg_tresult SO_CALL so_host_attribute_list_get_binary( void *self, Steinberg_Vst_IAttributeList_AttrID id, const void **data, Steinberg_uint32 *size_in_bytes );

so_host_message_t *so_host_message_new( void );
Steinberg_tresult SO_CALL so_host_message_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_host_message_add_ref( void *self );
u32 SO_CALL so_host_message_release( void *self );
Steinberg_FIDString SO_CALL so_host_message_get_message_id( void *self );
void SO_CALL so_host_message_set_message_id( void *self, Steinberg_FIDString id );
Steinberg_Vst_IAttributeList *SO_CALL so_host_message_get_attributes( void *self );

Steinberg_tresult SO_CALL so_component_handler_qi( void *self, const Steinberg_TUID iid, void **obj );
u32 SO_CALL so_component_handler_add_ref( void *self );
u32 SO_CALL so_component_handler_release( void *self );
Steinberg_tresult SO_CALL so_component_handler_begin_edit( void *self, Steinberg_Vst_ParamID id );
Steinberg_tresult SO_CALL so_component_handler_perform_edit( void *self, Steinberg_Vst_ParamID id, Steinberg_Vst_ParamValue value_normalized );
Steinberg_tresult SO_CALL so_component_handler_end_edit( void *self, Steinberg_Vst_ParamID id );
Steinberg_tresult SO_CALL so_component_handler_restart_component( void *self, Steinberg_int32 flags );
void so_component_handler_init( so_component_handler_t *handler );

#endif
