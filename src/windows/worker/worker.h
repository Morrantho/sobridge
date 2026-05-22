#ifndef SO_WORKER_H
#define SO_WORKER_H

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "../../shared/transport/transport.h"
#include "host.h"
#include "plugin.h"

int so_worker_env_truthy( const char *name );


int main( int argc, char **argv );

#endif